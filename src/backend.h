#pragma once

#include <QList>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

#include "profile.h"

class DaemonClient;
class FilePicker;

// The GUI's state: the daemon as seen over D-Bus, and the profile being
// edited. The edited profile is always the active one, so every edit goes to
// the daemon at once with PreviewProfile and the user feels it on the pad.
// Save writes it with ProfileStore and asks the daemon to reload; Revert goes
// back to the file. Both, like every edit, can be undone.
class Backend : public QObject {
    Q_OBJECT

    // The daemon. All of these are empty while the service is not running.
    Q_PROPERTY(bool serviceAvailable READ serviceAvailable NOTIFY daemonChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY daemonChanged)
    Q_PROPERTY(bool grabbed READ grabbed NOTIFY daemonChanged)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY daemonChanged)
    Q_PROPERTY(QString battery READ battery NOTIFY daemonChanged)
    Q_PROPERTY(bool charging READ charging NOTIFY daemonChanged)
    Q_PROPERTY(QString daemonError READ daemonError NOTIFY daemonChanged)
    Q_PROPERTY(bool startingService READ startingService NOTIFY startingServiceChanged)
    // Control id to its physical value, from the daemon's InputState signal.
    Q_PROPERTY(QVariantMap input READ input NOTIFY inputChanged)

    // Profiles on disk: [{file, name, active}], sorted by file name.
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    Q_PROPERTY(QString activeProfile READ activeProfile NOTIFY profilesChanged)
    Q_PROPERTY(QString profileDirectory READ profileDirectory CONSTANT)

    // The profile being edited, as plain data for QML (see profileMap()).
    Q_PROPERTY(QString currentProfile READ currentProfile NOTIFY profileChanged)
    Q_PROPERTY(QVariantMap profile READ profileMap NOTIFY profileChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY profileChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY profileChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY profileChanged)

    // A problem the user must see until they dismiss it.
    Q_PROPERTY(QString problem READ problem NOTIFY problemChanged)

    // [{id, kind, remappable, paddle}] in Controls::buttons order.
    Q_PROPERTY(QVariantList controls READ controls CONSTANT)
    // Button ids a button can send (every button except the paddles).
    Q_PROPERTY(QStringList targetButtons READ targetButtons CONSTANT)
    // [{name, label}] for keyboard targets.
    Q_PROPERTY(QVariantList keys READ keys CONSTANT)

public:
    // The app's backend: the XDG profile directory, the daemon on the
    // session bus, and the portal file picker.
    explicit Backend(QObject *parent = nullptr);
    // Tests pass a temp directory and fakes. The backend takes ownership of
    // the daemon and the picker.
    Backend(const QString &profileDirectory, DaemonClient *daemon, FilePicker *picker, QObject *parent = nullptr);

    bool serviceAvailable() const;
    bool connected() const;
    bool grabbed() const;
    QString deviceName() const;
    QString battery() const;
    bool charging() const;
    QString daemonError() const;
    bool startingService() const { return m_startingService; }
    QVariantMap input() const { return m_input; }

    QVariantList profiles() const { return m_profiles; }
    QString activeProfile() const;
    QString profileDirectory() const { return m_store.directory(); }
    QString currentProfile() const { return m_current; }
    const Profile &profile() const { return m_profile; }
    QVariantMap profileMap() const;
    bool dirty() const { return !(m_profile == m_saved); }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    QString problem() const { return m_problem; }

    QVariantList controls() const;
    QStringList targetButtons() const;
    QVariantList keys() const;

    // Edits. `layer` is "main" or "shift". A target is the profile string:
    // "" for the default, "none", a button id, or "key:KEY_*". Each returns
    // false and reports a problem when the value is not allowed.
    Q_INVOKABLE bool setButton(const QString &layer, const QString &source, const QString &target);
    Q_INVOKABLE bool setShiftButton(const QString &id);
    // Every button back to itself on both layers, and no shift button, as
    // one undo step ("Restore to default" on the Mapping page).
    Q_INVOKABLE void resetMapping();
    // `key` is innerDeadzone, outerDeadzone, invertY, or curve.
    Q_INVOKABLE bool setStick(const QString &side, const QString &key, const QVariant &value);
    // [[x, y], ...] in curve space; also switches the curve to custom.
    Q_INVOKABLE bool setCurvePoints(const QString &side, const QVariantList &points);
    // `key` is innerDeadzone or outerDeadzone.
    Q_INVOKABLE bool setTrigger(const QString &side, const QString &key, const QVariant &value);
    // swapSticks, swapTriggers, vibration, vibrationIntensity, ledBrightness.
    Q_INVOKABLE bool setOption(const QString &key, const QVariant &value);
    // Ends a run of slider or drag edits, so the next edit is its own undo step.
    Q_INVOKABLE void commitEdit();

    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE bool save();
    Q_INVOKABLE void revert();
    // Drops the edits without an undo step and tells the daemon at once, so
    // the controller is back on the saved profile before the app quits.
    Q_INVOKABLE void discardEdits();

    // Profile files. The QML asks before any of these drops unsaved edits.
    Q_INVOKABLE bool switchProfile(const QString &file);
    Q_INVOKABLE QString createProfile(const QString &displayName);
    Q_INVOKABLE QString duplicateProfile(const QString &file, const QString &displayName);
    Q_INVOKABLE QString renameProfile(const QString &file, const QString &displayName);
    Q_INVOKABLE bool deleteProfile(const QString &file);
    Q_INVOKABLE void importProfile();
    Q_INVOKABLE void exportProfile(const QString &file);
    Q_INVOKABLE QString fileNameFor(const QString &displayName, const QString &except = {}) const;

    Q_INVOKABLE void testRumble();
    Q_INVOKABLE void startService();
    Q_INVOKABLE void dismissProblem();

    // "key:KEY_*" for a key press, or "" when the key has no target name.
    // The scan code wins when the platform gives one (evdev code + 8 on xkb).
    Q_INVOKABLE QString keyTarget(int qtKey, int nativeScanCode) const;
    Q_INVOKABLE QString keyLabel(const QString &keyName) const;

    // The shaped response, for the graphs. Inputs and outputs are 0..1
    // magnitudes (sticks) or travel (triggers).
    Q_INVOKABLE QVariantList stickResponse(const QString &side, int samples) const;
    Q_INVOKABLE double stickOutput(const QString &side, double x, double y) const;
    Q_INVOKABLE double triggerOutput(const QString &side, double value) const;

    static QString curveName(Curve curve);
    static bool parseCurve(const QString &name, Curve *curve);
    static QString slug(const QString &displayName);

signals:
    void daemonChanged();
    void startingServiceChanged();
    void inputChanged();
    void profilesChanged();
    void profileChanged();
    void problemChanged();
    // A short message that something worked, shown for a moment.
    void notice(const QString &text);

private:
    void init();
    bool edit(const QString &mergeKey, const std::function<void(Profile &)> &change);
    void changed();
    void sendPreview();
    void refreshProfiles();
    bool loadCurrent(const QString &file);
    void onDaemonState();
    void onImport(const QUrl &url);
    void onExport(const QUrl &url);
    void setProblem(const QString &text);
    StickSettings *stick(Profile &profile, const QString &side);
    const StickSettings *stick(const QString &side) const;
    TriggerSettings *trigger(Profile &profile, const QString &side);
    const TriggerSettings *trigger(const QString &side) const;

    ProfileStore m_store;
    DaemonClient *m_daemon = nullptr;
    FilePicker *m_picker = nullptr;

    QString m_current;
    Profile m_saved, m_profile;
    QList<Profile> m_undo, m_redo;
    QString m_mergeKey;
    QTimer m_mergeTimer, m_previewTimer;

    QVariantList m_profiles;
    QVariantMap m_input;
    QString m_problem;
    QString m_exportFile;
    bool m_startingService = false;
};
