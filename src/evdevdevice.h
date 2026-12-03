#pragma once

#include <QHash>
#include <QList>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QSocketNotifier>
#include <QString>
#include <functional>
#include <linux/input.h>

struct udev;
struct udev_monitor;
struct udev_device;

// What udev knows about one /dev/input/event* node, read without opening it.
struct EvdevInfo {
    QString devnode;        // /dev/input/event264
    QString syspath;        // the event device in /sys
    QString parentSyspath;  // the gip device that owns it, for battery and LED; "" for virtual devices
    QString name, phys;
    quint16 bus = 0, vendor = 0, product = 0;
};

// The raw state of the physical controller, kept up to date from its events.
struct ControllerState {
    struct Range {
        int min = 0, max = 0;
    };
    QSet<int> keys;            // pressed EV_KEY codes
    QHash<int, int> abs;       // EV_ABS code -> value
    QHash<int, Range> ranges;  // EV_ABS code -> range from EVIOCGABS

    // Control ids from controls.h to values for the InputState signal: buttons
    // and d-pad directions 0/1, sticks -32768..32767, triggers 0..1023.
    QMap<QString, int> toMap() const;
};

// One opened evdev node of the controller. It reads every event in the socket
// notifier callback and hands it on at once, so nothing waits on a timer.
// After SYN_DROPPED it drops the rest of the frame, reads the true state with
// EVIOCGKEY/EVIOCGABS, and hands on the differences, so callers never see a
// gap.
class EvdevDevice : public QObject {
    Q_OBJECT

public:
    explicit EvdevDevice(QObject *parent = nullptr);
    ~EvdevDevice() override;

    // Xbox Elite Series 2 on xone: 045e:0b00, bus 0x0006 or 0x0003, phys
    // starting with physPrefix ("gip"; tests pass their own). The daemon's own
    // virtual devices never match.
    static bool isSupported(const EvdevInfo &info, const QString &physPrefix = "gip");
    static QString productName(quint16 product);

    bool open(const QString &devnode, QString *error = nullptr);
    void close();
    bool isOpen() const { return m_fd >= 0; }
    QString devnode() const { return m_devnode; }

    bool grab(QString *error = nullptr);
    void ungrab();
    bool isGrabbed() const { return m_grabbed; }

    const ControllerState &state() const { return m_state; }
    QList<int> absCodes() const { return m_absCodes; }

    // Force feedback on the physical pad. upload() sets effect.id; pass -1 as
    // the id for a new effect.
    bool uploadEffect(ff_effect *effect, QString *error = nullptr);
    void eraseEffect(int id);
    void playEffect(int id, int count);

    // Called for every event, SYN_REPORT included, in the notifier callback.
    std::function<void(const input_event &)> onEvent;

signals:
    // The node is gone (read failed with ENODEV). Close it from a queued slot.
    void lost();

private:
    void readEvents();
    void handle(const input_event &event);
    void resync();
    void emitEvent(quint16 type, quint16 code, qint32 value);

    int m_fd = -1;
    QString m_devnode;
    QSocketNotifier *m_notifier = nullptr;
    bool m_grabbed = false;
    bool m_dropped = false;
    QList<int> m_keyCodes, m_absCodes;
    ControllerState m_state;
};

// Finds input event devices with udev and reports hotplug. Only devices udev
// has finished with are reported, so their permissions are already set.
class DeviceMonitor : public QObject {
    Q_OBJECT

public:
    explicit DeviceMonitor(QObject *parent = nullptr);
    ~DeviceMonitor() override;

    bool start(QString *error = nullptr);
    QList<EvdevInfo> devices() const;

signals:
    void added(const EvdevInfo &info);
    void removed(const QString &devnode);

private:
    void receive();
    static EvdevInfo info(udev_device *device);

    udev *m_udev = nullptr;
    udev_monitor *m_monitor = nullptr;
    QSocketNotifier *m_notifier = nullptr;
};
