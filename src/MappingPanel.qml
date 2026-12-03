import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Labels.js" as Labels
import "MappingLayout.js" as Layout_

// The panel that slides in beside the art when a tile is chosen, like the
// mapping panel of Xbox Accessories: the layer, what the control sends, and
// the shift button.
Rectangle {
    id: root

    property string controlId: "a"
    property string buttonLayer: "main"

    signal closeRequested()
    signal layerSelected(string layer)

    readonly property var profile: backend.profile
    readonly property var map: (buttonLayer === "shift" ? profile.shiftButtons : profile.buttons) || ({})
    readonly property string currentTarget: map[controlId] !== undefined ? map[controlId] : ""
    readonly property string currentKind: Labels.targetKind(currentTarget)
    readonly property bool editable: controlId !== "guide"
    readonly property bool isShiftButton: profile.shiftButton !== "" && profile.shiftButton === controlId
    // What "default" sends: the control itself, or on the shift layer the
    // standard mapping.
    readonly property string defaultGlyph: {
        if (buttonLayer === "shift") {
            const main = profile.buttons || {}
            return Layout_.glyphFor(controlId, main[controlId] !== undefined ? main[controlId] : "", "main")
        }
        return Layout_.glyphFor(controlId, "", "main")
    }
    readonly property var choices: {
        const list = [{ kind: "default", target: "" }]
        for (const id of backend.targetButtons)
            list.push({ kind: "button", target: id })
        list.push({ kind: "key", target: "key" })
        list.push({ kind: "off", target: "none" })
        return list
    }
    readonly property int chosenIndex: {
        for (let i = 0; i < choices.length; ++i) {
            const c = choices[i]
            if (c.kind !== currentKind)
                continue
            if (c.kind !== "button" || c.target === currentTarget)
                return i
        }
        return 0
    }

    function setTarget(target) { backend.setButton(buttonLayer, controlId, target) }
    function pick(index) {
        const c = choices[index]
        if (c.kind === "key") {
            if (currentKind !== "key")
                setTarget("key:KEY_SPACE")
            list.currentIndex = index
            Qt.callLater(() => { if (list.currentItem && list.currentItem.capture) list.currentItem.capture.arm() })
        } else {
            setTarget(c.target)
        }
    }
    function focusList() {
        list.currentIndex = chosenIndex
        list.positionViewAtIndex(chosenIndex, ListView.Contain)
        list.forceActiveFocus()
    }

    color: theme.surface
    Material.roundedScale: Math.min(6, theme.radius)

    // Keeps a click on the panel from reaching what is under it.
    MouseArea { anchors.fill: parent }

    // The edge toward the art.
    Rectangle { anchors.left: parent.left; width: 1; height: parent.height; color: theme.lineStrong }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        anchors.topMargin: 14
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    Layout.fillWidth: true
                    text: root.buttonLayer === "shift" ? qsTr("%1 on the shift layer").arg(Labels.control(root.controlId))
                                                 : Labels.control(root.controlId)
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    color: theme.text
                    wrapMode: Text.WordWrap
                }
                Label {
                    visible: text !== ""
                    Layout.fillWidth: true
                    text: Labels.controlDetail(root.controlId)
                    color: theme.dim
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                }
            }
            ToolButton {
                Layout.alignment: Qt.AlignTop
                text: "✕"
                onClicked: root.closeRequested()
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: qsTr("Dismiss")
            }
        }

        // Standard or shift, as a two-part switch.
        Row {
            visible: root.editable
            spacing: 4
            Repeater {
                model: [
                    { value: "main", label: qsTr("Standard") },
                    { value: "shift", label: qsTr("Shift") }
                ]
                delegate: AppButton {
                    required property var modelData
                    text: modelData.label
                    highlighted: root.buttonLayer === modelData.value
                    flat: !highlighted
                    onClicked: root.layerSelected(modelData.value)
                }
            }
        }

        Label {
            Layout.fillWidth: true
            color: theme.faint
            font.pixelSize: 12
            wrapMode: Text.WordWrap
            // A short window gives the room to the list.
            visible: root.editable && root.height >= 520
            text: {
                const shift = root.profile.shiftButton
                if (root.buttonLayer === "shift")
                    return shift !== ""
                        ? qsTr("While you hold %1, these mappings replace the standard ones. A button left at “Same as standard” keeps its standard mapping.").arg(Labels.control(shift))
                        : qsTr("Pick a shift button first. Then hold it to use this layer.")
                return shift !== ""
                    ? qsTr("Hold %1 to use the shift layer. The shift button itself sends nothing.").arg(Labels.control(shift))
                    : qsTr("Every button sends itself until you change it. Pick a shift button to get a second layer.")
            }
        }

        Label {
            visible: !root.editable
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.dim
            text: qsTr("The Xbox button always opens the guide and turns the controller on and off. No profile can change it.")
        }
        Label {
            visible: root.editable && root.isShiftButton
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.warning
            text: qsTr("This is the shift button, so it sends nothing while you hold it. Pick another shift button to remap it.")
        }

        Label {
            visible: root.editable
            text: qsTr("Sends")
            color: theme.dim
            font.pixelSize: 12
        }

        ListView {
            id: list
            visible: root.editable
            enabled: !root.isShiftButton
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            keyNavigationEnabled: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.choices
            highlightMoveDuration: 0
            ScrollBar.vertical: ScrollBar {}

            // Enter and Space on a row click it, which picks it.

            delegate: ItemDelegate {
                id: row
                required property var modelData
                required property int index
                readonly property bool chosen: index === root.chosenIndex
                readonly property bool isKey: modelData.kind === "key"
                property alias capture: capture
                width: ListView.view.width
                height: isKey && chosen ? 44 + keyBox.implicitHeight + 8 : 44
                onClicked: {
                    list.currentIndex = index
                    list.forceActiveFocus()
                    root.pick(index)
                }
                background: Rectangle {
                    radius: Math.min(6, theme.radius)
                    color: row.chosen ? Qt.rgba(Material.accentColor.r, Material.accentColor.g, Material.accentColor.b, 0.16)
                         : row.hovered ? theme.raised : "transparent"
                    border.width: list.activeFocus && row.ListView.isCurrentItem ? 1 : 0
                    border.color: theme.accent
                }
                contentItem: Item {
                    RowLayout {
                        width: parent.width
                        height: 44 - row.topPadding - row.bottomPadding
                        spacing: 12
                        Glyph {
                            Layout.preferredWidth: 26
                            Layout.preferredHeight: 26
                            glyph: row.modelData.kind === "default" ? root.defaultGlyph
                                 : row.modelData.kind === "off" ? "none"
                                 : row.modelData.kind === "key" ? "key" : row.modelData.target
                            color: row.chosen ? theme.accent : theme.text
                        }
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            color: row.chosen ? theme.accent : theme.text
                            font.weight: row.chosen ? Font.DemiBold : Font.Normal
                            text: row.modelData.kind === "default"
                                    ? qsTr("%1 (default)").arg(Labels.defaultTarget(root.controlId, root.buttonLayer))
                                : row.modelData.kind === "key" ? qsTr("A keyboard key")
                                : row.modelData.kind === "off" ? qsTr("Off, sends nothing")
                                : Labels.control(row.modelData.target)
                        }
                        Label {
                            visible: row.chosen
                            text: "✓"
                            color: theme.accent
                            font.weight: Font.DemiBold
                        }
                    }
                    // The key, by capture or from the list.
                    ColumnLayout {
                        id: keyBox
                        visible: row.isKey && row.chosen
                        y: 44 - row.topPadding
                        width: parent.width
                        spacing: 6
                        KeyCaptureField {
                            id: capture
                            Layout.fillWidth: true
                            implicitHeight: 40
                            target: root.currentKind === "key" ? root.currentTarget : ""
                            onCaptured: target => root.setTarget(target)
                        }
                        ValueComboBox {
                            Layout.fillWidth: true
                            valueRole: "name"
                            model: row.isKey ? backend.keys : []
                            value: root.currentKind === "key" ? root.currentTarget.slice(4) : ""
                            onPicked: name => root.setTarget("key:" + name)
                        }
                    }
                }
            }
        }

        Item { visible: !root.editable; Layout.fillHeight: true }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.line }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Label {
                Layout.fillWidth: true
                text: qsTr("Shift button")
                color: theme.dim
                elide: Text.ElideRight
            }
            ValueComboBox {
                Layout.preferredWidth: 170
                model: {
                    const choices = [{ id: "", label: qsTr("None") }]
                    for (const control of backend.controls)
                        if (control.remappable)
                            choices.push({ id: control.id, label: Labels.control(control.id) })
                    return choices
                }
                value: root.profile.shiftButton
                onPicked: id => backend.setShiftButton(id)
            }
        }
    }
}
