.pragma library

// Where the Mapping page puts the controller art and the tiles around it, as
// in Xbox Accessories: the front on the left, the back on the right, a row
// of tiles above and below each, and the d-pad tiles in a column on the left.
// The art itself is in viewBox units (ControllerGeometry.js); everything here
// turns those into pixels for one page size.

// The tile groups. Each tile sits as close to its control as the tiles
// beside it allow.
var groups = [
    { view: "front", side: "top", ids: ["ls", "view", "share", "menu", "x", "y", "a", "b"] },
    { view: "front", side: "left", ids: ["dpad_up", "dpad_left", "dpad_down", "dpad_right"] },
    { view: "front", side: "bottom", ids: ["rs"] },
    { view: "back", side: "top", ids: ["rt", "rb", "lb", "lt"] },
    { view: "back", side: "bottom", ids: ["p1", "p2", "p3", "p4"] }
]

// The part of each viewBox the controller covers. The views overlap by
// `overlap` units, since the art has empty space at its sides.
var content = { left: 20, right: 980, top: 30, bottom: 700 }
var overlap = 40

// Tile sizes in pixels, and the tile size as a share of a viewBox unit.
var tileMin = 44
var tileMax = 64
var tilePerUnit = 0.1

// Puts items of `size` along a line, each as near its wish as it can be
// without overlap, inside [low, high]. Items keep their order. Overlapping
// items form a cluster centred on the mean of their wishes.
function pack(wishes, size, gap, low, high) {
    var pitch = size + gap
    var clusters = []
    for (var i = 0; i < wishes.length; ++i) {
        clusters.push({ first: i, count: 1, sum: wishes[i], start: wishes[i] })
        while (clusters.length > 1) {
            var b = clusters[clusters.length - 1]
            var a = clusters[clusters.length - 2]
            if (a.start + a.count * pitch <= b.start)
                break
            a.count += b.count
            a.sum += b.sum
            // The cluster's centre is the mean wish.
            a.start = a.sum / a.count - pitch * (a.count - 1) / 2
            clusters.pop()
        }
    }
    var out = []
    for (var c = 0; c < clusters.length; ++c)
        for (var j = 0; j < clusters[c].count; ++j)
            out.push(clusters[c].start + j * pitch)
    // Keep the line inside its bounds, first from the high end, then the low.
    var n = out.length
    for (var h = n - 1; h >= 0; --h) {
        var limit = high - size / 2 - (n - 1 - h) * pitch
        if (out[h] > limit)
            out[h] = limit
    }
    for (var l = 0; l < n; ++l) {
        var floor = low + size / 2 + l * pitch
        if (out[l] < floor)
            out[l] = floor
    }
    return out
}

// Lays out the page: `width` x `height` pixels, anchors per view. Returns the
// scale, both views' rectangles, the tile size, and every tile with its
// centre, its anchor, and the path of its leader line.
function layout(width, height, front, back) {
    var unitsWide = 2000 - overlap - content.left - (1000 - content.right)
    var unitsHigh = content.bottom - content.top
    var tile = tileMax
    var gapRow = 0, gapCol = 0, scale = 0
    // The tile size depends on the scale and the scale on the room the
    // tiles leave, so settle them in a few rounds.
    for (var round = 0; round < 3; ++round) {
        gapRow = Math.round(tile * 0.45)
        gapCol = Math.round(tile * 1.1)
        var sw = (width - tile - gapCol) / unitsWide
        var sh = (height - 2 * (tile + gapRow)) / unitsHigh
        scale = Math.max(0.05, Math.min(sw, sh))
        tile = Math.round(Math.max(tileMin, Math.min(tileMax, scale * 1000 * tilePerUnit)))
    }
    var gap = Math.max(6, Math.round(tile * 0.14))

    var total = tile + gapCol + unitsWide * scale
    var left = Math.max(0, (width - total) / 2)
    var top = Math.max(0, (height - (2 * (tile + gapRow) + unitsHigh * scale)) / 2)
    // Pixel origin of each viewBox.
    var fx = left + tile + gapCol - content.left * scale
    var fy = top + tile + gapRow - content.top * scale
    var bx = fx + (1000 - overlap) * scale
    var views = {
        front: { x: fx, y: fy, width: 1000 * scale, height: 720 * scale },
        back: { x: bx, y: fy, width: 1000 * scale, height: 720 * scale }
    }
    var middle = fx + (1000 - overlap / 2) * scale

    var anchors = { front: front, back: back }
    var tiles = []
    for (var g = 0; g < groups.length; ++g) {
        var group = groups[g]
        var view = views[group.view]
        var map = anchors[group.view]
        var ids = group.ids.slice()
        // A row follows its controls from left to right, so no two leader
        // lines cross. The d-pad column keeps the order of Xbox Accessories.
        if (group.side !== "left")
            ids = ids.map(function (id, i) { return { id: id, i: i, x: (map[id] || { x: 500 }).x } })
                     .sort(function (a, b) { return a.x - b.x || a.i - b.i })
                     .map(function (e) { return e.id })
        var points = []
        for (var i = 0; i < ids.length; ++i) {
            var a = map[ids[i]] || { x: 500, y: 360, r: 0 }
            points.push({ x: view.x + a.x * scale, y: view.y + a.y * scale, r: a.r * scale })
        }
        var centres
        if (group.side === "left") {
            centres = pack(points.map(function (p) { return p.y }), tile, gap, top, height - top)
        } else {
            var low = group.view === "front" ? left : middle + gap / 2
            var high = group.view === "front" ? middle - gap / 2 : width
            centres = pack(points.map(function (p) { return p.x }), tile, gap, low, high)
        }
        for (var t = 0; t < ids.length; ++t) {
            var p = points[t]
            var cx, cy, path
            if (group.side === "left") {
                cx = left + tile / 2
                cy = centres[t]
                // Across to just short of the art, then straight in.
                var ex = left + tile + gapCol * 0.7
                path = [Qt.point(cx + tile / 2, cy), Qt.point(ex, cy), Qt.point(p.x, p.y)]
            } else {
                cx = centres[t]
                var up = group.side === "top"
                cy = up ? view.y + content.top * scale - gapRow - tile / 2
                        : view.y + content.bottom * scale + gapRow + tile / 2
                var sy = up ? cy + tile / 2 : cy - tile / 2
                // Across on a slant, then straight into the control.
                var ey = sy + (p.y - sy) * 0.65
                path = [Qt.point(cx, sy), Qt.point(p.x, ey), Qt.point(p.x, p.y)]
            }
            tiles.push({ id: ids[t], view: group.view, side: group.side,
                         x: cx - tile / 2, y: cy - tile / 2, anchor: p, path: path })
        }
    }
    return { scale: scale, tile: tile, views: views, tiles: tiles }
}

// The tile to go to from `from` with an arrow key: the nearest one in that
// direction, with distance off the axis counted double.
function neighbour(tiles, from, dx, dy) {
    var origin = null
    for (var i = 0; i < tiles.length; ++i)
        if (tiles[i].id === from)
            origin = tiles[i]
    if (!origin)
        return tiles.length > 0 ? tiles[0].id : ""
    var best = "", bestScore = Infinity
    for (var j = 0; j < tiles.length; ++j) {
        var t = tiles[j]
        var vx = t.x - origin.x, vy = t.y - origin.y
        var along = vx * dx + vy * dy
        if (along <= 0.5)
            continue
        var across = Math.abs(vx * dy) + Math.abs(vy * dx)
        var score = along + 2 * across
        if (score < bestScore) {
            bestScore = score
            best = t.id
        }
    }
    return best
}

// The glyph a target string shows: a button id, "key", or "none".
function glyphFor(source, target, layer) {
    if (!target)
        return layer === "shift" ? "" : (source.length === 2 && source[0] === "p" ? "none" : source)
    if (target === "none")
        return "none"
    if (target.indexOf("key:") === 0)
        return "key"
    return target
}

