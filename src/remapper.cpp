#include "remapper.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr int stickAxes[4] = {ABS_X, ABS_Y, ABS_RX, ABS_RY};
constexpr int triggerAxes[2] = {ABS_Z, ABS_RZ};

int stickOutput(double value) {
    const double scaled = value >= 0 ? value * Remapper::stickMax : value * -double(Remapper::stickMin);
    return std::clamp(int(std::lround(scaled)), Remapper::stickMin, Remapper::stickMax);
}

int triggerOutput(double value) {
    return std::clamp(int(std::lround(value * Remapper::triggerMax)), 0, Remapper::triggerMax);
}

} // namespace

Remapper::Remapper(const Profile &profile) : m_profile(profile) {
    m_axisMin = {stickMin, stickMin, stickMin, stickMin, 0, 0, -1, -1};
    m_axisMax = {stickMax, stickMax, stickMax, stickMax, triggerMax, triggerMax, 1, 1};
    compile();
}

int Remapper::axisSlot(quint16 code) {
    switch (code) {
    case ABS_X: return 0;
    case ABS_Y: return 1;
    case ABS_RX: return 2;
    case ABS_RY: return 3;
    case ABS_Z: return 4;
    case ABS_RZ: return 5;
    case ABS_HAT0X: return 6;
    case ABS_HAT0Y: return 7;
    }
    return -1;
}

void Remapper::setAxisRange(quint16 code, int min, int max) {
    const int slot = axisSlot(code);
    if (slot < 0 || max <= min)
        return;
    m_axisMin[slot] = min;
    m_axisMax[slot] = max;
}

double Remapper::normalize(int slot, int value) const {
    const double min = m_axisMin[slot], max = m_axisMax[slot];
    if (slot < 4)
        return std::clamp((value - (min + max) / 2) / ((max - min) / 2), -1.0, 1.0);
    return std::clamp((value - min) / (max - min), 0.0, 1.0);
}

Remapper::Resolved Remapper::resolve(int source, bool shifted) const {
    const Controls::Control &control = Controls::buttons[source];
    const Resolved self{Resolved::Kind::Button, source};
    // The guide button always sends itself, whatever the profile says.
    if (QLatin1String(control.id) == QLatin1String("guide"))
        return self;

    const QString id = QString::fromLatin1(control.id);
    ButtonTarget target;
    auto found = m_profile.shiftButtons.constEnd();
    if (shifted)
        found = m_profile.shiftButtons.constFind(id);
    if (shifted && found != m_profile.shiftButtons.constEnd()) {
        target = found.value();
    } else {
        const auto base = m_profile.buttons.constFind(id);
        if (base != m_profile.buttons.constEnd())
            target = base.value();
    }

    switch (target.type) {
    case ButtonTarget::Type::Default:
        // The paddles are not on a standard pad, so unmapped they do nothing.
        return Controls::isPaddle(id) ? Resolved{} : self;
    case ButtonTarget::Type::None:
        return {};
    case ButtonTarget::Type::Key:
        return {Resolved::Kind::Key, target.keyCode};
    case ButtonTarget::Type::Button:
        if (Controls::isPaddle(target.button))
            return {};
        for (int i = 0; i < sourceCount; ++i)
            if (target.button == QLatin1String(Controls::buttons[i].id))
                return {Resolved::Kind::Button, i};
        return {};
    }
    return {};
}

void Remapper::compile() {
    for (int i = 0; i < sourceCount; ++i) {
        m_resolved[0][i] = resolve(i, false);
        m_resolved[1][i] = resolve(i, true);
    }
    m_shiftIndex = -1;
    if (!m_profile.shiftButton.isEmpty() && m_profile.shiftButton != QLatin1String("guide"))
        for (int i = 0; i < sourceCount; ++i)
            if (m_profile.shiftButton == QLatin1String(Controls::buttons[i].id))
                m_shiftIndex = i;
    m_shiftHeld = m_shiftIndex >= 0 && m_down[m_shiftIndex];
}

void Remapper::acquire(const Resolved &target, Output &out) {
    if (target.kind == Resolved::Kind::Button) {
        if (++m_refs[target.index] != 1)
            return;
        const Controls::Control &control = Controls::buttons[target.index];
        if (control.kind == Controls::Kind::Hat) {
            if (!m_hatDeferred)
                updateHat(control.code - ABS_HAT0X, out);
        } else {
            out.gamepad.append({EV_KEY, quint16(control.code), 1});
        }
    } else if (target.kind == Resolved::Kind::Key) {
        KeyRef *slot = nullptr;
        for (KeyRef &ref : m_keyRefs) {
            if (ref.count > 0 && ref.code == target.index) {
                slot = &ref;
                break;
            }
            if (ref.count == 0 && !slot)
                slot = &ref;
        }
        slot->code = target.index;
        if (++slot->count == 1)
            out.keyboard.append({EV_KEY, quint16(target.index), 1});
    }
}

void Remapper::release(const Resolved &target, Output &out) {
    if (target.kind == Resolved::Kind::Button) {
        if (--m_refs[target.index] != 0)
            return;
        const Controls::Control &control = Controls::buttons[target.index];
        if (control.kind == Controls::Kind::Hat) {
            if (!m_hatDeferred)
                updateHat(control.code - ABS_HAT0X, out);
        } else {
            out.gamepad.append({EV_KEY, quint16(control.code), 0});
        }
    } else if (target.kind == Resolved::Kind::Key) {
        for (KeyRef &ref : m_keyRefs)
            if (ref.count > 0 && ref.code == target.index) {
                if (--ref.count == 0)
                    out.keyboard.append({EV_KEY, quint16(target.index), 0});
                return;
            }
    }
}

// Both directions of one axis held at once cancel to 0. A real d-pad cannot do
// that, but two remapped buttons can, and neutral is what games expect.
void Remapper::updateHat(int axis, Output &out) {
    int value = 0;
    for (int i = 0; i < sourceCount; ++i) {
        const Controls::Control &control = Controls::buttons[i];
        if (control.kind == Controls::Kind::Hat && control.code == ABS_HAT0X + axis && m_refs[i] > 0)
            value += control.hatValue;
    }
    if (value != m_hatOut[axis]) {
        m_hatOut[axis] = value;
        out.gamepad.append({EV_ABS, quint16(ABS_HAT0X + axis), value});
    }
}

void Remapper::setSource(int source, bool down, Output &out) {
    if (m_down[source] == down)
        return;
    m_down[source] = down;
    if (source == m_shiftIndex) {
        m_shiftHeld = down;
        return;
    }
    if (down) {
        m_sent[source] = m_resolved[m_shiftHeld ? 1 : 0][source];
        acquire(m_sent[source], out);
    } else {
        release(m_sent[source], out);
        m_sent[source] = {};
    }
}

void Remapper::refreshSticks(Output &out) {
    int wanted[4];
    for (int side = 0; side < 2; ++side) {
        const StickSettings &settings = side == 0 ? m_profile.leftStick : m_profile.rightStick;
        const QPointF shaped = shapeStick({m_norm[side * 2], m_norm[side * 2 + 1]}, settings);
        const int target = (m_profile.swapSticks ? 1 - side : side) * 2;
        wanted[target] = stickOutput(shaped.x());
        wanted[target + 1] = stickOutput(shaped.y());
    }
    for (int i = 0; i < 4; ++i)
        if (wanted[i] != m_stickOut[i]) {
            m_stickOut[i] = wanted[i];
            out.gamepad.append({EV_ABS, quint16(stickAxes[i]), wanted[i]});
        }
}

void Remapper::refreshTriggers(Output &out) {
    int wanted[2];
    for (int side = 0; side < 2; ++side) {
        const TriggerSettings &settings = side == 0 ? m_profile.leftTrigger : m_profile.rightTrigger;
        wanted[m_profile.swapTriggers ? 1 - side : side] = triggerOutput(shapeTrigger(m_norm[4 + side], settings));
    }
    for (int i = 0; i < 2; ++i)
        if (wanted[i] != m_triggerOut[i]) {
            m_triggerOut[i] = wanted[i];
            out.gamepad.append({EV_ABS, quint16(triggerAxes[i]), wanted[i]});
        }
}

Remapper::Output Remapper::process(const InputEvent &event) {
    Output out;
    if (event.type == EV_KEY) {
        for (int i = 0; i < sourceCount; ++i) {
            const Controls::Control &control = Controls::buttons[i];
            // Value 2 is auto-repeat, which is not a new press.
            if (control.kind == Controls::Kind::Button && control.code == event.code) {
                setSource(i, event.value != 0, out);
                break;
            }
        }
    } else if (event.type == EV_ABS) {
        const int slot = axisSlot(event.code);
        if (slot < 0)
            return out;
        if (slot >= 6) {
            // One hat event can release one direction and press the other. Let
            // both land before the output is worked out, so a swing from left
            // to right does not pass through a spurious 0.
            m_hatDeferred = true;
            for (int i = 0; i < sourceCount; ++i) {
                const Controls::Control &control = Controls::buttons[i];
                if (control.kind == Controls::Kind::Hat && control.code == event.code)
                    setSource(i, control.hatValue < 0 ? event.value < 0 : event.value > 0, out);
            }
            m_hatDeferred = false;
            updateHat(0, out);
            updateHat(1, out);
            return out;
        }
        m_norm[slot] = normalize(slot, event.value);
        if (slot < 4)
            refreshSticks(out);
        else
            refreshTriggers(out);
    }
    return out;
}

void Remapper::releaseOutputs(Output &out) {
    for (int i = 0; i < sourceCount; ++i) {
        release(m_sent[i], out);
        m_sent[i] = {};
    }
}

Remapper::Output Remapper::setProfile(const Profile &profile) {
    Output out;
    const auto previous = m_sent;
    m_profile = profile;
    compile();
    // Held buttons move to what the new profile maps them to, on the layer its
    // shift button picks. New targets are pressed before old ones are
    // released, so a button whose target did not change sends nothing: a live
    // preview every 30 ms must not repeat a held press in a game.
    m_hatDeferred = true;
    for (int i = 0; i < sourceCount; ++i) {
        m_sent[i] = m_down[i] && i != m_shiftIndex ? m_resolved[m_shiftHeld ? 1 : 0][i] : Resolved{};
        acquire(m_sent[i], out);
    }
    for (int i = 0; i < sourceCount; ++i)
        release(previous[i], out);
    m_hatDeferred = false;
    updateHat(0, out);
    updateHat(1, out);
    // A stick held through the switch keeps its place under the new settings.
    refreshSticks(out);
    refreshTriggers(out);
    return out;
}

Remapper::Output Remapper::releaseAll() {
    Output out;
    releaseOutputs(out);
    m_down.fill(false);
    m_shiftHeld = false;
    m_norm.fill(0);
    refreshSticks(out);
    refreshTriggers(out);
    return out;
}

double Remapper::applyCurve(double magnitude, Curve curve, const QList<QPointF> &points) {
    const double m = std::clamp(magnitude, 0.0, 1.0);
    switch (curve) {
    case Curve::Default:
        return m;
    case Curve::Quick:
        return std::pow(m, 0.6);
    case Curve::Delay:
        return m * m;
    case Curve::Steady:
        return m * m * (3 - 2 * m);
    case Curve::Instant:
        return m > 0 ? 1.0 : 0.0;
    case Curve::Custom: {
        QPointF previous{0, 0};
        for (int i = 0; i <= points.size(); ++i) {
            const QPointF next = i < points.size() ? points[i] : QPointF{1, 1};
            if (next.x() <= previous.x())
                continue;  // a malformed point that does not advance in x
            if (m <= next.x()) {
                const double t = (m - previous.x()) / (next.x() - previous.x());
                return std::clamp(previous.y() + t * (next.y() - previous.y()), 0.0, 1.0);
            }
            previous = next;
        }
        return 1.0;
    }
    }
    return m;
}

QPointF Remapper::shapeStick(QPointF xy, const StickSettings &settings) {
    const double magnitude = std::hypot(xy.x(), xy.y());
    if (magnitude <= settings.innerDeadzone || magnitude <= 0)
        return {0, 0};
    // The deadzones work on the distance from the center, so a stick pushed
    // diagonally is not cut off per axis.
    const double span = settings.outerDeadzone - settings.innerDeadzone;
    const double scaled = span > 0 ? std::clamp((magnitude - settings.innerDeadzone) / span, 0.0, 1.0) : 1.0;
    const double shaped = applyCurve(scaled, settings.curve, settings.points);
    const double y = xy.y() / magnitude * shaped;
    return {xy.x() / magnitude * shaped, settings.invertY ? -y : y};
}

double Remapper::shapeTrigger(double value, const TriggerSettings &settings) {
    if (value <= settings.innerDeadzone)
        return 0.0;
    const double span = settings.outerDeadzone - settings.innerDeadzone;
    if (span <= 0 || value >= settings.outerDeadzone)
        return 1.0;
    return (value - settings.innerDeadzone) / span;
}
