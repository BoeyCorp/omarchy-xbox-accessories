# Architecture

One binary, `omarchy-xbox-accessories`, in three modes:

| Command | Mode | Entry |
|---|---|---|
| `omarchy-xbox-accessories` or `… open` | Qt Quick GUI | `src/gui.cpp` |
| `… daemon` | Remap service, run by the systemd user unit | `src/daemon.cpp` |
| `… status`, `… profile …`, `… skill install` | CLI, no display | `src/cli.cpp` |

```text
 Elite Series 2 ──evdev, EVIOCGRAB──▶ daemon ──uinput──▶ "Xbox Accessories Virtual Controller" ──▶ games
 (xone, dongle/USB)                     │  └─uinput──▶ "Xbox Accessories Virtual Keyboard"
                                        │
                   session D-Bus  org.omarchy.XboxAccessories
                                        │
                              GUI (Backend) and CLI
```

v1 supports the Xbox Wireless Adapter and USB (the `xone` driver) only.
Bluetooth (`xpadneo`) is v2.

## Files

| File | Job |
|---|---|
| `src/controls.h` | Control ids and their evdev codes. |
| `src/profile.{h,cpp}` | `Profile` data, JSON, and `ProfileStore` (atomic saves). |
| `src/remapper.{h,cpp}` | Pure event transform. No I/O. |
| `src/evdevdevice.{h,cpp}` | Finds the controller with udev, opens and grabs it, reads events. |
| `src/uinputdevice.{h,cpp}` | Creates the virtual controller and keyboard, forwards force feedback. |
| `src/daemon.{h,cpp}` | Glues the above, owns the D-Bus service, the active profile, battery, LED. |
| `src/cli.{h,cpp}` | CLI commands, which talk to the daemon over D-Bus or read profiles directly. |
| `src/backend.{h,cpp}` | GUI state: D-Bus client, profile editing. |
| `src/*.qml` | GUI layout. |

## Device facts (xone 0.5.8, kernel 7.2, Elite Series 2 `045e:0b00`)

- Event device name `Microsoft Xbox Controller`, `phys` starts with `gip`, bus `0x0006`.
- Keys: `BTN_A B X Y TL TR SELECT START MODE THUMBL THUMBR`, `KEY_RECORD`
  (share), `BTN_GRIPL GRIPR GRIPL2 GRIPR2` (paddles).
- Axes: `ABS_X Y RX RY` sticks −32768..32767, `ABS_Z RZ` triggers 0..1023,
  `ABS_HAT0X/Y` the d-pad −1..1. Force feedback: `FF_RUMBLE`.
- Battery: `/sys/class/power_supply/gip*/capacity_level` and `status`.
- Guide LED: `/sys/class/leds/gip*:white:status/brightness` (0..`max_brightness`,
  50) and `mode`. Root-owned; the package's udev rule gives the `input` group
  write access.
- The controller has no hidraw node on xone, so EVIOCGRAB hides it from SDL
  and games completely.

## Profile JSON

`~/.config/omarchy-xbox-accessories/profiles/<name>.json`, names
`[a-z0-9_-]{1,64}`. The active profile name is in
`~/.config/omarchy-xbox-accessories/active`. Every key except `version` is
optional and takes the default shown.

```json
{
  "version": 1,
  "name": "Default",
  "buttons": { "p1": "a", "p2": "key:KEY_SPACE", "view": "none" },
  "shift": { "button": "p4", "buttons": { "a": "x" } },
  "sticks": {
    "left":  { "innerDeadzone": 0.05, "outerDeadzone": 1.0, "curve": "default", "invertY": false },
    "right": { "innerDeadzone": 0.05, "outerDeadzone": 1.0, "curve": "custom",
               "points": [[0.25, 0.1], [0.5, 0.4], [0.75, 0.7]], "invertY": false }
  },
  "triggers": {
    "left":  { "innerDeadzone": 0.0, "outerDeadzone": 1.0 },
    "right": { "innerDeadzone": 0.0, "outerDeadzone": 0.3 }
  },
  "swapSticks": false,
  "swapTriggers": false,
  "vibration": { "enabled": true, "intensity": 1.0 },
  "led": { "brightness": 20 }
}
```

- `curve` is one of `default`, `quick`, `delay`, `steady`, `instant`,
  `custom`. A custom curve gives up to 8 points between (0,0) and (1,1),
  sorted by x; the curve runs straight between them.
- The shift button itself sends nothing while it is the shift button.
- The guide button cannot be remapped or turned off, so a profile can never
  lock the user out of the Xbox button.

## D-Bus API

Service `org.omarchy.XboxAccessories` on the session bus, object
`/org/omarchy/XboxAccessories`, interface `org.omarchy.XboxAccessories1`.
JSON travels as strings, so the GUI, CLI, and `busctl` share one format.

### Properties (read-only, `PropertiesChanged` on change)

| Name | Type | Meaning |
|---|---|---|
| `Connected` | `b` | A supported controller is open. |
| `Grabbed` | `b` | The daemon holds the controller exclusively and remaps it. |
| `DeviceName` | `s` | For example `Xbox Elite Series 2`. |
| `Battery` | `s` | `capacity_level`: `Full`, `High`, `Normal`, `Low`, `Critical`, `Unknown`, or `""`. |
| `Charging` | `b` | `status` is `Charging`. |
| `ActiveProfile` | `s` | Profile file name. |
| `Profiles` | `as` | Profile file names, sorted. |
| `Error` | `s` | `""`, or one sentence for the user (for example no permission on `/dev/uinput`). |

### Methods

| Signature | Effect |
|---|---|
| `Status() → s` | All properties as one JSON object (the CLI's `status --json`). |
| `ActivateProfile(s name)` | Load it, apply it, store it as active. D-Bus error on a bad name. |
| `ReloadProfiles()` | Re-read the directory and the active file (after the GUI saves). |
| `PreviewProfile(s json)` | Apply unsaved JSON live, until the next Activate or Reload, or until the caller leaves the bus. |
| `TestRumble(d strength, u ms)` | Rumble the physical pad. |
| `SetLedBrightness(i value)` | Set the guide LED now, without a profile change. |

### Signals

| Signature | Meaning |
|---|---|
| `InputState(a{si} values)` | The physical state, at most 60 times a second, only while it changes. Keys are control ids from `controls.h`; buttons 0/1, `left_stick_x` etc. −32768..32767, `lt`/`rt` 0..1023. Paddles included. |

## Lifecycle

1. The systemd user unit `omarchy-xbox-accessories.service` runs `… daemon`.
2. The daemon watches udev for `045e:0b00` event devices whose `phys` starts
   with `gip`, opens the first, reads its axis ranges, creates the virtual
   devices, grabs the physical one, and applies the active profile.
3. On a disconnect it releases all outputs, destroys the virtual devices, and
   waits for the next connect.
4. It never reads its own virtual devices (it skips devices with its own
   names and `phys`).
5. On SIGTERM it releases outputs and the grab before exit.
