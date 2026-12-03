import QtQuick
import QtQuick.Controls

// A square tile beside the controller art. It shows what its control sends:
// the target's glyph large, and the shift layer's target small in the
// corner. Live input fills it with the accent.
Rectangle {
    id: root

    property string controlId
    property string glyph            // what the control sends
    property string keyText          // the key's name, when it sends a key
    property string shiftGlyph       // what it sends on the shift layer, or ""
    property bool isShiftButton: false
    property bool live: false        // pressed on the controller now
    property bool selected: false
    property string toolTip
    readonly property bool hovered: hover.hovered
    readonly property bool lit: live || selected || hovered || activeFocus

    signal activated()

    radius: Math.min(4, theme.radius)
    color: live ? theme.accent : hovered ? theme.raised : theme.surface
    border.width: selected || activeFocus ? 2 : 1
    border.color: selected || activeFocus ? theme.accent : theme.line
    activeFocusOnTab: true

    Accessible.role: Accessible.Button
    Accessible.name: toolTip
    Accessible.onPressAction: root.activated()

    readonly property color ink: live ? theme.accentForeground : theme.text

    Glyph {
        id: main
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.glyph === "key" ? parent.height * 0.12 : (parent.height - height) / 2
        width: Math.round(parent.width * (root.glyph === "key" ? 0.46 : 0.56))
        height: width
        glyph: root.glyph
        color: root.ink
        opacity: root.isShiftButton ? 0.35 : 1
    }
    Text {
        visible: root.glyph === "key"
        anchors.horizontalCenter: parent.horizontalCenter
        y: main.y + main.height + 1
        width: parent.width - 6
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        text: root.keyText
        color: root.ink
        font.pixelSize: Math.max(9, Math.round(root.height * 0.17))
    }
    Glyph {
        visible: root.shiftGlyph !== "" && !root.isShiftButton
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Math.round(parent.width * 0.07)
        width: Math.round(parent.width * 0.3)
        height: width
        glyph: root.shiftGlyph
        color: root.ink
    }
    Text {
        visible: root.isShiftButton
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 3
        width: parent.width - 4
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        text: qsTr("Shift")
        color: root.live ? theme.accentForeground : theme.accent
        font.pixelSize: Math.max(9, Math.round(root.height * 0.18))
        font.weight: Font.DemiBold
    }

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        onTapped: {
            root.forceActiveFocus()
            root.activated()
        }
    }
    Keys.onReturnPressed: root.activated()
    Keys.onEnterPressed: root.activated()
    Keys.onSpacePressed: root.activated()

    ToolTip.visible: hovered
    ToolTip.delay: 500
    ToolTip.text: toolTip
}
