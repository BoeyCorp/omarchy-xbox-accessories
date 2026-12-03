import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// A question with up to three answers: the main one, an optional
// destructive one, and Cancel. ask() takes the answers' callbacks.
Dialog {
    id: root

    property string text
    property string acceptText: qsTr("OK")
    property string discardText
    property bool acceptDestructive: false
    property var onAccept: null
    property var onDiscard: null

    function ask(title, text, acceptText, discardText, onAccept, onDiscard, acceptDestructive) {
        root.title = title
        root.text = text
        root.acceptText = acceptText
        root.discardText = discardText || ""
        root.onAccept = onAccept || null
        root.onDiscard = onDiscard || null
        root.acceptDestructive = !!acceptDestructive
        open()
    }

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(460, Overlay.overlay ? Overlay.overlay.width - 48 : 460)
    Material.roundedScale: theme.radius
    closePolicy: Popup.CloseOnEscape
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.6) }
    background: Rectangle {
        color: theme.raised
        border.color: theme.lineStrong
        radius: theme.radius
    }

    onAccepted: if (onAccept) onAccept()
    onOpened: acceptButton.forceActiveFocus()

    Label {
        width: parent.width
        text: root.text
        wrapMode: Text.WordWrap
        color: theme.dim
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
                id: acceptButton
                width: Math.min(implicitWidth, answers.width)
                text: root.acceptText
                highlighted: true
                Material.accent: root.acceptDestructive ? theme.danger : theme.accent
                onClicked: root.accept()
                Keys.onReturnPressed: root.accept()
                Keys.onEnterPressed: root.accept()
            }
            AppButton {
                visible: root.discardText !== ""
                width: Math.min(implicitWidth, answers.width)
                text: root.discardText
                flat: true
                Material.foreground: theme.danger
                onClicked: {
                    const discard = root.onDiscard
                    root.close()
                    if (discard) discard()
                }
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
