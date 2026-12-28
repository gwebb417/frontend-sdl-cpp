# projectM SDL frontend (unofficial fork)

A music visualizer for Windows and Linux: projectM shows Milkdrop presets that react to whatever your PC is playing. I
forked it to be able to save favorite presets, then added more features and fixed a number of bugs.

This is not an official projectM release. The original is
[projectM-visualizer/frontend-sdl-cpp](https://github.com/projectM-visualizer/frontend-sdl-cpp).

## Download

Get **v1.6** from the [latest release](https://github.com/gwebb417/frontend-sdl-cpp/releases/latest). Presets and
textures are included.

- **Windows:** unzip `projectMSDL-portable-windows-x64.zip` and run `projectMSDL.exe`. If Windows shows "Windows
  protected your PC", click **More info**, then **Run anyway** (the exe isn't code-signed).
- **Linux (x86_64):** unpack `projectMSDL-portable-linux-x86_64.tar.gz` and run `./projectMSDL`. Needs glibc 2.35 or
  newer, SDL2 and FreeType.

**Updating:** unpack the new version and copy your old `userdata` folder into it. Your settings, favorites and disabled
presets carry over.

### New in v1.6

- The remote control stays signed in after you enter the password once.
- A **Save all settings** button on the remote page.

## Features

**Presets**
- **Favorites:** save presets and play only those.
- **Disabled presets:** hide the ones you don't like, and bring them back later.
- **Preset search** (from upstream PR #139).
- **No stutter on preset switches:** the next preset is loaded in advance.
- **Transition effects:** choose which ones are used, including the new **Beat Pulse** and **Datamosh**.

**Picture**
- **Mirror and zoom** effects.
- **Ambient Speed:** slows down everything a preset animates.
- **Same Speed at Any FPS:** presets no longer run faster at higher frame rates.
- **Spout output** for OBS (Windows).

**Sound**
- **Beat Sensitivity** that works, plus separate Bass, Mid and Treble Sensitivity.
- **Frequency bands** that match real bass, mids and treble. The original Milkdrop bands and custom ranges are available.
- **Linux** visualizes what's playing by default, instead of the microphone.

**App**
- **Remote control** from your phone's browser.
- **Portable mode:** with a `portable.txt` file next to the program (included in the downloads), everything is stored in
  its `userdata` folder. Without it, `%APPDATA%\projectM` or `~/.config/projectM` is used.
- **Settings window** with type-in values. Most changes apply immediately; click **Save Settings** to keep them.
- **FPS counter** with optional frame times, and on-screen messages in any corner.

## Keys

Also listed in the app under **Help > Quick Help**.

| Key | Action |
|---|---|
| ESC | Show or hide the menu |
| N / P | Next / previous preset (SHIFT: smooth transition) |
| R | Random preset |
| BACKSPACE | Back to the last preset played |
| SPACE | Lock or unlock the current preset |
| Y | Shuffle on/off |
| ENTER | Search presets; ENTER again plays the selected one |
| **S** | **Save the preset to favorites** |
| **F** | **Favorites only / all presets** |
| **DEL** | **Disable the preset** (in favorites: remove it; in disabled presets: re-enable it) |
| **CTRL-DEL** | **Disabled presets only / all presets** |
| **CTRL-Z** | **Undo the last save, removal, disable or re-enable** (up to 20) |
| UP / DOWN | Beat Sensitivity |
| LEFT / RIGHT | Ambient Speed |
| M | Next mirror mode |
| + / - | Zoom |
| A | Aspect correction on/off |
| CTRL-F | Fullscreen |
| CTRL-M | Move to the next display |
| CTRL-I | Next audio input device |
| CTRL-C | Copy the preset's path |
| CTRL-S | Settings |
| CTRL-Q | Quit |

Favorites are copies, stored in `userdata/favorites`. Disabling a preset moves its file to `userdata/disabled`, and it
stays disabled after an update.

## Remote control

Switch presets, manage favorites and change transitions, effects and music reaction from your phone.

1. In **Settings > Remote / Spout** (Linux: **Remote Control**), turn on **Enable Remote Control** and **Allow Other
   Devices**, then set a **Password** and press Enter. If Windows asks, allow private networks.
2. On your phone, in the same Wi-Fi, open the address shown in the settings, e.g. `http://192.168.1.20:8765`.
3. Enter the password. The device stays signed in for up to 400 days, or until you change the password. On an iPhone, a
   home-screen icon signs in separately from Safari.

The connection isn't encrypted, so only use this in your home network. Without **Allow Other Devices**, the page only
opens on the PC itself.

Changes last until projectM closes. **Save all settings** at the bottom of the page keeps them, along with all other
current projectM settings.

**Edit layout** lets you move, hide and rename buttons, change their size and colors, and create your own buttons that
run several steps. The layout is shared by all your devices.

## Spout output (OBS)

Sends the picture directly to OBS, without menus or messages, even while projectM is minimized (Windows only).

1. Install the [OBS Spout2 plugin](https://github.com/Off-World-Live/obs-spout2-plugin/releases/latest).
2. In projectM, turn on **Options > Spout Output**.
3. In OBS, add a **Spout2 Capture** source and pick **projectM**.

## Bug fixes

Fixed in the original code:

- Beat Sensitivity had no effect.
- The app could freeze when switching presets, mostly on Linux.
- Linux: the app could close when switching fullscreen on or off.
- Windows: no presets were found in folders with characters like ä, ö or ü.
- Windows: command-line options like `--presetPath` were ignored.
- The FPS limit was inaccurate (60 gave about 62.5).
- Presets stopped changing with a Transition Duration of 0.
- Transition effects could flash again at the end of a transition.
- Random and shuffle could pick the preset already playing.
- Broken presets left the wrong name in the title.
- Broken texture files were read again on every frame.
- OBS Game Capture showed wrong colors.
- "Enable Hard Cuts" changed aspect correction instead.
- "Play Next Preset" went to the previous preset.
- "Exclusive Mode Resolution" and Ctrl+S did nothing.
- On-screen messages disappeared instantly.
- The UI scale only affected on-screen messages, and Reset buttons were cut off at larger scales.
- The mouse was offset in the UI on some multi-monitor setups and in borderless windows.
- Built-in defaults didn't match the config file, and the Adaptive VSync description was misleading.
- Copied preset paths contained a double slash.

## Building

See [BUILDING.md](BUILDING.md) for Windows, Linux and macOS, and for the changes made to libprojectM.

## Credits and license

- [projectM](https://github.com/projectM-visualizer) by the projectM team
- Presets: [Cream of the Crop](https://github.com/projectM-visualizer/presets-cream-of-the-crop) by Jason Fletcher,
  about 9,800 presets
- Textures: [Milkdrop texture pack](https://github.com/projectM-visualizer/presets-milkdrop-texture-pack)
- Beat Pulse and Datamosh: [C06alt1/projectm_ext](https://github.com/C06alt1/projectm_ext) (LGPL 2.1)
- Texture fix: [iceyaye/projectm](https://github.com/iceyaye/projectm)
- Spout output: [Spout2](https://github.com/leadedge/Spout2) (BSD 2-Clause)

Licensed under the GNU GPL 3.0, see [LICENSE.md](LICENSE.md).
