import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import "Labels.js" as Labels
import "MappingLayout.js" as Arrange
import "ControllerGeometry.js" as Geometry

// The Mapping page, as in Xbox Accessories: the controller's front and back
// with a tile for every button connected by leader lines. Choosing a tile
// slides in MappingPanel on the trailing edge.
Item {
    id: page

    property string selected: ""
    property string buttonLayer: "main"
    property bool panelOpen: false

    signal layerSelected(string layer)
    // LT and RT are axes, not buttons: their tiles open the Triggers page.
    signal triggersRequested()

    readonly property var profile: backend.profile
    readonly property var input: backend.input

    // The panel takes room from the art when there is room to give;
    // otherwise it covers the art's far side.
    readonly property real panelWidth: Math.round(Math.max(300, Math.min(380, width * 0.34)))
    readonly property bool panelBeside: width - panelWidth >= 700
    readonly property real stageWidth: panelOpen && panelBeside ? width - panelWidth : width

    readonly property bool rtl: LayoutMirroring.enabled

    readonly property var arrangement: Arrange.layout(stage.width, stage.height, Geometry.front, Geometry.back)
    // The Repeaters count the tiles rather than take the list, so a resize
    // moves the tiles instead of making them again (which drops focus).
    readonly property int tileCount: Arrange.groups.reduce((n, g) => n + g.ids.length, 0)

    function targetOf(layer, id) {
        const map = (layer === "shift" ? profile.shiftButtons : profile.buttons) || {}
        return map[id] !== undefined ? map[id] : ""
    }
    function isDown(id) {
        const v = input[id] || 0
        return id === "lt" || id === "rt" ? v > 100 : v > 0
    }
    function tileItem(id) {
        for (let i = 0; i < tiles.count; ++i) {
            const t = tiles.itemAt(i)
            if (t && t.controlId === id)
                return t
        }
        return null
    }
    function focusTiles() {
        const t = tileItem(selected !== "" ? selected : "a")
        if (t)
            t.forceActiveFocus()
    }
    function open(id) {
        selected = id
        panelOpen = true
        panel.focusList()
    }
    function closePanel() {
        panelOpen = false
        focusTiles()
    }

    Material.roundedScale: theme.radius

    ColumnLayout {
        id: column
        x: page.rtl ? page.width - width : 0
        width: page.stageWidth
        height: parent.height
        spacing: 8
        Behavior on width { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 24
            Layout.rightMargin: 24
            Layout.topMargin: 12
            spacing: 16

            Label {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                horizontalAlignment: Text.AlignLeft
                text: qsTr("Choose a button to map.")
                color: theme.text
                font.pixelSize: 14
                wrapMode: Text.WordWrap
            }

            // Why the tiles are not live.
            RowLayout {
                visible: !backend.connected
                Layout.maximumWidth: Math.max(220, page.stageWidth * 0.45)
                Layout.alignment: Qt.AlignTop
                spacing: 8
                Rectangle {
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 5
                    Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 4
                    color: !backend.serviceAvailable ? theme.danger : theme.faint
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("No controller connected")
                        font.weight: Font.DemiBold
                        color: theme.text
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.dim
                        font.pixelSize: 12
                        text: !backend.serviceAvailable ? qsTr("Live input needs the service. Start it above.")
                            : backend.daemonError !== "" ? backend.daemonError
                            : qsTr("Turn on the Elite Series 2 and connect it with the Xbox Wireless Adapter or a USB cable.")
                    }
                }
            }
        }

        // The art and its tiles keep the controller's physical layout in
        // every language.
        Item {
            id: stage
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true

            // A click on the empty stage, outside the panel, closes the panel.
            MouseArea {
                anchors.fill: parent
                enabled: page.panelOpen
                onClicked: page.closePanel()
            }

            Repeater {
                model: ["front", "back"]
                delegate: ControllerArt {
                    required property string modelData
                    readonly property var rect: page.arrangement.views[modelData]
                    view: modelData
                    x: rect.x
                    y: rect.y
                    width: rect.width
                    height: rect.height
                }
            }

            // The controls light up where they are on the art.
            Repeater {
                model: page.tileCount
                delegate: Rectangle {
                    required property int index
                    readonly property var modelData: page.arrangement.tiles[index]
                    readonly property var tile: tiles.itemAt(index)
                    readonly property bool down: page.isDown(modelData.id)
                    readonly property real size: Math.max(12, modelData.anchor.r * 2)
                    visible: down || (!!tile && tile.lit)
                    x: modelData.anchor.x - size / 2
                    y: modelData.anchor.y - size / 2
                    width: size
                    height: size
                    radius: size / 2
                    color: Qt.alpha(theme.accent, down ? 0.55 : 0.18)
                    border.color: theme.accent
                    border.width: 2
                }
            }

            // Where each stick is pushed now.
            Repeater {
                model: ["left", "right"]
                delegate: Rectangle {
                    required property string modelData
                    readonly property var cap: Geometry.front[modelData + "_stick"]
                    readonly property var view: page.arrangement.views.front
                    readonly property real s: page.arrangement.scale
                    readonly property real ax: Math.max(-1, Math.min(1, (page.input[modelData + "_stick_x"] || 0) / 32768))
                    readonly property real ay: Math.max(-1, Math.min(1, (page.input[modelData + "_stick_y"] || 0) / 32768))
                    visible: backend.connected && Math.abs(ax) + Math.abs(ay) > 0.05
                    width: 10
                    height: 10
                    radius: 5
                    z: 1
                    x: view.x + (cap.x + ax * cap.r * 0.8) * s - 5
                    y: view.y + (cap.y + ay * cap.r * 0.8) * s - 5
                    color: theme.accent
                    border.color: theme.window
                    border.width: 1.5
                }
            }

            // The leader lines, tile to control, with one bend.
            Repeater {
                model: page.tileCount
                delegate: Shape {
                    id: leader
                    required property int index
                    readonly property var modelData: page.arrangement.tiles[index]
                    readonly property var tile: tiles.itemAt(index)
                    readonly property bool lit: page.isDown(modelData.id) || (!!tile && tile.lit)
                    anchors.fill: parent
                    z: lit ? 1 : 0
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: parent.lit ? theme.accent : theme.lineStrong
                        strokeWidth: 1.5
                        fillColor: "transparent"
                        joinStyle: ShapePath.RoundJoin
                        capStyle: ShapePath.RoundCap
                        PathPolyline { path: leader.modelData.path }
                    }
                }
            }

            Repeater {
                id: tiles
                model: page.tileCount
                delegate: MappingTile {
                    required property int index
                    readonly property var modelData: page.arrangement.tiles[index]
                    readonly property string main: page.targetOf("main", modelData.id)
                    readonly property string shift: page.profile.shiftButton !== "" ? page.targetOf("shift", modelData.id) : ""
                    z: 2
                    x: modelData.x
                    y: modelData.y
                    width: page.arrangement.tile
                    height: page.arrangement.tile
                    controlId: modelData.id
                    glyph: Arrange.glyphFor(modelData.id, main, "main")
                    keyText: main.indexOf("key:") === 0 ? backend.keyLabel(main) : ""
                    shiftGlyph: Arrange.glyphFor(modelData.id, shift, "shift")
                    isShiftButton: page.profile.shiftButton === modelData.id
                    live: page.isDown(modelData.id)
                    selected: page.panelOpen && page.selected === modelData.id
                    toolTip: Labels.control(modelData.id) + "\n"
                             + Labels.target(main, modelData.id, "main", keyText)
                    onActivated: modelData.id === "lt" || modelData.id === "rt" ? page.triggersRequested() : page.open(modelData.id)
                    onActiveFocusChanged: if (activeFocus && page.panelOpen) page.selected = modelData.id
                    Keys.onEscapePressed: event => {
                        event.accepted = page.panelOpen
                        page.panelOpen = false
                    }
                    Keys.onPressed: event => {
                        const d = event.key === Qt.Key_Left ? [-1, 0] : event.key === Qt.Key_Right ? [1, 0]
                                : event.key === Qt.Key_Up ? [0, -1] : event.key === Qt.Key_Down ? [0, 1] : null
                        if (!d)
                            return
                        const next = page.tileItem(Arrange.neighbour(page.arrangement.tiles, modelData.id, d[0], d[1]))
                        if (next)
                            next.forceActiveFocus()
                        event.accepted = true
                    }
                }
            }
        }

        AppButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 12
            Layout.preferredWidth: Math.max(implicitWidth + 48, 240)
            text: qsTr("Restore to default")
            enabled: Object.keys(page.profile.buttons || {}).length > 0
                     || Object.keys(page.profile.shiftButtons || {}).length > 0
                     || page.profile.shiftButton !== ""
            onClicked: backend.resetMapping()
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Every button sends itself again, and the shift layer is cleared.")
        }
    }

    MappingPanel {
        id: panel
        width: page.panelWidth
        height: parent.height
        // It comes in from the trailing edge, so it mirrors with the window.
        x: page.rtl ? (page.panelOpen ? 0 : -width - 1)
                    : (page.panelOpen ? page.width - width : page.width + 1)
        visible: x < page.width && x + width > 0
        Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        controlId: page.selected !== "" ? page.selected : "a"
        buttonLayer: page.buttonLayer
        onCloseRequested: page.closePanel()
        onLayerSelected: layer => page.layerSelected(layer)
        Keys.onEscapePressed: page.closePanel()
    }
}
