#include "daemon.h"

#include <QCoreApplication>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSocketNotifier>
#include <QTextStream>
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

#include "controls.h"
#include "modes.h"

namespace {

// At most 60 InputState signals a second.
constexpr int inputStateInterval = 17;

QString readLine(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString();
}

void append(Remapper::Output *to, const Remapper::Output &from) {
    to->gamepad += from.gamepad;
    to->keyboard += from.keyboard;
}

} // namespace

Daemon::Daemon(const DaemonOptions &options, QObject *parent)
    : QObject(parent), m_options(options), m_store(options.profileDirectory) {
    m_watchDebounce.setSingleShot(true);
    m_watchDebounce.setInterval(100);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watchDebounce, &QTimer::timeout, this, [this] {
        loadProfiles(false);
        watchProfiles();
    });

    m_batteryTimer.setInterval(30000);
    connect(&m_batteryTimer, &QTimer::timeout, this, &Daemon::readBattery);

    // A grab that Steam holds, or a /dev/uinput without permission, can come
    // right later without a reconnect, so keep trying while the pad is here.
    m_retryTimer.setInterval(3000);
    connect(&m_retryTimer, &QTimer::timeout, this, &Daemon::startRemapping);

    m_stateTimer.setSingleShot(true);
    connect(&m_stateTimer, &QTimer::timeout, this, &Daemon::publishInputState);

    connect(&m_monitor, &DeviceMonitor::added, this, [this](const EvdevInfo &info) {
        if (!m_device && EvdevDevice::isSupported(info, m_options.physPrefix))
            connectDevice(info);
    });
    connect(&m_monitor, &DeviceMonitor::removed, this, [this](const QString &devnode) {
        if (m_device && m_device->devnode() == devnode) {
            disconnectDevice();
            scan();
        } else if (!m_device && !m_deviceError.isEmpty()) {
            m_deviceError.clear();
            updateProperties();
        }
    });
}

Daemon::~Daemon() {
    stop();
    if (m_registered) {
        auto bus = QDBusConnection::sessionBus();
        bus.unregisterService(m_options.serviceName);
        bus.unregisterObject(objectPath);
    }
}

bool Daemon::start(QString *error) {
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };

    qDBusRegisterMetaType<InputStateMap>();
    if (!m_options.serviceName.isEmpty()) {
        auto bus = QDBusConnection::sessionBus();
        if (!bus.isConnected())
            return fail("Cannot reach the session D-Bus.");
        // The object goes up before the name, so a client that sees the name
        // can always call it.
        new DaemonAdaptor(this, bus);
        if (!bus.registerObject(objectPath, this))
            return fail(QString("Cannot register %1 on D-Bus.").arg(objectPath));
        if (!bus.registerService(m_options.serviceName)) {
            bus.unregisterObject(objectPath);
            return fail(QString("Another Xbox Accessories daemon already runs (%1 is taken).").arg(m_options.serviceName));
        }
        m_registered = true;
    }

    if (::access(m_options.uinputPath.toLocal8Bit().constData(), W_OK) != 0)
        m_uinputError = QString("No permission to write %1, so the virtual controller cannot be made. "
                                "Install the package's udev rule, then log in again.").arg(m_options.uinputPath);

    m_store.ensureDefault();
    loadProfiles(true);
    watchProfiles();

    QString problem;
    if (!m_monitor.start(&problem))
        return fail(problem);
    m_batteryTimer.start();
    scan();
    updateProperties();
    return true;
}

void Daemon::stop() {
    if (m_device) {
        stopRemapping();
        m_device->close();
        delete m_device;
        m_device = nullptr;
    }
    m_retryTimer.stop();
}

QVariantMap Daemon::properties() const {
    return {
        {"Connected", m_device != nullptr},
        {"Grabbed", m_remapping},
        {"DeviceName", m_device ? EvdevDevice::productName(m_info.product) : QString()},
        {"Battery", m_battery},
        {"Charging", m_charging},
        {"ActiveProfile", m_activeName},
        {"Profiles", m_profileNames},
        {"Error", error()},
    };
}

QString Daemon::statusJson() const {
    return QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(properties())).toJson(QJsonDocument::Compact));
}

// One sentence, the most pressing problem first.
QString Daemon::error() const {
    if (!m_uinputError.isEmpty())
        return m_uinputError;
    if (!m_deviceError.isEmpty())
        return m_deviceError;
    if (!m_device)
        return "No Xbox Elite Series 2 is connected. Connect it with the Xbox Wireless Adapter or a USB cable.";
    if (!m_profileError.isEmpty())
        return m_profileError;
    return m_ledError;
}

// Controller

void Daemon::scan() {
    if (m_device)
        return;
    for (const auto &info : m_monitor.devices())
        if (EvdevDevice::isSupported(info, m_options.physPrefix) && connectDevice(info))
            return;
    updateProperties();
}

bool Daemon::connectDevice(const EvdevInfo &info) {
    auto *device = new EvdevDevice(this);
    QString problem;
    if (!device->open(info.devnode, &problem)) {
        qWarning("%s", qPrintable(problem));
        delete device;
        m_deviceError = problem;
        updateProperties();
        return false;
    }
    m_device = device;
    m_info = info;
    m_deviceError.clear();
    m_device->onEvent = [this](const input_event &event) { onDeviceEvent(event); };
    connect(m_device, &EvdevDevice::lost, this, [this, device] {
        if (m_device != device)
            return;
        disconnectDevice();
        scan();
    });
    qInfo("Found %s at %s (%s)", qPrintable(info.name), qPrintable(info.devnode), qPrintable(info.phys));

    // A fresh Remapper per connect, so nothing pressed on the last pad lingers.
    m_remapper = Remapper(m_profile);
    for (int code : m_device->absCodes()) {
        const auto range = m_device->state().ranges.value(code);
        m_remapper.setAxisRange(code, range.min, range.max);
    }
    startRemapping();
    readBattery();
    QString ledError;
    writeLed(m_profile.ledBrightness, &ledError);
    updateProperties();
    publishInputState();
    return true;
}

void Daemon::disconnectDevice() {
    if (!m_device)
        return;
    qInfo("Lost %s", qPrintable(m_device->devnode()));
    stopRemapping();
    m_device->close();
    m_device->deleteLater();
    m_device = nullptr;
    m_info = {};
    m_battery.clear();
    m_charging = false;
    m_ledError.clear();
    m_retryTimer.stop();
    m_stateTimer.stop();
    m_lastState.clear();
    updateProperties();
}

void Daemon::startRemapping() {
    if (!m_device || m_remapping)
        return;
    // Check /dev/uinput before the grab, so a missing permission never takes
    // the pad away from games for nothing.
    if (::access(m_options.uinputPath.toLocal8Bit().constData(), W_OK) != 0) {
        m_uinputError = QString("No permission to write %1, so the virtual controller cannot be made. "
                                "Install the package's udev rule, then log in again.").arg(m_options.uinputPath);
        m_retryTimer.start();
        updateProperties();
        return;
    }
    QString problem;
    if (!m_device->grab(&problem)) {
        if (m_deviceError != problem)
            qWarning("%s", qPrintable(problem));
        m_uinputError.clear();
        m_deviceError = problem;
        m_retryTimer.start();
        updateProperties();
        return;
    }
    m_gamepad = new UinputDevice(UinputDevice::gamepadSpec(), this);
    m_keyboard = new UinputDevice(UinputDevice::keyboardSpec(), this);
    if (!m_gamepad->create(m_options.uinputPath, &problem) || !m_keyboard->create(m_options.uinputPath, &problem)) {
        qWarning("%s", qPrintable(problem));
        delete m_gamepad;
        delete m_keyboard;
        m_gamepad = m_keyboard = nullptr;
        m_device->ungrab();
        m_uinputError = problem;
        m_retryTimer.start();
        updateProperties();
        return;
    }
    m_gamepad->onUpload = [this](const ff_effect &effect) { return uploadEffect(effect); };
    m_gamepad->onErase = [this](int id) { eraseEffect(id); };
    m_gamepad->onPlay = [this](int id, int count) { playEffect(id, count); };
    m_uinputError.clear();
    m_deviceError.clear();
    m_remapping = true;
    m_retryTimer.stop();
    qInfo("Remapping %s to %s", qPrintable(m_device->devnode()), qPrintable(m_gamepad->eventNode()));
    feedState();
    updateProperties();
}

void Daemon::stopRemapping() {
    if (!m_remapping)
        return;
    send(m_remapper.releaseAll());
    m_pending = {};
    for (const auto &slot : std::as_const(m_effects))
        if (slot.physicalId >= 0)
            m_device->eraseEffect(slot.physicalId);
    m_effects.clear();
    if (m_testEffectId >= 0)
        m_device->eraseEffect(m_testEffectId);
    m_testEffectId = -1;
    delete m_gamepad;
    delete m_keyboard;
    m_gamepad = m_keyboard = nullptr;
    m_device->ungrab();
    m_remapping = false;
}

// The hot path: every event of the pad, in the notifier callback that read it.
void Daemon::onDeviceEvent(const input_event &event) {
    if (event.type == EV_KEY || event.type == EV_ABS) {
        m_stateDirty = true;
        if (m_remapping)
            append(&m_pending, m_remapper.process({event.type, event.code, event.value}));
    } else if (event.type == EV_SYN && event.code == SYN_REPORT) {
        flush();
        if (m_stateDirty) {
            m_stateDirty = false;
            scheduleInputState();
        }
    }
}

// Sends what is held and where the axes are, so the virtual pad starts (or,
// after a profile switch, goes on) from the true state.
void Daemon::feedState() {
    if (!m_remapping)
        return;
    const auto &state = m_device->state();
    // The shift button goes first, so the buttons held with it resolve on the
    // shift layer.
    if (const auto *shift = Controls::findButton(m_profile.shiftButton)) {
        if (shift->kind == Controls::Kind::Hat)
            append(&m_pending, m_remapper.process({EV_ABS, quint16(shift->code), state.abs.value(shift->code)}));
        else if (state.keys.contains(shift->code))
            append(&m_pending, m_remapper.process({EV_KEY, quint16(shift->code), 1}));
    }
    auto keys = state.keys.values();
    std::sort(keys.begin(), keys.end());
    for (int code : keys)
        append(&m_pending, m_remapper.process({EV_KEY, quint16(code), 1}));
    for (int code : m_device->absCodes())
        append(&m_pending, m_remapper.process({EV_ABS, quint16(code), state.abs.value(code)}));
    flush();
}

void Daemon::send(const Remapper::Output &output) {
    if (m_gamepad)
        m_gamepad->send(output.gamepad);
    if (m_keyboard)
        m_keyboard->send(output.keyboard);
}

void Daemon::flush() {
    if (m_pending.isEmpty())
        return;
    send(m_pending);
    m_pending = {};
}

// Profiles

void Daemon::loadProfiles(bool force) {
    m_profileNames = m_store.names();
    QString name = m_store.activeName();
    if (!m_profileNames.contains(name))
        name = m_profileNames.contains("default") ? QString("default") : m_profileNames.value(0);

    Profile profile;
    QString problem;
    if (!name.isEmpty() && !m_store.load(name, &profile, &problem)) {
        // Keep what runs now rather than quietly switching to defaults.
        m_profileError = QString("The profile \"%1\" cannot be used: %2.").arg(name, problem);
        m_activeName = name;
        updateProperties();
        return;
    }
    m_profileError.clear();
    // A save of some other profile must not end a preview of this one.
    const bool changed = force || name != m_activeName || profile != m_savedProfile;
    m_activeName = name;
    if (changed) {
        m_savedProfile = profile;
        applyProfile(profile);
    }
    updateProperties();
}

void Daemon::reloadProfiles() {
    loadProfiles(true);
    watchProfiles();
}

bool Daemon::activateProfile(const QString &name, QString *error) {
    QString problem;
    Profile profile;
    if (!ProfileStore::isValidName(name) || !m_store.names().contains(name))
        problem = QString("There is no profile named \"%1\".").arg(name);
    else if (!m_store.load(name, &profile, &problem) || !m_store.setActiveName(name, &problem))
        problem = QString("Cannot activate \"%1\": %2.").arg(name, problem);
    if (!problem.isEmpty()) {
        if (error)
            *error = problem;
        return false;
    }
    m_profileNames = m_store.names();
    m_activeName = name;
    m_savedProfile = profile;
    m_profileError.clear();
    applyProfile(profile);
    watchProfiles();
    return true;
}

bool Daemon::previewProfile(const QString &json, QString *error) {
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(json.toUtf8(), &parseError);
    QString problem;
    if (parseError.error != QJsonParseError::NoError)
        problem = QString("The profile is not valid JSON: %1.").arg(parseError.errorString());
    else if (!document.isObject())
        problem = "The profile must be a JSON object.";
    Profile profile;
    if (problem.isEmpty()) {
        QString invalid;
        profile = Profile::fromJson(document.object(), &invalid);
        if (!invalid.isEmpty())
            problem = QString("The profile is not valid: %1.").arg(invalid);
    }
    if (!problem.isEmpty()) {
        if (error)
            *error = problem;
        return false;
    }
    applyProfile(profile);
    return true;
}

void Daemon::applyProfile(const Profile &profile) {
    m_profile = profile;
    if (m_remapping) {
        send(m_remapper.setProfile(profile));
        feedState();
    } else {
        m_remapper.setProfile(profile);
    }
    for (auto &slot : m_effects)
        syncEffect(slot);
    if (m_device)
        writeLed(profile.ledBrightness, nullptr);
    updateProperties();
}

void Daemon::watchProfiles() {
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);
    // Saves rename files into place, so watch the directories, and the files
    // for editors that write in place.
    const QDir directory(m_store.directory());
    QStringList candidates{directory.absolutePath(), QFileInfo(directory.absolutePath()).absolutePath(),
                           QFileInfo(directory.absolutePath()).absolutePath() + "/active"};
    for (const auto &name : std::as_const(m_profileNames))
        candidates << directory.filePath(name + ".json");
    for (const auto &path : candidates)
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);
}

// Force feedback

ff_effect Daemon::scaleEffect(const ff_effect &effect, double intensity) {
    ff_effect scaled = effect;
    intensity = std::clamp(intensity, 0.0, 1.0);
    if (scaled.type == FF_RUMBLE) {
        scaled.u.rumble.strong_magnitude = quint16(std::lround(effect.u.rumble.strong_magnitude * intensity));
        scaled.u.rumble.weak_magnitude = quint16(std::lround(effect.u.rumble.weak_magnitude * intensity));
    }
    return scaled;
}

int Daemon::uploadEffect(const ff_effect &effect) {
    if (effect.type != FF_RUMBLE)
        return -EINVAL;
    auto &slot = m_effects[effect.id];
    slot.effect = effect;
    return syncEffect(slot);
}

// Puts one game effect on the physical pad as the profile wants it, or takes
// it off when vibration is off. The game always hears success, so turning
// vibration off never breaks it.
int Daemon::syncEffect(Effect &slot) {
    if (!m_device)
        return 0;
    if (!m_profile.vibration) {
        if (slot.physicalId >= 0) {
            m_device->playEffect(slot.physicalId, 0);
            m_device->eraseEffect(slot.physicalId);
        }
        slot.physicalId = -1;
        return 0;
    }
    ff_effect scaled = scaleEffect(slot.effect, m_profile.vibrationIntensity);
    scaled.id = slot.physicalId;
    QString problem;
    if (!m_device->uploadEffect(&scaled, &problem)) {
        qWarning("Cannot pass rumble to the controller: %s", qPrintable(problem));
        return -EIO;
    }
    slot.physicalId = scaled.id;
    return 0;
}

void Daemon::eraseEffect(int id) {
    const auto slot = m_effects.take(id);
    if (m_device && slot.physicalId >= 0)
        m_device->eraseEffect(slot.physicalId);
}

void Daemon::playEffect(int id, int count) {
    const auto it = m_effects.constFind(id);
    if (m_device && it != m_effects.constEnd() && it->physicalId >= 0)
        m_device->playEffect(it->physicalId, count);
}

bool Daemon::testRumble(double strength, uint milliseconds, QString *error) {
    QString problem;
    if (!m_device) {
        problem = "No controller is connected.";
    } else {
        ff_effect effect{};
        effect.type = FF_RUMBLE;
        effect.id = m_testEffectId;
        const auto magnitude = quint16(std::lround(std::clamp(strength, 0.0, 1.0) * 0xffff));
        effect.u.rumble.strong_magnitude = magnitude;
        effect.u.rumble.weak_magnitude = magnitude;
        effect.replay.length = quint16(std::clamp<uint>(milliseconds, 1, 10000));
        if (m_device->uploadEffect(&effect, &problem)) {
            m_testEffectId = effect.id;
            m_device->playEffect(effect.id, 1);
        } else {
            problem = QString("The controller refused to rumble: %1.").arg(problem);
        }
    }
    if (!problem.isEmpty() && error)
        *error = problem;
    return problem.isEmpty();
}

// Battery and LED

void Daemon::readBattery() {
    QString level, status;
    if (m_device && !m_info.parentSyspath.isEmpty()) {
        const QDir supplies(m_info.parentSyspath + "/power_supply");
        const auto names = supplies.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        if (!names.isEmpty()) {
            level = readLine(supplies.filePath(names.first() + "/capacity_level"));
            status = readLine(supplies.filePath(names.first() + "/status"));
            if (level.isEmpty())
                level = "Unknown";
        }
    }
    m_battery = level;
    m_charging = status == "Charging";
    updateProperties();
}

QString Daemon::ledPath() const {
    if (!m_device || m_info.parentSyspath.isEmpty())
        return {};
    const QDir leds(m_info.parentSyspath + "/leds");
    const auto names = leds.entryList({"*:white:status"}, QDir::Dirs | QDir::NoDotAndDotDot);
    return names.isEmpty() ? QString() : leds.filePath(names.first());
}

bool Daemon::writeLed(int value, QString *error) {
    const QString path = ledPath();
    QString problem;
    if (path.isEmpty()) {
        problem = "The controller has no guide button light to set.";
    } else {
        bool ok = false;
        const int max = readLine(path + "/max_brightness").toInt(&ok);
        const QByteArray text = QByteArray::number(std::clamp(value, 0, ok && max > 0 ? max : 50)) + "\n";
        const int fd = ::open(QString(path + "/brightness").toLocal8Bit().constData(), O_WRONLY | O_CLOEXEC);
        if (fd < 0 || ::write(fd, text.constData(), text.size()) < 0)
            problem = errno == EACCES || errno == EPERM
                        ? QString("No permission to set the guide button light. Install the package's udev rule, then reconnect the controller.")
                        : QString("Cannot set the guide button light: %1.").arg(QString::fromLocal8Bit(strerror(errno)));
        if (fd >= 0)
            ::close(fd);
        // A light without permission is worth one sentence, never a failure.
        m_ledError = problem;
        updateProperties();
    }
    if (!problem.isEmpty() && error)
        *error = problem;
    return problem.isEmpty();
}

bool Daemon::setLedBrightness(int value, QString *error) {
    if (!m_device) {
        if (error)
            *error = "No controller is connected.";
        return false;
    }
    return writeLed(value, error);
}

// State reports

void Daemon::scheduleInputState() {
    if (m_stateTimer.isActive())
        return;
    const qint64 wait = m_stateClock.isValid() ? inputStateInterval - m_stateClock.elapsed() : 0;
    if (wait <= 0)
        publishInputState();
    else
        m_stateTimer.start(int(wait));
}

void Daemon::publishInputState() {
    if (!m_device)
        return;
    const auto values = m_device->state().toMap();
    if (values == m_lastState)
        return;
    m_lastState = values;
    m_stateClock.start();
    emit inputState(values);
}

void Daemon::updateProperties() {
    const auto current = properties();
    QVariantMap changed;
    for (auto it = current.begin(); it != current.end(); ++it)
        if (m_published.value(it.key()) != it.value() || !m_published.contains(it.key()))
            changed.insert(it.key(), it.value());
    m_published = current;
    if (!changed.isEmpty())
        emit propertiesChanged(changed);
}

// D-Bus

DaemonAdaptor::DaemonAdaptor(Daemon *daemon, const QDBusConnection &connection)
    : QDBusAbstractAdaptor(daemon), m_daemon(daemon), m_connection(connection) {
    connect(daemon, &Daemon::inputState, this, &DaemonAdaptor::InputState);
    // Qt sends no PropertiesChanged for adaptors, so send it by hand.
    connect(daemon, &Daemon::propertiesChanged, this, [this](const QVariantMap &changed) {
        auto signal = QDBusMessage::createSignal(Daemon::objectPath, "org.freedesktop.DBus.Properties",
                                                 "PropertiesChanged");
        signal << QString::fromLatin1(Daemon::interfaceName) << changed << QStringList();
        m_connection.send(signal);
    });
    m_previewWatcher.setConnection(m_connection);
    m_previewWatcher.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_previewWatcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
        endPreviewWatch();
        m_daemon->reloadProfiles();
    });
}

void DaemonAdaptor::endPreviewWatch() { m_previewWatcher.setWatchedServices({}); }

QString DaemonAdaptor::Status() { return m_daemon->statusJson(); }

void DaemonAdaptor::ActivateProfile(const QString &name, const QDBusMessage &message) {
    QString error;
    const bool ok = m_daemon->activateProfile(name, &error);
    if (ok)
        endPreviewWatch();
    reply(message, ok, error);
}

void DaemonAdaptor::ReloadProfiles() {
    endPreviewWatch();
    m_daemon->reloadProfiles();
}

void DaemonAdaptor::PreviewProfile(const QString &json, const QDBusMessage &message) {
    QString error;
    const bool ok = m_daemon->previewProfile(json, &error);
    if (ok && !message.service().isEmpty())
        m_previewWatcher.setWatchedServices({message.service()});
    reply(message, ok, error);
}

void DaemonAdaptor::TestRumble(double strength, uint ms, const QDBusMessage &message) {
    QString error;
    const bool ok = m_daemon->testRumble(strength, ms, &error);
    reply(message, ok, error);
}

void DaemonAdaptor::SetLedBrightness(int value, const QDBusMessage &message) {
    QString error;
    const bool ok = m_daemon->setLedBrightness(value, &error);
    reply(message, ok, error);
}

void DaemonAdaptor::reply(const QDBusMessage &message, bool ok, const QString &error) {
    if (ok)
        return;
    message.setDelayedReply(true);
    m_connection.send(message.createErrorReply(QDBusError::Failed, error));
}

// Entry point

namespace {

int signalSockets[2] = {-1, -1};

void onSignal(int) {
    const char byte = 1;
    if (::write(signalSockets[0], &byte, 1) < 0) {
        // Nothing to do in a signal handler; the next signal tries again.
    }
}

} // namespace

int runDaemon(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    app.setApplicationName("omarchy-xbox-accessories");

    // SIGTERM and SIGINT end the event loop through a socket, so the cleanup
    // below runs in normal code: release, ungrab, destroy.
    if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, signalSockets) != 0) {
        QTextStream(stderr) << "daemon: cannot set up signal handling\n";
        return 1;
    }
    QSocketNotifier signalNotifier(signalSockets[1], QSocketNotifier::Read);
    QObject::connect(&signalNotifier, &QSocketNotifier::activated, &app, [] {
        char byte;
        if (::read(signalSockets[1], &byte, 1) > 0)
            QCoreApplication::quit();
    });
    struct sigaction action {};
    action.sa_handler = onSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);

    Daemon daemon;
    QString error;
    if (!daemon.start(&error)) {
        QTextStream(stderr) << "daemon: " << error << "\n";
        return 1;
    }
    const int code = app.exec();
    daemon.stop();
    return code;
}
