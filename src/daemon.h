#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <linux/input.h>

#include "evdevdevice.h"
#include "profile.h"
#include "remapper.h"
#include "uinputdevice.h"

using InputStateMap = QMap<QString, int>;

struct DaemonOptions {
    QString profileDirectory;                          // {} means ProfileStore's XDG path
    QString physPrefix = "gip";                        // which controllers to take; tests use their own
    QString serviceName = "org.omarchy.XboxAccessories"; // {} stays off the bus (tests)
    QString uinputPath = "/dev/uinput";
};

// The remap service: finds the controller, grabs it, feeds its events through
// the Remapper into the virtual devices, and reports its state on D-Bus as
// docs/ARCHITECTURE.md describes. Events go out in the socket notifier
// callback that reads them; no timer sits in that path.
class Daemon : public QObject {
    Q_OBJECT

public:
    static constexpr char objectPath[] = "/org/omarchy/XboxAccessories";
    static constexpr char interfaceName[] = "org.omarchy.XboxAccessories1";

    explicit Daemon(const DaemonOptions &options = DaemonOptions(), QObject *parent = nullptr);
    ~Daemon() override;

    // Takes the bus name (and fails if another daemon has it), loads the
    // profiles, and starts looking for the controller.
    bool start(QString *error = nullptr);
    // Releases every output, destroys the virtual devices, and lets go of the
    // controller.
    void stop();

    // The D-Bus properties, by their D-Bus names.
    QVariantMap properties() const;
    QString statusJson() const;
    QString error() const;
    bool isConnected() const { return m_device != nullptr; }
    bool isGrabbed() const { return m_remapping; }
    const Profile &profile() const { return m_profile; }

    bool activateProfile(const QString &name, QString *error = nullptr);
    void reloadProfiles();
    bool previewProfile(const QString &json, QString *error = nullptr);
    bool testRumble(double strength, uint milliseconds, QString *error = nullptr);
    bool setLedBrightness(int value, QString *error = nullptr);

    QString gamepadEventNode() const { return m_gamepad ? m_gamepad->eventNode() : QString(); }
    QString keyboardEventNode() const { return m_keyboard ? m_keyboard->eventNode() : QString(); }

    // A game's rumble, scaled by the profile's intensity (0..1).
    static ff_effect scaleEffect(const ff_effect &effect, double intensity);

signals:
    void propertiesChanged(const QVariantMap &changed);
    void inputState(const InputStateMap &values);

private:
    struct Effect {
        ff_effect effect{};
        int physicalId = -1;
    };

    void scan();
    bool connectDevice(const EvdevInfo &info);
    void disconnectDevice();
    void startRemapping();
    void stopRemapping();
    void onDeviceEvent(const input_event &event);
    void feedState();
    void send(const Remapper::Output &output);
    void flush();

    void loadProfiles(bool force);
    void applyProfile(const Profile &profile);
    void watchProfiles();

    int uploadEffect(const ff_effect &effect);
    int syncEffect(Effect &slot);
    void eraseEffect(int id);
    void playEffect(int id, int count);

    void readBattery();
    QString ledPath() const;
    bool writeLed(int value, QString *error);

    void scheduleInputState();
    void publishInputState();
    void updateProperties();

    DaemonOptions m_options;
    bool m_registered = false;
    ProfileStore m_store;
    DeviceMonitor m_monitor;
    EvdevDevice *m_device = nullptr;
    EvdevInfo m_info;
    UinputDevice *m_gamepad = nullptr;
    UinputDevice *m_keyboard = nullptr;
    bool m_remapping = false;
    Remapper m_remapper;
    Remapper::Output m_pending;

    Profile m_profile;        // the one applied, maybe a preview
    Profile m_savedProfile;   // the active profile as it is on disk
    QString m_activeName;
    QStringList m_profileNames;
    QFileSystemWatcher m_watcher;
    QTimer m_watchDebounce;

    QHash<int, Effect> m_effects;  // the virtual pad's effect id -> the physical one
    int m_testEffectId = -1;

    QString m_battery;
    bool m_charging = false;
    QTimer m_batteryTimer;
    QTimer m_retryTimer;

    QString m_uinputError, m_deviceError, m_profileError, m_ledError;
    QVariantMap m_published;

    bool m_stateDirty = false;
    InputStateMap m_lastState;
    QElapsedTimer m_stateClock;
    QTimer m_stateTimer;
};

// The org.omarchy.XboxAccessories1 interface on the session bus.
class DaemonAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.omarchy.XboxAccessories1")
    Q_PROPERTY(bool Connected READ connected)
    Q_PROPERTY(bool Grabbed READ grabbed)
    Q_PROPERTY(QString DeviceName READ deviceName)
    Q_PROPERTY(QString Battery READ battery)
    Q_PROPERTY(bool Charging READ charging)
    Q_PROPERTY(QString ActiveProfile READ activeProfile)
    Q_PROPERTY(QStringList Profiles READ profiles)
    Q_PROPERTY(QString Error READ error)

public:
    DaemonAdaptor(Daemon *daemon, const QDBusConnection &connection);

    bool connected() const { return value("Connected").toBool(); }
    bool grabbed() const { return value("Grabbed").toBool(); }
    QString deviceName() const { return value("DeviceName").toString(); }
    QString battery() const { return value("Battery").toString(); }
    bool charging() const { return value("Charging").toBool(); }
    QString activeProfile() const { return value("ActiveProfile").toString(); }
    QStringList profiles() const { return value("Profiles").toStringList(); }
    QString error() const { return m_daemon->error(); }

public slots:
    QString Status();
    void ActivateProfile(const QString &name, const QDBusMessage &message);
    void ReloadProfiles();
    void PreviewProfile(const QString &json, const QDBusMessage &message);
    void TestRumble(double strength, uint ms, const QDBusMessage &message);
    void SetLedBrightness(int value, const QDBusMessage &message);

signals:
    void InputState(const InputStateMap &values);

private:
    QVariant value(const char *name) const { return m_daemon->properties().value(QLatin1String(name)); }
    void reply(const QDBusMessage &message, bool ok, const QString &error);

    void endPreviewWatch();

    Daemon *m_daemon;
    QDBusConnection m_connection;
    // The client whose unsaved preview runs now. If it leaves the bus (a GUI
    // crash), the saved profile comes back so the preview never sticks.
    QDBusServiceWatcher m_previewWatcher;
};
