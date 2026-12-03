import QtQuick

// One view of the controller, src/art/elite-front.png or elite-back.png,
// scaled to the item. The art's canvas is 1000 x 720.
Image {
    property string view: "front"

    source: "qrc:/art/elite-" + view + ".png"
    fillMode: Image.PreserveAspectFit
    asynchronous: true
    smooth: true
    mipmap: true
}
