import QtQuick
import QtQuick.Controls

// Click it (or press Enter or Space on it), then press the key a button
// should send. While it waits it takes every key, the app's shortcuts too,
// so Q or Esc can be a target.
Rectangle {
    id: root

    property string target          // "key:KEY_*" or ""
    property bool armed: false
    property string failure: ""

    signal captured(string target)

    function arm() {
        failure = ""
        armed = true
        forceActiveFocus()
    }

    implicitWidth: 220
    implicitHeight: 48
    radius: Math.min(6, theme.radius)
    color: theme.raised
    border.color: armed || activeFocus ? theme.accent : theme.lineStrong
    border.width: armed ? 2 : 1
    activeFocusOnTab: true

    onActiveFocusChanged: if (!activeFocus) armed = false

    Text {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        color: root.armed ? theme.accent : root.failure !== "" ? theme.warning : theme.text
        font.pixelSize: 14
        text: root.armed ? qsTr("Press a key…")
            : root.failure !== "" ? root.failure
            : root.target !== "" ? backend.keyLabel(root.target)
            : qsTr("Click, then press a key")
    }

    TapHandler { onTapped: root.arm() }
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    Keys.onShortcutOverride: event => { if (root.armed) event.accepted = true }
    Keys.onPressed: event => {
        if (!root.armed) {
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                root.arm()
                event.accepted = true
            }
            return
        }
        event.accepted = true
        const target = backend.keyTarget(event.key, event.nativeScanCode)
        root.armed = false
        if (target === "")
            root.failure = qsTr("That key cannot be sent. Pick one from the list.")
        else
            root.captured(target)
    }
}
