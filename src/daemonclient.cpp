#include "daemonclient.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusArgument>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

DBusDaemonClient::DBusDaemonClient(QObject *parent)
    : DaemonClient(parent),
      m_watcher(service, QDBusConnection::sessionBus(),
                QDBusServiceWatcher::WatchForRegistration | QDBusServiceWatcher::WatchForUnregistration) {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        DaemonState state;
        state.error = tr("There is no session D-Bus, so the app cannot reach the daemon.");
        setState(state);
        return;
    }

    // Subscribing by the well-known name keeps working across daemon
    // restarts, so these are set up once.
    bus.connect(service, path, "org.freedesktop.DBus.Properties", "PropertiesChanged", this,
                SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
    bus.connect(service, path, interface, "InputState", this, SLOT(onInputState(QDBusMessage)));

    connect(&m_watcher, &QDBusServiceWatcher::serviceRegistered, this, &DBusDaemonClient::fetchAll);
    connect(&m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] { setState({}); });

    if (bus.interface() && bus.interface()->isServiceRegistered(service))
        fetchAll();
}

void DBusDaemonClient::fetchAll() {
    auto message = QDBusMessage::createMethodCall(service, path, "org.freedesktop.DBus.Properties", "GetAll");
    message << QString(interface);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        QDBusPendingReply<QVariantMap> reply = *watcher;
        if (reply.isError()) {
            DaemonState state;
            state.available = true;
            state.error = tr("The daemon is running but does not answer: %1").arg(reply.error().message());
            setState(state);
            return;
        }
        DaemonState state;
        state.available = true;
        setState(state);
        applyProperties(reply.value());
    });
}

void DBusDaemonClient::applyProperties(const QVariantMap &properties) {
    DaemonState state = this->state();
    state.available = true;
    for (auto it = properties.begin(); it != properties.end(); ++it) {
        const QString &key = it.key();
        const QVariant &value = it.value();
        if (key == "Connected")
            state.connected = value.toBool();
        else if (key == "Grabbed")
            state.grabbed = value.toBool();
        else if (key == "DeviceName")
            state.deviceName = value.toString();
        else if (key == "Battery")
            state.battery = value.toString();
        else if (key == "Charging")
            state.charging = value.toBool();
        else if (key == "ActiveProfile")
            state.activeProfile = value.toString();
        else if (key == "Profiles")
            state.profiles = value.toStringList();
        else if (key == "Error")
            state.error = value.toString();
    }
    setState(state);
}

void DBusDaemonClient::onPropertiesChanged(const QString &interfaceName, const QVariantMap &changed,
                                           const QStringList &invalidated) {
    if (interfaceName != interface)
        return;
    applyProperties(changed);
    if (!invalidated.isEmpty())
        fetchAll();
}

// InputState is a{si}, which arrives as a raw QDBusArgument, so it is read
// by hand rather than through a registered map type.
void DBusDaemonClient::onInputState(const QDBusMessage &message) {
    if (message.arguments().isEmpty())
        return;
    const auto values = qdbus_cast<QMap<QString, int>>(message.arguments().first());
    QVariantMap map;
    for (auto it = values.begin(); it != values.end(); ++it)
        map.insert(it.key(), it.value());
    emit inputState(map);
}

void DBusDaemonClient::call(const QString &method, const QVariantList &arguments) {
    if (!state().available)
        return;
    auto message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setArguments(arguments);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, method] {
        watcher->deleteLater();
        QDBusPendingReply<> reply = *watcher;
        if (reply.isError())
            emit callFailed(tr("The daemon refused %1: %2").arg(method, reply.error().message()));
    });
}

void DBusDaemonClient::activateProfile(const QString &name) { call("ActivateProfile", {name}); }
void DBusDaemonClient::reloadProfiles() { call("ReloadProfiles", {}); }
void DBusDaemonClient::reloadProfilesNow() {
    if (!state().available)
        return;
    auto message = QDBusMessage::createMethodCall(service, path, interface, "ReloadProfiles");
    QDBusConnection::sessionBus().call(message, QDBus::Block, 1000);
}

void DBusDaemonClient::previewProfile(const QByteArray &json) { call("PreviewProfile", {QString::fromUtf8(json)}); }
void DBusDaemonClient::testRumble(double strength, uint milliseconds) { call("TestRumble", {strength, milliseconds}); }
void DBusDaemonClient::setLedBrightness(int value) { call("SetLedBrightness", {value}); }
