import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Labels.js" as Labels

// The screen behind the back arrow, like the main screen of Xbox
// Accessories: the controller, and its profiles. Open one, make, copy,
// rename, delete, import, and export. Main.qml owns the dialogs, so it can
// ask about unsaved edits first.
Item {
    id: page

    property string highlighted: backend.activeProfile
    readonly property var entry: {
        for (const p of backend.profiles)
            if (p.file === highlighted)
                return p
        return backend.profiles.length > 0 ? backend.profiles[0] : null
    }

    signal activateRequested(string file)
    signal backRequested()
    signal newRequested()
    signal duplicateRequested(string file, string name)
    signal renameRequested(string file, string name)
    signal deleteRequested(string file, string name)

    function focusList() { list.forceActiveFocus() }

    // A short window puts the buttons in two columns, so they fit.
    readonly property bool compact: height < 600

    Material.roundedScale: Math.min(6, theme.radius)

    PageScroll {
        anchors.fill: parent
        anchors.topMargin: 4
        anchors.bottomMargin: 16
        maxContentWidth: 880

        // The controller.
        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: 8
            spacing: 20

            ControllerArt {
                // A short window keeps more room for the list.
                Layout.preferredWidth: page.compact ? 110 : 180
                Layout.preferredHeight: Layout.preferredWidth * 0.72
                view: "front"
                opacity: backend.connected ? 1 : 0.45
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Label {
                    Layout.fillWidth: true
                    text: backend.connected ? (backend.deviceName !== "" ? backend.deviceName : qsTr("Xbox Elite Series 2"))
                                            : qsTr("No controller connected")
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    color: theme.text
                    elide: Text.ElideRight
                }
                RowLayout {
                    spacing: 8
                    Rectangle {
                        Layout.preferredWidth: 8
                        Layout.preferredHeight: 8
                        radius: 4
                        color: !backend.serviceAvailable ? theme.danger
                             : !backend.connected ? theme.faint
                             : backend.grabbed ? theme.good : theme.warning
                    }
                    Label {
                        text: !backend.serviceAvailable ? qsTr("Service not running")
                            : !backend.connected ? qsTr("Waiting for the controller")
                            : backend.grabbed ? qsTr("Connected, remapping")
                            : qsTr("Connected, not remapped")
                        color: theme.dim
                    }
                }
                Label {
                    visible: backend.connected
                    text: backend.charging ? qsTr("Battery %1, charging").arg(Labels.battery(backend.battery))
                                           : qsTr("Battery %1").arg(Labels.battery(backend.battery))
                    color: theme.dim
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.surface
                border.color: theme.line
                radius: theme.radius

                ListView {
                    id: list
                    anchors.fill: parent
                    anchors.margins: 6
                    clip: true
                    focus: true
                    keyNavigationEnabled: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: backend.profiles
                    currentIndex: {
                        for (let i = 0; i < backend.profiles.length; ++i)
                            if (backend.profiles[i].file === page.highlighted)
                                return i
                        return 0
                    }
                    onCurrentIndexChanged: {
                        const p = backend.profiles[currentIndex]
                        if (p && p.file !== page.highlighted)
                            page.highlighted = p.file
                    }
                    ScrollBar.vertical: ScrollBar {}

                    Keys.onEscapePressed: page.backRequested()
                    Keys.onDeletePressed: if (page.entry) page.deleteRequested(page.entry.file, page.entry.name)
                    Keys.onPressed: event => {
                        if (event.key === Qt.Key_F2 && page.entry) {
                            page.renameRequested(page.entry.file, page.entry.name)
                            event.accepted = true
                        }
                    }

                    delegate: ItemDelegate {
                        id: row
                        required property var modelData
                        required property int index
                        width: ListView.view.width
                        height: 54
                        highlighted: modelData.file === page.highlighted
                        onClicked: {
                            page.highlighted = modelData.file
                            list.forceActiveFocus()
                        }
                        onDoubleClicked: page.activateRequested(modelData.file)
                        // The row would take Enter as a click, which only
                        // highlights it.
                        Keys.onReturnPressed: page.activateRequested(modelData.file)
                        Keys.onEnterPressed: page.activateRequested(modelData.file)
                        background: Rectangle {
                            radius: Math.min(6, theme.radius)
                            color: row.highlighted ? Qt.rgba(Material.accentColor.r, Material.accentColor.g, Material.accentColor.b, 0.16)
                                 : row.hovered ? theme.raised : "transparent"
                        }
                        contentItem: RowLayout {
                            spacing: 10
                            Rectangle {
                                Layout.preferredWidth: 8
                                Layout.preferredHeight: 8
                                radius: 4
                                color: row.modelData.active ? theme.accent : "transparent"
                                border.color: row.modelData.active ? theme.accent : theme.lineStrong
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    Layout.fillWidth: true
                                    text: row.modelData.name
                                    color: theme.text
                                    font.weight: row.modelData.active ? Font.DemiBold : Font.Normal
                                    elide: Text.ElideRight
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: row.modelData.file + ".json"
                                    color: theme.faint
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                            }
                            Label {
                                visible: row.modelData.active
                                Layout.fillWidth: true
                                Layout.maximumWidth: implicitWidth
                                Layout.minimumWidth: Math.min(implicitWidth, 48)
                                elide: Text.ElideRight
                                text: backend.dirty ? qsTr("Active, unsaved") : qsTr("Active")
                                color: theme.accent
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                            }
                        }
                    }
                }
            }

            PanelCard {
                // A narrow page gives the list more room.
                Layout.preferredWidth: page.width < 600 ? Math.round(Math.max(200, page.width * 0.46)) : page.compact ? 340 : 260
                Layout.fillHeight: true
                title: page.entry ? page.entry.name : ""
                subtitle: page.entry ? (page.entry.active ? qsTr("This profile is active. Edits apply to it.") : qsTr("Not active.")) : ""

                GridLayout {
                    Layout.fillWidth: true
                    columns: page.compact ? 2 : 1
                    columnSpacing: 8
                    rowSpacing: 0

                    AppButton {
                        Layout.fillWidth: true
                        Layout.columnSpan: parent.columns
                        text: qsTr("Activate")
                        highlighted: true
                        enabled: !!page.entry && !page.entry.active
                        onClicked: page.activateRequested(page.entry.file)
                    }
                    AppButton {
                        Layout.fillWidth: true
                        text: qsTr("New profile…")
                        onClicked: page.newRequested()
                    }
                    AppButton {
                        Layout.fillWidth: true
                        text: qsTr("Duplicate…")
                        enabled: !!page.entry
                        onClicked: page.duplicateRequested(page.entry.file, page.entry.name)
                    }
                    AppButton {
                        Layout.fillWidth: true
                        text: qsTr("Rename…")
                        enabled: !!page.entry
                        onClicked: page.renameRequested(page.entry.file, page.entry.name)
                    }
                    AppButton {
                        Layout.fillWidth: true
                        text: qsTr("Delete…")
                        enabled: !!page.entry && backend.profiles.length > 1
                        Material.foreground: theme.danger
                        onClicked: page.deleteRequested(page.entry.file, page.entry.name)
                    }

                    Rectangle { Layout.fillWidth: true; Layout.columnSpan: parent.columns; Layout.topMargin: 8; Layout.bottomMargin: 8; Layout.preferredHeight: 1; color: theme.line }

                    AppButton {
                        Layout.fillWidth: true
                        text: qsTr("Import…")
                        onClicked: backend.importProfile()
                    }
                    AppButton {
                        Layout.fillWidth: true
                        text: qsTr("Export…")
                        enabled: !!page.entry
                        onClicked: backend.exportProfile(page.entry.file)
                    }
                }

                Item { Layout.fillHeight: true }

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Profiles are in %1").arg(backend.profileDirectory)
                    color: theme.faint
                    font.pixelSize: 11
                    wrapMode: Text.WrapAnywhere
                }
            }
        }
    }
}
