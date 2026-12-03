#include <QtTest>
#include <cmath>

#include "remapper.h"
#include "tests.h"

using Out = Remapper::Output;

static InputEvent key(int code, int value) { return {EV_KEY, quint16(code), value}; }
static InputEvent abs(int code, int value) { return {EV_ABS, quint16(code), value}; }

static QList<InputEvent> events(std::initializer_list<InputEvent> list) { return QList<InputEvent>(list); }

class RemapperTests : public QObject {
    Q_OBJECT

private slots:
    void unmappedButtonsPassThrough()
    {
        Remapper r;
        QCOMPARE(r.process(key(BTN_A, 1)).gamepad, events({key(BTN_A, 1)}));
        QCOMPARE(r.process(key(BTN_A, 0)).gamepad, events({key(BTN_A, 0)}));
        QVERIFY(r.process(key(BTN_A, 0)).isEmpty());  // a release without a press is ignored
        QCOMPARE(r.process(key(KEY_RECORD, 1)).gamepad, events({key(KEY_RECORD, 1)}));
    }

    void autoRepeatIsNotAPress()
    {
        Remapper r;
        r.process(key(BTN_A, 1));
        QVERIFY(r.process(key(BTN_A, 2)).isEmpty());
    }

    void paddlesDoNothingUnlessMapped()
    {
        Remapper r;
        QVERIFY(r.process(key(BTN_GRIPR, 1)).isEmpty());
        QVERIFY(r.process(key(BTN_GRIPR, 0)).isEmpty());
    }

    void buttonRemap()
    {
        Profile p;
        p.buttons["a"] = ButtonTarget::parse("b");
        p.buttons["p1"] = ButtonTarget::parse("a");
        Remapper r(p);
        QCOMPARE(r.process(key(BTN_A, 1)).gamepad, events({key(BTN_B, 1)}));
        QCOMPARE(r.process(key(BTN_A, 0)).gamepad, events({key(BTN_B, 0)}));
        QCOMPARE(r.process(key(BTN_GRIPR, 1)).gamepad, events({key(BTN_A, 1)}));
        QCOMPARE(r.process(key(BTN_GRIPR, 0)).gamepad, events({key(BTN_A, 0)}));
    }

    void noneSendsNothing()
    {
        Profile p;
        p.buttons["view"] = ButtonTarget::parse("none");
        Remapper r(p);
        QVERIFY(r.process(key(BTN_SELECT, 1)).isEmpty());
        QVERIFY(r.process(key(BTN_SELECT, 0)).isEmpty());
    }

    void keyTargetsGoToTheKeyboard()
    {
        Profile p;
        p.buttons["p2"] = ButtonTarget::parse("key:KEY_SPACE");
        Remapper r(p);
        const Out down = r.process(key(BTN_GRIPR2, 1));
        QVERIFY(down.gamepad.isEmpty());
        QCOMPARE(down.keyboard, events({key(KEY_SPACE, 1)}));
        const Out up = r.process(key(BTN_GRIPR2, 0));
        QVERIFY(up.gamepad.isEmpty());
        QCOMPARE(up.keyboard, events({key(KEY_SPACE, 0)}));
    }

    void guideCannotBeRemapped()
    {
        Profile p;
        p.buttons["guide"] = ButtonTarget::parse("none");  // fromJson refuses this; the remapper still holds the line
        p.shiftButton = "guide";
        Remapper r(p);
        QCOMPARE(r.process(key(BTN_MODE, 1)).gamepad, events({key(BTN_MODE, 1)}));
        QCOMPARE(r.process(key(BTN_MODE, 0)).gamepad, events({key(BTN_MODE, 0)}));
    }

    void buttonsCannotTargetPaddles()
    {
        Profile p;
        p.buttons["a"] = {ButtonTarget::Type::Button, "p1", 0};
        Remapper r(p);
        QVERIFY(r.process(key(BTN_A, 1)).isEmpty());
    }

    void shiftSendsNothingItself()
    {
        Profile p;
        p.shiftButton = "p4";
        Remapper r(p);
        QVERIFY(r.process(key(BTN_GRIPL2, 1)).isEmpty());
        QVERIFY(r.process(key(BTN_GRIPL2, 0)).isEmpty());
    }

    void shiftSwitchesTargetsAndFallsThrough()
    {
        Profile p;
        p.shiftButton = "p4";
        p.shiftButtons["a"] = ButtonTarget::parse("x");
        p.buttons["b"] = ButtonTarget::parse("y");
        p.buttons["a"] = ButtonTarget::parse("lb");
        Remapper r(p);
        r.process(key(BTN_GRIPL2, 1));
        // In shift: an entry in shiftButtons wins, a missing one falls back to buttons, then to itself.
        QCOMPARE(r.process(key(BTN_A, 1)).gamepad, events({key(BTN_X, 1)}));
        QCOMPARE(r.process(key(BTN_B, 1)).gamepad, events({key(BTN_Y, 1)}));
        QCOMPARE(r.process(key(BTN_THUMBL, 1)).gamepad, events({key(BTN_THUMBL, 1)}));
        r.releaseAll();
        // Without shift, the base map applies.
        QCOMPARE(r.process(key(BTN_A, 1)).gamepad, events({key(BTN_TL, 1)}));
    }

    void releaseMatchesThePressEvenIfShiftChanged()
    {
        Profile p;
        p.shiftButton = "p4";
        p.shiftButtons["a"] = ButtonTarget::parse("x");
        Remapper r(p);
        // Press A with shift held, then let go of shift, then release A.
        r.process(key(BTN_GRIPL2, 1));
        QCOMPARE(r.process(key(BTN_A, 1)).gamepad, events({key(BTN_X, 1)}));
        r.process(key(BTN_GRIPL2, 0));
        QCOMPARE(r.process(key(BTN_A, 0)).gamepad, events({key(BTN_X, 0)}));
        // And the other way: press A, press shift, release A.
        QCOMPARE(r.process(key(BTN_A, 1)).gamepad, events({key(BTN_A, 1)}));
        r.process(key(BTN_GRIPL2, 1));
        QCOMPARE(r.process(key(BTN_A, 0)).gamepad, events({key(BTN_A, 0)}));
    }

    void shiftOnlyKeyTarget()
    {
        Profile p;
        p.shiftButton = "lb";
        p.shiftButtons["a"] = ButtonTarget::parse("key:KEY_ENTER");
        Remapper r(p);
        r.process(key(BTN_TL, 1));
        QCOMPARE(r.process(key(BTN_A, 1)).keyboard, events({key(KEY_ENTER, 1)}));
        r.process(key(BTN_TL, 0));
        QCOMPARE(r.process(key(BTN_A, 0)).keyboard, events({key(KEY_ENTER, 0)}));
    }

    void sourcesSharingAnOutputAreRefCounted()
    {
        Profile p;
        p.buttons["p1"] = ButtonTarget::parse("a");
        Remapper r(p);
        QCOMPARE(r.process(key(BTN_A, 1)).gamepad, events({key(BTN_A, 1)}));
        QVERIFY(r.process(key(BTN_GRIPR, 1)).isEmpty());
        QVERIFY(r.process(key(BTN_A, 0)).isEmpty());
        QCOMPARE(r.process(key(BTN_GRIPR, 0)).gamepad, events({key(BTN_A, 0)}));
    }

    void keysSharingAnOutputAreRefCounted()
    {
        Profile p;
        p.buttons["a"] = ButtonTarget::parse("key:KEY_E");
        p.buttons["b"] = ButtonTarget::parse("key:KEY_E");
        Remapper r(p);
        QCOMPARE(r.process(key(BTN_A, 1)).keyboard, events({key(KEY_E, 1)}));
        QVERIFY(r.process(key(BTN_B, 1)).isEmpty());
        QVERIFY(r.process(key(BTN_A, 0)).isEmpty());
        QCOMPARE(r.process(key(BTN_B, 0)).keyboard, events({key(KEY_E, 0)}));
    }

    void dpadPassesThrough()
    {
        Remapper r;
        QCOMPARE(r.process(abs(ABS_HAT0X, -1)).gamepad, events({abs(ABS_HAT0X, -1)}));
        QCOMPARE(r.process(abs(ABS_HAT0X, 1)).gamepad, events({abs(ABS_HAT0X, 1)}));
        // A swing straight from right to left has no 0 in between.
        QCOMPARE(r.process(abs(ABS_HAT0X, -1)).gamepad, events({abs(ABS_HAT0X, -1)}));
        QCOMPARE(r.process(abs(ABS_HAT0X, 0)).gamepad, events({abs(ABS_HAT0X, 0)}));
        QCOMPARE(r.process(abs(ABS_HAT0Y, -1)).gamepad, events({abs(ABS_HAT0Y, -1)}));
        QCOMPARE(r.process(abs(ABS_HAT0Y, 0)).gamepad, events({abs(ABS_HAT0Y, 0)}));
    }

    void dpadRemapsToButtonsAndKeys()
    {
        Profile p;
        p.buttons["dpad_up"] = ButtonTarget::parse("a");
        p.buttons["dpad_left"] = ButtonTarget::parse("key:KEY_LEFT");
        p.buttons["dpad_down"] = ButtonTarget::parse("dpad_right");
        Remapper r(p);
        QCOMPARE(r.process(abs(ABS_HAT0Y, -1)).gamepad, events({key(BTN_A, 1)}));
        QCOMPARE(r.process(abs(ABS_HAT0Y, 0)).gamepad, events({key(BTN_A, 0)}));
        QCOMPARE(r.process(abs(ABS_HAT0X, -1)).keyboard, events({key(KEY_LEFT, 1)}));
        QCOMPARE(r.process(abs(ABS_HAT0X, 0)).keyboard, events({key(KEY_LEFT, 0)}));
        // Down becomes right, which lives on the other hat axis.
        QCOMPARE(r.process(abs(ABS_HAT0Y, 1)).gamepad, events({abs(ABS_HAT0X, 1)}));
        QCOMPARE(r.process(abs(ABS_HAT0Y, 0)).gamepad, events({abs(ABS_HAT0X, 0)}));
    }

    void buttonsCanPressDpadDirections()
    {
        Profile p;
        p.buttons["p1"] = ButtonTarget::parse("dpad_up");
        p.buttons["p2"] = ButtonTarget::parse("dpad_down");
        Remapper r(p);
        QCOMPARE(r.process(key(BTN_GRIPR, 1)).gamepad, events({abs(ABS_HAT0Y, -1)}));
        // Up and down together cancel to neutral; releasing one leaves the other.
        QCOMPARE(r.process(key(BTN_GRIPR2, 1)).gamepad, events({abs(ABS_HAT0Y, 0)}));
        QCOMPARE(r.process(key(BTN_GRIPR, 0)).gamepad, events({abs(ABS_HAT0Y, 1)}));
        QCOMPARE(r.process(key(BTN_GRIPR2, 0)).gamepad, events({abs(ABS_HAT0Y, 0)}));
    }

    void physicalAndRemappedDpadShareARefCount()
    {
        Profile p;
        p.buttons["p1"] = ButtonTarget::parse("dpad_up");
        Remapper r(p);
        QCOMPARE(r.process(abs(ABS_HAT0Y, -1)).gamepad, events({abs(ABS_HAT0Y, -1)}));
        QVERIFY(r.process(key(BTN_GRIPR, 1)).isEmpty());
        QVERIFY(r.process(abs(ABS_HAT0Y, 0)).isEmpty());
        QCOMPARE(r.process(key(BTN_GRIPR, 0)).gamepad, events({abs(ABS_HAT0Y, 0)}));
    }

    void dpadCanBeTheShiftButton()
    {
        Profile p;
        p.shiftButton = "dpad_down";
        p.shiftButtons["a"] = ButtonTarget::parse("b");
        Remapper r(p);
        QVERIFY(r.process(abs(ABS_HAT0Y, 1)).isEmpty());
        QCOMPARE(r.process(key(BTN_A, 1)).gamepad, events({key(BTN_B, 1)}));
    }

    void releaseAllReleasesEverything()
    {
        Profile p;
        p.buttons["p1"] = ButtonTarget::parse("dpad_left");
        p.buttons["p2"] = ButtonTarget::parse("key:KEY_Q");
        Remapper r(p);
        r.process(key(BTN_A, 1));
        r.process(key(BTN_GRIPR, 1));
        r.process(key(BTN_GRIPR2, 1));
        r.process(abs(ABS_X, 20000));
        r.process(abs(ABS_Z, 1023));
        const Out out = r.releaseAll();
        QVERIFY(out.gamepad.contains(key(BTN_A, 0)));
        QVERIFY(out.gamepad.contains(abs(ABS_HAT0X, 0)));
        QVERIFY(out.gamepad.contains(abs(ABS_X, 0)));
        QVERIFY(out.gamepad.contains(abs(ABS_Z, 0)));
        QCOMPARE(out.keyboard, events({key(KEY_Q, 0)}));
        // Nothing is left to release.
        QVERIFY(r.releaseAll().isEmpty());
        // A late physical release of an already released button is ignored.
        QVERIFY(r.process(key(BTN_A, 0)).isEmpty());
    }

    void setProfileMovesHeldButtonsToTheNewMap()
    {
        Profile p;
        p.buttons["a"] = ButtonTarget::parse("key:KEY_X");
        Remapper r(p);
        r.process(key(BTN_A, 1));
        r.process(key(BTN_B, 1));
        const Out out = r.setProfile(Profile());
        QCOMPARE(out.keyboard, events({key(KEY_X, 0)}));
        // A still held now sends itself; B's target did not change, so it sends nothing.
        QCOMPARE(out.gamepad, events({key(BTN_A, 1)}));
        QCOMPARE(r.profile(), Profile());
        QCOMPARE(r.process(key(BTN_A, 0)).gamepad, events({key(BTN_A, 0)}));
        QCOMPARE(r.process(key(BTN_B, 0)).gamepad, events({key(BTN_B, 0)}));
    }

    void repeatedPreviewsDoNotRepeatHeldPresses()
    {
        Profile p;
        p.buttons["p1"] = ButtonTarget::parse("a");
        p.buttons["p2"] = ButtonTarget::parse("key:KEY_SPACE");
        Remapper r(p);
        r.process(key(BTN_GRIPR, 1));
        r.process(key(BTN_GRIPR2, 1));
        r.process(abs(ABS_HAT0X, -1));
        p.leftStick.innerDeadzone = 0.2;
        QVERIFY(r.setProfile(p).isEmpty());
        QVERIFY(r.setProfile(p).isEmpty());
        QCOMPARE(r.process(key(BTN_GRIPR, 0)).gamepad, events({key(BTN_A, 0)}));
        QCOMPARE(r.process(key(BTN_GRIPR2, 0)).keyboard, events({key(KEY_SPACE, 0)}));
        QCOMPARE(r.process(abs(ABS_HAT0X, 0)).gamepad, events({abs(ABS_HAT0X, 0)}));
    }

    void setProfileResolvesHeldButtonsOnTheShiftLayer()
    {
        Remapper r;
        r.process(key(BTN_GRIPL2, 1));
        r.process(key(BTN_A, 1));
        Profile p;
        p.shiftButton = "p4";
        p.shiftButtons["a"] = ButtonTarget::parse("x");
        const Out out = r.setProfile(p);
        QCOMPARE(out.gamepad, events({key(BTN_X, 1), key(BTN_A, 0)}));
        QCOMPARE(r.process(key(BTN_A, 0)).gamepad, events({key(BTN_X, 0)}));
    }

    void setProfileKeepsAHeldStick()
    {
        Remapper r;
        r.process(abs(ABS_X, 32767));
        Profile p;
        p.swapSticks = true;
        const Out out = r.setProfile(p);
        QVERIFY(out.gamepad.contains(abs(ABS_X, 0)));
        QVERIFY(out.gamepad.contains(abs(ABS_RX, 32767)));
    }

    void stickPassesThroughWithinTheOutputRange()
    {
        Profile p;
        p.leftStick.innerDeadzone = 0;
        Remapper r(p);
        QCOMPARE(r.process(abs(ABS_X, 32767)).gamepad, events({abs(ABS_X, 32767)}));
        QCOMPARE(r.process(abs(ABS_X, -32768)).gamepad, events({abs(ABS_X, -32768)}));
        QCOMPARE(r.process(abs(ABS_X, 0)).gamepad, events({abs(ABS_X, 0)}));
        QCOMPARE(r.process(abs(ABS_Y, 16384)).gamepad, events({abs(ABS_Y, 16384)}));
    }

    void stickRespectsTheDeviceRange()
    {
        Profile p;
        p.leftStick.innerDeadzone = 0;
        Remapper r(p);
        r.setAxisRange(ABS_X, 0, 255);
        const Out max = r.process(abs(ABS_X, 255));
        QCOMPARE(max.gamepad, events({abs(ABS_X, 32767)}));
        QCOMPARE(r.process(abs(ABS_X, 0)).gamepad, events({abs(ABS_X, -32768)}));
        const Out mid = r.process(abs(ABS_X, 128));
        QVERIFY(std::abs(mid.gamepad.value(0).value) < 200);
    }

    void stickEventsOnlyOnChange()
    {
        Remapper r;
        QVERIFY(r.process(abs(ABS_X, 0)).isEmpty());
        QVERIFY(r.process(abs(ABS_X, 100)).isEmpty());  // inside the default deadzone
    }

    void invertYFlipsOnlyY()
    {
        Profile p;
        p.leftStick.innerDeadzone = 0;
        p.leftStick.invertY = true;
        Remapper r(p);
        r.process(abs(ABS_X, 32767));
        const Out out = r.process(abs(ABS_Y, 32767));
        QVERIFY(out.gamepad.contains(abs(ABS_Y, -32768)) || out.gamepad.contains(abs(ABS_Y, -23170)));
        QVERIFY(!out.gamepad.contains(abs(ABS_Y, 32767)));
    }

    void swapSticks()
    {
        Profile p;
        p.swapSticks = true;
        p.leftStick.innerDeadzone = 0;
        p.rightStick.innerDeadzone = 0;
        Remapper r(p);
        QCOMPARE(r.process(abs(ABS_X, 32767)).gamepad, events({abs(ABS_RX, 32767)}));
        QCOMPARE(r.process(abs(ABS_RY, -32768)).gamepad, events({abs(ABS_Y, -32768)}));
    }

    void swapTriggers()
    {
        Profile p;
        p.swapTriggers = true;
        Remapper r(p);
        QCOMPARE(r.process(abs(ABS_Z, 1023)).gamepad, events({abs(ABS_RZ, 1023)}));
        QCOMPARE(r.process(abs(ABS_RZ, 512)).gamepad, events({abs(ABS_Z, 512)}));
    }

    void triggersRescaleBetweenDeadzones()
    {
        Profile p;
        p.leftTrigger = {0.2, 0.8};
        Remapper r(p);
        QVERIFY(r.process(abs(ABS_Z, 100)).isEmpty());  // 0.098, under the inner deadzone
        const Out mid = r.process(abs(ABS_Z, 512));
        QCOMPARE(mid.gamepad.size(), 1);
        QVERIFY(std::abs(mid.gamepad[0].value - 512) <= 3);
        QCOMPARE(r.process(abs(ABS_Z, 900)).gamepad, events({abs(ABS_Z, 1023)}));
        QCOMPARE(r.process(abs(ABS_Z, 0)).gamepad, events({abs(ABS_Z, 0)}));
    }

    void shapeStickDeadzones()
    {
        StickSettings s;
        s.innerDeadzone = 0.2;
        s.outerDeadzone = 0.8;
        QCOMPARE(Remapper::shapeStick({0.1, 0.1}, s), QPointF(0, 0));
        QCOMPARE(Remapper::shapeStick({0.2, 0}, s), QPointF(0, 0));
        const QPointF mid = Remapper::shapeStick({0.5, 0}, s);
        QVERIFY(qFuzzyCompare(mid.x(), 0.5));
        QVERIFY(qFuzzyIsNull(mid.y()));
        const QPointF full = Remapper::shapeStick({0.9, 0}, s);
        QVERIFY(qFuzzyCompare(full.x(), 1.0));
        // The deadzone is radial: a diagonal push keeps its direction.
        const QPointF diag = Remapper::shapeStick({0.5, 0.5}, s);
        QVERIFY(qFuzzyCompare(diag.x(), diag.y()));
        QVERIFY(diag.x() > 0.4 && diag.x() < 0.8);
        // One axis under the deadzone does not zero it when the stick is pushed on the other.
        QVERIFY(Remapper::shapeStick({0.1, 0.9}, s).x() > 0);
    }

    void shapeStickNeverExceedsUnitLength()
    {
        StickSettings s;
        const QPointF corner = Remapper::shapeStick({1, 1}, s);
        QVERIFY(std::hypot(corner.x(), corner.y()) <= 1.0 + 1e-9);
    }

    void shapeStickInvertY()
    {
        StickSettings s;
        s.innerDeadzone = 0;
        s.invertY = true;
        const QPointF out = Remapper::shapeStick({0.3, 0.6}, s);
        QVERIFY(qFuzzyCompare(out.x(), 0.3));
        QVERIFY(qFuzzyCompare(out.y(), -0.6));
    }

    void shapeTriggerDeadzones()
    {
        TriggerSettings t{0.1, 0.5};
        QCOMPARE(Remapper::shapeTrigger(0.05, t), 0.0);
        QCOMPARE(Remapper::shapeTrigger(0.1, t), 0.0);
        QVERIFY(qFuzzyCompare(Remapper::shapeTrigger(0.3, t), 0.5));
        QCOMPARE(Remapper::shapeTrigger(0.5, t), 1.0);
        QCOMPARE(Remapper::shapeTrigger(1.0, t), 1.0);
        TriggerSettings plain;
        QVERIFY(qFuzzyCompare(Remapper::shapeTrigger(0.25, plain), 0.25));
    }

    void curvesHaveFixedEndpoints()
    {
        const QList<QPointF> points{{0.25, 0.1}, {0.5, 0.4}, {0.75, 0.7}};
        for (Curve c : {Curve::Default, Curve::Quick, Curve::Delay, Curve::Steady, Curve::Instant, Curve::Custom}) {
            QCOMPARE(Remapper::applyCurve(0.0, c, points), 0.0);
            QCOMPARE(Remapper::applyCurve(1.0, c, points), 1.0);
        }
    }

    void curvesAreMonotonic()
    {
        const QList<QPointF> points{{0.25, 0.1}, {0.5, 0.4}, {0.75, 0.7}};
        for (Curve c : {Curve::Default, Curve::Quick, Curve::Delay, Curve::Steady, Curve::Instant, Curve::Custom}) {
            double last = 0;
            for (int i = 0; i <= 200; ++i) {
                const double v = Remapper::applyCurve(i / 200.0, c, points);
                QVERIFY2(v >= last - 1e-12, qPrintable(QString("curve %1 at %2").arg(int(c)).arg(i)));
                QVERIFY(v >= 0 && v <= 1);
                last = v;
            }
        }
    }

    void curveShapes()
    {
        const double m = 0.5;
        QCOMPARE(Remapper::applyCurve(m, Curve::Default, {}), 0.5);
        QVERIFY(Remapper::applyCurve(m, Curve::Quick, {}) > m);
        QVERIFY(Remapper::applyCurve(m, Curve::Delay, {}) < m);
        QVERIFY(Remapper::applyCurve(0.25, Curve::Steady, {}) < 0.25);
        QVERIFY(Remapper::applyCurve(0.75, Curve::Steady, {}) > 0.75);
        QVERIFY(qFuzzyCompare(Remapper::applyCurve(0.5, Curve::Steady, {}), 0.5));
        QCOMPARE(Remapper::applyCurve(0.001, Curve::Instant, {}), 1.0);
    }

    void customCurveInterpolates()
    {
        const QList<QPointF> points{{0.5, 0.2}};
        QVERIFY(qFuzzyCompare(Remapper::applyCurve(0.25, Curve::Custom, points), 0.1));
        QVERIFY(qFuzzyCompare(Remapper::applyCurve(0.5, Curve::Custom, points), 0.2));
        QVERIFY(qFuzzyCompare(Remapper::applyCurve(0.75, Curve::Custom, points), 0.6));
        // No points means a straight line.
        QVERIFY(qFuzzyCompare(Remapper::applyCurve(0.3, Curve::Custom, {}), 0.3));
    }

    void instantCurveOnTheStick()
    {
        Profile p;
        p.leftStick.curve = Curve::Instant;
        Remapper r(p);
        // Just past the deadzone, the stick reads full in that direction.
        QCOMPARE(r.process(abs(ABS_X, 3000)).gamepad, events({abs(ABS_X, 32767)}));
    }

    void curvePreservesDirection()
    {
        StickSettings s;
        s.innerDeadzone = 0;
        s.curve = Curve::Delay;
        const QPointF out = Remapper::shapeStick({0.3, 0.4}, s);
        QVERIFY(qFuzzyCompare(out.x() / out.y(), 0.3 / 0.4));
        QVERIFY(qFuzzyCompare(std::hypot(out.x(), out.y()), 0.25));
    }
};

REGISTER_TEST(RemapperTests)
#include "test_remapper.moc"
