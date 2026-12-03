// The portal request flow follows Omacut (MIT, David Heinemeier Hansson).
#include "portalfilepicker.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QRandomGenerator>
#include <QStandardPaths>

namespace {
struct PortalFilterRule {
    uint type;
    QString pattern;
};
using PortalFilterRules = QList<PortalFilterRule>;

struct PortalFileFilter {
    QString name;
    PortalFilterRules rules;
};
using PortalFileFilters = QList<PortalFileFilter>;
QDBusArgument &operator<<(QDBusArgument &argument, const PortalFilterRule &rule) {
    argument.beginStructure();
    argument << rule.type << rule.pattern;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PortalFilterRule &rule) {
    argument.beginStructure();
    argument >> rule.type >> rule.pattern;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const PortalFileFilter &filter) {
    argument.beginStructure();
    argument << filter.name << filter.rules;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PortalFileFilter &filter) {
    argument.beginStructure();
    argument >> filter.name >> filter.rules;
    argument.endStructure();
    return argument;
}

void registerPortalTypes() {
    static const bool registered = [] {
        qDBusRegisterMetaType<PortalFilterRule>();
        qDBusRegisterMetaType<PortalFilterRules>();
        qDBusRegisterMetaType<PortalFileFilter>();
        qDBusRegisterMetaType<PortalFileFilters>();
        return true;
    }();
    Q_UNUSED(registered);
}

PortalFileFilter jsonFilter() {
    return {PortalFilePicker::tr("Profiles (JSON)"),
            {{1, QStringLiteral("application/json")}, {0, QStringLiteral("*.json")}}};
}

PortalFileFilters jsonFilters() {
    return {jsonFilter(), {PortalFilePicker::tr("All files"), {{0, QStringLiteral("*")}}}};
}

QString portalToken() {
    return QStringLiteral("oxa_%1").arg(QRandomGenerator::global()->generate());
}

// The portal wants paths as NUL-terminated byte strings.
QByteArray portalPathBytes(const QString &path) {
    QByteArray bytes = path.toUtf8();
    bytes.append('\0');
    return bytes;
}

QString startFolder() {
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return QDir(documents).exists() ? documents : QDir::homePath();
}
} // namespace

PortalFilePicker::PortalFilePicker(QObject *parent) : FilePicker(parent) {
    registerPortalTypes();
}

void PortalFilePicker::openProfile() {
    QVariantMap options;
    options.insert("accept_label", tr("Import"));
    options.insert("modal", true);
    options.insert("multiple", false);
    options.insert("current_folder", portalPathBytes(startFolder()));
    options.insert("filters", QVariant::fromValue(jsonFilters()));
    options.insert("current_filter", QVariant::fromValue(jsonFilter()));
    requestFile("OpenFile", tr("Import Profile"), options, Action::Open);
}

void PortalFilePicker::saveProfile(const QString &suggestedName) {
    QVariantMap options;
    options.insert("accept_label", tr("Export"));
    options.insert("modal", true);
    options.insert("current_folder", portalPathBytes(startFolder()));
    options.insert("current_name", suggestedName);
    options.insert("filters", QVariant::fromValue(PortalFileFilters{jsonFilter()}));
    options.insert("current_filter", QVariant::fromValue(jsonFilter()));
    requestFile("SaveFile", tr("Export Profile"), options, Action::Save);
}

bool PortalFilePicker::connectToRequestPath(const QString &path) {
    m_pendingPath = path;
    return QDBusConnection::sessionBus().connect("org.freedesktop.portal.Desktop", m_pendingPath,
                                                 "org.freedesktop.portal.Request", "Response", this,
                                                 SLOT(handleResponse(uint, QVariantMap)));
}

void PortalFilePicker::closePendingRequest() {
    if (m_pendingPath.isEmpty())
        return;
    QDBusInterface request("org.freedesktop.portal.Desktop", m_pendingPath, "org.freedesktop.portal.Request",
                           QDBusConnection::sessionBus());
    request.asyncCall("Close");
}

void PortalFilePicker::requestFile(const QString &method, const QString &title, QVariantMap options,
                                   Action action) {
    // A request whose Response never arrives (the portal crashed with the
    // dialog up) must not block every later dialog, so replace it.
    if (m_pendingAction != Action::None) {
        closePendingRequest();
        clearPending();
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    QDBusInterface portal("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                          "org.freedesktop.portal.FileChooser", bus);
    if (!portal.isValid()) {
        emit failed(tr("The desktop portal file chooser is not available. Install xdg-desktop-portal."));
        return;
    }

    // Listen at the request path the portal derives from handle_token before
    // the call, so a fast response cannot slip past the match rule.
    const QString token = portalToken();
    options.insert("handle_token", token);
    QString sender = bus.baseService().mid(1);
    sender.replace('.', '_');
    const QString predictedPath = QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);

    m_pendingAction = action;
    if (!connectToRequestPath(predictedPath)) {
        clearPending();
        emit failed(tr("Could not listen for the file chooser's answer."));
        return;
    }

    const int generation = ++m_pendingGeneration;
    auto *watcher = new QDBusPendingCallWatcher(portal.asyncCall(method, QString(), title, options), this);
    m_pendingWatcher = watcher;

    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, generation]() {
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (m_pendingWatcher == watcher)
            m_pendingWatcher = nullptr;
        if (generation != m_pendingGeneration || m_pendingAction == Action::None)
            return;

        if (reply.isError()) {
            clearPending();
            emit failed(tr("The file chooser failed: %1").arg(reply.error().message()));
            return;
        }

        // Old portals can hand back a different request path than the token
        // predicts; move the subscription over if so.
        const QString actualPath = reply.value().path();
        if (actualPath != m_pendingPath) {
            QDBusConnection::sessionBus().disconnect("org.freedesktop.portal.Desktop", m_pendingPath,
                                                     "org.freedesktop.portal.Request", "Response", this,
                                                     SLOT(handleResponse(uint, QVariantMap)));
            if (!connectToRequestPath(actualPath)) {
                clearPending();
                emit failed(tr("Could not listen for the file chooser's answer."));
            }
        }
    });
}

void PortalFilePicker::handleResponse(uint response, const QVariantMap &results) {
    const Action action = m_pendingAction;
    clearPending();

    // 1 is a cancel, which needs no message.
    if (response != 0)
        return;
    const QStringList uris = results.value("uris").toStringList();
    if (uris.isEmpty())
        return;

    const QUrl url(uris.first());
    if (action == Action::Open)
        emit openSelected(url);
    else if (action == Action::Save)
        emit saveSelected(url);
}

void PortalFilePicker::clearPending() {
    if (m_pendingWatcher) {
        m_pendingWatcher->deleteLater();
        m_pendingWatcher = nullptr;
    }
    if (!m_pendingPath.isEmpty())
        QDBusConnection::sessionBus().disconnect("org.freedesktop.portal.Desktop", m_pendingPath,
                                                 "org.freedesktop.portal.Request", "Response", this,
                                                 SLOT(handleResponse(uint, QVariantMap)));
    m_pendingPath.clear();
    m_pendingAction = Action::None;
}
