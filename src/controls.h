#pragma once

#include <QString>
#include <QStringList>
#include <linux/input-event-codes.h>

// The physical controls of an Xbox Elite Series 2 as the xone driver reports
// them, and the names profiles, the CLI, and D-Bus use for them. The ids are
// stable on disk, so never rename one; add new ones at the end.
namespace Controls {

enum class Kind { Button, Trigger, Stick, Hat };

struct Control {
    const char *id;     // "a", "p1", "dpad_up"
    Kind kind;
    int code;           // evdev code: a BTN_* for buttons, an ABS_* for the rest
    int hatValue;       // for the d-pad: the ABS_HAT0X/Y value that means pressed
};

// Buttons a profile can remap. The d-pad arrives as ABS_HAT0X/Y, so the four
// directions carry the hat axis and the value that presses them. The Elite
// paddles are P1 upper right, P2 lower right, P3 upper left, P4 lower left,
// which the kernel names GRIPR, GRIPR2, GRIPL, and GRIPL2.
inline constexpr Control buttons[] = {
    {"a", Kind::Button, BTN_A, 0},
    {"b", Kind::Button, BTN_B, 0},
    {"x", Kind::Button, BTN_X, 0},
    {"y", Kind::Button, BTN_Y, 0},
    {"lb", Kind::Button, BTN_TL, 0},
    {"rb", Kind::Button, BTN_TR, 0},
    {"view", Kind::Button, BTN_SELECT, 0},
    {"menu", Kind::Button, BTN_START, 0},
    {"guide", Kind::Button, BTN_MODE, 0},
    {"share", Kind::Button, KEY_RECORD, 0},
    {"ls", Kind::Button, BTN_THUMBL, 0},
    {"rs", Kind::Button, BTN_THUMBR, 0},
    {"dpad_up", Kind::Hat, ABS_HAT0Y, -1},
    {"dpad_down", Kind::Hat, ABS_HAT0Y, 1},
    {"dpad_left", Kind::Hat, ABS_HAT0X, -1},
    {"dpad_right", Kind::Hat, ABS_HAT0X, 1},
    {"p1", Kind::Button, BTN_GRIPR, 0},
    {"p2", Kind::Button, BTN_GRIPR2, 0},
    {"p3", Kind::Button, BTN_GRIPL, 0},
    {"p4", Kind::Button, BTN_GRIPL2, 0},
};

// Analog controls. Sticks are two axes each; triggers are one.
inline constexpr Control analogs[] = {
    {"left_stick", Kind::Stick, ABS_X, 0},     // ABS_X and ABS_Y
    {"right_stick", Kind::Stick, ABS_RX, 0},   // ABS_RX and ABS_RY
    {"lt", Kind::Trigger, ABS_Z, 0},
    {"rt", Kind::Trigger, ABS_RZ, 0},
};

// The paddles are not on a standard Xbox pad, so they are sources only: a
// profile maps them onto another button, a key, or nothing. Every other
// button id is also a valid target.
inline bool isPaddle(const QString &id) { return id.size() == 2 && id[0] == 'p'; }

inline const Control *findButton(const QString &id) {
    for (const auto &c : buttons)
        if (id == QLatin1String(c.id))
            return &c;
    return nullptr;
}

inline QStringList buttonIds() {
    QStringList ids;
    for (const auto &c : buttons)
        ids << QString::fromLatin1(c.id);
    return ids;
}

} // namespace Controls
