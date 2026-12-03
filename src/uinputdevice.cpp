#include "uinputdevice.h"

#include <QDir>
#include <QVarLengthArray>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

UinputDevice::Spec UinputDevice::gamepadSpec() {
    Spec spec;
    spec.name = QString::fromLatin1(namePrefix) + " Controller";
    spec.phys = QString::fromLatin1(physPrefix) + "gamepad";
    spec.vendor = 0x045e;
    spec.product = 0x02ea;
    spec.version = 0x0301;
    spec.keys = {BTN_A, BTN_B, BTN_X, BTN_Y, BTN_TL, BTN_TR, BTN_SELECT, BTN_START,
                 BTN_MODE, BTN_THUMBL, BTN_THUMBR, KEY_RECORD};
    for (int code : {ABS_X, ABS_Y, ABS_RX, ABS_RY})
        spec.axes << Axis{code, Remapper::stickMin, Remapper::stickMax, 16, 128};
    spec.axes << Axis{ABS_Z, 0, Remapper::triggerMax} << Axis{ABS_RZ, 0, Remapper::triggerMax};
    spec.axes << Axis{ABS_HAT0X, -1, 1} << Axis{ABS_HAT0Y, -1, 1};
    spec.rumble = true;
    return spec;
}

UinputDevice::Spec UinputDevice::keyboardSpec() {
    Spec spec;
    spec.name = QString::fromLatin1(namePrefix) + " Keyboard";
    spec.phys = QString::fromLatin1(physPrefix) + "keyboard";
    spec.bus = BUS_VIRTUAL;
    // Every key below the button range, which holds all a profile can send.
    // Joystick and mouse buttons stay out, or udev would call the keyboard a
    // joystick. Power and radio keys stay out too, so logind and rfkill have
    // no reason to listen to it.
    const QList<int> skipped{KEY_POWER, KEY_SLEEP, KEY_WAKEUP, KEY_SUSPEND, KEY_BLUETOOTH,
                             KEY_WLAN, KEY_UWB, KEY_WWAN, KEY_RFKILL};
    for (int code = KEY_ESC; code < BTN_MISC; ++code)
        if (!skipped.contains(code))
            spec.keys << code;
    return spec;
}

UinputDevice::UinputDevice(const Spec &spec, QObject *parent) : QObject(parent), m_spec(spec) {}

UinputDevice::~UinputDevice() { destroy(); }

bool UinputDevice::create(const QString &path, QString *error) {
    destroy();
    const int fd = ::open(path.toLocal8Bit().constData(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        if (error)
            *error = errno == EACCES || errno == EPERM
                       ? QString("No permission to write %1, so the virtual controller cannot be made. "
                                 "Install the package's udev rule, then log in again.").arg(path)
                       : QString("Cannot open %1: %2.").arg(path, QString::fromLocal8Bit(strerror(errno)));
        return false;
    }

    bool ok = true;
    if (!m_spec.keys.isEmpty()) {
        ok &= ioctl(fd, UI_SET_EVBIT, EV_KEY) == 0;
        for (int code : m_spec.keys)
            ok &= ioctl(fd, UI_SET_KEYBIT, code) == 0;
    }
    if (!m_spec.axes.isEmpty()) {
        ok &= ioctl(fd, UI_SET_EVBIT, EV_ABS) == 0;
        for (const auto &axis : m_spec.axes) {
            uinput_abs_setup setup{};
            setup.code = axis.code;
            setup.absinfo.minimum = axis.min;
            setup.absinfo.maximum = axis.max;
            setup.absinfo.fuzz = axis.fuzz;
            setup.absinfo.flat = axis.flat;
            ok &= ioctl(fd, UI_ABS_SETUP, &setup) == 0;
        }
    }
    if (m_spec.rumble) {
        ok &= ioctl(fd, UI_SET_EVBIT, EV_FF) == 0;
        ok &= ioctl(fd, UI_SET_FFBIT, FF_RUMBLE) == 0;
    }
    uinput_setup setup{};
    setup.id.bustype = m_spec.bus;
    setup.id.vendor = m_spec.vendor;
    setup.id.product = m_spec.product;
    setup.id.version = m_spec.version;
    setup.ff_effects_max = m_spec.rumble ? 16 : 0;
    std::strncpy(setup.name, m_spec.name.toUtf8().constData(), UINPUT_MAX_NAME_SIZE - 1);
    ok &= ioctl(fd, UI_DEV_SETUP, &setup) == 0;
    ok &= ioctl(fd, UI_SET_PHYS, m_spec.phys.toUtf8().constData()) == 0;
    if (!ok || ioctl(fd, UI_DEV_CREATE) != 0) {
        if (error)
            *error = QString("Cannot make the virtual device \"%1\": %2.")
                         .arg(m_spec.name, QString::fromLocal8Bit(strerror(errno)));
        ::close(fd);
        return false;
    }
    m_fd = fd;

    // Only force feedback comes back from the kernel; a keyboard needs no reader.
    if (m_spec.rumble) {
        m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, &UinputDevice::readRequests);
    }
    return true;
}

void UinputDevice::destroy() {
    if (m_notifier) {
        m_notifier->setEnabled(false);
        m_notifier->deleteLater();
        m_notifier = nullptr;
    }
    if (m_fd >= 0) {
        ioctl(m_fd, UI_DEV_DESTROY);
        ::close(m_fd);
    }
    m_fd = -1;
}

void UinputDevice::send(const QList<InputEvent> &events) {
    if (m_fd < 0 || events.isEmpty())
        return;
    QVarLengthArray<input_event, 32> buffer;
    for (const auto &event : events) {
        input_event raw{};
        raw.type = event.type;
        raw.code = event.code;
        raw.value = event.value;
        buffer.append(raw);
    }
    buffer.append(input_event{});  // EV_SYN, SYN_REPORT, 0
    const ssize_t size = ::write(m_fd, buffer.constData(), buffer.size() * sizeof(input_event));
    if (size < 0)
        qWarning("uinput write to %s failed: %s", qPrintable(m_spec.name), strerror(errno));
}

QString UinputDevice::eventNode() const {
    if (m_fd < 0)
        return {};
    char sysname[64] = {};
    if (ioctl(m_fd, UI_GET_SYSNAME(sizeof sysname - 1), sysname) < 0)
        return {};
    const QDir dir("/sys/devices/virtual/input/" + QString::fromLatin1(sysname));
    const auto events = dir.entryList({"event*"}, QDir::Dirs);
    return events.isEmpty() ? QString() : "/dev/input/" + events.first();
}

void UinputDevice::readRequests() {
    input_event events[16];
    for (;;) {
        const ssize_t size = ::read(m_fd, events, sizeof events);
        if (size <= 0)
            return;
        for (int i = 0; i < int(size / sizeof(input_event)); ++i) {
            const auto &event = events[i];
            if (event.type == EV_UINPUT && event.code == UI_FF_UPLOAD) {
                uinput_ff_upload upload{};
                upload.request_id = event.value;
                if (ioctl(m_fd, UI_BEGIN_FF_UPLOAD, &upload) != 0)
                    continue;
                upload.retval = onUpload ? onUpload(upload.effect) : 0;
                ioctl(m_fd, UI_END_FF_UPLOAD, &upload);
            } else if (event.type == EV_UINPUT && event.code == UI_FF_ERASE) {
                uinput_ff_erase erase{};
                erase.request_id = event.value;
                if (ioctl(m_fd, UI_BEGIN_FF_ERASE, &erase) != 0)
                    continue;
                if (onErase)
                    onErase(erase.effect_id);
                erase.retval = 0;
                ioctl(m_fd, UI_END_FF_ERASE, &erase);
            } else if (event.type == EV_FF && onPlay) {
                onPlay(event.code, event.value);
            }
        }
    }
}
