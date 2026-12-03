#include "evdevdevice.h"

#include <QTimer>
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <libudev.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "controls.h"
#include "uinputdevice.h"

namespace {

constexpr quint16 microsoftVendor = 0x045e;
constexpr quint16 eliteSeries2Product = 0x0b00;

bool testBit(const unsigned char *bits, int bit) { return bits[bit / 8] & (1 << (bit % 8)); }

// Scales a raw axis value onto the fixed range InputState reports.
int scale(int value, const ControllerState::Range &range, int outMin, int outMax) {
    if (range.max <= range.min || (range.min == outMin && range.max == outMax))
        return std::clamp(value, outMin, outMax);
    const long long span = range.max - range.min;
    const long long scaled = outMin + (static_cast<long long>(value) - range.min) * (outMax - outMin) / span;
    return static_cast<int>(std::clamp<long long>(scaled, outMin, outMax));
}

QString attribute(udev_device *device, const char *name) {
    const char *value = device ? udev_device_get_sysattr_value(device, name) : nullptr;
    return value ? QString::fromLatin1(value).trimmed() : QString();
}

} // namespace

QMap<QString, int> ControllerState::toMap() const {
    QMap<QString, int> values;
    for (const auto &control : Controls::buttons) {
        const bool pressed = control.kind == Controls::Kind::Hat ? abs.value(control.code) == control.hatValue
                                                                 : keys.contains(control.code);
        values.insert(QString::fromLatin1(control.id), pressed ? 1 : 0);
    }
    const struct {
        const char *id;
        int code;
        bool trigger;
    } axes[] = {{"left_stick_x", ABS_X, false},  {"left_stick_y", ABS_Y, false}, {"right_stick_x", ABS_RX, false},
                {"right_stick_y", ABS_RY, false}, {"lt", ABS_Z, true},           {"rt", ABS_RZ, true}};
    for (const auto &axis : axes) {
        const int value = abs.value(axis.code, axis.trigger ? ranges.value(axis.code).min : 0);
        values.insert(QString::fromLatin1(axis.id), axis.trigger ? scale(value, ranges.value(axis.code), 0, 1023)
                                                                 : scale(value, ranges.value(axis.code), -32768, 32767));
    }
    return values;
}

EvdevDevice::EvdevDevice(QObject *parent) : QObject(parent) {}

EvdevDevice::~EvdevDevice() { close(); }

bool EvdevDevice::isSupported(const EvdevInfo &info, const QString &physPrefix) {
    // Our own virtual controller says it is an Xbox pad too, so rule it out by
    // name and phys before anything else.
    if (info.phys.startsWith(QLatin1String(UinputDevice::physPrefix))
        || info.name.startsWith(QLatin1String(UinputDevice::namePrefix)))
        return false;
    return info.vendor == microsoftVendor && info.product == eliteSeries2Product
        && (info.bus == BUS_VIRTUAL || info.bus == BUS_USB) && !physPrefix.isEmpty()
        && info.phys.startsWith(physPrefix) && info.devnode.startsWith("/dev/input/event");
}

QString EvdevDevice::productName(quint16 product) {
    return product == eliteSeries2Product ? "Xbox Elite Series 2" : "Xbox Controller";
}

bool EvdevDevice::open(const QString &devnode, QString *error) {
    close();
    // Read-write, because force feedback is written to the node.
    m_fd = ::open(devnode.toLocal8Bit().constData(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (m_fd < 0) {
        if (error)
            *error = errno == EACCES ? QString("No permission to open %1. Add your user to the input group.").arg(devnode)
                                     : QString("Cannot open %1: %2.").arg(devnode, QString::fromLocal8Bit(strerror(errno)));
        return false;
    }
    m_devnode = devnode;

    unsigned char keyBits[KEY_MAX / 8 + 1] = {};
    unsigned char absBits[ABS_MAX / 8 + 1] = {};
    ioctl(m_fd, EVIOCGBIT(EV_KEY, sizeof keyBits), keyBits);
    ioctl(m_fd, EVIOCGBIT(EV_ABS, sizeof absBits), absBits);
    for (int code = 0; code <= KEY_MAX; ++code)
        if (testBit(keyBits, code))
            m_keyCodes << code;
    for (int code = 0; code <= ABS_MAX; ++code) {
        input_absinfo info{};
        if (testBit(absBits, code) && ioctl(m_fd, EVIOCGABS(code), &info) == 0) {
            m_absCodes << code;
            m_state.ranges.insert(code, {info.minimum, info.maximum});
            m_state.abs.insert(code, info.value);
        }
    }
    unsigned char pressed[KEY_MAX / 8 + 1] = {};
    if (ioctl(m_fd, EVIOCGKEY(sizeof pressed), pressed) >= 0)
        for (int code : m_keyCodes)
            if (testBit(pressed, code))
                m_state.keys.insert(code);

    m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &EvdevDevice::readEvents);
    return true;
}

void EvdevDevice::close() {
    if (m_notifier) {
        m_notifier->setEnabled(false);
        m_notifier->deleteLater();
        m_notifier = nullptr;
    }
    if (m_fd >= 0) {
        ungrab();
        ::close(m_fd);
    }
    m_fd = -1;
    m_grabbed = false;
    m_dropped = false;
    m_keyCodes.clear();
    m_absCodes.clear();
    m_state = {};
}

bool EvdevDevice::grab(QString *error) {
    if (m_grabbed)
        return true;
    if (m_fd >= 0 && ioctl(m_fd, EVIOCGRAB, 1) == 0) {
        m_grabbed = true;
        return true;
    }
    if (error)
        *error = errno == EBUSY ? QString("Another program, often Steam, holds the controller, so it cannot be remapped.")
                                : QString("Cannot take the controller: %1.").arg(QString::fromLocal8Bit(strerror(errno)));
    return false;
}

void EvdevDevice::ungrab() {
    if (m_grabbed && m_fd >= 0)
        ioctl(m_fd, EVIOCGRAB, 0);
    m_grabbed = false;
}

bool EvdevDevice::uploadEffect(ff_effect *effect, QString *error) {
    if (m_fd >= 0 && ioctl(m_fd, EVIOCSFF, effect) == 0)
        return true;
    if (error)
        *error = QString::fromLocal8Bit(strerror(errno));
    return false;
}

void EvdevDevice::eraseEffect(int id) {
    if (m_fd >= 0 && id >= 0)
        ioctl(m_fd, EVIOCRMFF, id);
}

void EvdevDevice::playEffect(int id, int count) {
    if (m_fd < 0 || id < 0)
        return;
    input_event event{};
    event.type = EV_FF;
    event.code = id;
    event.value = count;
    if (::write(m_fd, &event, sizeof event) < 0) {
        // A full queue or a vanished pad; the next read reports the latter.
    }
}

void EvdevDevice::readEvents() {
    input_event events[64];
    while (m_fd >= 0) {
        const ssize_t size = ::read(m_fd, events, sizeof events);
        if (size < 0) {
            if (errno == EINTR)
                continue;
            if (errno != EAGAIN) {
                // The controller is gone. Stop the notifier now, or it fires
                // again and again until the queued slot closes the node.
                m_notifier->setEnabled(false);
                QTimer::singleShot(0, this, &EvdevDevice::lost);
            }
            return;
        }
        const int count = size / sizeof(input_event);
        for (int i = 0; i < count && m_fd >= 0; ++i)
            handle(events[i]);
        if (count < int(std::size(events)))
            return;
    }
}

void EvdevDevice::handle(const input_event &event) {
    if (event.type == EV_SYN && event.code == SYN_DROPPED) {
        m_dropped = true;
        return;
    }
    if (m_dropped) {
        // The kernel's queue overflowed: what follows up to the next report is
        // a partial frame, so drop it and read the true state instead.
        if (event.type == EV_SYN && event.code == SYN_REPORT) {
            m_dropped = false;
            resync();
        }
        return;
    }
    if (event.type == EV_KEY) {
        if (event.value)
            m_state.keys.insert(event.code);
        else
            m_state.keys.remove(event.code);
    } else if (event.type == EV_ABS) {
        m_state.abs.insert(event.code, event.value);
    }
    if (onEvent)
        onEvent(event);
}

void EvdevDevice::resync() {
    unsigned char pressed[KEY_MAX / 8 + 1] = {};
    if (ioctl(m_fd, EVIOCGKEY(sizeof pressed), pressed) >= 0) {
        for (int code : m_keyCodes) {
            const bool down = testBit(pressed, code);
            if (down != m_state.keys.contains(code))
                emitEvent(EV_KEY, code, down ? 1 : 0);
        }
    }
    for (int code : m_absCodes) {
        input_absinfo info{};
        if (ioctl(m_fd, EVIOCGABS(code), &info) == 0 && info.value != m_state.abs.value(code))
            emitEvent(EV_ABS, code, info.value);
    }
    emitEvent(EV_SYN, SYN_REPORT, 0);
}

void EvdevDevice::emitEvent(quint16 type, quint16 code, qint32 value) {
    input_event event{};
    event.type = type;
    event.code = code;
    event.value = value;
    handle(event);
}

DeviceMonitor::DeviceMonitor(QObject *parent) : QObject(parent) {}

DeviceMonitor::~DeviceMonitor() {
    delete m_notifier;
    if (m_monitor)
        udev_monitor_unref(m_monitor);
    if (m_udev)
        udev_unref(m_udev);
}

bool DeviceMonitor::start(QString *error) {
    m_udev = udev_new();
    if (m_udev)
        m_monitor = udev_monitor_new_from_netlink(m_udev, "udev");
    if (!m_monitor || udev_monitor_filter_add_match_subsystem_devtype(m_monitor, "input", nullptr) < 0
        || udev_monitor_enable_receiving(m_monitor) < 0) {
        if (error)
            *error = "Cannot watch udev for controllers.";
        return false;
    }
    const int fd = udev_monitor_get_fd(m_monitor);
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
    m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &DeviceMonitor::receive);
    return true;
}

QList<EvdevInfo> DeviceMonitor::devices() const {
    QList<EvdevInfo> list;
    if (!m_udev)
        return list;
    udev_enumerate *enumerate = udev_enumerate_new(m_udev);
    udev_enumerate_add_match_subsystem(enumerate, "input");
    udev_enumerate_add_match_sysname(enumerate, "event*");
    // Skips nodes udev is still setting up; their "add" arrives on the monitor.
    udev_enumerate_add_match_is_initialized(enumerate);
    udev_enumerate_scan_devices(enumerate);
    udev_list_entry *entry;
    udev_list_entry_foreach(entry, udev_enumerate_get_list_entry(enumerate)) {
        udev_device *device = udev_device_new_from_syspath(m_udev, udev_list_entry_get_name(entry));
        if (!device)
            continue;
        const auto found = info(device);
        if (!found.devnode.isEmpty())
            list << found;
        udev_device_unref(device);
    }
    udev_enumerate_unref(enumerate);
    std::sort(list.begin(), list.end(), [](const EvdevInfo &a, const EvdevInfo &b) { return a.devnode < b.devnode; });
    return list;
}

void DeviceMonitor::receive() {
    while (udev_device *device = udev_monitor_receive_device(m_monitor)) {
        const QString action = QString::fromLatin1(udev_device_get_action(device));
        const QString sysname = QString::fromLatin1(udev_device_get_sysname(device));
        if (sysname.startsWith("event")) {
            const auto found = info(device);
            if (action == "remove") {
                const char *node = udev_device_get_devnode(device);
                emit removed(node ? QString::fromLocal8Bit(node) : "/dev/input/" + sysname);
            } else if ((action == "add" || action == "change") && !found.devnode.isEmpty()) {
                emit added(found);
            }
        }
        udev_device_unref(device);
    }
}

EvdevInfo DeviceMonitor::info(udev_device *device) {
    EvdevInfo found;
    const char *node = udev_device_get_devnode(device);
    if (!node)
        return found;
    found.devnode = QString::fromLocal8Bit(node);
    found.syspath = QString::fromLocal8Bit(udev_device_get_syspath(device));
    // eventN sits under inputN, which carries the ids, under the gip device.
    udev_device *input = udev_device_get_parent(device);
    found.name = attribute(input, "name");
    found.phys = attribute(input, "phys");
    found.bus = attribute(input, "id/bustype").toUShort(nullptr, 16);
    found.vendor = attribute(input, "id/vendor").toUShort(nullptr, 16);
    found.product = attribute(input, "id/product").toUShort(nullptr, 16);
    if (udev_device *owner = input ? udev_device_get_parent(input) : nullptr)
        found.parentSyspath = QString::fromLocal8Bit(udev_device_get_syspath(owner));
    return found;
}
