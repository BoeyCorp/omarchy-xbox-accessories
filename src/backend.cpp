#include "backend.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>
#include <algorithm>
#include <cmath>

#include "controls.h"
#include "daemonclient.h"
#include "keynames.h"
#include "portalfilepicker.h"
#include "remapper.h"

namespace {
// Undo keeps this many steps; a long slider session merges into one anyway.
constexpr int undoLimit = 200;
// Edits to one slider within this time are one undo step.
constexpr int mergeMilliseconds = 800;
// Previews go out at most this often while a slider moves.
constexpr int previewMilliseconds = 30;
constexpr int maxCurvePoints = 8;
// Deadzones keep at least this much travel between inner and outer.
constexpr double minimumTravel = 0.05;

QVariantMap targetMap(const QHash<QString, ButtonTarget> &targets) {
    QVariantMap map;
    for (auto it = targets.begin(); it != targets.end(); ++it)
        map.insert(it.key(), it.value().toString());
    return map;
}

QVariantMap stickMap(const StickSettings &stick) {
    QVariantList points;
    for (const auto &point : stick.points)
        points.append(QVariant(QVariantList{point.x(), point.y()}));
    return {{"innerDeadzone", stick.innerDeadzone},
            {"outerDeadzone", stick.outerDeadzone},
            {"curve", Backend::curveName(stick.curve)},
            {"points", points},
            {"invertY", stick.invertY}};
}

QVariantMap triggerMap(const TriggerSettings &trigger) {
    return {{"innerDeadzone", trigger.innerDeadzone}, {"outerDeadzone", trigger.outerDeadzone}};
}

QString qtKeyName(int key) {
    if (key >= Qt::Key_A && key <= Qt::Key_Z)
        return QStringLiteral("KEY_%1").arg(QChar(key));
    if (key >= Qt::Key_0 && key <= Qt::Key_9)
        return QStringLiteral("KEY_%1").arg(QChar(key));
    if (key >= Qt::Key_F1 && key <= Qt::Key_F12)
        return QStringLiteral("KEY_F%1").arg(key - Qt::Key_F1 + 1);
    static const QHash<int, QString> names = {
        {Qt::Key_Space, "KEY_SPACE"}, {Qt::Key_Return, "KEY_ENTER"}, {Qt::Key_Enter, "KEY_ENTER"},
        {Qt::Key_Escape, "KEY_ESC"}, {Qt::Key_Tab, "KEY_TAB"}, {Qt::Key_Backtab, "KEY_TAB"},
        {Qt::Key_Backspace, "KEY_BACKSPACE"}, {Qt::Key_Shift, "KEY_LEFTSHIFT"},
        {Qt::Key_Control, "KEY_LEFTCTRL"}, {Qt::Key_Alt, "KEY_LEFTALT"}, {Qt::Key_AltGr, "KEY_RIGHTALT"},
        {Qt::Key_Meta, "KEY_LEFTMETA"}, {Qt::Key_Super_L, "KEY_LEFTMETA"}, {Qt::Key_CapsLock, "KEY_CAPSLOCK"},
        {Qt::Key_Up, "KEY_UP"}, {Qt::Key_Down, "KEY_DOWN"}, {Qt::Key_Left, "KEY_LEFT"},
        {Qt::Key_Right, "KEY_RIGHT"}, {Qt::Key_Minus, "KEY_MINUS"}, {Qt::Key_Equal, "KEY_EQUAL"},
        {Qt::Key_BracketLeft, "KEY_LEFTBRACE"}, {Qt::Key_BracketRight, "KEY_RIGHTBRACE"},
        {Qt::Key_Semicolon, "KEY_SEMICOLON"}, {Qt::Key_Apostrophe, "KEY_APOSTROPHE"},
        {Qt::Key_QuoteLeft, "KEY_GRAVE"}, {Qt::Key_Backslash, "KEY_BACKSLASH"}, {Qt::Key_Comma, "KEY_COMMA"},
        {Qt::Key_Period, "KEY_DOT"}, {Qt::Key_Slash, "KEY_SLASH"}, {Qt::Key_Insert, "KEY_INSERT"},
        {Qt::Key_Delete, "KEY_DELETE"}, {Qt::Key_Home, "KEY_HOME"}, {Qt::Key_End, "KEY_END"},
        {Qt::Key_PageUp, "KEY_PAGEUP"}, {Qt::Key_PageDown, "KEY_PAGEDOWN"}, {Qt::Key_Print, "KEY_SYSRQ"},
        {Qt::Key_Pause, "KEY_PAUSE"}, {Qt::Key_MediaPlay, "KEY_PLAYPAUSE"},
        {Qt::Key_MediaTogglePlayPause, "KEY_PLAYPAUSE"}, {Qt::Key_MediaNext, "KEY_NEXTSONG"},
        {Qt::Key_MediaPrevious, "KEY_PREVIOUSSONG"}, {Qt::Key_VolumeUp, "KEY_VOLUMEUP"},
        {Qt::Key_VolumeDown, "KEY_VOLUMEDOWN"}, {Qt::Key_VolumeMute, "KEY_MUTE"},
    };
    return names.value(key);
}
} // namespace

Backend::Backend(QObject *parent)
    : QObject(parent), m_daemon(new DBusDaemonClient(this)), m_picker(new PortalFilePicker(this)) {
    init();
}

Backend::Backend(const QString &profileDirectory, DaemonClient *daemon, FilePicker *picker, QObject *parent)
    : QObject(parent), m_store(profileDirectory), m_daemon(daemon), m_picker(picker) {
    m_daemon->setParent(this);
    m_picker->setParent(this);
    init();
}

void Backend::init() {
    m_mergeTimer.setSingleShot(true);
    m_mergeTimer.setInterval(mergeMilliseconds);
    m_previewTimer.setSingleShot(true);
    m_previewTimer.setInterval(previewMilliseconds);
    connect(&m_previewTimer, &QTimer::timeout, this, &Backend::sendPreview);

    connect(m_daemon, &DaemonClient::stateChanged, this, &Backend::onDaemonState);
    connect(m_daemon, &DaemonClient::callFailed, this, &Backend::setProblem);
    connect(m_daemon, &DaemonClient::inputState, this, [this](const QVariantMap &values) {
        // The daemon may send only what changed, so merge into what we have.
        for (auto it = values.begin(); it != values.end(); ++it)
            m_input.insert(it.key(), it.value());
        emit inputChanged();
    });
    connect(m_picker, &FilePicker::openSelected, this, &Backend::onImport);
    connect(m_picker, &FilePicker::saveSelected, this, &Backend::onExport);
    connect(m_picker, &FilePicker::failed, this, &Backend::setProblem);

    m_store.ensureDefault();
    refreshProfiles();
    const QStringList names = m_store.names();
    QString name = activeProfile();
    if (!names.contains(name))
        name = names.value(0, "default");
    if (names.contains(name))
        loadCurrent(name);
    else
        m_current = name;
}

// Daemon state ---------------------------------------------------------------

bool Backend::serviceAvailable() const { return m_daemon->state().available; }
bool Backend::connected() const { return m_daemon->state().connected; }
bool Backend::grabbed() const { return m_daemon->state().grabbed; }
QString Backend::deviceName() const { return m_daemon->state().deviceName; }
QString Backend::battery() const { return m_daemon->state().battery; }
bool Backend::charging() const { return m_daemon->state().charging; }
QString Backend::daemonError() const { return m_daemon->state().error; }

QString Backend::activeProfile() const {
    const auto &state = m_daemon->state();
    const QString name = state.available ? state.activeProfile : m_store.activeName();
    // With no active file yet, the daemon uses the profile it starts on.
    return name.isEmpty() ? m_current : name;
}

void Backend::onDaemonState() {
    const auto &state = m_daemon->state();
    if (!state.connected && !m_input.isEmpty()) {
        m_input.clear();
        emit inputChanged();
    }
    emit daemonChanged();
    refreshProfiles();

    if (!state.available)
        return;
    // Another client (the CLI) switched profiles. Follow it unless that
    // would drop the user's edits; Save or Revert then catches up.
    if (!state.activeProfile.isEmpty() && state.activeProfile != m_current && !dirty()) {
        loadCurrent(state.activeProfile);
        return;
    }
    // A daemon that just started knows nothing of the edits yet.
    if (dirty())
        m_previewTimer.start();
}

void Backend::startService() {
    if (m_startingService)
        return;
    m_startingService = true;
    emit startingServiceChanged();
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        m_startingService = false;
        emit startingServiceChanged();
        if (code != 0 || status != QProcess::NormalExit) {
            const QString output = QString::fromUtf8(process->readAllStandardError()).trimmed();
            setProblem(tr("Could not start the service: %1")
                           .arg(output.isEmpty() ? tr("systemctl exited with code %1").arg(code) : output));
        }
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        m_startingService = false;
        emit startingServiceChanged();
        setProblem(tr("Could not run systemctl, so the service cannot start from here."));
    });
    process->start("systemctl", {"--user", "start", "omarchy-xbox-accessories"});
}

void Backend::testRumble() {
    if (!m_daemon->state().connected) {
        setProblem(tr("Connect the controller to test vibration."));
        return;
    }
    if (!m_profile.vibration) {
        setProblem(tr("Vibration is off in this profile. Turn it on to test it."));
        return;
    }
    m_daemon->testRumble(m_profile.vibrationIntensity, 400);
}

void Backend::setProblem(const QString &text) {
    if (text == m_problem)
        return;
    m_problem = text;
    emit problemChanged();
}

void Backend::dismissProblem() { setProblem({}); }

// Profiles on disk -------------------------------------------------------------

void Backend::refreshProfiles() {
    const QString active = activeProfile();
    QVariantList list;
    for (const auto &file : m_store.names()) {
        Profile profile;
        QString name = file;
        if (file == m_current)
            name = m_saved.name;
        else if (m_store.load(file, &profile))
            name = profile.name;
        list.append(QVariantMap{{"file", file}, {"name", name.isEmpty() ? file : name}, {"active", file == active}});
    }
    if (list != m_profiles) {
        m_profiles = list;
        emit profilesChanged();
    }
}

bool Backend::loadCurrent(const QString &file) {
    Profile profile;
    QString error;
    if (!m_store.load(file, &profile, &error)) {
        setProblem(tr("Could not open the profile %1: %2").arg(file, error));
        return false;
    }
    m_current = file;
    m_saved = m_profile = profile;
    m_undo.clear();
    m_redo.clear();
    m_mergeKey.clear();
    m_previewTimer.stop();
    refreshProfiles();
    emit profileChanged();
    return true;
}

bool Backend::switchProfile(const QString &file) {
    if (!loadCurrent(file))
        return false;
    QString error;
    if (m_daemon->state().available)
        m_daemon->activateProfile(file);
    else if (!m_store.setActiveName(file, &error))
        setProblem(tr("Could not make %1 the active profile: %2").arg(file, error));
    refreshProfiles();
    return true;
}

QString Backend::slug(const QString &displayName) {
    // Profile files are [a-z0-9_-]{1,64}; keep room for a "-2" suffix.
    QString text = displayName.normalized(QString::NormalizationForm_KD).toLower();
    QString out;
    for (const QChar c : text) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')
            out += c;
        else if (c.isSpace() || c.isPunct() || c.isSymbol())
            out += '-';
    }
    out.replace(QRegularExpression("-+"), "-");
    while (out.startsWith('-'))
        out.remove(0, 1);
    out = out.left(60);
    while (out.endsWith('-'))
        out.chop(1);
    return out.isEmpty() ? QStringLiteral("profile") : out;
}

QString Backend::fileNameFor(const QString &displayName, const QString &except) const {
    const QString base = slug(displayName);
    QStringList taken = m_store.names();
    taken.removeAll(except);
    QString name = base;
    for (int i = 2; taken.contains(name); ++i)
        name = QStringLiteral("%1-%2").arg(base).arg(i);
    return name;
}

QString Backend::createProfile(const QString &displayName) {
    const QString name = displayName.trimmed();
    if (name.isEmpty()) {
        setProblem(tr("Give the profile a name."));
        return {};
    }
    Profile profile;
    profile.name = name;
    const QString file = fileNameFor(name);
    QString error;
    if (!m_store.save(file, profile, &error)) {
        setProblem(tr("Could not create the profile: %1").arg(error));
        return {};
    }
    refreshProfiles();
    m_daemon->reloadProfiles();
    return file;
}

QString Backend::duplicateProfile(const QString &file, const QString &displayName) {
    const QString name = displayName.trimmed();
    if (name.isEmpty()) {
        setProblem(tr("Give the profile a name."));
        return {};
    }
    // The current profile is copied as the user sees it, edits included.
    Profile profile = m_profile;
    QString error;
    if (file != m_current && !m_store.load(file, &profile, &error)) {
        setProblem(tr("Could not open the profile %1: %2").arg(file, error));
        return {};
    }
    profile.name = name;
    const QString copy = fileNameFor(name);
    if (!m_store.save(copy, profile, &error)) {
        setProblem(tr("Could not duplicate the profile: %1").arg(error));
        return {};
    }
    refreshProfiles();
    m_daemon->reloadProfiles();
    return copy;
}

QString Backend::renameProfile(const QString &file, const QString &displayName) {
    const QString name = displayName.trimmed();
    if (name.isEmpty()) {
        setProblem(tr("Give the profile a name."));
        return {};
    }
    Profile profile;
    QString error;
    if (file == m_current)
        profile = m_saved;
    else if (!m_store.load(file, &profile, &error)) {
        setProblem(tr("Could not open the profile %1: %2").arg(file, error));
        return {};
    }
    profile.name = name;

    // The file follows the name, so the CLI and the file list stay readable.
    const QString renamed = fileNameFor(name, file);
    if (!m_store.save(renamed, profile, &error)) {
        setProblem(tr("Could not rename the profile: %1").arg(error));
        return {};
    }
    const bool wasActive = activeProfile() == file;
    if (renamed != file && !m_store.remove(file, &error))
        setProblem(tr("Saved the profile as %1, but could not remove %2: %3").arg(renamed, file, error));

    if (file == m_current) {
        // A rename is not an edit: it changes the file, not the settings.
        m_current = renamed;
        m_saved.name = name;
        m_profile.name = name;
        for (auto &step : m_undo)
            step.name = name;
        for (auto &step : m_redo)
            step.name = name;
        emit profileChanged();
    }
    if (wasActive && renamed != file) {
        if (m_daemon->state().available) {
            m_daemon->reloadProfiles();
            m_daemon->activateProfile(renamed);
        } else {
            m_store.setActiveName(renamed);
        }
    } else {
        m_daemon->reloadProfiles();
    }
    // The reload put the saved settings back on the controller, so send the
    // unsaved edits again.
    if (renamed == m_current && dirty())
        m_previewTimer.start();
    refreshProfiles();
    return renamed;
}

bool Backend::deleteProfile(const QString &file) {
    QStringList names = m_store.names();
    if (names.size() <= 1) {
        setProblem(tr("Keep at least one profile."));
        return false;
    }
    QString error;
    if (!m_store.remove(file, &error)) {
        setProblem(tr("Could not delete the profile %1: %2").arg(file, error));
        return false;
    }
    names.removeAll(file);
    if (file == m_current || file == activeProfile())
        switchProfile(names.first());
    else
        m_daemon->reloadProfiles();
    refreshProfiles();
    return true;
}

void Backend::importProfile() { m_picker->openProfile(); }

void Backend::onImport(const QUrl &url) {
    QFile file(url.isLocalFile() ? url.toLocalFile() : url.toString());
    if (!file.open(QIODevice::ReadOnly)) {
        setProblem(tr("Could not read %1: %2").arg(file.fileName(), file.errorString()));
        return;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (!document.isObject()) {
        setProblem(tr("%1 is not a profile: %2").arg(file.fileName(), parseError.errorString()));
        return;
    }
    QString error;
    Profile profile = Profile::fromJson(document.object(), &error);
    if (!error.isEmpty()) {
        setProblem(tr("%1 is not a valid profile: %2").arg(file.fileName(), error));
        return;
    }
    if (profile.name.trimmed().isEmpty())
        profile.name = QFileInfo(file.fileName()).completeBaseName();
    const QString name = fileNameFor(profile.name);
    if (!m_store.save(name, profile, &error)) {
        setProblem(tr("Could not import the profile: %1").arg(error));
        return;
    }
    refreshProfiles();
    m_daemon->reloadProfiles();
    emit notice(tr("Imported %1").arg(profile.name));
}

void Backend::exportProfile(const QString &file) {
    m_exportFile = file;
    m_picker->saveProfile(file + ".json");
}

void Backend::onExport(const QUrl &url) {
    // The current profile is exported as the user sees it, edits included.
    Profile profile = m_profile;
    QString error;
    if (m_exportFile != m_current && !m_store.load(m_exportFile, &profile, &error)) {
        setProblem(tr("Could not open the profile %1: %2").arg(m_exportFile, error));
        return;
    }
    QSaveFile out(url.isLocalFile() ? url.toLocalFile() : url.toString());
    if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(profile.toJson()).toJson()) < 0 ||
        !out.commit()) {
        setProblem(tr("Could not export to %1: %2").arg(out.fileName(), out.errorString()));
        return;
    }
    emit notice(tr("Exported %1").arg(profile.name));
}

// Editing ----------------------------------------------------------------------

QVariantMap Backend::profileMap() const {
    const Profile &p = m_profile;
    return {{"name", p.name},
            {"buttons", targetMap(p.buttons)},
            {"shiftButton", p.shiftButton},
            {"shiftButtons", targetMap(p.shiftButtons)},
            {"leftStick", stickMap(p.leftStick)},
            {"rightStick", stickMap(p.rightStick)},
            {"leftTrigger", triggerMap(p.leftTrigger)},
            {"rightTrigger", triggerMap(p.rightTrigger)},
            {"swapSticks", p.swapSticks},
            {"swapTriggers", p.swapTriggers},
            {"vibration", p.vibration},
            {"vibrationIntensity", p.vibrationIntensity},
            {"ledBrightness", p.ledBrightness}};
}

bool Backend::edit(const QString &mergeKey, const std::function<void(Profile &)> &change) {
    Profile next = m_profile;
    change(next);
    if (next == m_profile)
        return true;
    const bool merge = !mergeKey.isEmpty() && mergeKey == m_mergeKey && m_mergeTimer.isActive();
    if (!merge) {
        m_undo.append(m_profile);
        while (m_undo.size() > undoLimit)
            m_undo.removeFirst();
    }
    m_redo.clear();
    m_profile = next;
    m_mergeKey = mergeKey;
    m_mergeTimer.start();
    changed();
    return true;
}

void Backend::changed() {
    emit profileChanged();
    m_previewTimer.start();
}

void Backend::sendPreview() {
    if (m_daemon->state().available)
        m_daemon->previewProfile(QJsonDocument(m_profile.toJson()).toJson(QJsonDocument::Compact));
}

void Backend::commitEdit() {
    m_mergeKey.clear();
    m_mergeTimer.stop();
}

void Backend::undo() {
    if (m_undo.isEmpty())
        return;
    m_redo.append(m_profile);
    m_profile = m_undo.takeLast();
    commitEdit();
    changed();
}

void Backend::redo() {
    if (m_redo.isEmpty())
        return;
    m_undo.append(m_profile);
    m_profile = m_redo.takeLast();
    commitEdit();
    changed();
}

bool Backend::save() {
    QString error;
    if (!m_store.save(m_current, m_profile, &error)) {
        setProblem(tr("Could not save the profile: %1").arg(error));
        return false;
    }
    m_saved = m_profile;
    commitEdit();
    // Reload drops the preview and applies the file the daemon now reads.
    m_daemon->reloadProfiles();
    refreshProfiles();
    emit profileChanged();
    emit notice(tr("Saved %1").arg(m_profile.name));
    return true;
}

void Backend::revert() {
    if (!dirty())
        return;
    // A revert is one more edit, so Ctrl+Z brings the work back.
    const Profile saved = m_saved;
    commitEdit();
    edit({}, [&](Profile &p) { p = saved; });
    commitEdit();
}

void Backend::discardEdits() {
    if (!dirty())
        return;
    m_previewTimer.stop();
    m_undo.append(m_profile);
    m_redo.clear();
    m_profile = m_saved;
    commitEdit();
    m_daemon->reloadProfilesNow();
    emit profileChanged();
}

bool Backend::setButton(const QString &layer, const QString &source, const QString &target) {
    const auto *control = Controls::findButton(source);
    if (!control) {
        setProblem(tr("There is no button called %1.").arg(source));
        return false;
    }
    if (source == "guide") {
        setProblem(tr("The Xbox button cannot be remapped, so a profile can never lock you out."));
        return false;
    }
    if (layer != "main" && layer != "shift")
        return false;

    ButtonTarget parsed;
    if (!target.isEmpty()) {
        QString error;
        parsed = ButtonTarget::parse(target, &error);
        if (!error.isEmpty()) {
            setProblem(tr("%1 is not a valid target: %2").arg(target, error));
            return false;
        }
        if (parsed.type == ButtonTarget::Type::Button && Controls::isPaddle(parsed.button)) {
            setProblem(tr("A paddle cannot be a target, because a standard pad has no paddles."));
            return false;
        }
    }
    // On the main layer a button that sends itself is the default.
    const bool reset = target.isEmpty() || parsed.type == ButtonTarget::Type::Default ||
                       (layer == "main" && parsed.type == ButtonTarget::Type::Button && parsed.button == source);
    return edit({}, [&](Profile &p) {
        auto &map = layer == "main" ? p.buttons : p.shiftButtons;
        if (reset)
            map.remove(source);
        else
            map.insert(source, parsed);
    });
}

bool Backend::setShiftButton(const QString &id) {
    if (!id.isEmpty() && (!Controls::findButton(id) || id == "guide")) {
        setProblem(tr("%1 cannot be the shift button.").arg(id));
        return false;
    }
    return edit({}, [&](Profile &p) { p.shiftButton = id; });
}

void Backend::resetMapping() {
    edit({}, [](Profile &p) {
        p.buttons.clear();
        p.shiftButton.clear();
        p.shiftButtons.clear();
    });
}

StickSettings *Backend::stick(Profile &profile, const QString &side) {
    return side == "left" ? &profile.leftStick : side == "right" ? &profile.rightStick : nullptr;
}

const StickSettings *Backend::stick(const QString &side) const {
    return side == "left" ? &m_profile.leftStick : side == "right" ? &m_profile.rightStick : nullptr;
}

TriggerSettings *Backend::trigger(Profile &profile, const QString &side) {
    return side == "left" ? &profile.leftTrigger : side == "right" ? &profile.rightTrigger : nullptr;
}

const TriggerSettings *Backend::trigger(const QString &side) const {
    return side == "left" ? &m_profile.leftTrigger : side == "right" ? &m_profile.rightTrigger : nullptr;
}

QString Backend::curveName(Curve curve) {
    switch (curve) {
    case Curve::Default: return "default";
    case Curve::Quick: return "quick";
    case Curve::Delay: return "delay";
    case Curve::Steady: return "steady";
    case Curve::Instant: return "instant";
    case Curve::Custom: return "custom";
    }
    return "default";
}

bool Backend::parseCurve(const QString &name, Curve *curve) {
    static const QHash<QString, Curve> curves = {{"default", Curve::Default}, {"quick", Curve::Quick},
                                                 {"delay", Curve::Delay},     {"steady", Curve::Steady},
                                                 {"instant", Curve::Instant}, {"custom", Curve::Custom}};
    if (!curves.contains(name))
        return false;
    *curve = curves.value(name);
    return true;
}

bool Backend::setStick(const QString &side, const QString &key, const QVariant &value) {
    if (!stick(side))
        return false;
    const QString mergeKey = QStringLiteral("stick:%1:%2").arg(side, key);
    if (key == "innerDeadzone" || key == "outerDeadzone") {
        const double v = std::clamp(value.toDouble(), 0.0, 1.0);
        return edit(mergeKey, [&](Profile &p) {
            auto *s = stick(p, side);
            if (key == "innerDeadzone")
                s->innerDeadzone = std::min(v, s->outerDeadzone - minimumTravel);
            else
                s->outerDeadzone = std::max(v, s->innerDeadzone + minimumTravel);
        });
    }
    if (key == "invertY")
        return edit({}, [&](Profile &p) { stick(p, side)->invertY = value.toBool(); });
    if (key == "curve") {
        Curve curve;
        if (!parseCurve(value.toString(), &curve)) {
            setProblem(tr("There is no curve called %1.").arg(value.toString()));
            return false;
        }
        return edit({}, [&](Profile &p) {
            auto *s = stick(p, side);
            // A new custom curve starts as a copy of the preset it replaces,
            // so switching to custom changes nothing until a point moves.
            if (curve == Curve::Custom && s->points.isEmpty()) {
                for (const double x : {0.25, 0.5, 0.75})
                    s->points.append({x, std::clamp(Remapper::applyCurve(x, s->curve, {}), 0.0, 1.0)});
            }
            s->curve = curve;
        });
    }
    return false;
}

bool Backend::setCurvePoints(const QString &side, const QVariantList &points) {
    if (!stick(side))
        return false;
    QList<QPointF> list;
    for (const auto &item : points) {
        double x, y;
        if (item.canConvert<QVariantMap>() && item.toMap().contains("x")) {
            x = item.toMap().value("x").toDouble();
            y = item.toMap().value("y").toDouble();
        } else {
            const auto pair = item.toList();
            if (pair.size() != 2)
                continue;
            x = pair[0].toDouble();
            y = pair[1].toDouble();
        }
        // Points sit strictly between the fixed ends (0,0) and (1,1).
        list.append({std::clamp(x, 0.01, 0.99), std::clamp(y, 0.0, 1.0)});
    }
    std::stable_sort(list.begin(), list.end(), [](const QPointF &a, const QPointF &b) { return a.x() < b.x(); });
    // Profiles need x to rise strictly, so a point dragged onto another one
    // moves just past it, and one with no room left is dropped.
    QList<QPointF> rising;
    for (QPointF point : list) {
        if (!rising.isEmpty() && point.x() < rising.last().x() + 0.01)
            point.setX(rising.last().x() + 0.01);
        if (point.x() <= 0.99 + 1e-9)
            rising.append(point);
    }
    list = rising.mid(0, maxCurvePoints);
    return edit(QStringLiteral("curve:%1").arg(side), [&](Profile &p) {
        auto *s = stick(p, side);
        s->points = list;
        s->curve = Curve::Custom;
    });
}

bool Backend::setTrigger(const QString &side, const QString &key, const QVariant &value) {
    if (!trigger(side) || (key != "innerDeadzone" && key != "outerDeadzone"))
        return false;
    const double v = std::clamp(value.toDouble(), 0.0, 1.0);
    return edit(QStringLiteral("trigger:%1:%2").arg(side, key), [&](Profile &p) {
        auto *t = trigger(p, side);
        if (key == "innerDeadzone")
            t->innerDeadzone = std::min(v, t->outerDeadzone - minimumTravel);
        else
            t->outerDeadzone = std::max(v, t->innerDeadzone + minimumTravel);
    });
}

bool Backend::setOption(const QString &key, const QVariant &value) {
    if (key == "swapSticks")
        return edit({}, [&](Profile &p) { p.swapSticks = value.toBool(); });
    if (key == "swapTriggers")
        return edit({}, [&](Profile &p) { p.swapTriggers = value.toBool(); });
    if (key == "vibration")
        return edit({}, [&](Profile &p) { p.vibration = value.toBool(); });
    if (key == "vibrationIntensity") {
        const double v = std::clamp(value.toDouble(), 0.0, 1.0);
        return edit(key, [&](Profile &p) { p.vibrationIntensity = v; });
    }
    if (key == "ledBrightness") {
        // The preview sets the light, at most every 30 ms while the slider moves.
        const int v = std::clamp(int(std::lround(value.toDouble())), 0, 50);
        return edit(key, [&](Profile &p) { p.ledBrightness = v; });
    }
    return false;
}

// Lists and helpers ------------------------------------------------------------

QVariantList Backend::controls() const {
    QVariantList list;
    for (const auto &control : Controls::buttons) {
        const QString id = QString::fromLatin1(control.id);
        list.append(QVariantMap{{"id", id},
                                {"kind", control.kind == Controls::Kind::Hat ? "hat" : "button"},
                                {"remappable", id != "guide"},
                                {"paddle", Controls::isPaddle(id)}});
    }
    return list;
}

QStringList Backend::targetButtons() const {
    QStringList ids;
    for (const auto &id : Controls::buttonIds())
        if (!Controls::isPaddle(id))
            ids << id;
    return ids;
}

QVariantList Backend::keys() const {
    QVariantList list;
    for (const auto &key : KeyNames::keys)
        list.append(QVariantMap{{"name", QString::fromLatin1(key.name)}, {"label", QString::fromUtf8(key.label)}});
    return list;
}

QString Backend::keyTarget(int qtKey, int nativeScanCode) const {
    if (nativeScanCode > 8)
        if (const auto *key = KeyNames::findByCode(nativeScanCode - 8))
            return QStringLiteral("key:") + QLatin1String(key->name);
    const QString name = qtKeyName(qtKey);
    return KeyNames::findByName(name) ? QStringLiteral("key:") + name : QString();
}

QString Backend::keyLabel(const QString &keyName) const {
    QString name = keyName;
    if (name.startsWith("key:"))
        name = name.mid(4);
    if (const auto *key = KeyNames::findByName(name))
        return QString::fromUtf8(key->label);
    return name.startsWith("KEY_") ? name.mid(4) : name;
}

QVariantList Backend::stickResponse(const QString &side, int samples) const {
    QVariantList out;
    const auto *s = stick(side);
    if (!s || samples < 1)
        return out;
    for (int i = 0; i <= samples; ++i) {
        const QPointF shaped = Remapper::shapeStick({double(i) / samples, 0.0}, *s);
        out.append(std::clamp(std::hypot(shaped.x(), shaped.y()), 0.0, 1.0));
    }
    return out;
}

double Backend::stickOutput(const QString &side, double x, double y) const {
    const auto *s = stick(side);
    if (!s)
        return 0;
    const QPointF shaped = Remapper::shapeStick({x, y}, *s);
    return std::clamp(std::hypot(shaped.x(), shaped.y()), 0.0, 1.0);
}

double Backend::triggerOutput(const QString &side, double value) const {
    const auto *t = trigger(side);
    return t ? std::clamp(Remapper::shapeTrigger(value, *t), 0.0, 1.0) : 0.0;
}
