#include "profile.h"

#include "controls.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>
#include <iterator>

namespace {

// The key names a "key:" target accepts. The set is a deliberate subset of
// linux/input-event-codes.h: what a game binds, not every obscure code.
struct KeyName {
    const char *name;
    int code;
};

#define K(name) {#name, name}
constexpr KeyName keyNames[] = {
    K(KEY_A), K(KEY_B), K(KEY_C), K(KEY_D), K(KEY_E), K(KEY_F), K(KEY_G), K(KEY_H), K(KEY_I),
    K(KEY_J), K(KEY_K), K(KEY_L), K(KEY_M), K(KEY_N), K(KEY_O), K(KEY_P), K(KEY_Q), K(KEY_R),
    K(KEY_S), K(KEY_T), K(KEY_U), K(KEY_V), K(KEY_W), K(KEY_X), K(KEY_Y), K(KEY_Z),
    K(KEY_0), K(KEY_1), K(KEY_2), K(KEY_3), K(KEY_4), K(KEY_5), K(KEY_6), K(KEY_7), K(KEY_8), K(KEY_9),
    K(KEY_F1), K(KEY_F2), K(KEY_F3), K(KEY_F4), K(KEY_F5), K(KEY_F6), K(KEY_F7), K(KEY_F8),
    K(KEY_F9), K(KEY_F10), K(KEY_F11), K(KEY_F12), K(KEY_F13), K(KEY_F14), K(KEY_F15), K(KEY_F16),
    K(KEY_F17), K(KEY_F18), K(KEY_F19), K(KEY_F20), K(KEY_F21), K(KEY_F22), K(KEY_F23), K(KEY_F24),
    K(KEY_LEFTCTRL), K(KEY_RIGHTCTRL), K(KEY_LEFTSHIFT), K(KEY_RIGHTSHIFT),
    K(KEY_LEFTALT), K(KEY_RIGHTALT), K(KEY_LEFTMETA), K(KEY_RIGHTMETA),
    K(KEY_UP), K(KEY_DOWN), K(KEY_LEFT), K(KEY_RIGHT),
    K(KEY_SPACE), K(KEY_ENTER), K(KEY_ESC), K(KEY_TAB), K(KEY_BACKSPACE), K(KEY_DELETE), K(KEY_INSERT),
    K(KEY_HOME), K(KEY_END), K(KEY_PAGEUP), K(KEY_PAGEDOWN), K(KEY_CAPSLOCK), K(KEY_MENU),
    K(KEY_SYSRQ), K(KEY_SCROLLLOCK), K(KEY_PAUSE), K(KEY_NUMLOCK),
    K(KEY_MINUS), K(KEY_EQUAL), K(KEY_LEFTBRACE), K(KEY_RIGHTBRACE), K(KEY_SEMICOLON),
    K(KEY_APOSTROPHE), K(KEY_GRAVE), K(KEY_BACKSLASH), K(KEY_COMMA), K(KEY_DOT), K(KEY_SLASH),
    K(KEY_KP0), K(KEY_KP1), K(KEY_KP2), K(KEY_KP3), K(KEY_KP4), K(KEY_KP5), K(KEY_KP6), K(KEY_KP7),
    K(KEY_KP8), K(KEY_KP9), K(KEY_KPENTER), K(KEY_KPPLUS), K(KEY_KPMINUS), K(KEY_KPASTERISK),
    K(KEY_KPSLASH), K(KEY_KPDOT),
    K(KEY_MUTE), K(KEY_VOLUMEDOWN), K(KEY_VOLUMEUP), K(KEY_PLAYPAUSE), K(KEY_STOPCD),
    K(KEY_NEXTSONG), K(KEY_PREVIOUSSONG), K(KEY_MICMUTE),
    K(KEY_BRIGHTNESSDOWN), K(KEY_BRIGHTNESSUP),
};
#undef K

const KeyName *findKeyByName(const QString &name) {
    const auto it = std::find_if(std::begin(keyNames), std::end(keyNames),
                                 [&](const KeyName &k) { return name == QLatin1String(k.name); });
    return it == std::end(keyNames) ? nullptr : it;
}

const KeyName *findKeyByCode(int code) {
    const auto it = std::find_if(std::begin(keyNames), std::end(keyNames),
                                 [&](const KeyName &k) { return k.code == code; });
    return it == std::end(keyNames) ? nullptr : it;
}

bool fail(QString *error, const QString &message) {
    if (error)
        *error = message;
    return false;
}

QString joinPath(const QString &prefix, const char *key) {
    return prefix.isEmpty() ? QString::fromLatin1(key) : prefix + '.' + QLatin1String(key);
}

// The readers below leave the value alone when the key is absent, so the
// struct's own default stays. A present key of the wrong type or range fails.
bool readObject(const QJsonObject &parent, const QString &prefix, const char *key, QJsonObject *out,
                QString *error) {
    const auto value = parent.value(QLatin1String(key));
    if (value.isUndefined())
        return true;
    if (!value.isObject())
        return fail(error, joinPath(prefix, key) + ": must be an object");
    *out = value.toObject();
    return true;
}

bool readBool(const QJsonObject &parent, const QString &prefix, const char *key, bool *out, QString *error) {
    const auto value = parent.value(QLatin1String(key));
    if (value.isUndefined())
        return true;
    if (!value.isBool())
        return fail(error, joinPath(prefix, key) + ": must be true or false");
    *out = value.toBool();
    return true;
}

bool readNumber(const QJsonObject &parent, const QString &prefix, const char *key, double min, double max,
                double *out, QString *error) {
    const auto value = parent.value(QLatin1String(key));
    if (value.isUndefined())
        return true;
    if (!value.isDouble())
        return fail(error, joinPath(prefix, key) + ": must be a number");
    const double number = value.toDouble();
    if (!(number >= min && number <= max))
        return fail(error, QString("%1: %2 is out of range, use %3 to %4")
                               .arg(joinPath(prefix, key)).arg(number).arg(min).arg(max));
    *out = number;
    return true;
}

bool readInt(const QJsonObject &parent, const QString &prefix, const char *key, int min, int max, int *out,
             QString *error) {
    const auto value = parent.value(QLatin1String(key));
    if (value.isUndefined())
        return true;
    if (!value.isDouble() || value.toDouble() != std::floor(value.toDouble()))
        return fail(error, joinPath(prefix, key) + ": must be a whole number");
    const double number = value.toDouble();
    if (number < min || number > max)
        return fail(error, QString("%1: %2 is out of range, use %3 to %4")
                               .arg(joinPath(prefix, key)).arg(number).arg(min).arg(max));
    *out = int(number);
    return true;
}

bool readString(const QJsonObject &parent, const QString &prefix, const char *key, QString *out, QString *error) {
    const auto value = parent.value(QLatin1String(key));
    if (value.isUndefined())
        return true;
    if (!value.isString())
        return fail(error, joinPath(prefix, key) + ": must be a string");
    *out = value.toString();
    return true;
}

// A map of source button id -> target text.
bool readTargets(const QJsonObject &object, const QString &prefix, QHash<QString, ButtonTarget> *out,
                 QString *error) {
    for (auto it = object.begin(); it != object.end(); ++it) {
        const QString path = prefix + '.' + it.key();
        if (!Controls::findButton(it.key()))
            return fail(error, path + ": unknown button");
        if (it.key() == QLatin1String("guide"))
            return fail(error, path + ": the guide button cannot be remapped");
        if (!it.value().isString())
            return fail(error, path + ": must be a string");
        QString problem;
        const ButtonTarget target = ButtonTarget::parse(it.value().toString(), &problem);
        if (!problem.isEmpty())
            return fail(error, path + ": " + problem);
        out->insert(it.key(), target);
    }
    return true;
}

bool readDeadzones(const QJsonObject &object, const QString &prefix, double *inner, double *outer,
                   QString *error) {
    if (!readNumber(object, prefix, "innerDeadzone", 0, 1, inner, error)
        || !readNumber(object, prefix, "outerDeadzone", 0, 1, outer, error))
        return false;
    if (*inner >= *outer)
        return fail(error, joinPath(prefix, "innerDeadzone") + ": must be less than outerDeadzone");
    return true;
}

bool readCurve(const QString &text, Curve *curve) {
    static const struct { const char *name; Curve curve; } curves[] = {
        {"default", Curve::Default}, {"quick", Curve::Quick}, {"delay", Curve::Delay},
        {"steady", Curve::Steady}, {"instant", Curve::Instant}, {"custom", Curve::Custom},
    };
    for (const auto &c : curves)
        if (text == QLatin1String(c.name)) {
            *curve = c.curve;
            return true;
        }
    return false;
}

const char *curveName(Curve curve) {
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

constexpr int maxCurvePoints = 8;

bool readPoints(const QJsonObject &object, const QString &prefix, QList<QPointF> *out, QString *error) {
    const auto value = object.value(QLatin1String("points"));
    if (value.isUndefined())
        return true;
    const QString path = joinPath(prefix, "points");
    if (!value.isArray())
        return fail(error, path + ": must be an array of [x, y] pairs");
    const QJsonArray array = value.toArray();
    if (array.size() > maxCurvePoints)
        return fail(error, QString("%1: at most %2 points are allowed").arg(path).arg(maxCurvePoints));
    QList<QPointF> points;
    for (int i = 0; i < array.size(); ++i) {
        const QString at = QString("%1[%2]").arg(path).arg(i);
        const QJsonArray pair = array[i].toArray();
        if (!array[i].isArray() || pair.size() != 2 || !pair[0].isDouble() || !pair[1].isDouble())
            return fail(error, at + ": must be an [x, y] pair of numbers");
        const double x = pair[0].toDouble(), y = pair[1].toDouble();
        if (!(x >= 0 && x <= 1 && y >= 0 && y <= 1))
            return fail(error, at + ": x and y must be between 0 and 1");
        if (!points.isEmpty() && x <= points.last().x())
            return fail(error, at + ": x must be greater than the point before it");
        points.append({x, y});
    }
    *out = points;
    return true;
}

bool readStick(const QJsonObject &object, const QString &prefix, StickSettings *stick, QString *error) {
    if (!readDeadzones(object, prefix, &stick->innerDeadzone, &stick->outerDeadzone, error))
        return false;
    QString curve;
    if (!readString(object, prefix, "curve", &curve, error))
        return false;
    if (!curve.isEmpty() && !readCurve(curve, &stick->curve))
        return fail(error, QString("%1: unknown curve \"%2\"").arg(joinPath(prefix, "curve"), curve));
    if (!readPoints(object, prefix, &stick->points, error))
        return false;
    return readBool(object, prefix, "invertY", &stick->invertY, error);
}

QJsonObject stickToJson(const StickSettings &stick) {
    QJsonObject object{
        {"innerDeadzone", stick.innerDeadzone},
        {"outerDeadzone", stick.outerDeadzone},
        {"curve", curveName(stick.curve)},
        {"invertY", stick.invertY},
    };
    if (!stick.points.isEmpty()) {
        QJsonArray points;
        for (const QPointF &p : stick.points)
            points.append(QJsonArray{p.x(), p.y()});
        object["points"] = points;
    }
    return object;
}

QJsonObject targetsToJson(const QHash<QString, ButtonTarget> &targets) {
    QJsonObject object;
    for (auto it = targets.begin(); it != targets.end(); ++it)
        if (it->type != ButtonTarget::Type::Default)
            object[it.key()] = it->toString();
    return object;
}

} // namespace

ButtonTarget ButtonTarget::parse(const QString &text, QString *error) {
    if (error)
        error->clear();
    if (text == QLatin1String("none"))
        return {Type::None, {}, 0};
    if (text.startsWith(QLatin1String("key:"))) {
        const QString name = text.mid(4);
        const KeyName *key = findKeyByName(name);
        if (!key) {
            fail(error, QString("unknown key name \"%1\"").arg(name));
            return {};
        }
        return {Type::Key, {}, key->code};
    }
    const Controls::Control *control = Controls::findButton(text);
    if (!control) {
        fail(error, QString("unknown target \"%1\"").arg(text));
        return {};
    }
    if (Controls::isPaddle(text)) {
        fail(error, QString("the paddle \"%1\" cannot be a target").arg(text));
        return {};
    }
    return {Type::Button, text, 0};
}

QString ButtonTarget::toString() const {
    switch (type) {
    case Type::Default: return {};
    case Type::None: return "none";
    case Type::Button: return button;
    case Type::Key: {
        const KeyName *key = findKeyByCode(keyCode);
        return key ? QString("key:") + QLatin1String(key->name) : QString();
    }
    }
    return {};
}

Profile Profile::fromJson(const QJsonObject &json, QString *error) {
    if (error)
        error->clear();
    auto bad = [&](const QString &message) { fail(error, message); return Profile(); };

    Profile profile;
    const auto version = json.value("version");
    if (version.isUndefined())
        return bad("version: required");
    if (!version.isDouble() || version.toDouble() != std::floor(version.toDouble()))
        return bad("version: must be a whole number");
    if (version.toInt() != formatVersion)
        return bad(QString("version: %1 is not supported, this app reads version %2")
                       .arg(version.toInt()).arg(formatVersion));

    QString problem;
    if (!readString(json, {}, "name", &profile.name, &problem))
        return bad(problem);
    if (profile.name.isEmpty())
        return bad("name: must not be empty");

    QJsonObject buttons;
    if (!readObject(json, {}, "buttons", &buttons, &problem)
        || !readTargets(buttons, "buttons", &profile.buttons, &problem))
        return bad(problem);

    QJsonObject shift;
    if (!readObject(json, {}, "shift", &shift, &problem))
        return bad(problem);
    if (!readString(shift, "shift", "button", &profile.shiftButton, &problem))
        return bad(problem);
    if (!profile.shiftButton.isEmpty()) {
        if (!Controls::findButton(profile.shiftButton))
            return bad("shift.button: unknown button");
        if (profile.shiftButton == QLatin1String("guide"))
            return bad("shift.button: the guide button cannot be the shift button");
    }
    QJsonObject shiftButtons;
    if (!readObject(shift, "shift", "buttons", &shiftButtons, &problem)
        || !readTargets(shiftButtons, "shift.buttons", &profile.shiftButtons, &problem))
        return bad(problem);

    QJsonObject sticks, left, right;
    if (!readObject(json, {}, "sticks", &sticks, &problem)
        || !readObject(sticks, "sticks", "left", &left, &problem)
        || !readObject(sticks, "sticks", "right", &right, &problem)
        || !readStick(left, "sticks.left", &profile.leftStick, &problem)
        || !readStick(right, "sticks.right", &profile.rightStick, &problem))
        return bad(problem);

    QJsonObject triggers, lt, rt;
    if (!readObject(json, {}, "triggers", &triggers, &problem)
        || !readObject(triggers, "triggers", "left", &lt, &problem)
        || !readObject(triggers, "triggers", "right", &rt, &problem)
        || !readDeadzones(lt, "triggers.left", &profile.leftTrigger.innerDeadzone,
                          &profile.leftTrigger.outerDeadzone, &problem)
        || !readDeadzones(rt, "triggers.right", &profile.rightTrigger.innerDeadzone,
                          &profile.rightTrigger.outerDeadzone, &problem))
        return bad(problem);

    if (!readBool(json, {}, "swapSticks", &profile.swapSticks, &problem)
        || !readBool(json, {}, "swapTriggers", &profile.swapTriggers, &problem))
        return bad(problem);

    QJsonObject vibration, led;
    if (!readObject(json, {}, "vibration", &vibration, &problem)
        || !readBool(vibration, "vibration", "enabled", &profile.vibration, &problem)
        || !readNumber(vibration, "vibration", "intensity", 0, 1, &profile.vibrationIntensity, &problem)
        || !readObject(json, {}, "led", &led, &problem)
        || !readInt(led, "led", "brightness", 0, 50, &profile.ledBrightness, &problem))
        return bad(problem);

    return profile;
}

QJsonObject Profile::toJson() const {
    QJsonObject shift;
    shift["button"] = shiftButton;
    shift["buttons"] = targetsToJson(shiftButtons);
    return {
        {"version", formatVersion},
        {"name", name},
        {"buttons", targetsToJson(buttons)},
        {"shift", shift},
        {"sticks", QJsonObject{{"left", stickToJson(leftStick)}, {"right", stickToJson(rightStick)}}},
        {"triggers", QJsonObject{
            {"left", QJsonObject{{"innerDeadzone", leftTrigger.innerDeadzone},
                                 {"outerDeadzone", leftTrigger.outerDeadzone}}},
            {"right", QJsonObject{{"innerDeadzone", rightTrigger.innerDeadzone},
                                  {"outerDeadzone", rightTrigger.outerDeadzone}}},
        }},
        {"swapSticks", swapSticks},
        {"swapTriggers", swapTriggers},
        {"vibration", QJsonObject{{"enabled", vibration}, {"intensity", vibrationIntensity}}},
        {"led", QJsonObject{{"brightness", ledBrightness}}},
    };
}

ProfileStore::ProfileStore(const QString &directory)
    : m_directory(directory.isEmpty()
                      ? QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                            + "/omarchy-xbox-accessories/profiles"
                      : directory) {}

bool ProfileStore::isValidName(const QString &name) {
    static const QRegularExpression pattern(QRegularExpression::anchoredPattern("[a-z0-9_-]{1,64}"));
    return pattern.match(name).hasMatch();
}

QStringList ProfileStore::names() const {
    QStringList names;
    const auto files = QDir(m_directory).entryInfoList({"*.json"}, QDir::Files);
    for (const QFileInfo &file : files)
        if (isValidName(file.completeBaseName()))
            names << file.completeBaseName();
    names.sort();
    return names;
}

bool ProfileStore::load(const QString &name, Profile *profile, QString *error) const {
    if (!isValidName(name))
        return fail(error, QString("\"%1\" is not a valid profile name, use a-z, 0-9, _ and -").arg(name));
    QFile file(QDir(m_directory).filePath(name + ".json"));
    if (!file.open(QIODevice::ReadOnly))
        return fail(error, QString("cannot read profile \"%1\": %2").arg(name, file.errorString()));
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return fail(error, QString("profile \"%1\" is not valid JSON: %2").arg(name, parseError.errorString()));
    if (!document.isObject())
        return fail(error, QString("profile \"%1\": the top level must be an object").arg(name));
    QString problem;
    const Profile loaded = Profile::fromJson(document.object(), &problem);
    if (!problem.isEmpty())
        return fail(error, QString("profile \"%1\": %2").arg(name, problem));
    *profile = loaded;
    return true;
}

bool ProfileStore::save(const QString &name, const Profile &profile, QString *error) const {
    if (!isValidName(name))
        return fail(error, QString("\"%1\" is not a valid profile name, use a-z, 0-9, _ and -").arg(name));
    if (!QDir().mkpath(m_directory))
        return fail(error, QString("cannot create %1").arg(m_directory));
    QSaveFile file(QDir(m_directory).filePath(name + ".json"));
    if (!file.open(QIODevice::WriteOnly))
        return fail(error, QString("cannot write profile \"%1\": %2").arg(name, file.errorString()));
    file.write(QJsonDocument(profile.toJson()).toJson(QJsonDocument::Indented));
    if (!file.commit())
        return fail(error, QString("cannot write profile \"%1\": %2").arg(name, file.errorString()));
    return true;
}

bool ProfileStore::remove(const QString &name, QString *error) const {
    if (!isValidName(name))
        return fail(error, QString("\"%1\" is not a valid profile name, use a-z, 0-9, _ and -").arg(name));
    QFile file(QDir(m_directory).filePath(name + ".json"));
    if (!file.exists())
        return fail(error, QString("profile \"%1\" does not exist").arg(name));
    if (!file.remove())
        return fail(error, QString("cannot remove profile \"%1\": %2").arg(name, file.errorString()));
    return true;
}

void ProfileStore::ensureDefault() const {
    if (names().isEmpty())
        save("default", Profile());
}

QString ProfileStore::activeName() const {
    QFile file(QDir::cleanPath(m_directory + "/../active"));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QString name = QString::fromUtf8(file.readAll()).trimmed();
    return isValidName(name) ? name : QString();
}

bool ProfileStore::setActiveName(const QString &name, QString *error) const {
    if (!isValidName(name))
        return fail(error, QString("\"%1\" is not a valid profile name, use a-z, 0-9, _ and -").arg(name));
    const QString path = QDir::cleanPath(m_directory + "/../active");
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return fail(error, QString("cannot create %1").arg(QFileInfo(path).absolutePath()));
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return fail(error, QString("cannot write %1: %2").arg(path, file.errorString()));
    file.write(name.toUtf8() + '\n');
    if (!file.commit())
        return fail(error, QString("cannot write %1: %2").arg(path, file.errorString()));
    return true;
}
