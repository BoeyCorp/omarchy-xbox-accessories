import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A page's column. It sits in the middle of the page, at most
// `maxContentWidth` wide, and scrolls when a small window cannot fit what the
// page needs.
ScrollView {
    id: root

    default property alias content: column.data
    property real maxContentWidth: 680
    property real sideMargin: 32

    contentWidth: availableWidth
    clip: true

    ColumnLayout {
        id: column
        width: Math.max(0, Math.min(root.maxContentWidth, root.availableWidth - 2 * root.sideMargin))
        x: (root.availableWidth - width) / 2
        height: Math.max(implicitHeight, root.availableHeight)
        spacing: 12
    }
}
