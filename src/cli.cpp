#include "cli.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>

#include "modes.h"
#include "profile.h"

namespace {

constexpr char objectPath[] = "/org/omarchy/XboxAccessories";
constexpr char interfaceName[] = "org.omarchy.XboxAccessories1";

const char usage[] = R"(usage: omarchy-xbox-accessories [command]

  open                             Open the settings window (the default)
  daemon                           Run the remap service (the systemd user unit runs it)
  status [--json]                  Show the controller, battery, profile, and errors
  profile list [--json]            List the profiles; * marks the active one
  profile activate <name>          Make a profile active
  profile show <name>              Print a profile as JSON
  profile export <name> <file>     Write a profile to a file (- for stdout)
  profile import <file> [<name>]   Check and add a profile file; --force replaces one
  skill install                    Install an agent skill for these commands
  help                             Show this text
)";

const char skillText[] = R"(---
name: omarchy-xbox-accessories
description: >
  Check and change the Xbox Elite Series 2 controller setup on Omarchy with
  the omarchy-xbox-accessories CLI: battery, connection, and profiles that
  remap buttons and paddles, shape sticks and triggers, and set vibration and
  the guide light. Use when asked about the Xbox controller, its paddles,
  button remapping, deadzones, or controller profiles.
---

# Xbox Accessories

`omarchy-xbox-accessories` remaps an Xbox Elite Series 2 (Xbox Wireless
Adapter or USB) in software. A systemd user service runs the daemon:
`systemctl --user status omarchy-xbox-accessories`. Games see the virtual
controller "Xbox Accessories Virtual Controller", never the real one.

## Commands

Each command exits 0 on success and 1 on failure, with the problem on stderr.

| Command | Does |
|---|---|
| `omarchy-xbox-accessories status --json` | Connected, Grabbed, DeviceName, Battery, Charging, ActiveProfile, Profiles, Error. Fails if the daemon is not running. |
| `omarchy-xbox-accessories profile list --json` | Every profile: `name` (the file name), `title`, `active`. |
| `omarchy-xbox-accessories profile show <name>` | The profile as JSON. |
| `omarchy-xbox-accessories profile export <name> <file>` | Writes the profile JSON to a file. |
| `omarchy-xbox-accessories profile import <file> [<name>] [--force]` | Checks the file and adds it; `--force` replaces a profile with that name. The daemon picks it up at once. |
| `omarchy-xbox-accessories profile activate <name>` | Applies the profile now and keeps it active. |

Profile names are `[a-z0-9_-]{1,64}`. Files live in
`~/.config/omarchy-xbox-accessories/profiles/<name>.json`.

## Changing a profile

Export it, edit the JSON, and import it with `--force`. Import checks the
file and names the bad key, so read its error and fix that key. Every key but
`version` is optional:

```json
{
  "version": 1,
  "name": "Shooter",
  "buttons": { "p1": "a", "p2": "key:KEY_SPACE", "view": "none" },
  "shift": { "button": "p4", "buttons": { "a": "x" } },
  "sticks": {
    "left":  { "innerDeadzone": 0.05, "outerDeadzone": 1.0, "curve": "default", "invertY": false },
    "right": { "innerDeadzone": 0.05, "outerDeadzone": 1.0, "curve": "custom",
               "points": [[0.25, 0.1], [0.5, 0.4], [0.75, 0.7]], "invertY": false }
  },
  "triggers": { "left": { "innerDeadzone": 0.0, "outerDeadzone": 1.0 },
                "right": { "innerDeadzone": 0.0, "outerDeadzone": 0.3 } },
  "swapSticks": false,
  "swapTriggers": false,
  "vibration": { "enabled": true, "intensity": 1.0 },
  "led": { "brightness": 20 }
}
```

- Buttons: `a b x y lb rb view menu share ls rs dpad_up dpad_down dpad_left
  dpad_right`, and the paddles `p1` (upper right), `p2` (lower right), `p3`
  (upper left), `p4` (lower left). A target is another button (not a paddle),
  `key:KEY_<NAME>` from linux/input-event-codes.h, or `none`.
- `guide` cannot be remapped.
- Curves: `default`, `quick`, `delay`, `steady`, `instant`, `custom`.
- `led.brightness` is 0 to 50.
)";

QString pretty(const QJsonDocument &document) { return QString::fromUtf8(document.toJson(QJsonDocument::Indented)); }

QString compact(const QJsonDocument &document) { return QString::fromUtf8(document.toJson(QJsonDocument::Compact)); }

// The daemon, if it is on the bus.
class DaemonLink {
public:
    explicit DaemonLink(const QString &service) : m_service(service), m_bus(QDBusConnection::sessionBus()) {}

    bool running() const {
        return m_bus.isConnected() && m_bus.interface() && m_bus.interface()->isServiceRegistered(m_service);
    }

    // Returns the reply, or an error reply with the message in `error`.
    QDBusMessage call(const QString &method, const QVariantList &arguments = {}, QString *error = nullptr) const {
        auto message = QDBusMessage::createMethodCall(m_service, objectPath, interfaceName, method);
        message.setArguments(arguments);
        const auto reply = m_bus.call(message, QDBus::Block, 5000);
        if (reply.type() == QDBusMessage::ErrorMessage && error)
            *error = reply.errorMessage();
        return reply;
    }

private:
    QString m_service;
    QDBusConnection m_bus;
};

const char notRunning[] = "The daemon is not running. Start it with: systemctl --user enable --now omarchy-xbox-accessories";

// A file name such as "My Shooter.json" made into a profile name.
QString nameFromFile(const QString &path) {
    QString name = QFileInfo(path).completeBaseName().toLower();
    name.replace(QRegularExpression("[^a-z0-9_-]+"), "-");
    name.remove(QRegularExpression("^-+|-+$"));
    return name.left(64);
}

bool readProfileFile(const QString &path, Profile *profile, QString *error) {
    QFile file(path);
    if (path == "-" ? !file.open(stdin, QIODevice::ReadOnly) : !file.open(QIODevice::ReadOnly)) {
        *error = QString("Cannot read %1: %2.").arg(path, file.errorString());
        return false;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        *error = QString("%1 is not valid JSON: %2 at byte %3.").arg(path, parseError.errorString()).arg(parseError.offset);
        return false;
    }
    if (!document.isObject()) {
        *error = QString("%1 must hold a JSON object.").arg(path);
        return false;
    }
    QString invalid;
    *profile = Profile::fromJson(document.object(), &invalid);
    if (!invalid.isEmpty()) {
        *error = QString("%1 is not a valid profile: %2.").arg(path, invalid);
        return false;
    }
    return true;
}

int status(bool json, QTextStream &out, QTextStream &err, const CliOptions &options) {
    const DaemonLink daemon(options.serviceName);
    if (!daemon.running()) {
        err << notRunning << "\n";
        return 1;
    }
    QString error;
    const auto reply = daemon.call("Status", {}, &error);
    if (reply.type() == QDBusMessage::ErrorMessage || reply.arguments().isEmpty()) {
        err << "The daemon did not answer: " << error << "\n";
        return 1;
    }
    const QString text = reply.arguments().first().toString();
    if (json) {
        out << text << "\n";
        return 0;
    }
    const auto state = QJsonDocument::fromJson(text.toUtf8()).object();
    if (!state.value("Connected").toBool())
        out << "Controller: not connected\n";
    else
        out << "Controller: " << state.value("DeviceName").toString()
            << (state.value("Grabbed").toBool() ? ", remapping" : ", not remapping") << "\n";
    if (!state.value("Battery").toString().isEmpty())
        out << "Battery: " << state.value("Battery").toString()
            << (state.value("Charging").toBool() ? ", charging" : "") << "\n";
    out << "Profile: " << state.value("ActiveProfile").toString() << "\n";
    QStringList profiles;
    for (const auto &value : state.value("Profiles").toArray())
        profiles << value.toString();
    out << "Profiles: " << profiles.join(", ") << "\n";
    if (!state.value("Error").toString().isEmpty())
        out << "Error: " << state.value("Error").toString() << "\n";
    return 0;
}

int profileList(bool json, QTextStream &out, const CliOptions &options) {
    const ProfileStore store(options.profileDirectory);
    const DaemonLink daemon(options.serviceName);
    // The daemon may run a fallback when the active file names nothing, so ask it first.
    QString active = store.activeName();
    if (daemon.running()) {
        const auto reply = daemon.call("Status");
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty())
            active = QJsonDocument::fromJson(reply.arguments().first().toString().toUtf8())
                         .object().value("ActiveProfile").toString(active);
    }
    QJsonArray list;
    for (const auto &name : store.names()) {
        Profile profile;
        QString error;
        QJsonObject entry{{"name", name}, {"active", name == active}};
        if (store.load(name, &profile, &error))
            entry.insert("title", profile.name);
        else
            entry.insert("error", error);
        list.append(entry);
    }
    if (json) {
        out << compact(QJsonDocument(list)) << "\n";
        return 0;
    }
    for (const auto &value : std::as_const(list)) {
        const auto entry = value.toObject();
        out << (entry.value("active").toBool() ? "* " : "  ") << entry.value("name").toString();
        if (entry.contains("error"))
            out << "  (cannot load: " << entry.value("error").toString() << ")";
        else if (entry.value("title").toString() != entry.value("name").toString())
            out << "  " << entry.value("title").toString();
        out << "\n";
    }
    return 0;
}

int profileActivate(const QString &name, bool json, QTextStream &out, QTextStream &err, const CliOptions &options) {
    const ProfileStore store(options.profileDirectory);
    Profile profile;
    QString error;
    if (!ProfileStore::isValidName(name) || !store.names().contains(name)) {
        err << "There is no profile named \"" << name << "\". See: omarchy-xbox-accessories profile list\n";
        return 1;
    }
    if (!store.load(name, &profile, &error)) {
        err << "The profile \"" << name << "\" cannot be used: " << error << "\n";
        return 1;
    }
    const DaemonLink daemon(options.serviceName);
    const bool running = daemon.running();
    if (running) {
        const auto reply = daemon.call("ActivateProfile", {name}, &error);
        if (reply.type() == QDBusMessage::ErrorMessage) {
            err << error << "\n";
            return 1;
        }
    } else if (!store.setActiveName(name, &error)) {
        err << "Cannot store the active profile: " << error << "\n";
        return 1;
    }
    if (json)
        out << compact(QJsonDocument(QJsonObject{{"active", name}, {"applied", running}})) << "\n";
    else if (running)
        out << "Activated " << name << ".\n";
    else
        out << "Activated " << name << ". The daemon is not running, so the profile applies when it starts.\n";
    return 0;
}

int profileShow(const QString &name, QTextStream &out, QTextStream &err, const CliOptions &options) {
    const ProfileStore store(options.profileDirectory);
    Profile profile;
    QString error;
    if (!ProfileStore::isValidName(name) || !store.names().contains(name)) {
        err << "There is no profile named \"" << name << "\".\n";
        return 1;
    }
    if (!store.load(name, &profile, &error)) {
        err << "The profile \"" << name << "\" cannot be used: " << error << "\n";
        return 1;
    }
    out << pretty(QJsonDocument(profile.toJson()));
    return 0;
}

int profileExport(const QString &name, const QString &path, bool json, QTextStream &out, QTextStream &err,
                  const CliOptions &options) {
    if (path == "-")
        return profileShow(name, out, err, options);
    const ProfileStore store(options.profileDirectory);
    Profile profile;
    QString error;
    if (!ProfileStore::isValidName(name) || !store.names().contains(name)) {
        err << "There is no profile named \"" << name << "\".\n";
        return 1;
    }
    if (!store.load(name, &profile, &error)) {
        err << "The profile \"" << name << "\" cannot be used: " << error << "\n";
        return 1;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(profile.toJson()).toJson()) < 0
        || !file.commit()) {
        err << "Cannot write " << path << ": " << file.errorString() << "\n";
        return 1;
    }
    const QString written = QFileInfo(path).absoluteFilePath();
    if (json)
        out << compact(QJsonDocument(QJsonObject{{"name", name}, {"file", written}})) << "\n";
    else
        out << "Exported " << name << " to " << written << ".\n";
    return 0;
}

int profileImport(const QString &path, QString name, bool force, bool json, QTextStream &out, QTextStream &err,
                  const CliOptions &options) {
    Profile profile;
    QString error;
    if (!readProfileFile(path, &profile, &error)) {
        err << error << "\n";
        return 1;
    }
    if (name.isEmpty())
        name = path == "-" ? QString() : nameFromFile(path);
    if (!ProfileStore::isValidName(name)) {
        err << "\"" << name << "\" is not a valid profile name. Use 1 to 64 of a-z, 0-9, _ and -, "
            << "for example: omarchy-xbox-accessories profile import " << path << " my-profile\n";
        return 1;
    }
    const ProfileStore store(options.profileDirectory);
    if (store.names().contains(name) && !force) {
        err << "A profile named \"" << name << "\" already exists. Pass --force to replace it, or give another name.\n";
        return 1;
    }
    if (!store.save(name, profile, &error)) {
        err << "Cannot save the profile: " << error << "\n";
        return 1;
    }
    // The daemon watches the directory too; this only makes it immediate.
    const DaemonLink daemon(options.serviceName);
    if (daemon.running())
        daemon.call("ReloadProfiles");
    if (json)
        out << compact(QJsonDocument(QJsonObject{{"name", name}, {"file", QDir(store.directory()).filePath(name + ".json")}}))
            << "\n";
    else
        out << "Imported " << name << ".\n";
    return 0;
}

int skillInstall(bool json, QTextStream &out, QTextStream &err, const CliOptions &options) {
    const QString directory = !options.skillDirectory.isEmpty()
                                ? options.skillDirectory
                                : QDir::homePath() + "/.claude/skills/omarchy-xbox-accessories";
    const QString path = directory + "/SKILL.md";
    QSaveFile file(path);
    if (!QDir().mkpath(directory) || !file.open(QIODevice::WriteOnly) || file.write(skillText) < 0 || !file.commit()) {
        err << "Cannot write " << path << ": " << file.errorString() << "\n";
        return 1;
    }
    if (json)
        out << compact(QJsonDocument(QJsonObject{{"file", path}})) << "\n";
    else
        out << "Installed the skill to " << path << ".\n";
    return 0;
}

} // namespace

QString cliSkillText() { return QString::fromUtf8(skillText); }

int runCliCommand(const QStringList &arguments, QTextStream &out, QTextStream &err, const CliOptions &options) {
    QStringList words;
    bool json = false, force = false;
    for (const auto &argument : arguments) {
        if (argument == "--json")
            json = true;
        else if (argument == "--force")
            force = true;
        else
            words << argument;
    }
    const QString command = words.value(0), sub = words.value(1);

    if (command == "help" || command == "--help" || command == "-h") {
        out << usage;
        return 0;
    }
    if (command == "status" && words.size() == 1)
        return status(json, out, err, options);
    if (command == "profile") {
        if (sub == "list" && words.size() == 2)
            return profileList(json, out, options);
        if (sub == "activate" && words.size() == 3)
            return profileActivate(words[2], json, out, err, options);
        if (sub == "show" && words.size() == 3)
            return profileShow(words[2], out, err, options);
        if (sub == "export" && words.size() == 4)
            return profileExport(words[2], words[3], json, out, err, options);
        if (sub == "import" && (words.size() == 3 || words.size() == 4))
            return profileImport(words[2], words.value(3), force, json, out, err, options);
    }
    if (command == "skill" && sub == "install" && words.size() == 2)
        return skillInstall(json, out, err, options);

    err << usage;
    return 1;
}

int runCli(int argc, char *argv[]) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    app.setApplicationName("omarchy-xbox-accessories");
    QTextStream out(stdout), err(stderr);
    return runCliCommand(app.arguments().mid(1), out, err);
}
