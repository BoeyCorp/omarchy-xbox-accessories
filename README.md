<img src="share/omarchy-xbox-accessories.svg" width="64" height="64" alt="">

# Xbox Accessories for Omarchy

Configure an Xbox Elite Series 2 controller on Omarchy, like the Xbox
Accessories app on Windows: remap the buttons and the four back paddles, add a
shift layer, shape the sticks and triggers, and set vibration and the guide
button light. Profiles switch from the window or the command line.

![Xbox Accessories, the buttons of a profile](assets/screenshots/mapping.png)

## Features

- **Button mapping.** Remap every button and the four back paddles (P1–P4) to
  another controller button, a keyboard key, or nothing. The front and back of
  the controller show where each button is.
- **Shift layer.** Hold one button to give the other buttons a second mapping.
- **Sticks.** Six response curves (Default, Quick, Delay, Steady, Instant, and
  Custom), a custom curve that you draw with up to eight points, inner and
  outer deadzones, Invert Y, and Swap sticks.
- **Triggers.** Set the start and the end of each trigger, for a hair trigger,
  and swap the triggers. The bars show the trigger live.
- **Vibration.** Turn rumble on or off, set its intensity, and test it.
- **Guide button light.** Set the brightness of the Xbox button.
- **Profiles.** Make, rename, import, export, and delete profiles, and pick
  the live one. Edits apply live, so you can feel them in a game before you
  save.
- **Live status.** The window shows the connection, the battery level, and a
  clear message when the service, a permission, or the driver is missing.
- **Omarchy native.** The window follows the Omarchy theme (light and dark),
  the window rounding, and the Omarchy language (50 languages, right to left
  included), live. Every action has a keyboard shortcut.
- **Command line and agents.** Every profile action works without a window,
  and `skill install` adds a skill for coding agents.

| Sticks | Triggers |
|---|---|
| ![The response curve of the right stick](assets/screenshots/sticks.png) | ![The range of each trigger](assets/screenshots/triggers.png) |
| **Vibration** | **Keyboard shortcuts** |
| ![Vibration settings](assets/screenshots/vibration.png) | ![The shortcut list](assets/screenshots/shortcuts.png) |

The window also follows light themes:

![The left stick on the Catppuccin Latte theme](assets/screenshots/light-theme.png)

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

The package is on its way to the Omarchy package repository. Until then,
build and install it from source:

```sh
bin/build
sudo cmake --install build --prefix /usr
systemctl --user enable --now omarchy-xbox-accessories
```

Then reconnect the controller and open **Xbox Accessories** from the app
launcher (`Super + Space`).

- The service and the udev rule work only from an install under `/usr`. An
  install with `--prefix ~/.local` adds the window to the launcher, but not
  the service.
- The guide button light needs write access to its sysfs file. The udev rule
  gives it to the `input` group. If you are not in that group, add yourself
  with `sudo usermod -aG input $USER`.
- Turn off Steam Input for Xbox controllers. If you do not, Steam and the
  service both try to take the controller. The window tells you when the
  service cannot take it.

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

## Themed icons

`share/icons/arcade/` and `share/icons/papercraft/` hold the app icon for
Omarchy's Arcade and Papercraft icon sets. The install puts them in
`/usr/share/omarchy/icons/`, beside Omarchy's own icons, and Omarchy draws
them in the theme's colors. They show at the next theme or icon set change.
To show them at once, run `omarchy-theme-set-icons`.

## Develop

```sh
bin/build   # build/omarchy-xbox-accessories
bin/test    # the Qt Test suite, offscreen
```

`omarchy agent look app -- ./build/omarchy-xbox-accessories` draws the window
offscreen and saves a screenshot.

## License

MIT. The theme and translator code follow Omacut and Monologue by David
Heinemeier Hansson.
