#pragma once

#include <QString>
#include <linux/input-event-codes.h>

// The keyboard keys the GUI offers as button targets, by their
// linux/input-event-codes.h name (what profiles store after "key:") and the
// label the picker shows. Key names stay in English in every language.
namespace KeyNames {

struct Key {
    const char *name;
    int code;
    const char *label;
};

#define OXA_KEY(name, label) {#name, name, label}
inline constexpr Key keys[] = {
    OXA_KEY(KEY_SPACE, "Space"), OXA_KEY(KEY_ENTER, "Enter"), OXA_KEY(KEY_ESC, "Esc"),
    OXA_KEY(KEY_TAB, "Tab"), OXA_KEY(KEY_BACKSPACE, "Backspace"),
    OXA_KEY(KEY_LEFTSHIFT, "Left Shift"), OXA_KEY(KEY_RIGHTSHIFT, "Right Shift"),
    OXA_KEY(KEY_LEFTCTRL, "Left Ctrl"), OXA_KEY(KEY_RIGHTCTRL, "Right Ctrl"),
    OXA_KEY(KEY_LEFTALT, "Left Alt"), OXA_KEY(KEY_RIGHTALT, "Right Alt"),
    OXA_KEY(KEY_LEFTMETA, "Super"), OXA_KEY(KEY_CAPSLOCK, "Caps Lock"),
    OXA_KEY(KEY_UP, "Up"), OXA_KEY(KEY_DOWN, "Down"), OXA_KEY(KEY_LEFT, "Left"), OXA_KEY(KEY_RIGHT, "Right"),
    OXA_KEY(KEY_A, "A"), OXA_KEY(KEY_B, "B"), OXA_KEY(KEY_C, "C"), OXA_KEY(KEY_D, "D"), OXA_KEY(KEY_E, "E"),
    OXA_KEY(KEY_F, "F"), OXA_KEY(KEY_G, "G"), OXA_KEY(KEY_H, "H"), OXA_KEY(KEY_I, "I"), OXA_KEY(KEY_J, "J"),
    OXA_KEY(KEY_K, "K"), OXA_KEY(KEY_L, "L"), OXA_KEY(KEY_M, "M"), OXA_KEY(KEY_N, "N"), OXA_KEY(KEY_O, "O"),
    OXA_KEY(KEY_P, "P"), OXA_KEY(KEY_Q, "Q"), OXA_KEY(KEY_R, "R"), OXA_KEY(KEY_S, "S"), OXA_KEY(KEY_T, "T"),
    OXA_KEY(KEY_U, "U"), OXA_KEY(KEY_V, "V"), OXA_KEY(KEY_W, "W"), OXA_KEY(KEY_X, "X"), OXA_KEY(KEY_Y, "Y"),
    OXA_KEY(KEY_Z, "Z"),
    OXA_KEY(KEY_1, "1"), OXA_KEY(KEY_2, "2"), OXA_KEY(KEY_3, "3"), OXA_KEY(KEY_4, "4"), OXA_KEY(KEY_5, "5"),
    OXA_KEY(KEY_6, "6"), OXA_KEY(KEY_7, "7"), OXA_KEY(KEY_8, "8"), OXA_KEY(KEY_9, "9"), OXA_KEY(KEY_0, "0"),
    OXA_KEY(KEY_F1, "F1"), OXA_KEY(KEY_F2, "F2"), OXA_KEY(KEY_F3, "F3"), OXA_KEY(KEY_F4, "F4"),
    OXA_KEY(KEY_F5, "F5"), OXA_KEY(KEY_F6, "F6"), OXA_KEY(KEY_F7, "F7"), OXA_KEY(KEY_F8, "F8"),
    OXA_KEY(KEY_F9, "F9"), OXA_KEY(KEY_F10, "F10"), OXA_KEY(KEY_F11, "F11"), OXA_KEY(KEY_F12, "F12"),
    OXA_KEY(KEY_MINUS, "-"), OXA_KEY(KEY_EQUAL, "="), OXA_KEY(KEY_LEFTBRACE, "["), OXA_KEY(KEY_RIGHTBRACE, "]"),
    OXA_KEY(KEY_SEMICOLON, ";"), OXA_KEY(KEY_APOSTROPHE, "'"), OXA_KEY(KEY_GRAVE, "`"),
    OXA_KEY(KEY_BACKSLASH, "\\"), OXA_KEY(KEY_COMMA, ","), OXA_KEY(KEY_DOT, "."), OXA_KEY(KEY_SLASH, "/"),
    OXA_KEY(KEY_INSERT, "Insert"), OXA_KEY(KEY_DELETE, "Delete"), OXA_KEY(KEY_HOME, "Home"),
    OXA_KEY(KEY_END, "End"), OXA_KEY(KEY_PAGEUP, "Page Up"), OXA_KEY(KEY_PAGEDOWN, "Page Down"),
    OXA_KEY(KEY_SYSRQ, "Print"), OXA_KEY(KEY_PAUSE, "Pause"),
    OXA_KEY(KEY_KP0, "Keypad 0"), OXA_KEY(KEY_KP1, "Keypad 1"), OXA_KEY(KEY_KP2, "Keypad 2"),
    OXA_KEY(KEY_KP3, "Keypad 3"), OXA_KEY(KEY_KP4, "Keypad 4"), OXA_KEY(KEY_KP5, "Keypad 5"),
    OXA_KEY(KEY_KP6, "Keypad 6"), OXA_KEY(KEY_KP7, "Keypad 7"), OXA_KEY(KEY_KP8, "Keypad 8"),
    OXA_KEY(KEY_KP9, "Keypad 9"), OXA_KEY(KEY_KPENTER, "Keypad Enter"), OXA_KEY(KEY_KPPLUS, "Keypad +"),
    OXA_KEY(KEY_KPMINUS, "Keypad -"),
    OXA_KEY(KEY_PLAYPAUSE, "Play/Pause"), OXA_KEY(KEY_NEXTSONG, "Next Track"),
    OXA_KEY(KEY_PREVIOUSSONG, "Previous Track"), OXA_KEY(KEY_VOLUMEUP, "Volume Up"),
    OXA_KEY(KEY_VOLUMEDOWN, "Volume Down"), OXA_KEY(KEY_MUTE, "Mute"),
};
#undef OXA_KEY

inline const Key *findByName(const QString &name) {
    for (const auto &key : keys)
        if (name == QLatin1String(key.name))
            return &key;
    return nullptr;
}

inline const Key *findByCode(int code) {
    for (const auto &key : keys)
        if (key.code == code)
            return &key;
    return nullptr;
}

} // namespace KeyNames
