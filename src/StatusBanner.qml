import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A problem or state the user must see, across the top of the window.
Rectangle {
    id: root

    property string tone: "error"      // error, warning, or info
    property string title
    property string text
    property string command            // shown as copyable text
    property string actionText
    property bool actionBusy: false
    property bool dismissible: false

    signal action()
    signal dismissed()

    readonly property color toneColor: tone === "error" ? theme.danger : tone === "warning" ? theme.warning : theme.accent

    Material.roundedScale: Math.min(4, theme.radius)
    radius: theme.radius
    color: Qt.tint(theme.surface, Qt.rgba(toneColor.r, toneColor.g, toneColor.b, 0.08))
    border.color: Qt.rgba(toneColor.r, toneColor.g, toneColor.b, 0.45)
    implicitHeight: row.implicitHeight + 20

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 10
        anchors.topMargin: 10
        anchors.bottomMargin: 10
        spacing: 12

        Rectangle {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 2
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
            radius: 9
            color: root.toneColor
            Text {
                anchors.centerIn: parent
                text: root.tone === "info" ? "i" : "!"
                color: theme.window
                font.pixelSize: 12
                font.bold: true
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3
            Label {
                visible: root.title !== ""
                Layout.fillWidth: true
                text: root.title
                font.weight: Font.DemiBold
                color: theme.text
                wrapMode: Text.WordWrap
            }
            Label {
                visible: root.text !== ""
                Layout.fillWidth: true
                text: root.text
                color: theme.dim
                wrapMode: Text.WordWrap
            }
            TextEdit {
                visible: root.command !== ""
                Layout.fillWidth: true
                text: root.command
                readOnly: true
                selectByMouse: true
                color: theme.text
                selectionColor: theme.accent
                selectedTextColor: theme.accentForeground
                font.family: "monospace"
                font.pixelSize: 12
                wrapMode: TextEdit.WrapAnywhere
            }
        }

        AppButton {
            visible: root.actionText !== ""
            Layout.alignment: Qt.AlignVCenter
            text: root.actionText
            enabled: !root.actionBusy
            highlighted: true
            onClicked: root.action()
        }
        ToolButton {
            visible: root.dismissible
            Layout.alignment: Qt.AlignTop
            text: "✕"
            onClicked: root.dismissed()
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Dismiss")
        }
    }
}
