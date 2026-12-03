.pragma library

// Where each control sits on the controller art, in the coordinates of the
// art files' canvas (src/art/elite-front.png and elite-back.png are both
// 1000 x 720). x and y are the centre of the control; r is the radius a
// click or a live highlight covers. The art and these numbers change
// together: whoever replaces the art updates this file.

var width = 1000
var height = 720

// Seen from the front: face buttons, sticks, d-pad, and the centre buttons.
// The d-pad entries sit on the four edges of the d-pad disc. left_stick and
// right_stick are the stick caps (for live position); ls and rs are the same
// places, as the stick clicks.
var front = {
    "a":           { x: 750, y: 277, r: 30 },
    "b":           { x: 815, y: 213, r: 30 },
    "x":           { x: 684, y: 213, r: 30 },
    "y":           { x: 750, y: 151, r: 30 },
    "view":        { x: 430, y: 212, r: 18 },
    "menu":        { x: 571, y: 212, r: 18 },
    "guide":       { x: 501, y: 114, r: 34 },
    "share":       { x: 500, y: 264, r: 16 },
    "ls":          { x: 250, y: 209, r: 46 },
    "rs":          { x: 630, y: 362, r: 46 },
    "left_stick":  { x: 250, y: 209, r: 46 },
    "right_stick": { x: 630, y: 362, r: 46 },
    "dpad_up":     { x: 372, y: 321, r: 22 },
    "dpad_down":   { x: 372, y: 419, r: 22 },
    "dpad_left":   { x: 324, y: 370, r: 22 },
    "dpad_right":  { x: 421, y: 370, r: 22 }
}

// Seen from the back, as in Xbox Accessories: the controller's right side is
// on the left of the picture. P1 upper right, P2 lower right, P3 upper left,
// P4 lower left, as the player holds it.
var back = {
    "lb": { x: 682, y: 56, r: 26 },
    "rb": { x: 318, y: 56, r: 26 },
    "lt": { x: 772, y: 94, r: 42 },
    "rt": { x: 226, y: 94, r: 42 },
    "p1": { x: 334, y: 369, r: 24 },
    "p2": { x: 284, y: 464, r: 24 },
    "p3": { x: 666, y: 369, r: 24 },
    "p4": { x: 716, y: 464, r: 24 }
}
