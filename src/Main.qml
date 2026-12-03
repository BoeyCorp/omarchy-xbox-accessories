import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1180
    height: 760
    minimumWidth: 820
    minimumHeight: 540
    visible: true
    title: backend.dirty ? qsTr("Xbox Accessories – %1 (unsaved)").arg(backend.profile.name)
                         : qsTr("Xbox Accessories – %1").arg(backend.profile.name)
    color: theme.window

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.window
    Material.foreground: theme.text
    Material.roundedScale: theme.radius

    property string buttonLayer: "main"
    property int currentTab: 0
    property bool quitting: false

    // Disable single-key shortcuts while a modal dialog or text field has focus.
    readonly property bool typing: names.opened || ask.opened || help.opened

    readonly property bool serviceBanner: !backend.serviceAvailable
    readonly property bool errorBanner: backend.serviceAvailable && backend.connected && backend.daemonError !== ""
    readonly property bool grabBanner: backend.serviceAvailable && backend.connected && !backend.grabbed && backend.daemonError === ""
    readonly property bool problemBanner: backend.problem !== ""

    readonly property var pageNames: [
        qsTr("Mapping"),
        qsTr("Left stick"),
        qsTr("Right stick"),
        qsTr("Triggers"),
        qsTr("Vibration"),
        qsTr("Brightness")
    ]

    function showPage(index) {
        currentTab = index
        if (index === 0)
            Qt.callLater(mappingPage.focusTiles)
    }

    // Runs `action` now, or after the user saves or drops the edits.
    function whenSettled(title, acceptText, discardText, action) {
        if (!backend.dirty) {
            action()
            return
        }
        ask.ask(title,
                qsTr("“%1” has unsaved changes.").arg(backend.profile.name),
                acceptText, discardText,
                () => { if (backend.save()) action() },
                action)
    }

    function openProfile(file) {
        if (file === backend.currentProfile)
            return
        whenSettled(qsTr("Save changes before you switch?"), qsTr("Save and switch"), qsTr("Switch without saving"), () => {
            backend.switchProfile(file)
        })
    }

    function requestQuit() {
        if (!backend.dirty) {
            quitting = true
            Qt.quit()
            return
        }
        whenSettled(qsTr("Save changes before you quit?"), qsTr("Save and quit"), qsTr("Quit without saving"), () => {
            backend.discardEdits()
            quitting = true
            Qt.quit()
        })
    }

    function newProfile() {
        names.ask(qsTr("New profile"), "", qsTr("Create"), "", name => {
            const file = backend.createProfile(name)
            if (file !== "")
                win.openProfile(file)
        })
    }

    onClosing: close => {
        if (!quitting && backend.dirty) {
            close.accepted = false
            requestQuit()
        }
    }

    Shortcut { sequence: "?"; enabled: !names.opened && !ask.opened; onActivated: help.visible ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: !win.typing; onActivated: win.requestQuit() }
    Shortcut { sequences: [StandardKey.Save]; onActivated: if (backend.dirty) backend.save() }
    Shortcut { sequences: [StandardKey.Undo]; enabled: !names.opened; onActivated: backend.undo() }
    Shortcut { sequences: ["Ctrl+Shift+Z", "Ctrl+Y"]; enabled: !names.opened; onActivated: backend.redo() }
    Shortcut { sequence: "Ctrl+R"; enabled: !win.typing; onActivated: backend.revert() }
    Shortcut { sequence: "T"; enabled: !win.typing; onActivated: backend.testRumble() }
    Shortcut { sequence: "Ctrl+N"; enabled: !win.typing; onActivated: win.newProfile() }
    Shortcut { sequence: "Ctrl+I"; enabled: !win.typing; onActivated: backend.importProfile() }
    Shortcut { sequence: "Ctrl+E"; enabled: !win.typing; onActivated: backend.exportProfile(backend.currentProfile) }
    Shortcut { sequence: "Ctrl+P"; enabled: !win.typing; onActivated: sidebar.focusList() }
    Shortcut { sequence: "1"; enabled: !win.typing; onActivated: win.showPage(0) }
    Shortcut { sequence: "2"; enabled: !win.typing; onActivated: win.showPage(1) }
    Shortcut { sequence: "3"; enabled: !win.typing; onActivated: win.showPage(2) }
    Shortcut { sequence: "4"; enabled: !win.typing; onActivated: win.showPage(3) }
    Shortcut { sequence: "5"; enabled: !win.typing; onActivated: win.showPage(4) }
    Shortcut { sequence: "6"; enabled: !win.typing; onActivated: win.showPage(5) }

    Item {
        id: content
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // Left pane: controller status + profiles list.
            ProfileSidebar {
                id: sidebar
                Layout.preferredWidth: 224
                Layout.fillHeight: true
                onActivateRequested: file => win.openProfile(file)
                onNewRequested: win.newProfile()
                onHelpRequested: help.open()
                onDuplicateRequested: (file, name) => names.ask(
                    qsTr("Duplicate profile"), qsTr("%1 copy").arg(name), qsTr("Duplicate"), "", newName => {
                        const copy = backend.duplicateProfile(file, newName)
                        if (copy !== "")
                            win.openProfile(copy)
                    })
                onRenameRequested: (file, name) => names.ask(
                    qsTr("Rename profile"), name, qsTr("Rename"), file, newName => {
                        backend.renameProfile(file, newName)
                    })
                onDeleteRequested: (file, name) => ask.ask(
                    qsTr("Delete “%1”?").arg(name),
                    file === backend.currentProfile && backend.dirty
                        ? qsTr("This removes %1.json and drops its unsaved changes. It cannot be undone.").arg(file)
                        : qsTr("This removes %1.json. It cannot be undone.").arg(file),
                    qsTr("Delete"), "", () => backend.deleteProfile(file), null, true)
            }

            // Right pane: top tab bar + banners + active page.
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Omarchy top bar: numbered section tabs on the left, edit actions on the right.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 50
                    color: theme.window

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 14
                        spacing: 8

                        Row {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 2
                            clip: true

                            Repeater {
                                model: win.pageNames
                                delegate: Item {
                                    id: tabItem
                                    required property string modelData
                                    required property int index
                                    readonly property bool active: win.currentTab === index

                                    width: tabRow.implicitWidth + 20
                                    height: parent.height

                                    Row {
                                        id: tabRow
                                        anchors.centerIn: parent
                                        spacing: 6
                                        Label {
                                            text: String(tabItem.index + 1)
                                            font.pixelSize: 11
                                            color: tabItem.active ? theme.accent : theme.faint
                                            anchors.verticalCenter: parent.verticalCenter
                                        }
                                        Label {
                                            text: tabItem.modelData
                                            font.pixelSize: 13
                                            font.weight: tabItem.active ? Font.DemiBold : Font.Normal
                                            color: tabItem.active ? theme.text : tabHover.hovered ? theme.text : theme.dim
                                            anchors.verticalCenter: parent.verticalCenter
                                        }
                                    }

                                    Rectangle {
                                        visible: tabItem.active
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.bottom: parent.bottom
                                        height: 2
                                        color: theme.accent
                                    }

                                    HoverHandler { id: tabHover }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: win.showPage(tabItem.index)
                                    }
                                }
                            }
                        }

                        RowLayout {
                            spacing: 6
                            opacity: backend.dirty ? 1 : 0
                            visible: opacity > 0
                            Behavior on opacity { NumberAnimation { duration: 120 } }
                            Rectangle {
                                Layout.preferredWidth: 7
                                Layout.preferredHeight: 7
                                radius: 3.5
                                color: theme.accent
                            }
                            Label {
                                text: qsTr("Edited")
                                color: theme.accent
                                font.pixelSize: 12
                            }
                        }

                        AppButton {
                            text: qsTr("Revert")
                            flat: true
                            enabled: backend.dirty
                            onClicked: backend.revert()
                            ToolTip.visible: hovered
                            ToolTip.delay: 600
                            ToolTip.text: qsTr("Go back to the saved profile (Ctrl+R). Undo brings the edits back.")
                        }

                        AppButton {
                            text: qsTr("Save")
                            highlighted: true
                            enabled: backend.dirty
                            onClicked: backend.save()
                            ToolTip.visible: hovered
                            ToolTip.delay: 600
                            ToolTip.text: qsTr("Save the profile (Ctrl+S)")
                        }
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 1
                        color: theme.line
                    }
                }

                // Status banners when the daemon or controller needs attention.
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: false
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 10
                    visible: win.serviceBanner || win.errorBanner || win.grabBanner || win.problemBanner
                    spacing: 8

                    StatusBanner {
                        visible: win.serviceBanner
                        Layout.fillWidth: true
                        tone: "warning"
                        title: qsTr("The Xbox Accessories service is not running")
                        text: qsTr("Without it, the controller is not remapped and this window cannot show live input. You can still edit and save profiles. To start the service at every login, run:")
                        command: "systemctl --user enable --now omarchy-xbox-accessories"
                        actionText: backend.startingService ? qsTr("Starting…") : qsTr("Start service")
                        actionBusy: backend.startingService
                        onAction: backend.startService()
                    }
                    StatusBanner {
                        visible: win.errorBanner
                        Layout.fillWidth: true
                        tone: "error"
                        title: qsTr("The service reports a problem")
                        text: backend.daemonError
                    }
                    StatusBanner {
                        visible: win.grabBanner
                        Layout.fillWidth: true
                        tone: "warning"
                        title: qsTr("The controller is connected, but not remapped")
                        text: qsTr("Another program may hold it. Games see the controller without this profile.")
                    }
                    StatusBanner {
                        visible: win.problemBanner
                        Layout.fillWidth: true
                        tone: "error"
                        text: backend.problem
                        dismissible: true
                        onDismissed: backend.dismissProblem()
                    }
                }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: win.currentTab

                    MappingPage {
                        id: mappingPage
                        buttonLayer: win.buttonLayer
                        onLayerSelected: layer => win.buttonLayer = layer
                        onTriggersRequested: win.showPage(3)
                    }
                    SticksPage { side: "left" }
                    SticksPage { side: "right" }
                    TriggersPage {}
                    VibrationPage {}
                    BrightnessPage {}
                }
            }
        }

        // Toast notice at the bottom center.
        Rectangle {
            id: toast
            property string text
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 24
            width: Math.min(toastLabel.implicitWidth + 32, parent.width - 48)
            height: 36
            radius: theme.radius
            color: theme.raised
            border.color: theme.lineStrong
            opacity: toastTimer.running ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 160 } }
            Label {
                id: toastLabel
                anchors.centerIn: parent
                width: Math.min(implicitWidth, toast.width - 32)
                elide: Text.ElideRight
                text: toast.text
                color: theme.text
            }
            Timer { id: toastTimer; interval: 2200 }
            Connections {
                target: backend
                function onNotice(text) {
                    toast.text = text
                    toastTimer.restart()
                }
            }
        }
    }

    HelpOverlay { id: help }
    AskDialog { id: ask }
    NameDialog { id: names }

    Component.onCompleted: mappingPage.focusTiles()
}
