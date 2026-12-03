#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtTest>
#include <linux/input-event-codes.h>

#include "profile.h"
#include "tests.h"

class ProfileTests : public QObject {
    Q_OBJECT

private slots:
    void targetParsesButtons()
    {
        QString error;
        const auto target = ButtonTarget::parse("lb", &error);
        QVERIFY(error.isEmpty());
        QCOMPARE(target.type, ButtonTarget::Type::Button);
        QCOMPARE(target.button, QString("lb"));
        QCOMPARE(ButtonTarget::parse("dpad_up").type, ButtonTarget::Type::Button);
        QCOMPARE(ButtonTarget::parse("guide").type, ButtonTarget::Type::Button);
    }

    void targetParsesNoneAndKeys()
    {
        QCOMPARE(ButtonTarget::parse("none").type, ButtonTarget::Type::None);
        const auto key = ButtonTarget::parse("key:KEY_SPACE");
        QCOMPARE(key.type, ButtonTarget::Type::Key);
        QCOMPARE(key.keyCode, int(KEY_SPACE));
        QCOMPARE(ButtonTarget::parse("key:KEY_F24").keyCode, int(KEY_F24));
        QCOMPARE(ButtonTarget::parse("key:KEY_LEFTCTRL").keyCode, int(KEY_LEFTCTRL));
        QCOMPARE(ButtonTarget::parse("key:KEY_PLAYPAUSE").keyCode, int(KEY_PLAYPAUSE));
    }

    void targetRejectsBadText()
    {
        for (const char *text : {"", "A", "p1", "p4", "banana", "key:", "key:KEY_NOPE", "key:space", "KEY_SPACE"}) {
            QString error;
            ButtonTarget::parse(text, &error);
            QVERIFY2(!error.isEmpty(), text);
        }
    }

    void targetRoundTrips()
    {
        for (const char *text : {"a", "dpad_left", "none", "key:KEY_ESC", "key:KEY_F13", "key:KEY_KP5"})
            QCOMPARE(ButtonTarget::parse(text).toString(), QString(text));
        QVERIFY(ButtonTarget().toString().isEmpty());
    }

    void emptyJsonNeedsOnlyAVersion()
    {
        QString error;
        const Profile profile = Profile::fromJson({{"version", 1}}, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(profile, Profile());
    }

    void versionIsRequiredAndChecked()
    {
        QString error;
        Profile::fromJson({}, &error);
        QVERIFY(error.contains("version"));
        Profile::fromJson({{"version", 2}}, &error);
        QVERIFY(error.contains("version"));
        Profile::fromJson({{"version", "1"}}, &error);
        QVERIFY(error.contains("version"));
    }

    void parsesTheDocumentedExample()
    {
        const auto json = QJsonDocument::fromJson(R"({
          "version": 1, "name": "Default",
          "buttons": { "p1": "a", "p2": "key:KEY_SPACE", "view": "none" },
          "shift": { "button": "p4", "buttons": { "a": "x" } },
          "sticks": {
            "left":  { "innerDeadzone": 0.05, "outerDeadzone": 1.0, "curve": "default", "invertY": false },
            "right": { "innerDeadzone": 0.05, "outerDeadzone": 1.0, "curve": "custom",
                       "points": [[0.25, 0.1], [0.5, 0.4], [0.75, 0.7]], "invertY": true }
          },
          "triggers": { "left": { "innerDeadzone": 0.0, "outerDeadzone": 1.0 },
                        "right": { "innerDeadzone": 0.1, "outerDeadzone": 0.3 } },
          "swapSticks": true, "swapTriggers": true,
          "vibration": { "enabled": false, "intensity": 0.5 },
          "led": { "brightness": 30 }
        })").object();
        QString error;
        const Profile p = Profile::fromJson(json, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(p.buttons.value("p1").button, QString("a"));
        QCOMPARE(p.buttons.value("p2").keyCode, int(KEY_SPACE));
        QCOMPARE(p.buttons.value("view").type, ButtonTarget::Type::None);
        QCOMPARE(p.shiftButton, QString("p4"));
        QCOMPARE(p.shiftButtons.value("a").button, QString("x"));
        QCOMPARE(p.rightStick.curve, Curve::Custom);
        QCOMPARE(p.rightStick.points.size(), 3);
        QCOMPARE(p.rightStick.points[1], QPointF(0.5, 0.4));
        QVERIFY(p.rightStick.invertY);
        QCOMPARE(p.rightTrigger.innerDeadzone, 0.1);
        QCOMPARE(p.rightTrigger.outerDeadzone, 0.3);
        QVERIFY(p.swapSticks && p.swapTriggers);
        QVERIFY(!p.vibration);
        QCOMPARE(p.vibrationIntensity, 0.5);
        QCOMPARE(p.ledBrightness, 30);
    }

    void jsonRoundTrips()
    {
        Profile p;
        p.name = "Racing";
        p.buttons["p1"] = ButtonTarget::parse("a");
        p.buttons["p2"] = ButtonTarget::parse("key:KEY_ENTER");
        p.buttons["view"] = ButtonTarget::parse("none");
        p.buttons["dpad_up"] = ButtonTarget::parse("dpad_down");
        p.shiftButton = "p3";
        p.shiftButtons["b"] = ButtonTarget::parse("y");
        p.leftStick = {0.1, 0.9, Curve::Quick, {}, true};
        p.rightStick = {0.0, 0.8, Curve::Custom, {{0.2, 0.1}, {0.6, 0.9}}, false};
        p.leftTrigger = {0.2, 0.7};
        p.rightTrigger = {0.0, 0.5};
        p.swapSticks = true;
        p.swapTriggers = true;
        p.vibration = false;
        p.vibrationIntensity = 0.25;
        p.ledBrightness = 7;

        QString error;
        const Profile back = Profile::fromJson(p.toJson(), &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(back, p);
        // The JSON itself survives a text round trip too.
        const auto text = QJsonDocument(p.toJson()).toJson();
        QCOMPARE(Profile::fromJson(QJsonDocument::fromJson(text).object()), p);
    }

    void everyCurveRoundTrips()
    {
        for (Curve c : {Curve::Default, Curve::Quick, Curve::Delay, Curve::Steady, Curve::Instant, Curve::Custom}) {
            Profile p;
            p.leftStick.curve = c;
            QCOMPARE(Profile::fromJson(p.toJson()).leftStick.curve, c);
        }
    }

    void unknownKeysAreIgnored()
    {
        QString error;
        Profile::fromJson({{"version", 1}, {"future", 5}, {"vibration", QJsonObject{{"pulse", true}}}}, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
    }

    void errorsNameTheKey()
    {
        struct Case { const char *json; const char *key; };
        const Case cases[] = {
            {R"({"version":1,"name":""})", "name"},
            {R"({"version":1,"name":5})", "name"},
            {R"({"version":1,"buttons":[]})", "buttons"},
            {R"({"version":1,"buttons":{"zz":"a"}})", "buttons.zz"},
            {R"({"version":1,"buttons":{"a":"zz"}})", "buttons.a"},
            {R"({"version":1,"buttons":{"a":3}})", "buttons.a"},
            {R"({"version":1,"buttons":{"a":"p1"}})", "buttons.a"},
            {R"({"version":1,"buttons":{"a":"key:KEY_NOPE"}})", "buttons.a"},
            {R"({"version":1,"buttons":{"guide":"a"}})", "buttons.guide"},
            {R"({"version":1,"buttons":{"guide":"none"}})", "buttons.guide"},
            {R"({"version":1,"shift":{"button":"guide"}})", "shift.button"},
            {R"({"version":1,"shift":{"button":"zz"}})", "shift.button"},
            {R"({"version":1,"shift":{"button":5}})", "shift.button"},
            {R"({"version":1,"shift":{"buttons":{"guide":"a"}}})", "shift.buttons.guide"},
            {R"({"version":1,"shift":{"buttons":{"a":"p2"}}})", "shift.buttons.a"},
            {R"({"version":1,"sticks":{"left":{"innerDeadzone":-0.1}}})", "sticks.left.innerDeadzone"},
            {R"({"version":1,"sticks":{"left":{"innerDeadzone":1.5}}})", "sticks.left.innerDeadzone"},
            {R"({"version":1,"sticks":{"left":{"innerDeadzone":"x"}}})", "sticks.left.innerDeadzone"},
            {R"({"version":1,"sticks":{"right":{"outerDeadzone":2}}})", "sticks.right.outerDeadzone"},
            {R"({"version":1,"sticks":{"right":{"innerDeadzone":0.6,"outerDeadzone":0.5}}})", "sticks.right.innerDeadzone"},
            {R"({"version":1,"sticks":{"left":{"curve":"wavy"}}})", "sticks.left.curve"},
            {R"({"version":1,"sticks":{"left":{"curve":3}}})", "sticks.left.curve"},
            {R"({"version":1,"sticks":{"left":{"invertY":1}}})", "sticks.left.invertY"},
            {R"({"version":1,"sticks":{"left":{"points":5}}})", "sticks.left.points"},
            {R"({"version":1,"sticks":{"left":{"points":[[0.5]]}}})", "sticks.left.points[0]"},
            {R"({"version":1,"sticks":{"left":{"points":[[0.5,1.5]]}}})", "sticks.left.points[0]"},
            {R"({"version":1,"sticks":{"left":{"points":[[0.5,0.5],[0.4,0.6]]}}})", "sticks.left.points[1]"},
            {R"({"version":1,"sticks":{"left":{"points":[[0.1,0.1],[0.2,0.2],[0.3,0.3],[0.4,0.4],[0.5,0.5],[0.6,0.6],[0.7,0.7],[0.8,0.8],[0.9,0.9]]}}})", "sticks.left.points"},
            {R"({"version":1,"triggers":{"right":{"outerDeadzone":1.1}}})", "triggers.right.outerDeadzone"},
            {R"({"version":1,"triggers":{"left":{"innerDeadzone":-1}}})", "triggers.left.innerDeadzone"},
            {R"({"version":1,"triggers":[]})", "triggers"},
            {R"({"version":1,"swapSticks":"yes"})", "swapSticks"},
            {R"({"version":1,"swapTriggers":1})", "swapTriggers"},
            {R"({"version":1,"vibration":{"enabled":"on"}})", "vibration.enabled"},
            {R"({"version":1,"vibration":{"intensity":1.5}})", "vibration.intensity"},
            {R"({"version":1,"led":{"brightness":51}})", "led.brightness"},
            {R"({"version":1,"led":{"brightness":-1}})", "led.brightness"},
            {R"({"version":1,"led":{"brightness":2.5}})", "led.brightness"},
        };
        for (const auto &c : cases) {
            QString error;
            Profile::fromJson(QJsonDocument::fromJson(c.json).object(), &error);
            QVERIFY2(error.contains(c.key), c.json);
        }
    }

    void failureReturnsDefaultProfile()
    {
        QString error;
        const Profile p = Profile::fromJson({{"version", 1}, {"name", "x"}, {"led", QJsonObject{{"brightness", 99}}}}, &error);
        QVERIFY(!error.isEmpty());
        QCOMPARE(p, Profile());
    }

    void paddlesAreValidSources()
    {
        QString error;
        const Profile p = Profile::fromJson(
            QJsonDocument::fromJson(R"({"version":1,"buttons":{"p1":"a","p3":"none"},"shift":{"button":"p4"}})").object(),
            &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(p.buttons.size(), 2);
    }

    void validNames()
    {
        for (const char *name : {"default", "a", "my-profile_2", "0"})
            QVERIFY2(ProfileStore::isValidName(name), name);
        for (const char *name : {"", "Default", "has space", "a/b", "../x", "dot.json", "ü"})
            QVERIFY2(!ProfileStore::isValidName(name), name);
        QVERIFY(ProfileStore::isValidName(QString(64, 'a')));
        QVERIFY(!ProfileStore::isValidName(QString(65, 'a')));
    }

    void storeSavesAndLoads()
    {
        QTemporaryDir dir;
        ProfileStore store(dir.path() + "/nested/profiles");
        Profile p;
        p.name = "Mine";
        p.swapSticks = true;
        p.buttons["x"] = ButtonTarget::parse("key:KEY_E");
        QString error;
        QVERIFY2(store.save("mine", p, &error), qPrintable(error));
        QVERIFY(QFile::exists(dir.path() + "/nested/profiles/mine.json"));

        Profile back;
        QVERIFY2(store.load("mine", &back, &error), qPrintable(error));
        QCOMPARE(back, p);
    }

    void storeListsSorted()
    {
        QTemporaryDir dir;
        ProfileStore store(dir.path());
        QVERIFY(store.names().isEmpty());
        for (const char *name : {"zeta", "alpha", "mid"})
            QVERIFY(store.save(name, Profile()));
        // Files that are not profile names do not show up.
        write(dir.path() + "/Bad Name.json", "{}");
        write(dir.path() + "/note.txt", "{}");
        QCOMPARE(store.names(), QStringList({"alpha", "mid", "zeta"}));
    }

    void storeSaveOverwrites()
    {
        QTemporaryDir dir;
        ProfileStore store(dir.path());
        Profile p;
        QVERIFY(store.save("a", p));
        p.ledBrightness = 3;
        QVERIFY(store.save("a", p));
        Profile back;
        QVERIFY(store.load("a", &back));
        QCOMPARE(back.ledBrightness, 3);
        // The atomic save leaves no temporary file behind.
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 1);
    }

    void storeRejectsBadNames()
    {
        QTemporaryDir dir;
        ProfileStore store(dir.path());
        Profile p;
        QString error;
        QVERIFY(!store.save("../evil", p, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!store.load("../evil", &p, &error));
        QVERIFY(!store.remove("Bad", &error));
        QVERIFY(!store.setActiveName("a b", &error));
    }

    void storeLoadReportsProblems()
    {
        QTemporaryDir dir;
        ProfileStore store(dir.path());
        Profile p;
        QString error;
        QVERIFY(!store.load("missing", &p, &error));
        QVERIFY(error.contains("missing"));

        write(dir.path() + "/broken.json", "{ not json");
        QVERIFY(!store.load("broken", &p, &error));
        QVERIFY(error.contains("broken"));

        write(dir.path() + "/list.json", "[]");
        QVERIFY(!store.load("list", &p, &error));

        write(dir.path() + "/range.json", R"({"version":1,"led":{"brightness":99}})");
        QVERIFY(!store.load("range", &p, &error));
        QVERIFY(error.contains("led.brightness"));
    }

    void storeRemoves()
    {
        QTemporaryDir dir;
        ProfileStore store(dir.path());
        QVERIFY(store.save("gone", Profile()));
        QString error;
        QVERIFY(store.remove("gone", &error));
        QVERIFY(store.names().isEmpty());
        QVERIFY(!store.remove("gone", &error));
        QVERIFY(!error.isEmpty());
    }

    void ensureDefaultCreatesOnlyWhenEmpty()
    {
        QTemporaryDir dir;
        ProfileStore store(dir.path() + "/profiles");
        store.ensureDefault();
        QCOMPARE(store.names(), QStringList({"default"}));
        Profile p;
        QVERIFY(store.load("default", &p));
        QCOMPARE(p, Profile());

        QVERIFY(store.remove("default"));
        QVERIFY(store.save("other", Profile()));
        store.ensureDefault();
        QCOMPARE(store.names(), QStringList({"other"}));
    }

    void activeNameLivesBesideTheProfilesDirectory()
    {
        QTemporaryDir dir;
        ProfileStore store(dir.path() + "/cfg/profiles");
        QVERIFY(store.activeName().isEmpty());
        QString error;
        QVERIFY2(store.setActiveName("racing", &error), qPrintable(error));
        QVERIFY(QFile::exists(dir.path() + "/cfg/active"));
        QCOMPARE(store.activeName(), QString("racing"));
        QVERIFY(store.setActiveName("other"));
        QCOMPARE(store.activeName(), QString("other"));
    }

    void activeNameIgnoresGarbage()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("profiles");
        ProfileStore store(dir.path() + "/profiles/");
        write(dir.path() + "/active", "  Not Valid!\n");
        QVERIFY(store.activeName().isEmpty());
        write(dir.path() + "/active", "fine\n");
        QCOMPARE(store.activeName(), QString("fine"));
    }

    void defaultDirectoryFollowsXdg()
    {
        QTemporaryDir dir;
        qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
        ProfileStore store;
        QCOMPARE(store.directory(), dir.path() + "/omarchy-xbox-accessories/profiles");
        qunsetenv("XDG_CONFIG_HOME");
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
};

REGISTER_TEST(ProfileTests)
#include "test_profile.moc"
