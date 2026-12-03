#pragma once

#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

// What the GUI knows about the daemon, from its D-Bus properties
// (docs/ARCHITECTURE.md). `available` is false while the service is not on
// the bus; every other field is then empty.
struct DaemonState {
    bool available = false;
    bool connected = false;
    bool grabbed = false;
    QString deviceName;
    QString battery;
    bool charging = false;
    QString activeProfile;
    QStringList profiles;
    QString error;
    bool operator==(const DaemonState &other) const = default;
};

// The GUI's link to the daemon. The app uses DBusDaemonClient; tests use a
// fake that records the calls and sets the state by hand.
class DaemonClient : public QObject {
    Q_OBJECT

public:
    explicit DaemonClient(QObject *parent = nullptr) : QObject(parent) {}

    const DaemonState &state() const { return m_state; }

    // Each call is asynchronous. A D-Bus error arrives as callFailed().
    virtual void activateProfile(const QString &name) = 0;
    virtual void reloadProfiles() = 0;
    // Waits for the daemon to take it, for the moment before the app quits.
    virtual void reloadProfilesNow() { reloadProfiles(); }
    virtual void previewProfile(const QByteArray &json) = 0;
    virtual void testRumble(double strength, uint milliseconds) = 0;
    virtual void setLedBrightness(int value) = 0;

signals:
    void stateChanged();
    // Control id to value, the daemon's InputState signal as it arrives.
    void inputState(const QVariantMap &values);
    void callFailed(const QString &message);

protected:
    void setState(const DaemonState &state) {
        if (state == m_state)
            return;
        m_state = state;
        emit stateChanged();
    }

private:
    DaemonState m_state;
};

// Talks to org.omarchy.XboxAccessories on the session bus, and follows the
// service as it starts and stops.
class DBusDaemonClient : public DaemonClient {
    Q_OBJECT

public:
    static constexpr const char *service = "org.omarchy.XboxAccessories";
    static constexpr const char *path = "/org/omarchy/XboxAccessories";
    static constexpr const char *interface = "org.omarchy.XboxAccessories1";

    explicit DBusDaemonClient(QObject *parent = nullptr);

    void activateProfile(const QString &name) override;
    void reloadProfiles() override;
    void reloadProfilesNow() override;
    void previewProfile(const QByteArray &json) override;
    void testRumble(double strength, uint milliseconds) override;
    void setLedBrightness(int value) override;

private slots:
    void onPropertiesChanged(const QString &interfaceName, const QVariantMap &changed, const QStringList &invalidated);
    void onInputState(const QDBusMessage &message);

private:
    void fetchAll();
    void applyProperties(const QVariantMap &properties);
    void call(const QString &method, const QVariantList &arguments);

    QDBusServiceWatcher m_watcher;
};
