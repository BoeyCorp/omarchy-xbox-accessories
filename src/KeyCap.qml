import QtQuick

// A keyboard key, for the shortcut overlay and hints.
Rectangle {
    property alias text: label.text

    implicitWidth: Math.max(24, label.implicitWidth + 14)
    implicitHeight: 24
    radius: Math.min(4, theme.radius)
    color: theme.raised
    border.color: theme.lineStrong

    Text {
        id: label
        anchors.centerIn: parent
        color: theme.text
        font.pixelSize: 12
        font.family: "monospace"
    }
}
