<img src="pkgbuild/omarchy-xbox-accessories.svg" width="64" height="64" alt="">

# Xbox Accessories for Omarchy

Configure an Xbox Elite Series 2 controller on Omarchy, like the Xbox
Accessories app on Windows: remap the buttons and the four back paddles, add a
shift layer, shape the sticks and triggers, and set vibration and the guide
button light. Profiles switch from the window or the command line.

![Xbox Accessories, editing the buttons of a profile](assets/screenshot.png)

## How it works

The controller keeps its own settings. A small service,
`omarchy-xbox-accessories daemon`, takes the controller for itself and sends a
remapped copy to games as a virtual Xbox controller (and a virtual keyboard,
for buttons mapped to keys). Games see only the virtual controller.

Version 1 supports the Elite Series 2 on the Xbox Wireless Adapter or a USB
cable, through the [`xone`](https://github.com/dlundqvist/xone) driver.
Bluetooth (`xpadneo`) is planned for version 2. Profiles are not written to
the controller's own memory.

## Install

```sh
bin/install
systemctl --user enable --now omarchy-xbox-accessories
```

Then reconnect the controller and open **Xbox Accessories** from the app
launcher (`Super + Space`).

- The guide button light needs write access to its sysfs file. The package's
  udev rule gives it to the `input` group; add yourself with
  `sudo usermod -aG input $USER` if you are not in it.
- Turn off Steam Input for Xbox controllers, or Steam and the service both
  try to take the controller. The window says so when it cannot take it.

## Keyboard

| Keys | Action |
|---|---|
| `?` | Show or hide the shortcut list |
| `1`–`6` | Mapping, Left stick, Right stick, Triggers, Vibration, Brightness |
| `Ctrl+P` | Show the profiles, or go back to the profile (the back arrow does the same) |
| `Ctrl+S` | Save the profile |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / redo |
| `Ctrl+R` | Revert to the saved profile |
| `T` | Test vibration |
| `Ctrl+N` | New profile |
| `Ctrl+I` / `Ctrl+E` | Import / export a profile |
| `←` `→` `↑` `↓` | Move between the buttons (Mapping) |
| `↑` `↓` | Move through a list |
| `Enter` | Map the button (Mapping), open the profile (Profiles), or wait for a key (key field) |
| `F2` | Rename the profile (Profiles) |
| `Delete` | Delete the profile (Profiles), or the selected curve point |
| `Esc` | Close the mapping panel, a dialog, or the shortcut list |
| `Q` | Quit, after it asks about unsaved changes |

Edits apply to the controller at once, so you can feel them in a game. Save
to keep them.

## Command line

```text
omarchy-xbox-accessories status [--json]
omarchy-xbox-accessories profile list [--json]
omarchy-xbox-accessories profile activate <name>
omarchy-xbox-accessories profile show <name>
omarchy-xbox-accessories profile export <name> <file>
omarchy-xbox-accessories profile import <file> [<name>] [--force]
omarchy-xbox-accessories skill install
```

Each command exits 0 or 1 and writes errors to stderr. `skill install` adds a
short skill so coding agents can drive these commands.

Profiles are JSON files in `~/.config/omarchy-xbox-accessories/profiles/`.
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) describes the format and the
D-Bus API.

## Develop

```sh
bin/build   # build/omarchy-xbox-accessories
bin/test    # Qt Test suite, offscreen
```

## License

MIT. The theme and translator code follow Omacut and Monologue by David
Heinemeier Hansson.
