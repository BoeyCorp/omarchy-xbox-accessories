import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// Material makes buttons pills with white text on the accent. Omarchy
// buttons follow the window rounding, and text on the accent takes the
// theme's readable color for it.
Button {
    id: control

    Material.roundedScale: theme.radius
    // Whole pixels, so a layout that rounds the width down does not elide
    // the text by a fraction of a pixel.
    implicitWidth: Math.ceil(Math.max(implicitBackgroundWidth + leftInset + rightInset,
                                      implicitContentWidth + leftPadding + rightPadding))

    contentItem: Text {
        text: control.text
        font: control.font
        elide: Text.ElideRight
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: !control.enabled ? control.Material.hintTextColor
             : control.highlighted && !control.flat ? theme.accentForeground
             : control.highlighted ? control.Material.accentColor
             : control.Material.foreground
    }
}
