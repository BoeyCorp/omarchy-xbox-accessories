import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Labels.js" as Labels

// The top of the window, as in Xbox Accessories: a back arrow and the
// profile's name as the title. On the other side, the controller's state,
// its battery, and Save.
Item {
    id: root

    property string title
    property string backToolTip

    signal backRequested()
    signal helpRequested()

    // In a narrow window the state, battery, and unsaved notes drop their
    // words and keep their marks; the full words are in the tooltips. The
    // widths used here do not change when the words hide, so this does not
    // loop.
    readonly property real fullWidth: 48 + 220 + stateText.implicitWidth + batteryText.implicitWidth + unsavedText.implicitWidth
                                      + revertButton.implicitWidth + saveButton.implicitWidth + helpButton.implicitWidth
                                      + 30 + 24 + 8 + 9 * 14
    readonly property bool compact: width < fullWidth

    implicitHeight: 64
    Material.roundedScale: Math.min(6, theme.radius)

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 12
        spacing: root.compact ? 8 : 14

        ToolButton {
            id: backButton
            Layout.alignment: Qt.AlignVCenter
            // The arrow points to where "back" is in the reading direction.
            text: root.LayoutMirroring.enabled ? "→" : "←"
            font.pixelSize: 20
            onClicked: root.backRequested()
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: root.backToolTip
            Accessible.name: root.backToolTip
        }

        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 80
            text: root.title
            horizontalAlignment: Text.AlignLeft
            font.pixelSize: 26
            font.weight: Font.DemiBold
            color: theme.text
            elide: Text.ElideRight
        }

        // The controller: a dot for its state, and its battery.
        RowLayout {
            spacing: 6
            ToolTip.visible: stateHover.hovered && root.compact
            ToolTip.text: stateText.text
            HoverHandler { id: stateHover }
            Rectangle {
                Layout.preferredWidth: 8
                Layout.preferredHeight: 8
                radius: 4
                color: !backend.serviceAvailable ? theme.danger
                     : !backend.connected ? theme.faint
                     : backend.grabbed ? theme.good : theme.warning
            }
            Label {
                id: stateText
                visible: !root.compact
                text: !backend.serviceAvailable ? qsTr("Service not running")
                    : !backend.connected ? qsTr("Waiting for the controller")
                    : backend.grabbed ? qsTr("Connected, remapping")
                    : qsTr("Connected, not remapped")
                color: theme.dim
                font.pixelSize: 13
            }
        }

        RowLayout {
            visible: backend.connected
            spacing: 8
            ToolTip.visible: batteryHover.hovered
            ToolTip.text: backend.charging ? qsTr("Battery %1, charging").arg(Labels.battery(backend.battery))
                                           : qsTr("Battery %1").arg(Labels.battery(backend.battery))
            HoverHandler { id: batteryHover }

            // A small cell that fills with the level.
            Item {
                id: battery
                Layout.preferredWidth: 30
                Layout.preferredHeight: 14
                LayoutMirroring.enabled: false
                readonly property real level: Labels.batteryFraction(backend.battery)
                readonly property color levelColor: level <= 0.25 && !backend.charging ? theme.danger : backend.charging ? theme.accent : theme.text
                Rectangle {
                    id: cell
                    width: 27
                    height: 14
                    radius: 3
                    color: "transparent"
                    border.color: theme.dim
                    border.width: 1.5
                    Rectangle {
                        x: 2.5; y: 2.5
                        width: (cell.width - 5) * battery.level
                        height: cell.height - 5
                        radius: 1.5
                        color: battery.levelColor
                    }
                }
                Rectangle { x: 27.5; y: 4.5; width: 2.5; height: 5; radius: 1; color: theme.dim }
            }
            Label {
                id: batteryText
                visible: !root.compact
                text: backend.charging ? qsTr("%1, charging").arg(Labels.battery(backend.battery)) : Labels.battery(backend.battery)
                color: theme.dim
                font.pixelSize: 13
            }
        }

        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 24; color: theme.line }

        RowLayout {
            spacing: 6
            opacity: backend.dirty ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 120 } }
            ToolTip.visible: root.compact && unsavedHover.hovered
            ToolTip.text: unsavedText.text
            HoverHandler { id: unsavedHover }
            Rectangle { Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 4; color: theme.accent }
            Label { id: unsavedText; visible: !root.compact; text: qsTr("Unsaved"); color: theme.accent; font.pixelSize: 13 }
        }

        AppButton {
            id: revertButton
            text: qsTr("Revert")
            flat: true
            enabled: backend.dirty
            onClicked: backend.revert()
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Go back to the saved profile (Ctrl+R). Undo brings the edits back.")
        }
        AppButton {
            id: saveButton
            text: qsTr("Save")
            highlighted: true
            enabled: backend.dirty
            onClicked: backend.save()
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Save the profile (Ctrl+S)")
        }
        ToolButton {
            id: helpButton
            text: "?"
            font.pixelSize: 16
            onClicked: root.helpRequested()
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Keyboard shortcuts (?)")
        }
    }
}
