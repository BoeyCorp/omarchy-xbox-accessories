#pragma once

#include <QList>
#include <QSet>
#include <QtGlobal>
#include <array>
#include <iterator>

#include "controls.h"
#include "profile.h"

struct InputEvent {
    quint16 type = 0;   // EV_KEY or EV_ABS
    quint16 code = 0;
    qint32 value = 0;
    bool operator==(const InputEvent &other) const = default;
};

// Turns events from the physical controller into events for the virtual
// controller and the virtual keyboard, by one profile. It does no I/O, so the
// tests drive it directly. The caller sends EV_SYN after each batch.
//
// Output ranges are fixed, the same as an Xbox One pad on xpad: sticks
// -32768..32767, triggers 0..1023, the hat -1..1.
class Remapper {
public:
    struct Output {
        QList<InputEvent> gamepad;
        QList<InputEvent> keyboard;
        bool isEmpty() const { return gamepad.isEmpty() && keyboard.isEmpty(); }
    };

    static constexpr int stickMin = -32768, stickMax = 32767, triggerMax = 1023;

    explicit Remapper(const Profile &profile = Profile());

    // Releases everything the old profile holds down, then applies the new one.
    Output setProfile(const Profile &profile);
    const Profile &profile() const { return m_profile; }

    // The physical axis ranges, from EVIOCGABS. Until set, the output ranges
    // above are assumed.
    void setAxisRange(quint16 code, int min, int max);

    Output process(const InputEvent &event);

    // Releases every pressed output, for a disconnect or a profile switch.
    Output releaseAll();

    // Pure helpers, public for tests: normalized input in, normalized out.
    static QPointF shapeStick(QPointF xy, const StickSettings &settings);  // -1..1 each
    static double shapeTrigger(double value, const TriggerSettings &settings); // 0..1
    static double applyCurve(double magnitude, Curve curve, const QList<QPointF> &points); // 0..1

private:
    static constexpr int sourceCount = int(std::size(Controls::buttons));

    // What a source button sends, worked out once per profile so a press does
    // no string lookups. index is a Controls::buttons index, or an evdev key.
    struct Resolved {
        enum class Kind : quint8 { None, Button, Key };
        Kind kind = Kind::None;
        int index = 0;
    };
    struct KeyRef {
        int code = 0;
        int count = 0;
    };

    void compile();
    Resolved resolve(int source, bool shifted) const;
    void releaseOutputs(Output &out);
    void setSource(int source, bool down, Output &out);
    void acquire(const Resolved &target, Output &out);
    void release(const Resolved &target, Output &out);
    void updateHat(int axis, Output &out);
    void refreshSticks(Output &out);
    void refreshTriggers(Output &out);
    static int axisSlot(quint16 code);
    double normalize(int slot, int value) const;

    Profile m_profile;
    std::array<std::array<Resolved, sourceCount>, 2> m_resolved;  // [shift held][source]
    std::array<Resolved, sourceCount> m_sent;   // what each held source pressed
    std::array<bool, sourceCount> m_down{};     // the physical state of each source
    std::array<int, sourceCount> m_refs{};      // sources holding each virtual button
    std::array<KeyRef, sourceCount> m_keyRefs{};
    std::array<int, 2> m_hatOut{};              // the last ABS_HAT0X/Y sent
    int m_shiftIndex = -1;
    bool m_shiftHeld = false;
    bool m_hatDeferred = false;                 // set while one hat event moves two directions

    // Axis slots: X, Y, RX, RY, Z, RZ, HAT0X, HAT0Y.
    std::array<int, 8> m_axisMin{}, m_axisMax{};
    std::array<double, 6> m_norm{};             // sticks -1..1, triggers 0..1
    std::array<int, 4> m_stickOut{};            // the last values sent
    std::array<int, 2> m_triggerOut{};
};
