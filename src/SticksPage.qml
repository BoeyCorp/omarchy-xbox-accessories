import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Labels.js" as Labels

// One stick, as in Xbox Accessories: the response curves as a list on the
// left, the graph on the right with the stick live on it, and the deadzones
// and switches under the list.
Item {
    id: page

    property string side: "left"

    readonly property var stick: side === "left" ? backend.profile.leftStick : backend.profile.rightStick
    readonly property real rawX: Math.max(-1, Math.min(1, (backend.input[side + "_stick_x"] || 0) / 32768))
    readonly property real rawY: Math.max(-1, Math.min(1, (backend.input[side + "_stick_y"] || 0) / 32768))
    readonly property real liveInput: Math.min(1, Math.sqrt(rawX * rawX + rawY * rawY))
    readonly property real liveOutput: { void backend.profile; return backend.stickOutput(side, rawX, rawY) }
    readonly property var curves: ["default", "quick", "delay", "steady", "instant", "custom"]

    function percent(value) { return Labels.percent(value, translator.language, Qt.locale()) }

    Material.roundedScale: Math.min(6, theme.radius)

    // A choice whose words wrap rather than run past the column.
    component ChoiceRadio: RadioButton {
        id: choice
        Layout.fillWidth: true
        Layout.preferredHeight: 38
        topPadding: 0
        bottomPadding: 0
        contentItem: Text {
            leftPadding: choice.indicator && !choice.mirrored ? choice.indicator.width + choice.spacing : 0
            rightPadding: choice.indicator && choice.mirrored ? choice.indicator.width + choice.spacing : 0
            text: choice.text
            font: choice.font
            color: choice.checked ? theme.text : theme.dim
            wrapMode: Text.Wrap
            verticalAlignment: Text.AlignVCenter
        }
    }

    component Heading: Label {
        Layout.fillWidth: true
        font.pixelSize: 16
        font.weight: Font.DemiBold
        color: theme.text
        elide: Text.ElideRight
    }

    // The settings and the graph sit in the middle of the page, at most
    // 1100 wide.
    RowLayout {
        width: Math.min(1100, page.width - 64)
        x: (page.width - width) / 2
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.topMargin: 8
        anchors.bottomMargin: 16
        spacing: 40

        // The settings. A short window scrolls them.
        ScrollView {
            id: settings
            Layout.fillHeight: true
            Layout.preferredWidth: Math.round(Math.max(250, Math.min(400, page.width * 0.34)))
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                width: settings.availableWidth - 12
                spacing: 6

                Heading { text: qsTr("Curve") }

                ButtonGroup { id: curveGroup }
                Repeater {
                    model: page.curves
                    delegate: ChoiceRadio {
                        required property string modelData
                        ButtonGroup.group: curveGroup
                        text: Labels.curve(modelData)
                        checked: page.stick.curve === modelData
                        onClicked: backend.setStick(page.side, "curve", modelData)
                    }
                }
                Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                    text: Labels.curveDetail(page.stick.curve)
                    color: theme.faint
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                }

                Rectangle { Layout.fillWidth: true; Layout.topMargin: 12; Layout.bottomMargin: 8; Layout.preferredHeight: 1; color: theme.line }

                ValueSlider {
                    Layout.fillWidth: true
                    label: qsTr("Inner deadzone")
                    detail: qsTr("The stick reads zero until it moves past this.")
                    from: 0; to: 0.5
                    value: page.stick.innerDeadzone
                    valueText: page.percent(page.stick.innerDeadzone)
                    onMoved: value => backend.setStick(page.side, "innerDeadzone", value)
                    onCommitted: backend.commitEdit()
                }
                ValueSlider {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    label: qsTr("Outer deadzone")
                    detail: qsTr("The stick reads full from this point on.")
                    from: 0.5; to: 1
                    value: page.stick.outerDeadzone
                    valueText: page.percent(page.stick.outerDeadzone)
                    onMoved: value => backend.setStick(page.side, "outerDeadzone", value)
                    onCommitted: backend.commitEdit()
                }

                Switch {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    Layout.leftMargin: -6
                    text: qsTr("Invert Y axis")
                    checked: page.stick.invertY
                    onToggled: backend.setStick(page.side, "invertY", checked)
                }
                Switch {
                    Layout.fillWidth: true
                    Layout.leftMargin: -6
                    text: qsTr("Swap sticks")
                    checked: backend.profile.swapSticks
                    onToggled: backend.setOption("swapSticks", checked)
                }
            }
        }

        // The graph and the stick now.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8

            Heading { text: qsTr("Response") }
            Label {
                Layout.fillWidth: true
                text: page.stick.curve === "custom"
                    ? qsTr("Drag a point to shape the curve. Double-click to add a point. Right-click a point, or select it and press Delete, to remove it.")
                    : qsTr("Double-click the graph to start a custom curve.")
                color: theme.dim
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }

            CurveGraph {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 160
                side: page.side
                stick: page.stick
                samples: { void backend.profile; return backend.stickResponse(page.side, 96) }
                liveInput: page.liveInput
                liveOutput: page.liveOutput
                liveVisible: backend.connected && page.liveInput > 0.01
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 24
                opacity: backend.connected ? 1 : 0.5
                RowLayout {
                    spacing: 8
                    Label { text: qsTr("Stick now"); color: theme.dim; font.pixelSize: 12 }
                    Label { text: page.percent(page.liveInput); color: theme.text; font.pixelSize: 12 }
                }
                RowLayout {
                    spacing: 8
                    Label { text: qsTr("Output now"); color: theme.dim; font.pixelSize: 12 }
                    Label { text: page.percent(page.liveOutput); color: theme.accent; font.pixelSize: 12; font.weight: Font.DemiBold }
                }
            }
        }
    }
}
