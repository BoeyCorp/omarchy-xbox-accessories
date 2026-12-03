import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// A ComboBox that always shows `value`. A plain ComboBox jumps to its first
// entry when its model is rebuilt (a rename, or a language switch), and a
// choice waits here until the app really takes it (it may ask first).
ComboBox {
    id: root

    property string value

    signal picked(string value)

    function sync() { currentIndex = count > 0 ? indexOfValue(value) : -1 }

    textRole: "label"
    valueRole: "id"
    Material.roundedScale: Math.min(6, theme.radius)

    onValueChanged: sync()
    onCountChanged: sync()
    onModelChanged: Qt.callLater(sync)
    Component.onCompleted: sync()
    onActivated: {
        const chosen = currentValue
        sync()
        picked(chosen)
    }
}
