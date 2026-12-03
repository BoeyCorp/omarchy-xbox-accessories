import QtQuick

// A control's glyph from src/glyphs, drawn in `color` by the C++
// GlyphProvider. `glyph` is a control id, "key", or "none".
Item {
    id: root

    property string glyph
    property color color: "white"

    implicitWidth: 32
    implicitHeight: 32

    Image {
        anchors.fill: parent
        // The size steps in 8 px buckets, so a tile that grows during an
        // animation reuses one cached image instead of drawing a new one
        // every frame; the GPU scales it the rest of the way.
        readonly property int pixels: Math.max(8, Math.ceil(Math.max(root.width, root.height) * Screen.devicePixelRatio / 8) * 8)
        source: root.glyph !== "" ? "image://glyph/" + root.glyph + "/" + root.color.toString().slice(1) : ""
        sourceSize: Qt.size(pixels, pixels)
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
    }
}
