import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Labels.js" as Labels

// Rumble on or off, its strength, and a test.
Item {
    id: page

    function percent(value) { return Labels.percent(value, translator.language, Qt.locale()) }

    Material.roundedScale: Math.min(6, theme.radius)

    PageScroll {
        anchors.fill: parent
        anchors.topMargin: 8
        anchors.bottomMargin: 16
        maxContentWidth: 640

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6

            Label {
                text: qsTr("Vibration")
                font.pixelSize: 22
                font.weight: Font.DemiBold
                color: theme.text
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("Games send rumble to the controller. This scales how strong it feels.")
                color: theme.dim
                wrapMode: Text.WordWrap
            }
        }

        // The controller, dimmed while its rumble is off. The art keeps its
        // physical layout in every language.
        Item {
            id: art
            Layout.fillWidth: true
            // Takes the height the rest leaves, up to a limit.
            Layout.preferredHeight: Math.max(100, Math.min(400, page.height - 340))
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            ControllerArt {
                view: "front"
                height: art.height
                width: height * 1000 / 720
                anchors.horizontalCenter: parent.horizontalCenter
                opacity: backend.profile.vibration ? 1 : 0.35
                Behavior on opacity { NumberAnimation { duration: 160 } }
            }
        }

        Switch {
            Layout.fillWidth: true
            Layout.leftMargin: -6
            font.pixelSize: 16
            text: qsTr("Rumble when a game asks for it")
            checked: backend.profile.vibration
            onToggled: backend.setOption("vibration", checked)
        }

        ValueSlider {
            Layout.fillWidth: true
            large: true
            enabled: backend.profile.vibration
            label: qsTr("Intensity")
            value: backend.profile.vibrationIntensity
            valueText: page.percent(backend.profile.vibrationIntensity)
            onMoved: value => backend.setOption("vibrationIntensity", value)
            onCommitted: backend.commitEdit()
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 16
            AppButton {
                Layout.preferredWidth: Math.max(implicitWidth + 24, 180)
                text: qsTr("Test vibration")
                highlighted: enabled
                enabled: backend.profile.vibration && backend.connected
                onClicked: backend.testRumble()
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.faint
                font.pixelSize: 12
                text: !backend.connected ? qsTr("Connect the controller to test it.")
                    : qsTr("Rumbles the controller for a moment at this intensity. Shortcut: T")
            }
        }

        Item { Layout.fillHeight: true }
    }
}
