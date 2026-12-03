import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A labeled slider with its value on the right. `moved` fires as the user
// drags or presses the arrow keys; `committed` when the drag ends, so a drag
// is one undo step.
ColumnLayout {
    id: root

    property string label
    property string detail
    property string valueText
    property real value
    property real from: 0
    property real to: 1
    property real stepSize: 0.01
    property bool large: false
    property alias slider: slider

    signal moved(real value)
    signal committed()

    spacing: 0
    Material.roundedScale: theme.radius

    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: root.label
            color: theme.text
            font.pixelSize: root.large ? 17 : 14
            font.weight: root.large ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
        }
        Label {
            text: root.valueText
            color: theme.accent
            font.pixelSize: root.large ? 17 : 14
            font.weight: Font.DemiBold
        }
    }

    Slider {
        id: slider
        Layout.fillWidth: true
        Layout.leftMargin: -6
        Layout.rightMargin: -6
        from: root.from
        to: root.to
        stepSize: root.stepSize
        value: root.value
        onMoved: root.moved(value)
        onPressedChanged: if (!pressed) root.committed()
        Keys.onReleased: event => {
            if (event.key === Qt.Key_Left || event.key === Qt.Key_Right || event.key === Qt.Key_Up
                    || event.key === Qt.Key_Down || event.key === Qt.Key_PageUp || event.key === Qt.Key_PageDown)
                root.committed()
        }
    }

    Label {
        visible: root.detail !== ""
        Layout.fillWidth: true
        text: root.detail
        color: theme.faint
        font.pixelSize: 12
        wrapMode: Text.WordWrap
    }
}
