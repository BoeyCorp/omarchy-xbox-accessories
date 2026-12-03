#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <linux/input-event-codes.h>

#include "backend.h"
#include "daemonclient.h"
#include "filepicker.h"
#include "tests.h"

namespace {

// Records what the backend asks of the daemon, and lets a test set the
// daemon's state as if it came over D-Bus.
class RecordingDaemon : public DaemonClient {
public:
    using DaemonClient::DaemonClient;

    void set(const DaemonState &state) { setState(state); }
    void sendInput(const QVariantMap &values) { emit inputState(values); }

    void activateProfile(const QString &name) override {
        activated << name;
        DaemonState s = state();
        s.activeProfile = name;
        setState(s);
    }
    void reloadProfiles() override { ++reloads; }
    void previewProfile(const QByteArray &json) override { previews << json; }
    void testRumble(double strength, uint milliseconds) override { rumbles << qMakePair(strength, milliseconds); }
    void setLedBrightness(int value) override { leds << value; }

    QStringList activated;
    int reloads = 0;
    QList<QByteArray> previews;
    QList<QPair<double, uint>> rumbles;
    QList<int> leds;
};

// Answers at once with the URL a test sets.
class ScriptedPicker : public FilePicker {
public:
    using FilePicker::FilePicker;
    void openProfile() override { emit openSelected(next); }
    void saveProfile(const QString &suggestedName) override {
        suggested = suggestedName;
        emit saveSelected(next);
    }
    QUrl next;
    QString suggested;
};

} // namespace

class BackendTests : public QObject {
    Q_OBJECT

private slots:
    void init() {
        m_dir.reset(new QTemporaryDir);
        QVERIFY(m_dir->isValid());
        m_profiles = m_dir->path() + "/config/profiles";
        QVERIFY(QDir().mkpath(m_profiles));
    }

    void cleanup() { m_backend.reset(); }

    void startsOnTheActiveProfileClean() {
        writeProfile("default", R"({"version":1,"name":"Default"})");
        writeProfile("fps", R"({"version":1,"name":"Shooter","buttons":{"p1":"a"}})");
        QVERIFY(ProfileStore(m_profiles).setActiveName("fps"));

        auto [backend, daemon, picker] = make();
        QCOMPARE(backend->currentProfile(), QString("fps"));
        QCOMPARE(backend->profile().name, QString("Shooter"));
        QVERIFY(!backend->dirty());
        QVERIFY(!backend->canUndo());
        QCOMPARE(backend->profiles().size(), 2);
        QCOMPARE(backend->profileMap().value("buttons").toMap().value("p1").toString(), QString("a"));
    }

    void createsADefaultProfileInAnEmptyDirectory() {
        auto [backend, daemon, picker] = make();
        QCOMPARE(ProfileStore(m_profiles).names(), QStringList{"default"});
        QCOMPARE(backend->currentProfile(), QString("default"));
    }

    void editMarksDirtyAndPreviewsLive() {
        auto [backend, daemon, picker] = make(true);
        QVERIFY(backend->setButton("main", "p1", "key:KEY_SPACE"));
        QVERIFY(backend->dirty());
        QTRY_COMPARE(daemon->previews.size(), 1);
        const auto json = QJsonDocument::fromJson(daemon->previews.last()).object();
        QCOMPARE(json.value("buttons").toObject().value("p1").toString(), QString("key:KEY_SPACE"));
    }

    void noPreviewWithoutTheDaemon() {
        auto [backend, daemon, picker] = make(false);
        QVERIFY(backend->setOption("swapSticks", true));
        QTest::qWait(80);
        QVERIFY(daemon->previews.isEmpty());
    }

    void undoAndRedoWalkTheEdits() {
        auto [backend, daemon, picker] = make();
        backend->setButton("main", "a", "b");
        backend->setButton("main", "b", "none");
        QCOMPARE(backend->profile().buttons.size(), 2);

        backend->undo();
        QCOMPARE(backend->profile().buttons.size(), 1);
        QVERIFY(backend->canRedo());
        backend->undo();
        QVERIFY(!backend->dirty());
        QVERIFY(!backend->canUndo());

        backend->redo();
        backend->redo();
        QCOMPARE(backend->profile().buttons.value("b").type, ButtonTarget::Type::None);
        QVERIFY(!backend->canRedo());

        // A new edit drops what could be redone.
        backend->undo();
        backend->setOption("vibration", false);
        QVERIFY(!backend->canRedo());
    }

    void sliderDragIsOneUndoStep() {
        auto [backend, daemon, picker] = make();
        for (double v : {0.1, 0.12, 0.15, 0.2})
            backend->setStick("left", "innerDeadzone", v);
        QCOMPARE(backend->profile().leftStick.innerDeadzone, 0.2);
        backend->commitEdit();
        backend->setStick("left", "innerDeadzone", 0.3);

        backend->undo();
        QCOMPARE(backend->profile().leftStick.innerDeadzone, 0.2);
        backend->undo();
        QCOMPARE(backend->profile().leftStick.innerDeadzone, Profile().leftStick.innerDeadzone);
    }

    void deadzonesKeepTravel() {
        auto [backend, daemon, picker] = make();
        backend->setStick("right", "outerDeadzone", 0.5);
        backend->setStick("right", "innerDeadzone", 0.9);
        QVERIFY(backend->profile().rightStick.innerDeadzone < backend->profile().rightStick.outerDeadzone);
        backend->setTrigger("left", "outerDeadzone", 0.3);
        backend->setTrigger("left", "innerDeadzone", 0.6);
        QVERIFY(backend->profile().leftTrigger.innerDeadzone < backend->profile().leftTrigger.outerDeadzone);
        QCOMPARE(backend->profile().leftTrigger.outerDeadzone, 0.3);
    }

    void saveWritesTheFileAndReloadsTheDaemon() {
        auto [backend, daemon, picker] = make(true, {}, true);
        QSignalSpy notices(backend, &Backend::notice);
        backend->setButton("main", "p2", "x");
        backend->setOption("ledBrightness", 33);
        QVERIFY(backend->save());
        QVERIFY(!backend->dirty());
        QCOMPARE(daemon->reloads, 1);
        QCOMPARE(notices.size(), 1);

        Profile saved;
        QVERIFY(ProfileStore(m_profiles).load(backend->currentProfile(), &saved));
        QCOMPARE(saved.buttons.value("p2").button, QString("x"));
        QCOMPARE(saved.ledBrightness, 33);
        QVERIFY(daemon->leds.isEmpty());  // the preview sets the light, not a separate call
    }

    void revertGoesBackAndCanBeUndone() {
        auto [backend, daemon, picker] = make();
        backend->setButton("main", "y", "a");
        backend->revert();
        QVERIFY(!backend->dirty());
        QVERIFY(backend->profile().buttons.isEmpty());
        backend->undo();
        QVERIFY(backend->dirty());
        QCOMPARE(backend->profile().buttons.value("y").button, QString("a"));
    }

    void discardEditsDropsThemAtOnce() {
        auto [backend, daemon, picker] = make(true);
        backend->setOption("swapTriggers", true);
        backend->discardEdits();
        QVERIFY(!backend->dirty());
        QCOMPARE(daemon->reloads, 1);
    }

    void shiftLayerHasItsOwnMap() {
        auto [backend, daemon, picker] = make();
        QVERIFY(backend->setShiftButton("p4"));
        QVERIFY(backend->setButton("shift", "a", "key:KEY_R"));
        QVERIFY(backend->profile().buttons.isEmpty());
        QCOMPARE(backend->profile().shiftButton, QString("p4"));
        QCOMPARE(backend->profile().shiftButtons.value("a").keyCode, int(KEY_R));
        // "" on the shift layer falls back to the standard mapping.
        QVERIFY(backend->setButton("shift", "a", ""));
        QVERIFY(backend->profile().shiftButtons.isEmpty());
    }

    void refusesWhatAProfileCannotHold() {
        auto [backend, daemon, picker] = make();
        QVERIFY(!backend->setButton("main", "guide", "a"));
        QVERIFY(!backend->problem().isEmpty());
        backend->dismissProblem();
        QVERIFY(!backend->setButton("main", "a", "p1"));
        QVERIFY(!backend->setButton("main", "nope", "a"));
        QVERIFY(!backend->setShiftButton("guide"));
        QVERIFY(!backend->setStick("left", "curve", "wobbly"));
        QVERIFY(!backend->dirty());
    }

    void resetMappingIsOneUndoStep() {
        auto [backend, daemon, picker] = make();
        backend->setButton("main", "p1", "a");
        backend->setShiftButton("p4");
        backend->setButton("shift", "a", "key:KEY_R");
        backend->resetMapping();
        QVERIFY(backend->profile().buttons.isEmpty());
        QVERIFY(backend->profile().shiftButton.isEmpty());
        QVERIFY(backend->profile().shiftButtons.isEmpty());
        backend->undo();
        QCOMPARE(backend->profile().shiftButton, QString("p4"));
        QCOMPARE(backend->profile().buttons.size(), 1);
        QCOMPARE(backend->profile().shiftButtons.size(), 1);
    }

    void aButtonSendingItselfIsTheDefault() {
        auto [backend, daemon, picker] = make();
        backend->setButton("main", "a", "b");
        backend->setButton("main", "a", "a");
        QVERIFY(backend->profile().buttons.isEmpty());
    }

    void customCurveStartsFromThePresetAndStaysValid() {
        auto [backend, daemon, picker] = make();
        backend->setStick("left", "curve", "delay");
        backend->setStick("left", "curve", "custom");
        const auto &points = backend->profile().leftStick.points;
        QCOMPARE(points.size(), 3);
        QCOMPARE(points[1].y(), 0.25); // delay is m*m, so 0.5 gives 0.25

        // Unsorted, clashing, and out of range points come back sorted,
        // strictly rising, inside the ends, and at most eight.
        QVariantList list;
        for (double x : {0.9, 0.2, 0.2, 1.4, 0.5, 0.6, 0.7, 0.8, 0.3, 0.4})
            list << QVariant(QVariantList{x, 0.5});
        backend->setCurvePoints("left", list);
        const auto &shaped = backend->profile().leftStick.points;
        QCOMPARE(shaped.size(), 8);
        for (int i = 1; i < shaped.size(); ++i)
            QVERIFY(shaped[i].x() > shaped[i - 1].x());
        QVERIFY(shaped.last().x() <= 0.99);

        // The profile survives a save and load.
        QVERIFY(backend->save());
        Profile loaded;
        QString error;
        QVERIFY2(ProfileStore(m_profiles).load(backend->currentProfile(), &loaded, &error), qPrintable(error));
        QCOMPARE(loaded.leftStick.points.size(), 8);
    }

    void profileFilesFollowTheirNames() {
        auto [backend, daemon, picker] = make();
        const QString made = backend->createProfile("My FPS  Setup!");
        QCOMPARE(made, QString("my-fps-setup"));
        QCOMPARE(backend->createProfile("My FPS Setup"), QString("my-fps-setup-2"));
        QVERIFY(backend->createProfile("   ").isEmpty());

        const QString copy = backend->duplicateProfile(made, "Racing");
        QCOMPARE(copy, QString("racing"));
        Profile racing;
        QVERIFY(ProfileStore(m_profiles).load(copy, &racing));
        QCOMPARE(racing.name, QString("Racing"));

        QCOMPARE(backend->renameProfile(copy, "Drift"), QString("drift"));
        QVERIFY(!ProfileStore(m_profiles).names().contains("racing"));
        QVERIFY(ProfileStore(m_profiles).names().contains("drift"));

        QVERIFY(backend->deleteProfile("drift"));
        QVERIFY(!ProfileStore(m_profiles).names().contains("drift"));
    }

    void renamingTheCurrentProfileKeepsItsEdits() {
        auto [backend, daemon, picker] = make(true);
        backend->setButton("main", "x", "y");
        const QString renamed = backend->renameProfile(backend->currentProfile(), "Main");
        QCOMPARE(renamed, QString("main"));
        QCOMPARE(backend->currentProfile(), QString("main"));
        QVERIFY(backend->dirty());
        QCOMPARE(daemon->activated.last(), QString("main"));
        Profile onDisk;
        QVERIFY(ProfileStore(m_profiles).load("main", &onDisk));
        QVERIFY(onDisk.buttons.isEmpty());
    }

    void keepsTheLastProfile() {
        auto [backend, daemon, picker] = make();
        QVERIFY(!backend->deleteProfile(backend->currentProfile()));
        QVERIFY(!backend->problem().isEmpty());
    }

    void deletingTheActiveProfileSwitchesAway() {
        writeProfile("a", R"({"version":1,"name":"A"})");
        writeProfile("b", R"({"version":1,"name":"B"})");
        QVERIFY(ProfileStore(m_profiles).setActiveName("b"));
        auto [backend, daemon, picker] = make(true, "b");
        QVERIFY(backend->deleteProfile("b"));
        QCOMPARE(backend->currentProfile(), QString("a"));
        QCOMPARE(daemon->activated.last(), QString("a"));
    }

    void switchingActivatesAndClearsHistory() {
        writeProfile("a", R"({"version":1,"name":"A"})");
        writeProfile("b", R"({"version":1,"name":"B","swapSticks":true})");
        QVERIFY(ProfileStore(m_profiles).setActiveName("a"));

        auto [backend, daemon, picker] = make(false);
        backend->setOption("vibration", false);
        QVERIFY(backend->switchProfile("b"));
        QCOMPARE(backend->currentProfile(), QString("b"));
        QVERIFY(backend->profile().swapSticks);
        QVERIFY(!backend->dirty());
        QVERIFY(!backend->canUndo());
        // Without the daemon the GUI writes the active file itself.
        QCOMPARE(ProfileStore(m_profiles).activeName(), QString("b"));
    }

    void followsAnotherClientOnlyWhenClean() {
        writeProfile("a", R"({"version":1,"name":"A"})");
        writeProfile("b", R"({"version":1,"name":"B"})");
        auto [backend, daemon, picker] = make(true, "a");
        QCOMPARE(backend->currentProfile(), QString("a"));

        DaemonState s = daemon->state();
        s.activeProfile = "b";
        daemon->set(s);
        QCOMPARE(backend->currentProfile(), QString("b"));

        backend->setOption("swapSticks", true);
        s.activeProfile = "a";
        daemon->set(s);
        QCOMPARE(backend->currentProfile(), QString("b"));
        QVERIFY(backend->dirty());
    }

    void showsTheDaemonState() {
        auto [backend, daemon, picker] = make(false);
        QSignalSpy changed(backend, &Backend::daemonChanged);
        QVERIFY(!backend->serviceAvailable());
        DaemonState s;
        s.available = true;
        s.connected = true;
        s.grabbed = true;
        s.deviceName = "Xbox Elite Series 2";
        s.battery = "Low";
        s.charging = true;
        s.error = "No permission on /dev/uinput";
        daemon->set(s);
        QCOMPARE(changed.size(), 1);
        QVERIFY(backend->connected());
        QCOMPARE(backend->battery(), QString("Low"));
        QVERIFY(backend->charging());
        QCOMPARE(backend->daemonError(), QString("No permission on /dev/uinput"));

        daemon->sendInput({{"a", 1}, {"left_stick_x", 1200}});
        daemon->sendInput({{"a", 0}});
        QCOMPARE(backend->input().value("a").toInt(), 0);
        QCOMPARE(backend->input().value("left_stick_x").toInt(), 1200);

        s.connected = false;
        daemon->set(s);
        QVERIFY(backend->input().isEmpty());
    }

    void testRumbleNeedsAController() {
        auto [backend, daemon, picker] = make(true);
        backend->testRumble();
        backend->setOption("ledBrightness", 7);
        QVERIFY(daemon->rumbles.isEmpty());
        QVERIFY(daemon->leds.isEmpty());
        QVERIFY(!backend->problem().isEmpty());
    }

    void testRumbleUsesTheProfileIntensity() {
        auto [backend, daemon, picker] = make(true, {}, true);
        backend->setOption("vibrationIntensity", 0.4);
        backend->testRumble();
        QCOMPARE(daemon->rumbles.size(), 1);
        QCOMPARE(daemon->rumbles.first().first, 0.4);
        backend->setOption("vibration", false);
        backend->testRumble();
        QCOMPARE(daemon->rumbles.size(), 1);
        QVERIFY(!backend->problem().isEmpty());
    }

    void importsAndExportsThroughThePicker() {
        auto [backend, daemon, picker] = make();
        const QString source = m_dir->path() + "/shared.json";
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({"version":1,"name":"Shared Setup","buttons":{"p3":"lb"}})");
        file.close();

        picker->next = QUrl::fromLocalFile(source);
        backend->importProfile();
        QVERIFY2(backend->problem().isEmpty(), qPrintable(backend->problem()));
        Profile imported;
        QVERIFY(ProfileStore(m_profiles).load("shared-setup", &imported));
        QCOMPARE(imported.buttons.value("p3").button, QString("lb"));

        // The current profile exports as shown, edits included.
        backend->setButton("main", "rb", "none");
        const QString target = m_dir->path() + "/out.json";
        picker->next = QUrl::fromLocalFile(target);
        backend->exportProfile(backend->currentProfile());
        QCOMPARE(picker->suggested, backend->currentProfile() + ".json");
        QFile out(target);
        QVERIFY(out.open(QIODevice::ReadOnly));
        const auto json = QJsonDocument::fromJson(out.readAll()).object();
        QCOMPARE(json.value("buttons").toObject().value("rb").toString(), QString("none"));
    }

    void importRejectsABrokenFile() {
        auto [backend, daemon, picker] = make();
        const QString source = m_dir->path() + "/broken.json";
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({"version":1,"buttons":{"a":"warp"}})");
        file.close();
        const int before = ProfileStore(m_profiles).names().size();
        picker->next = QUrl::fromLocalFile(source);
        backend->importProfile();
        QVERIFY(!backend->problem().isEmpty());
        QCOMPARE(ProfileStore(m_profiles).names().size(), before);
    }

    void keyPressesBecomeTargets() {
        auto [backend, daemon, picker] = make();
        // The scan code wins when the platform gives one: evdev code + 8.
        QCOMPARE(backend->keyTarget(Qt::Key_A, KEY_Q + 8), QString("key:KEY_Q"));
        QCOMPARE(backend->keyTarget(Qt::Key_A, 0), QString("key:KEY_A"));
        QCOMPARE(backend->keyTarget(Qt::Key_Space, 0), QString("key:KEY_SPACE"));
        QCOMPARE(backend->keyTarget(Qt::Key_F5, 0), QString("key:KEY_F5"));
        QCOMPARE(backend->keyTarget(Qt::Key_Control, 0), QString("key:KEY_LEFTCTRL"));
        QVERIFY(backend->keyTarget(Qt::Key_Launch0, 0).isEmpty());
        QCOMPARE(backend->keyLabel("key:KEY_LEFTSHIFT"), QString("Left Shift"));

        // Every key the picker offers is one a profile can hold.
        for (const auto &key : backend->keys()) {
            QString error;
            const QString name = key.toMap().value("name").toString();
            const auto target = ButtonTarget::parse("key:" + name, &error);
            QVERIFY2(error.isEmpty() && target.type == ButtonTarget::Type::Key, qPrintable(name + ": " + error));
        }
    }

    void slugsAreValidFileNames() {
        for (const QString &name : QStringList{"Ünïcode Name", "!!!", "a/b\\c", QString(100, 'x'), "Ok_name-1"}) {
            const QString slug = Backend::slug(name);
            QVERIFY2(ProfileStore::isValidName(slug), qPrintable(slug));
        }
        QCOMPARE(Backend::slug("Ünïcode Name"), QString("unicode-name"));
    }

private:
    struct Made {
        Backend *backend;
        RecordingDaemon *daemon;
        ScriptedPicker *picker;
    };

    // A backend on the temp directory. With `available` the fake daemon is
    // up, with `active` as its active profile; with `connected` a controller
    // is on it.
    Made make(bool available = false, const QString &active = {}, bool connected = false) {
        ProfileStore store(m_profiles);
        store.ensureDefault();
        auto *daemon = new RecordingDaemon;
        if (available) {
            DaemonState s;
            s.available = true;
            s.connected = connected;
            s.activeProfile = !active.isEmpty() ? active
                            : !store.activeName().isEmpty() ? store.activeName() : store.names().first();
            daemon->set(s);
        }
        auto *picker = new ScriptedPicker;
        m_backend.reset(new Backend(m_profiles, daemon, picker));
        return {m_backend.get(), daemon, picker};
    }

    void writeProfile(const QString &name, const QByteArray &json) {
        QFile file(m_profiles + "/" + name + ".json");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(json);
    }

    QScopedPointer<QTemporaryDir> m_dir;
    QString m_profiles;
    std::unique_ptr<Backend> m_backend;
};

REGISTER_TEST(BackendTests)
#include "test_backend.moc"
