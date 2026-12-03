import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import "Labels.js" as Labels

// The stick's response: how far the stick is pushed (across) against what
// the game gets (up), deadzones included. The shaded bands are the
// deadzones. A custom curve shows its points: drag one to move it,
// double-click the graph to add one, right-click or Delete to remove one.
// The accent dot is the stick right now.
Item {
    id: root

    property string side: "left"
    property var stick: ({ innerDeadzone: 0, outerDeadzone: 1, curve: "default", points: [] })
    property var samples: []
    property real liveInput: 0     // 0..1 magnitude of the physical stick
    property real liveOutput: 0
    property bool liveVisible: false

    readonly property bool custom: stick.curve === "custom"
    readonly property var points: stick.points || []
    readonly property real inner: stick.innerDeadzone
    readonly property real outer: Math.max(stick.outerDeadzone, inner + 0.01)

    // The plot area inside the axis labels.
    readonly property real padLeft: 40
    readonly property real padBottom: 30
    readonly property real padTop: 8
    readonly property real padRight: 10
    readonly property real plotSize: Math.max(40, Math.min(width - padLeft - padRight, height - padTop - padBottom))

    function px(x) { return plot.x + x * plotSize }
    function py(y) { return plot.y + (1 - y) * plotSize }
    // A point in curve space sits at this x on the graph.
    function graphX(curveX) { return inner + curveX * (outer - inner) }
    function curveX(graphX) { return (graphX - inner) / (outer - inner) }

    function setPoint(index, x, y) {
        const list = []
        for (let i = 0; i < points.length; ++i)
            list.push(i === index ? [x, y] : [points[i][0], points[i][1]])
        backend.setCurvePoints(side, list)
    }
    function removePoint(index) {
        const list = []
        for (let i = 0; i < points.length; ++i)
            if (i !== index)
                list.push([points[i][0], points[i][1]])
        backend.setCurvePoints(side, list)
        backend.commitEdit()
    }
    function addPoint(gx, gy) {
        if (!custom)
            backend.setStick(side, "curve", "custom")
        const current = side === "left" ? backend.profile.leftStick.points : backend.profile.rightStick.points
        if (current.length >= 8)
            return
        const list = current.map(p => [p[0], p[1]])
        list.push([Math.max(0.01, Math.min(0.99, curveX(gx))), Math.max(0, Math.min(1, gy))])
        backend.setCurvePoints(side, list)
        backend.commitEdit()
    }

    implicitWidth: 320
    implicitHeight: 320

    // The plot, square, left of center so the axis labels fit.
    Rectangle {
        id: plot
        x: root.padLeft + (root.width - root.padLeft - root.padRight - root.plotSize) / 2
        y: root.padTop
        width: root.plotSize
        height: root.plotSize
        color: theme.well
        border.color: theme.line
        radius: Math.min(4, theme.radius)

        // Grid at quarters.
        Repeater {
            model: 3
            delegate: Item {
                required property int index
                Rectangle { x: (index + 1) * plot.width / 4; y: 0; width: 1; height: plot.height; color: theme.line }
                Rectangle { x: 0; y: (index + 1) * plot.height / 4; width: plot.width; height: 1; color: theme.line }
            }
        }

        // The deadzones.
        Rectangle {
            x: 1; y: 1
            width: Math.max(0, root.inner * plot.width - 1)
            height: plot.height - 2
            color: theme.faint
            opacity: 0.18
        }
        Rectangle {
            x: root.outer * plot.width
            y: 1
            width: Math.max(0, (1 - root.outer) * plot.width - 1)
            height: plot.height - 2
            color: theme.faint
            opacity: 0.18
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            onDoubleClicked: mouse => root.addPoint(mouse.x / plot.width, 1 - mouse.y / plot.height)
        }
    }

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        // One to one, for reference.
        ShapePath {
            strokeColor: theme.lineStrong
            strokeWidth: 1
            strokeStyle: ShapePath.DashLine
            dashPattern: [3, 3]
            fillColor: "transparent"
            startX: root.px(0); startY: root.py(0)
            PathLine { x: root.px(1); y: root.py(1) }
        }

        ShapePath {
            strokeColor: theme.accent
            strokeWidth: 2.5
            fillColor: "transparent"
            joinStyle: ShapePath.RoundJoin
            capStyle: ShapePath.RoundCap
            PathPolyline {
                path: {
                    const list = []
                    const n = root.samples.length - 1
                    for (let i = 0; i <= n; ++i)
                        list.push(Qt.point(root.px(i / n), root.py(root.samples[i])))
                    return list
                }
            }
        }
    }

    // The live stick.
    Rectangle {
        visible: root.liveVisible
        x: root.px(root.liveInput) - 0.5
        y: plot.y
        width: 1
        height: plot.height
        color: theme.accent
        opacity: 0.35
    }
    Rectangle {
        visible: root.liveVisible
        width: 12
        height: 12
        radius: 6
        x: root.px(root.liveInput) - 6
        y: root.py(root.liveOutput) - 6
        color: theme.accent
        border.color: theme.window
        border.width: 2
    }

    // Custom points. The model is a count, so a drag that moves a point does
    // not rebuild the handles under the pointer.
    Repeater {
        model: root.custom ? root.points.length : 0
        delegate: Rectangle {
            id: handle
            required property int index
            readonly property var point: root.points[index] || [0, 0]
            width: 16
            height: 16
            radius: 8
            x: root.px(root.graphX(point[0])) - 8
            y: root.py(point[1]) - 8
            color: drag.pressed || activeFocus ? theme.accent : theme.window
            border.color: theme.accent
            border.width: 2
            activeFocusOnTab: true

            function nudge(dx, dy) {
                const lower = index > 0 ? root.points[index - 1][0] + 0.01 : 0.01
                const upper = index < root.points.length - 1 ? root.points[index + 1][0] - 0.01 : 0.99
                root.setPoint(index, Math.max(lower, Math.min(upper, point[0] + dx)), Math.max(0, Math.min(1, point[1] + dy)))
            }

            Keys.onPressed: event => {
                const step = event.modifiers & Qt.ShiftModifier ? 0.05 : 0.01
                if (event.key === Qt.Key_Left) nudge(-step, 0)
                else if (event.key === Qt.Key_Right) nudge(step, 0)
                else if (event.key === Qt.Key_Up) nudge(0, step)
                else if (event.key === Qt.Key_Down) nudge(0, -step)
                else if (event.key === Qt.Key_Delete || event.key === Qt.Key_Backspace) { root.removePoint(index); return }
                else return
                event.accepted = true
            }
            Keys.onReleased: event => { if (!event.isAutoRepeat) backend.commitEdit() }

            MouseArea {
                id: drag
                anchors.fill: parent
                anchors.margins: -6
                preventStealing: true
                hoverEnabled: true
                cursorShape: Qt.SizeAllCursor
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onPressed: mouse => {
                    handle.forceActiveFocus()
                    if (mouse.button === Qt.RightButton)
                        root.removePoint(handle.index)
                }
                onPositionChanged: mouse => {
                    if (!pressed || !(mouse.buttons & Qt.LeftButton))
                        return
                    const p = mapToItem(plot, mouse.x, mouse.y)
                    const i = handle.index
                    const lower = i > 0 ? root.points[i - 1][0] + 0.01 : 0.01
                    const upper = i < root.points.length - 1 ? root.points[i + 1][0] - 0.01 : 0.99
                    const x = Math.max(lower, Math.min(upper, root.curveX(p.x / plot.width)))
                    const y = Math.max(0, Math.min(1, 1 - p.y / plot.height))
                    root.setPoint(i, x, y)
                }
                onReleased: backend.commitEdit()
            }
        }
    }

    // Axis labels.
    Label {
        x: plot.x - width - 6; y: plot.y - 2
        text: Labels.percent(1, translator.language, Qt.locale())
        color: theme.faint; font.pixelSize: 11
    }
    Label {
        x: plot.x - width - 6; y: plot.y + plot.height - height + 2
        text: Labels.percent(0, translator.language, Qt.locale())
        color: theme.faint; font.pixelSize: 11
    }
    Label {
        x: plot.x + plot.width - width; y: plot.y + plot.height + 4
        text: Labels.percent(1, translator.language, Qt.locale())
        color: theme.faint; font.pixelSize: 11
    }
    Label {
        anchors.horizontalCenter: plot.horizontalCenter
        y: plot.y + plot.height + 4
        text: qsTr("Stick")
        color: theme.dim; font.pixelSize: 12
    }
    Label {
        x: plot.x - 26 - width / 2 + height / 2
        y: plot.y + plot.height / 2 - height / 2
        rotation: -90
        text: qsTr("Output")
        color: theme.dim; font.pixelSize: 12
    }
}
