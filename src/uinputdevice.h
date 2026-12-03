#pragma once

#include <QList>
#include <QObject>
#include <QSocketNotifier>
#include <QString>
#include <functional>
#include <linux/input.h>

#include "remapper.h"

// One virtual input device made through /dev/uinput: the controller games see,
// the keyboard that paddles can type on, or, in the tests, a fake physical pad.
class UinputDevice : public QObject {
    Q_OBJECT

public:
    // Every device the daemon makes carries these, so it never reads its own.
    static constexpr char namePrefix[] = "Xbox Accessories Virtual";
    static constexpr char physPrefix[] = "omarchy-xbox-accessories/";

    struct Axis {
        int code, min, max, fuzz = 0, flat = 0;
    };
    struct Spec {
        QString name, phys;
        quint16 bus = BUS_USB, vendor = 0, product = 0, version = 0;
        QList<int> keys;
        QList<Axis> axes;
        bool rumble = false;   // FF_RUMBLE, with uploads answered through the callbacks below
    };

    // An Xbox One S pad (045e:02ea), so SDL and Steam give it the standard
    // Xbox layout, and a keyboard with every key a profile can send.
    static Spec gamepadSpec();
    static Spec keyboardSpec();

    explicit UinputDevice(const Spec &spec, QObject *parent = nullptr);
    ~UinputDevice() override;

    bool create(const QString &path = "/dev/uinput", QString *error = nullptr);
    void destroy();
    bool isCreated() const { return m_fd >= 0; }
    const Spec &spec() const { return m_spec; }

    // Writes the events and a SYN_REPORT in one write.
    void send(const QList<InputEvent> &events);

    // /dev/input/eventN of the new device, for tests and logs.
    QString eventNode() const;

    // Force feedback requests from games. The kernel holds the game's call
    // until the answer, so they are answered in the notifier callback.
    // onUpload returns 0 or a negative errno.
    std::function<int(const ff_effect &effect)> onUpload;
    std::function<void(int id)> onErase;
    std::function<void(int id, int count)> onPlay;

private:
    void readRequests();

    Spec m_spec;
    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
};
