#include <QDBusConnection>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <fcntl.h>
#include <unistd.h>

#include "cli.h"
#include "daemon.h"
#include "evdevdevice.h"
#include "tests.h"
#include "uinputdevice.h"

// Reads a virtual device the daemon made, as a game would.
class EventReader {
public:
    ~EventReader() {
        if (m_fd >= 0)
            ::close(m_fd);
    }
    // udev sets the node's permissions a moment after it appears, so callers
    // retry this in QTRY_VERIFY.
    bool open(const QString &node) {
        if (m_fd < 0 && !node.isEmpty())
            m_fd = ::open(node.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        return m_fd >= 0;
    }
    // Drains what arrived and says whether the event is among everything seen.
    bool saw(quint16 type, quint16 code, qint32 value) {
        input_event events[64];
        ssize_t size;
        while (m_fd >= 0 && (size = ::read(m_fd, events, sizeof events)) > 0)
            for (int i = 0; i < int(size / sizeof(input_event)); ++i)
                m_seen.append({events[i].type, events[i].code, events[i].value});
        return m_seen.contains(InputEvent{type, code, value});
    }

private:
    int m_fd = -1;
    QList<InputEvent> m_seen;
};

class DaemonTests : public QObject {
    Q_OBJECT

private slots:
    void matchesOnlyTheElite()
    {
        EvdevInfo elite{"/dev/input/event20", {}, {}, "Microsoft Xbox Controller", "gip0.0/input0", 0x0006, 0x045e, 0x0b00};
        QVERIFY(EvdevDevice::isSupported(elite));

        auto usb = elite;
        usb.bus = 0x0003;
        QVERIFY(EvdevDevice::isSupported(usb));

        auto bluetooth = elite;
        bluetooth.bus = 0x0005;
        QVERIFY(!EvdevDevice::isSupported(bluetooth));

        auto xpad = elite;
        xpad.phys = "usb-0000:00:14.0-1/input0";
        QVERIFY(!EvdevDevice::isSupported(xpad));

        auto chatpad = elite;
        chatpad.product = 0x0b02;
        QVERIFY(!EvdevDevice::isSupported(chatpad));

        auto ours = elite;
        ours.phys = "omarchy-xbox-accessories/gamepad";
        QVERIFY(!EvdevDevice::isSupported(ours));
        ours.phys = "gip0.0/input0";
        ours.name = "Xbox Accessories Virtual Controller";
        QVERIFY(!EvdevDevice::isSupported(ours));

        auto fake = elite;
        fake.phys = "oxa-test/input0";
        QVERIFY(!EvdevDevice::isSupported(fake));
        QVERIFY(EvdevDevice::isSupported(fake, "oxa-test"));
        QVERIFY(!EvdevDevice::isSupported(elite, "oxa-test"));
    }

    void stateMapsControlIds()
    {
        ControllerState state;
        state.keys = {BTN_A, BTN_GRIPR};
        state.ranges = {{ABS_X, {-32768, 32767}}, {ABS_Y, {-32768, 32767}}, {ABS_Z, {0, 255}}, {ABS_RZ, {0, 1023}}};
        state.abs = {{ABS_X, 1000}, {ABS_Y, -32768}, {ABS_Z, 255}, {ABS_RZ, 0}, {ABS_HAT0Y, -1}, {ABS_HAT0X, 1}};
        const auto values = state.toMap();
        QCOMPARE(values.value("a"), 1);
        QCOMPARE(values.value("b"), 0);
        QCOMPARE(values.value("p1"), 1);
        QCOMPARE(values.value("p2"), 0);
        QCOMPARE(values.value("dpad_up"), 1);
        QCOMPARE(values.value("dpad_down"), 0);
        QCOMPARE(values.value("dpad_right"), 1);
        QCOMPARE(values.value("left_stick_x"), 1000);
        QCOMPARE(values.value("left_stick_y"), -32768);
        QCOMPARE(values.value("lt"), 1023);
        QCOMPARE(values.value("rt"), 0);
        QVERIFY(values.contains("right_stick_x"));
        QCOMPARE(values.size(), 26);
    }

    void rumbleScalesByIntensity()
    {
        ff_effect effect{};
        effect.type = FF_RUMBLE;
        effect.u.rumble.strong_magnitude = 0xffff;
        effect.u.rumble.weak_magnitude = 0x8000;
        effect.replay.length = 300;
        const auto half = Daemon::scaleEffect(effect, 0.5);
        QCOMPARE(int(half.u.rumble.strong_magnitude), 0x8000);
        QCOMPARE(int(half.u.rumble.weak_magnitude), 0x4000);
        QCOMPARE(int(half.replay.length), 300);
        QCOMPARE(int(Daemon::scaleEffect(effect, 0.0).u.rumble.strong_magnitude), 0);
        QCOMPARE(int(Daemon::scaleEffect(effect, 2.0).u.rumble.strong_magnitude), 0xffff);
    }

    void virtualDevicesLookLikeTheContract()
    {
        const auto pad = UinputDevice::gamepadSpec();
        QCOMPARE(pad.name, QString("Xbox Accessories Virtual Controller"));
        QCOMPARE(pad.phys, QString("omarchy-xbox-accessories/gamepad"));
        QCOMPARE(int(pad.vendor), 0x045e);
        QCOMPARE(int(pad.product), 0x02ea);
        QVERIFY(pad.rumble);
        QVERIFY(pad.keys.contains(KEY_RECORD));
        QVERIFY(!pad.keys.contains(BTN_GRIPR));
        QCOMPARE(pad.axes.size(), 8);

        const auto keyboard = UinputDevice::keyboardSpec();
        QCOMPARE(keyboard.name, QString("Xbox Accessories Virtual Keyboard"));
        QVERIFY(keyboard.keys.contains(KEY_SPACE));
        QVERIFY(keyboard.keys.contains(KEY_F24));
        QVERIFY(keyboard.keys.contains(KEY_PLAYPAUSE));
        QVERIFY(!keyboard.keys.contains(KEY_POWER));
        for (int code : keyboard.keys)
            QVERIFY(code > 0 && code < BTN_MISC);
    }

    void reportsNoController()
    {
        QTemporaryDir dir;
        Daemon daemon(options(dir));
        QString error;
        QVERIFY2(daemon.start(&error), qPrintable(error));
        const auto status = QJsonDocument::fromJson(daemon.statusJson().toUtf8()).object();
        QCOMPARE(status.value("Connected").toBool(true), false);
        QCOMPARE(status.value("Grabbed").toBool(true), false);
        QCOMPARE(status.value("ActiveProfile").toString(), QString("default"));
        QCOMPARE(status.value("Profiles").toArray(), QJsonArray{"default"});
        QCOMPARE(status.value("Battery").toString("x"), QString());
        QVERIFY(!status.value("Error").toString().isEmpty());
        for (const char *key : {"DeviceName", "Charging"})
            QVERIFY(status.contains(key));
        QVERIFY(!daemon.testRumble(1, 100, &error));
        QVERIFY(!daemon.setLedBrightness(10, &error));
    }

    void activatesAndPreviews()
    {
        QTemporaryDir dir;
        Daemon daemon(options(dir));
        QVERIFY(daemon.start());
        QSignalSpy changes(&daemon, &Daemon::propertiesChanged);

        QString error;
        QVERIFY(!daemon.activateProfile("nope", &error));
        QVERIFY(error.contains("nope"));
        QVERIFY(!daemon.activateProfile("../etc", &error));

        Profile quiet;
        quiet.name = "Quiet";
        quiet.vibration = false;
        ProfileStore store(dir.path() + "/profiles");
        QVERIFY(store.save("quiet", quiet));
        daemon.reloadProfiles();
        QCOMPARE(daemon.properties().value("Profiles").toStringList(), QStringList({"default", "quiet"}));

        QVERIFY2(daemon.activateProfile("quiet", &error), qPrintable(error));
        QCOMPARE(daemon.properties().value("ActiveProfile").toString(), QString("quiet"));
        QCOMPARE(store.activeName(), QString("quiet"));
        QVERIFY(!daemon.profile().vibration);
        QVERIFY(!changes.isEmpty());
        QCOMPARE(changes.last().first().toMap().value("ActiveProfile").toString(), QString("quiet"));

        QVERIFY(!daemon.previewProfile("{nope", &error));
        QVERIFY(!daemon.previewProfile("[]", &error));
        QVERIFY(!daemon.previewProfile(R"({"version": 1, "led": {"brightness": 99}})", &error));
        QVERIFY(error.contains("led.brightness"));
        QVERIFY2(daemon.previewProfile(R"({"version": 1, "name": "Try", "swapSticks": true})", &error),
                 qPrintable(error));
        QVERIFY(daemon.profile().swapSticks);

        // Reload ends the preview.
        daemon.reloadProfiles();
        QCOMPARE(daemon.profile(), quiet);
    }

    void followsTheProfileDirectory()
    {
        QTemporaryDir dir;
        Daemon daemon(options(dir));
        QVERIFY(daemon.start());
        ProfileStore store(dir.path() + "/profiles");
        Profile racing;
        racing.name = "Racing";
        QVERIFY(store.save("racing", racing));
        QTRY_COMPARE(daemon.properties().value("Profiles").toStringList(), QStringList({"default", "racing"}));

        // The GUI or the CLI writes the active file; the daemon follows.
        QVERIFY(store.setActiveName("racing"));
        QTRY_COMPARE(daemon.properties().value("ActiveProfile").toString(), QString("racing"));
        QCOMPARE(daemon.profile().name, QString("Racing"));

        // Watching re-arms after each change.
        racing.ledBrightness = 7;
        QVERIFY(store.save("racing", racing));
        QTRY_COMPARE(daemon.profile().ledBrightness, 7);
    }

    void servesDBus()
    {
        auto bus = QDBusConnection::sessionBus();
        if (!bus.isConnected())
            QSKIP("No session D-Bus.");
        QTemporaryDir dir;
        auto daemonOptions = options(dir);
        daemonOptions.serviceName = QString("org.omarchy.XboxAccessories.Test%1").arg(QCoreApplication::applicationPid());
        Daemon daemon(daemonOptions);
        QString error;
        QVERIFY2(daemon.start(&error), qPrintable(error));

        // A second daemon on another connection must refuse the taken name.
        auto other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "oxa-test-other");
        QVERIFY(!other.registerService(daemonOptions.serviceName));
        QDBusConnection::disconnectFromBus("oxa-test-other");

        CliOptions cli;
        cli.profileDirectory = dir.path() + "/profiles";
        cli.serviceName = daemonOptions.serviceName;
        QString outText, errText;
        QTextStream out(&outText), err(&errText);
        QCOMPARE(runCliCommand({"status", "--json"}, out, err, cli), 0);
        out.flush();
        const auto status = QJsonDocument::fromJson(outText.toUtf8()).object();
        QCOMPARE(status.value("ActiveProfile").toString(), QString("default"));
        QCOMPARE(status.value("Connected").toBool(true), false);

        outText.clear();
        QCOMPARE(runCliCommand({"profile", "activate", "nope"}, out, err, cli), 1);
        QCOMPARE(runCliCommand({"profile", "activate", "default"}, out, err, cli), 0);
    }

    void remapsAFakeController()
    {
        if (::access("/dev/uinput", W_OK) != 0)
            QSKIP("/dev/uinput is not writable here.");
        const QString prefix = QString("oxa-test-%1").arg(QCoreApplication::applicationPid());
        UinputDevice::Spec spec;
        spec.name = "Microsoft Xbox Controller";
        spec.phys = prefix + "/input0";
        spec.vendor = 0x045e;
        spec.product = 0x0b00;
        spec.keys = {BTN_A, BTN_B, BTN_X, BTN_Y, BTN_TL, BTN_TR, BTN_SELECT, BTN_START, BTN_MODE,
                     BTN_THUMBL, BTN_THUMBR, KEY_RECORD, BTN_GRIPL, BTN_GRIPR, BTN_GRIPL2, BTN_GRIPR2};
        for (int code : {ABS_X, ABS_Y, ABS_RX, ABS_RY})
            spec.axes << UinputDevice::Axis{code, -32768, 32767};
        spec.axes << UinputDevice::Axis{ABS_Z, 0, 1023} << UinputDevice::Axis{ABS_RZ, 0, 1023}
                  << UinputDevice::Axis{ABS_HAT0X, -1, 1} << UinputDevice::Axis{ABS_HAT0Y, -1, 1};
        auto fake = std::make_unique<UinputDevice>(spec);
        QString error;
        QVERIFY2(fake->create("/dev/uinput", &error), qPrintable(error));

        QTemporaryDir dir;
        auto daemonOptions = options(dir);
        daemonOptions.physPrefix = prefix;
        Daemon daemon(daemonOptions);
        QSignalSpy states(&daemon, &Daemon::inputState);
        QVERIFY(daemon.start());
        QTRY_VERIFY_WITH_TIMEOUT(daemon.isGrabbed(), 5000);
        QCOMPARE(daemon.properties().value("DeviceName").toString(), QString("Xbox Elite Series 2"));

        EventReader pad;
        QTRY_VERIFY_WITH_TIMEOUT(pad.open(daemon.gamepadEventNode()), 5000);
        fake->send({{EV_KEY, BTN_A, 1}});
        QTRY_VERIFY(pad.saw(EV_KEY, BTN_A, 1));
        fake->send({{EV_KEY, BTN_A, 0}});
        QTRY_VERIFY(pad.saw(EV_KEY, BTN_A, 0));
        QTRY_VERIFY(std::any_of(states.begin(), states.end(),
                                [](const QList<QVariant> &args) { return args.first().value<InputStateMap>().value("a") == 1; }));

        // A paddle on a key goes out on the virtual keyboard.
        QVERIFY2(daemon.previewProfile(R"({"version": 1, "buttons": {"p1": "key:KEY_SPACE"}})", &error), qPrintable(error));
        EventReader keyboard;
        QTRY_VERIFY_WITH_TIMEOUT(keyboard.open(daemon.keyboardEventNode()), 5000);
        fake->send({{EV_KEY, BTN_GRIPR, 1}});
        QTRY_VERIFY(keyboard.saw(EV_KEY, KEY_SPACE, 1));
        fake->send({{EV_KEY, BTN_GRIPR, 0}});
        QTRY_VERIFY(keyboard.saw(EV_KEY, KEY_SPACE, 0));

        // The fake has no force feedback, so a test rumble fails cleanly.
        QVERIFY(!daemon.testRumble(0.5, 100, &error));

        // Unplug, then plug back in.
        fake.reset();
        QTRY_VERIFY_WITH_TIMEOUT(!daemon.isConnected(), 5000);
        QVERIFY(daemon.gamepadEventNode().isEmpty());
        QVERIFY(!daemon.error().isEmpty());
        fake = std::make_unique<UinputDevice>(spec);
        QVERIFY(fake->create("/dev/uinput", &error));
        QTRY_VERIFY_WITH_TIMEOUT(daemon.isGrabbed(), 5000);
    }

    void cliWorksWithoutTheDaemon()
    {
        QTemporaryDir dir;
        CliOptions cli;
        cli.profileDirectory = dir.path() + "/profiles";
        cli.serviceName = "org.omarchy.XboxAccessories.Test.Nobody";
        cli.skillDirectory = dir.path() + "/skill";
        ProfileStore store(cli.profileDirectory);
        store.ensureDefault();

        QString outText, errText;
        QTextStream out(&outText), err(&errText);
        auto run = [&](const QStringList &arguments) {
            outText.clear();
            errText.clear();
            const int code = runCliCommand(arguments, out, err, cli);
            out.flush();
            err.flush();
            return code;
        };

        QCOMPARE(run({"status"}), 1);
        QVERIFY(errText.contains("not running"));
        QCOMPARE(run({"help"}), 0);
        QVERIFY(outText.contains("profile import"));
        QCOMPARE(run({"bogus"}), 1);
        QCOMPARE(run({"profile", "show"}), 1);

        QCOMPARE(run({"profile", "list", "--json"}), 0);
        const auto list = QJsonDocument::fromJson(outText.toUtf8()).array();
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.first().toObject().value("name").toString(), QString("default"));

        QCOMPARE(run({"profile", "show", "default"}), 0);
        QVERIFY(QJsonDocument::fromJson(outText.toUtf8()).isObject());
        QCOMPARE(run({"profile", "show", "nope"}), 1);

        const QString file = dir.path() + "/My Shooter.json";
        QCOMPARE(run({"profile", "export", "default", file}), 0);
        QVERIFY(QFile::exists(file));
        QCOMPARE(run({"profile", "import", file}), 0);
        QVERIFY(store.names().contains("my-shooter"));
        QCOMPARE(run({"profile", "import", file, "my-shooter"}), 1);
        QVERIFY(errText.contains("--force"));
        QCOMPARE(run({"profile", "import", file, "my-shooter", "--force"}), 0);
        QCOMPARE(run({"profile", "import", file, "Bad Name"}), 1);

        const QString broken = dir.path() + "/broken.json";
        QFile brokenFile(broken);
        QVERIFY(brokenFile.open(QIODevice::WriteOnly));
        brokenFile.write(R"({"version": 1, "buttons": {"p1": "banana"}})");
        brokenFile.close();
        QCOMPARE(run({"profile", "import", broken}), 1);
        QVERIFY(errText.contains("buttons.p1"));
        QVERIFY(!store.names().contains("broken"));

        QCOMPARE(run({"profile", "activate", "my-shooter"}), 0);
        QCOMPARE(store.activeName(), QString("my-shooter"));
        QCOMPARE(run({"profile", "activate", "nope"}), 1);

        QCOMPARE(run({"skill", "install", "--json"}), 0);
        QFile skill(cli.skillDirectory + "/SKILL.md");
        QVERIFY(skill.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(skill.readAll());
        QVERIFY(text.startsWith("---\nname: omarchy-xbox-accessories\n"));
        QVERIFY(text.contains("profile import"));
    }

private:
    // A daemon that stays off the real bus and away from the real controller.
    static DaemonOptions options(const QTemporaryDir &dir)
    {
        DaemonOptions options;
        options.profileDirectory = dir.path() + "/profiles";
        options.physPrefix = "oxa-nothing";
        options.serviceName.clear();
        return options;
    }
};

REGISTER_TEST(DaemonTests)
#include "test_daemon.moc"
