import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Every shortcut, toggled with ?.
Popup {
    id: root

    anchors.centerIn: Overlay.overlay
    width: Math.min(560, Overlay.overlay ? Overlay.overlay.width - 48 : 560)
    // A short window scrolls the list.
    height: Math.min(implicitHeight, Overlay.overlay ? Overlay.overlay.height - 48 : implicitHeight)
    padding: 24
    modal: false
    dim: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    Overlay.modeless: Rectangle { color: Qt.rgba(0, 0, 0, 0.6) }
    Material.roundedScale: theme.radius

    background: Rectangle {
        color: theme.raised
        border.color: theme.lineStrong
        radius: theme.radius
    }

    readonly property var shortcuts: [
        { keys: ["?"], text: qsTr("Show or hide this list") },
        { keys: ["1", "–", "6"], text: qsTr("Go to Mapping, Left stick, Right stick, Triggers, Vibration, or Brightness") },
        { keys: ["Ctrl", "P"], text: qsTr("Show the profiles, or go back to the profile") },
        { keys: ["Ctrl", "S"], text: qsTr("Save the profile") },
        { keys: ["Ctrl", "Z"], text: qsTr("Undo") },
        { keys: ["Ctrl", "Shift", "Z"], text: qsTr("Redo") },
        { keys: ["Ctrl", "R"], text: qsTr("Revert to the saved profile") },
        { keys: ["T"], text: qsTr("Test vibration") },
        { keys: ["Ctrl", "N"], text: qsTr("New profile") },
        { keys: ["Ctrl", "I"], text: qsTr("Import a profile") },
        { keys: ["Ctrl", "E"], text: qsTr("Export the active profile") },
        { keys: ["←", "→", "↑", "↓"], text: qsTr("Move between the buttons (Mapping)") },
        { keys: ["↑", "↓"], text: qsTr("Move through a list") },
        { keys: ["Enter"], text: qsTr("Map the button (Mapping), open the profile (Profiles), or wait for a key (key field)") },
        { keys: ["F2"], text: qsTr("Rename the profile (Profiles)") },
        { keys: ["Delete"], text: qsTr("Delete the profile (Profiles), or the selected curve point") },
        { keys: ["Esc"], text: qsTr("Close the mapping panel, a dialog, or this list") },
        { keys: ["Q"], text: qsTr("Quit, after it asks about unsaved changes") }
    ]

    // A popup is not inside the window's mirrored content, so it mirrors
    // itself for right-to-left languages.
    ColumnLayout {
        anchors.fill: parent
        spacing: 14
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Keyboard shortcuts")
            font.pixelSize: 17
            font.weight: Font.DemiBold
            color: theme.text
        }

        ScrollView {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: grid.implicitHeight
            contentWidth: availableWidth
            clip: true

            GridLayout {
                id: grid
                width: scroll.availableWidth
                columns: 2
                columnSpacing: 18
                rowSpacing: 8

                Repeater {
                    model: root.shortcuts
                    delegate: Item {
                        id: entry
                        required property var modelData
                        required property int index
                        Layout.row: index
                        Layout.column: 0
                        implicitWidth: keysRow.implicitWidth
                        implicitHeight: keysRow.implicitHeight
                        // A key combination reads left to right in every language.
                        Row {
                            id: keysRow
                            LayoutMirroring.enabled: false
                            spacing: 4
                            Repeater {
                                model: entry.modelData.keys
                                delegate: KeyCap { required property string modelData; text: modelData }
                            }
                        }
                    }
                }
                Repeater {
                    model: root.shortcuts
                    delegate: Label {
                        required property var modelData
                        required property int index
                        Layout.row: index
                        Layout.column: 1
                        Layout.fillWidth: true
                        text: modelData.text
                        color: theme.dim
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
