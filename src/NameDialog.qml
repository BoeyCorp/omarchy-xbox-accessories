import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Asks for a profile name and shows the file it becomes.
Dialog {
    id: root

    property string acceptText: qsTr("Create")
    property string exceptFile
    property var onName: null

    function ask(title, name, acceptText, exceptFile, onName) {
        root.title = title
        root.acceptText = acceptText
        root.exceptFile = exceptFile || ""
        root.onName = onName
        field.text = name
        open()
    }

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(440, Overlay.overlay ? Overlay.overlay.width - 48 : 440)
    Material.roundedScale: theme.radius
    closePolicy: Popup.CloseOnEscape
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.6) }
    background: Rectangle {
        color: theme.raised
        border.color: theme.lineStrong
        radius: theme.radius
    }

    onOpened: {
        field.forceActiveFocus()
        field.selectAll()
    }
    onAccepted: if (onName && field.text.trim() !== "") onName(field.text.trim())

    ColumnLayout {
        width: parent.width
        spacing: 6
        TextField {
            id: field
            Layout.fillWidth: true
            placeholderText: qsTr("Profile name")
            maximumLength: 80
            selectedTextColor: theme.accentForeground
            onAccepted: if (text.trim() !== "") root.accept()
        }
        Label {
            Layout.fillWidth: true
            text: field.text.trim() === "" ? qsTr("Type a name.")
                : qsTr("Saved as %1.json").arg(backend.fileNameFor(field.text, root.exceptFile))
            color: theme.faint
            font.pixelSize: 12
            elide: Text.ElideMiddle
        }
    }

    // A long title wraps rather than elides.
    header: Label {
        visible: root.title !== ""
        text: root.title
        wrapMode: Text.WordWrap
        padding: 24
        bottomPadding: 0
        font.pixelSize: root.Material.dialogTitleFontPixelSize
        color: theme.text
    }

    // The answers sit at the end of the row, the main one last, and wrap to
    // more rows when long. They are listed from the end of the row.
    footer: Item {
        implicitHeight: answers.implicitHeight + 8
        Flow {
            id: answers
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            layoutDirection: Qt.application.layoutDirection === Qt.RightToLeft ? Qt.LeftToRight : Qt.RightToLeft
            spacing: 8
            AppButton {
                width: Math.min(implicitWidth, answers.width)
                text: root.acceptText
                highlighted: true
                enabled: field.text.trim() !== ""
                onClicked: root.accept()
            }
            AppButton {
                width: Math.min(implicitWidth, answers.width)
                text: qsTr("Cancel")
                flat: true
                onClicked: root.reject()
            }
        }
    }
}
