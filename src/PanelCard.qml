import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A titled panel. Children go into a column under the title.
Rectangle {
    id: root

    property string title
    property string subtitle
    default property alias content: body.data

    color: theme.surface
    border.color: theme.line
    radius: theme.radius
    implicitHeight: column.implicitHeight + 32
    implicitWidth: column.implicitWidth + 32

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 16
        spacing: 14

        ColumnLayout {
            visible: root.title !== ""
            Layout.fillWidth: true
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: root.title
                font.pixelSize: 15
                font.weight: Font.DemiBold
                color: theme.text
                elide: Text.ElideRight
            }
            Label {
                visible: root.subtitle !== ""
                Layout.fillWidth: true
                text: root.subtitle
                color: theme.dim
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }
        }

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14
        }
    }
}
