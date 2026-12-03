.pragma library

// Names the user reads for control ids, targets, and states. Bindings that
// call these pass translator.language where they format numbers, so they
// update when the Omarchy language changes.

function control(id) {
    switch (id) {
    case "a": return "A"
    case "b": return "B"
    case "x": return "X"
    case "y": return "Y"
    case "lb": return "LB"
    case "rb": return "RB"
    case "lt": return "LT"
    case "rt": return "RT"
    case "view": return qsTr("View")
    case "menu": return qsTr("Menu")
    case "guide": return qsTr("Xbox button")
    case "share": return qsTr("Share")
    case "ls": return qsTr("Left stick click")
    case "rs": return qsTr("Right stick click")
    case "dpad_up": return qsTr("D-pad up")
    case "dpad_down": return qsTr("D-pad down")
    case "dpad_left": return qsTr("D-pad left")
    case "dpad_right": return qsTr("D-pad right")
    case "p1": return qsTr("Paddle P1")
    case "p2": return qsTr("Paddle P2")
    case "p3": return qsTr("Paddle P3")
    case "p4": return qsTr("Paddle P4")
    }
    return id
}

function controlDetail(id) {
    switch (id) {
    case "p1": return qsTr("Back, upper right")
    case "p2": return qsTr("Back, lower right")
    case "p3": return qsTr("Back, upper left")
    case "p4": return qsTr("Back, lower left")
    case "lb": return qsTr("Left bumper")
    case "rb": return qsTr("Right bumper")
    case "guide": return qsTr("Not remappable, so a profile can never lock you out")
    case "share": return qsTr("The button below the Xbox button")
    }
    return ""
}

function isPaddle(id) { return id.length === 2 && id[0] === "p" }

// What a target string means: "" default, "none", a button id, "key:KEY_*".
function targetKind(target) {
    if (!target) return "default"
    if (target === "none") return "off"
    if (target.indexOf("key:") === 0) return "key"
    return "button"
}

function defaultTarget(source, layer) {
    if (layer === "shift") return qsTr("Same as standard")
    return isPaddle(source) ? qsTr("Nothing") : qsTr("Itself")
}

function target(target, source, layer, keyLabel) {
    switch (targetKind(target)) {
    case "default": return defaultTarget(source, layer)
    case "off": return qsTr("Off")
    case "key": return qsTr("Key %1").arg(keyLabel)
    }
    return control(target)
}

function battery(level) {
    switch (level) {
    case "Full": return qsTr("Full")
    case "High": return qsTr("High")
    case "Normal": return qsTr("Normal")
    case "Low": return qsTr("Low")
    case "Critical": return qsTr("Critical")
    }
    return qsTr("Unknown")
}

function batteryFraction(level) {
    switch (level) {
    case "Full": return 1.0
    case "High": return 0.75
    case "Normal": return 0.5
    case "Low": return 0.25
    case "Critical": return 0.1
    }
    return 0
}

function curve(name) {
    switch (name) {
    case "default": return qsTr("Default")
    case "quick": return qsTr("Quick")
    case "delay": return qsTr("Delay")
    case "steady": return qsTr("Steady")
    case "instant": return qsTr("Instant")
    case "custom": return qsTr("Custom")
    }
    return name
}

function curveDetail(name) {
    switch (name) {
    case "default": return qsTr("Output follows the stick one to one.")
    case "quick": return qsTr("Small moves give more output, for fast turns.")
    case "delay": return qsTr("Small moves give less output, for fine aim.")
    case "steady": return qsTr("Soft at the center and at the edge.")
    case "instant": return qsTr("Any move past the deadzone gives full output.")
    case "custom": return qsTr("Your own curve, from the points on the graph.")
    }
    return ""
}

// A 0..1 value as a percentage in the user's locale.
function percent(value, language, locale) {
    return qsTr("%1%").arg(Math.round(value * 100).toLocaleString(locale, "f", 0))
}
