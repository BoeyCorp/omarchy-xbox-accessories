import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Labels.js" as Labels

// Omarchy two-pane sidebar: live controller status at the top, profiles list
// in the middle with quick actions, and keyboard hints at the bottom.
Rectangle {
    id: root

    signal activateRequested(string file)
    signal newRequested()
    signal duplicateRequested(string file, string name)
    signal renameRequested(string file, string name)
    signal deleteRequested(string file, string name)
    signal helpRequested()

    readonly property var currentEntry: {
        for (const p of backend.profiles)
            if (p.file === backend.currentProfile)
                return p
        return backend.profiles.length > 0 ? backend.profiles[0] : null
    }

    function focusList() { list.forceActiveFocus() }

    color: theme.surface
    Material.roundedScale: Math.min(4, theme.radius)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Controller status card.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: 14
            Layout.bottomMargin: 12
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: backend.connected
                          ? (backend.deviceName !== "" ? backend.deviceName : qsTr("Elite Series 2"))
                          : qsTr("Elite Series 2")
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: theme.text
                    elide: Text.ElideRight
                }

                Rectangle {
                    Layout.preferredWidth: 8
                    Layout.preferredHeight: 8
                    radius: 4
                    color: !backend.serviceAvailable ? theme.danger
                         : !backend.connected ? theme.faint
                         : backend.grabbed ? theme.good : theme.warning
                    ToolTip.visible: dotHover.hovered
                    ToolTip.text: !backend.serviceAvailable ? qsTr("Service not running")
                                : !backend.connected ? qsTr("Waiting for the controller")
                                : backend.grabbed ? qsTr("Connected, remapping")
                                : qsTr("Connected, not remapped")
                    HoverHandler { id: dotHover }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: !backend.serviceAvailable ? qsTr("Service stopped")
                        : !backend.connected ? qsTr("Disconnected")
                        : backend.grabbed ? qsTr("Connected")
                        : qsTr("Not remapped")
                    font.pixelSize: 11
                    color: theme.faint
                    elide: Text.ElideRight
                }

                // Compact battery indicator when connected.
                RowLayout {
                    visible: backend.connected
                    spacing: 5
                    ToolTip.visible: batHover.hovered
                    ToolTip.text: backend.charging
                        ? qsTr("Battery %1, charging").arg(Labels.battery(backend.battery))
                        : qsTr("Battery %1").arg(Labels.battery(backend.battery))
                    HoverHandler { id: batHover }

                    Item {
                        id: batIcon
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 11
                        LayoutMirroring.enabled: false
                        readonly property real level: Labels.batteryFraction(backend.battery)
                        readonly property color levelColor: level <= 0.25 && !backend.charging ? theme.danger
                                                          : backend.charging ? theme.accent : theme.text
                        Rectangle {
                            id: cell
                            width: 21
                            height: 11
                            radius: Math.min(2, theme.radius)
                            color: "transparent"
                            border.color: theme.faint
                            border.width: 1
                            Rectangle {
                                x: 2; y: 2
                                width: Math.max(0, (cell.width - 4) * batIcon.level)
                                height: cell.height - 4
                                color: batIcon.levelColor
                            }
                        }
                        Rectangle { x: 22; y: 3; width: 2; height: 5; color: theme.faint }
                    }
                    Label {
                        text: Labels.battery(backend.battery)
                        font.pixelSize: 11
                        color: theme.dim
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.line }

        // Profiles section header.
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 14
            Layout.rightMargin: 8
            Layout.topMargin: 10
            Layout.bottomMargin: 4
            spacing: 4

            Label {
                Layout.fillWidth: true
                text: qsTr("PROFILES")
                font.pixelSize: 10
                font.weight: Font.DemiBold
                font.letterSpacing: 1.0
                color: theme.faint
            }

            ToolButton {
                implicitWidth: 26
                implicitHeight: 26
                padding: 0
                text: "+"
                font.pixelSize: 16
                onClicked: root.newRequested()
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: qsTr("New profile (Ctrl+N)")
            }

            ToolButton {
                id: menuBtn
                implicitWidth: 26
                implicitHeight: 26
                padding: 0
                text: "⋯"
                font.pixelSize: 14
                onClicked: profileMenu.open()
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: qsTr("Profile actions")

                Menu {
                    id: profileMenu
                    y: menuBtn.height
                    Material.roundedScale: theme.radius
                    background: Rectangle {
                        color: theme.raised
                        border.color: theme.lineStrong
                        radius: theme.radius
                    }
                    MenuItem {
                        text: qsTr("Rename… (F2)")
                        enabled: !!root.currentEntry
                        onTriggered: if (root.currentEntry) root.renameRequested(root.currentEntry.file, root.currentEntry.name)
                    }
                    MenuItem {
                        text: qsTr("Duplicate…")
                        enabled: !!root.currentEntry
                        onTriggered: if (root.currentEntry) root.duplicateRequested(root.currentEntry.file, root.currentEntry.name)
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: qsTr("Import… (Ctrl+I)")
                        onTriggered: backend.importProfile()
                    }
                    MenuItem {
                        text: qsTr("Export… (Ctrl+E)")
                        enabled: !!root.currentEntry
                        onTriggered: if (root.currentEntry) backend.exportProfile(root.currentEntry.file)
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: qsTr("Delete…")
                        enabled: !!root.currentEntry && backend.profiles.length > 1
                        onTriggered: if (root.currentEntry) root.deleteRequested(root.currentEntry.file, root.currentEntry.name)
                    }
                }
            }
        }

        // Profiles list.
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 6
            Layout.rightMargin: 6
            Layout.bottomMargin: 6
            clip: true
            spacing: 2
            keyNavigationEnabled: true
            boundsBehavior: Flickable.StopAtBounds
            model: backend.profiles
            currentIndex: {
                for (let i = 0; i < backend.profiles.length; ++i)
                    if (backend.profiles[i].file === backend.currentProfile)
                        return i
                return 0
            }
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            Keys.onReturnPressed: if (currentIndex >= 0 && currentIndex < backend.profiles.length) root.activateRequested(backend.profiles[currentIndex].file)
            Keys.onEnterPressed: if (currentIndex >= 0 && currentIndex < backend.profiles.length) root.activateRequested(backend.profiles[currentIndex].file)
            Keys.onPressed: event => {
                if (event.key === Qt.Key_F2 && root.currentEntry) {
                    root.renameRequested(root.currentEntry.file, root.currentEntry.name)
                    event.accepted = true
                } else if (event.key === Qt.Key_Delete && root.currentEntry && backend.profiles.length > 1) {
                    root.deleteRequested(root.currentEntry.file, root.currentEntry.name)
                    event.accepted = true
                }
            }

            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                readonly property bool isCurrent: modelData.file === backend.currentProfile
                readonly property bool isLive: modelData.file === backend.activeProfile

                width: ListView.view.width
                height: 38
                radius: Math.min(4, theme.radius)
                color: isCurrent ? theme.raised : hover.hovered ? Qt.alpha(theme.raised, 0.55) : "transparent"

                // Crisp left accent bar on the active profile.
                Rectangle {
                    visible: row.isCurrent
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 2
                    color: theme.accent
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 6

                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        font.pixelSize: 13
                        font.weight: row.isCurrent ? Font.DemiBold : Font.Normal
                        color: row.isCurrent ? theme.text : theme.dim
                        elide: Text.ElideRight
                    }

                    Label {
                        visible: row.isLive
                        text: qsTr("LIVE")
                        font.pixelSize: 9
                        font.weight: Font.DemiBold
                        font.letterSpacing: 0.6
                        color: theme.accent
                    }
                }

                HoverHandler { id: hover }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.activateRequested(row.modelData.file)
                }
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.line }

        // Keyboard hints footer.
        Flow {
            Layout.fillWidth: true
            Layout.margins: 10
            spacing: 8

            Row {
                spacing: 4
                KeyCap { text: "?" }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Keys")
                    font.pixelSize: 11
                    color: theme.faint
                }
                TapHandler { onTapped: root.helpRequested() }
            }
            Row {
                spacing: 4
                KeyCap { text: "T" }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Rumble")
                    font.pixelSize: 11
                    color: theme.faint
                }
                TapHandler { onTapped: backend.testRumble() }
            }
            Row {
                spacing: 4
                KeyCap { text: "Q" }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Quit")
                    font.pixelSize: 11
                    color: theme.faint
                }
            }
        }
    }

    // 1px vertical hairline separating sidebar from the main workspace.
    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: theme.line
    }
}
