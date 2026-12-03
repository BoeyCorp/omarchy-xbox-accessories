import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import "Labels.js" as Labels
import "ControllerGeometry.js" as Geometry

// The Xbox button light.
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
                text: qsTr("Xbox button light")
                font.pixelSize: 22
                font.weight: Font.DemiBold
                color: theme.text
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("The light changes as you move the slider.")
                color: theme.dim
                wrapMode: Text.WordWrap
            }
        }

        // The top of the controller, its Xbox button as bright as the
        // slider says. The guide button sits in the middle of the picture.
        Item {
            id: preview
            readonly property var guide: Geometry.front.guide
            readonly property real level: backend.profile.ledBrightness / 50
            readonly property real guideY: Math.round(height * 0.3)
            // Wide enough for the whole front at its top.
            readonly property real artScale: width / 880
            Layout.fillWidth: true
            // Takes the height the title and the slider leave, up to a limit.
            Layout.preferredHeight: Math.max(170, Math.min(460, page.height - 250))
            clip: true
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true

            ControllerArt {
                view: "front"
                width: 1000 * preview.artScale
                height: 720 * preview.artScale
                x: preview.width / 2 - preview.guide.x * preview.artScale
                y: preview.guideY - preview.guide.y * preview.artScale
            }
            // The art draws the button lit; this dims it as the light goes down.
            Rectangle {
                readonly property real r: preview.guide.r * preview.artScale
                x: preview.width / 2 - r
                y: preview.guideY - r
                width: 2 * r
                height: 2 * r
                radius: r
                color: "#1a1b1e"
                opacity: 0.85 * (1 - preview.level)
            }
            Shape {
                id: glow
                readonly property real r: preview.guide.r * preview.artScale * 2.6
                x: preview.width / 2 - r
                y: preview.guideY - r
                width: 2 * r
                height: 2 * r
                opacity: preview.level
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: glow.r; centerY: glow.r; centerRadius: glow.r
                        focalX: glow.r; focalY: glow.r
                        GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.95) }
                        GradientStop { position: 0.32; color: Qt.rgba(1, 1, 1, 0.55) }
                        GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                    }
                    PathAngleArc {
                        centerX: glow.r; centerY: glow.r
                        radiusX: glow.r; radiusY: glow.r
                        startAngle: 0; sweepAngle: 360
                    }
                }
            }
            // The cut edge fades into the window, and so do the sides.
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: parent.height * 0.4
                gradient: Gradient {
                    GradientStop { position: 0; color: "transparent" }
                    GradientStop { position: 1; color: theme.window }
                }
            }
            Rectangle {
                anchors.left: parent.left
                height: parent.height
                width: parent.width * 0.12
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: theme.window }
                    GradientStop { position: 1; color: "transparent" }
                }
            }
            Rectangle {
                anchors.right: parent.right
                height: parent.height
                width: parent.width * 0.12
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "transparent" }
                    GradientStop { position: 1; color: theme.window }
                }
            }
        }

        ValueSlider {
            Layout.fillWidth: true
            large: true
            label: qsTr("Brightness")
            from: 0; to: 50; stepSize: 1
            value: backend.profile.ledBrightness
            valueText: backend.profile.ledBrightness === 0 ? qsTr("Off") : page.percent(backend.profile.ledBrightness / 50)
            onMoved: value => backend.setOption("ledBrightness", value)
            onCommitted: backend.commitEdit()
        }

        Item { Layout.fillHeight: true }
    }
}
