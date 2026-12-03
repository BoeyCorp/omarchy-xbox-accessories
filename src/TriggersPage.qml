import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Labels.js" as Labels

// Per trigger: the part of its travel that counts. Below the start it reads
// zero; at the end it reads full, so a low end makes a hair trigger.
Item {
    id: page

    function percent(value) { return Labels.percent(value, translator.language, Qt.locale()) }

    Material.roundedScale: Math.min(6, theme.radius)

    // A bar that fills with a 0..1 value, with the profile's range marked.
    component LevelBar: Rectangle {
        id: bar
        property real value: 0
        property real rangeStart: 0
        property real rangeEnd: 1
        property bool showRange: true
        implicitHeight: 14
        radius: Math.min(height / 2, theme.radius)
        color: theme.well
        border.color: theme.line
        clip: true

        Rectangle {
            visible: bar.showRange
            x: bar.width * bar.rangeStart
            width: bar.width * (bar.rangeEnd - bar.rangeStart)
            height: bar.height
            color: theme.raised
        }
        Rectangle {
            x: 2; y: 2
            width: Math.max(0, (bar.width - 4) * bar.value)
            height: bar.height - 4
            radius: Math.max(0, bar.radius - 2)
            color: theme.accent
        }
    }

    PageScroll {
        anchors.fill: parent
        anchors.topMargin: 8
        maxContentWidth: 1000

        // The note and the swap switch share a row while they fit.
        GridLayout {
            id: note
            Layout.fillWidth: true
            columns: Math.min(page.width - 64, 1000) >= 2 * swapSwitch.implicitWidth + 40 ? 2 : 1
            columnSpacing: 24
            rowSpacing: 4
            Label {
                Layout.fillWidth: true
                text: qsTr("Pull a trigger to see it here. The shaded part of each bar is the travel that counts.")
                color: theme.dim
                wrapMode: Text.WordWrap
            }
            Switch {
                id: swapSwitch
                Layout.fillWidth: note.columns === 1
                Layout.preferredWidth: Math.ceil(implicitWidth)
                Layout.maximumWidth: Math.ceil(implicitWidth)
                text: qsTr("Swap triggers")
                checked: backend.profile.swapTriggers
                onToggled: backend.setOption("swapTriggers", checked)
            }
        }

        // The triggers side by side, left and right as on the controller,
        // or one under the other in a narrow window.
        GridLayout {
            Layout.fillWidth: true
            Layout.topMargin: 12
            columns: page.width >= 900 ? 2 : 1
            columnSpacing: 48
            // LT stays on the left in every language: it is a side of the
            // controller, not a reading order. The cards' contents still mirror.
            LayoutMirroring.enabled: false
            rowSpacing: 28

            Repeater {
                model: [
                    { side: "left", id: "lt", title: qsTr("Left trigger (LT)") },
                    { side: "right", id: "rt", title: qsTr("Right trigger (RT)") }
                ]

                delegate: Rectangle {
                    id: box
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: card.implicitHeight + 44
                    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
                    LayoutMirroring.childrenInherit: true
                    color: theme.surface
                    border.color: theme.line
                    radius: theme.radius

                    ColumnLayout {
                        id: card
                        readonly property var modelData: box.modelData
                        readonly property var settings: modelData.side === "left" ? backend.profile.leftTrigger : backend.profile.rightTrigger
                        readonly property real raw: Math.max(0, Math.min(1, (backend.input[modelData.id] || 0) / 1023))
                        readonly property real output: { void backend.profile; return backend.triggerOutput(modelData.side, raw) }

                        anchors.fill: parent
                        anchors.margins: 22
                        spacing: 14

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            Glyph {
                                Layout.preferredWidth: 30
                                Layout.preferredHeight: 30
                                glyph: card.modelData.id
                                color: card.raw > 0.1 ? theme.accent : theme.text
                            }
                            Label {
                                Layout.fillWidth: true
                                text: card.modelData.title
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                                color: theme.text
                                elide: Text.ElideRight
                            }
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 3
                            columnSpacing: 12
                            rowSpacing: 8

                            Label { text: qsTr("Trigger now"); color: theme.dim; font.pixelSize: 12; Layout.maximumWidth: 140; wrapMode: Text.WordWrap }
                            LevelBar {
                                Layout.fillWidth: true
                                value: card.raw
                                rangeStart: card.settings.innerDeadzone
                                rangeEnd: card.settings.outerDeadzone
                            }
                            Label { text: page.percent(card.raw); color: theme.text; font.pixelSize: 12; Layout.preferredWidth: 44; horizontalAlignment: Text.AlignRight }

                            Label { text: qsTr("Output now"); color: theme.dim; font.pixelSize: 12; Layout.maximumWidth: 140; wrapMode: Text.WordWrap }
                            LevelBar {
                                Layout.fillWidth: true
                                value: card.output
                                showRange: false
                            }
                            Label { text: page.percent(card.output); color: theme.accent; font.pixelSize: 12; font.weight: Font.DemiBold; Layout.preferredWidth: 44; horizontalAlignment: Text.AlignRight }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    Layout.alignment: Qt.AlignTop
                                    text: qsTr("Range")
                                    color: theme.text
                                }
                                Label {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignRight
                                    wrapMode: Text.WordWrap
                                    text: qsTr("Starts at %1, full at %2").arg(page.percent(card.settings.innerDeadzone)).arg(page.percent(card.settings.outerDeadzone))
                                    color: theme.accent
                                    font.weight: Font.DemiBold
                                }
                            }
                            RangeSlider {
                                Layout.fillWidth: true
                                Layout.leftMargin: -6
                                Layout.rightMargin: -6
                                from: 0
                                to: 1
                                stepSize: 0.01
                                first.value: card.settings.innerDeadzone
                                second.value: card.settings.outerDeadzone
                                first.onMoved: backend.setTrigger(card.modelData.side, "innerDeadzone", first.value)
                                second.onMoved: backend.setTrigger(card.modelData.side, "outerDeadzone", second.value)
                                first.onPressedChanged: if (!first.pressed) backend.commitEdit()
                                second.onPressedChanged: if (!second.pressed) backend.commitEdit()
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Move the start up to ignore a light touch. Move the end down for a hair trigger.")
                                color: theme.faint
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
            }
        }

        Item { Layout.fillHeight: true }
    }
}
