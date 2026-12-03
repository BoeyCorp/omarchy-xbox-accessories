#pragma once

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QPointF>
#include <QString>

// One controller configuration, stored as
// ~/.config/omarchy-xbox-accessories/profiles/<file>.json. docs/ARCHITECTURE.md
// describes the JSON. Everything here is plain data; the Remapper applies it.

// What a button sends. A target is written on disk as a string:
//   "a" ... "p4"     another controller button (see Controls::buttons;
//                    paddles are not valid targets)
//   "key:KEY_SPACE"  a keyboard key, by its linux/input-event-codes.h name
//   "none"           nothing; the button is off
// A button with no entry in a map sends itself.
struct ButtonTarget {
    enum class Type { Default, None, Button, Key };
    Type type = Type::Default;
    QString button;   // for Type::Button
    int keyCode = 0;  // for Type::Key, an evdev KEY_* code

    static ButtonTarget parse(const QString &text, QString *error = nullptr);
    QString toString() const;
    bool operator==(const ButtonTarget &other) const = default;
};

// The response curves Windows Accessories offers, plus a custom curve.
enum class Curve { Default, Quick, Delay, Steady, Instant, Custom };

struct StickSettings {
    double innerDeadzone = 0.05;  // 0..1 of full deflection; inside it reads 0
    double outerDeadzone = 1.0;   // 0..1; at or past it reads full
    Curve curve = Curve::Default;
    QList<QPointF> points;        // Curve::Custom only: x and y in 0..1, sorted by x
    bool invertY = false;
    bool operator==(const StickSettings &other) const = default;
};

struct TriggerSettings {
    double innerDeadzone = 0.0;   // 0..1 of travel; below it reads 0
    double outerDeadzone = 1.0;   // 0..1; at or past it reads full (hair trigger)
    bool operator==(const TriggerSettings &other) const = default;
};

struct Profile {
    static constexpr int formatVersion = 1;

    QString name = "Default";
    QHash<QString, ButtonTarget> buttons;      // source button id -> target
    QString shiftButton;                       // "" for no shift; held, it switches to shiftButtons
    QHash<QString, ButtonTarget> shiftButtons; // a button with no entry here falls back to `buttons`
    StickSettings leftStick, rightStick;
    TriggerSettings leftTrigger, rightTrigger;
    bool swapSticks = false;
    bool swapTriggers = false;
    bool vibration = true;
    double vibrationIntensity = 1.0;           // 0..1, scales force feedback sent to the pad
    int ledBrightness = 20;                    // 0..50, the guide button light (xone's range)

    // Unknown keys are ignored so newer files still load. Invalid values fail
    // with a message naming the key, never silently fall back.
    static Profile fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
    bool operator==(const Profile &other) const = default;
};

// The profile files in one directory.
class ProfileStore {
public:
    explicit ProfileStore(const QString &directory = {}); // {} means the XDG config path above

    QString directory() const { return m_directory; }
    QStringList names() const;                             // file base names, sorted
    bool load(const QString &name, Profile *profile, QString *error = nullptr) const;
    // Writes beside the target, then renames it into place.
    bool save(const QString &name, const Profile &profile, QString *error = nullptr) const;
    bool remove(const QString &name, QString *error = nullptr) const;
    // Creates "default.json" when the directory has no profiles.
    void ensureDefault() const;

    // Which profile is active, kept in <directory>/../active.
    QString activeName() const;
    bool setActiveName(const QString &name, QString *error = nullptr) const;

    static bool isValidName(const QString &name);           // [a-z0-9_-]{1,64}

private:
    QString m_directory;
};
