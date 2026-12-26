# D2DX

This repository ([sk2001/d2dx](https://github.com/sk2001/d2dx)) is a fork of [bolrog/d2dx](https://github.com/bolrog/d2dx), the original D2DX project by Bolrog, and adds an in-game settings menu and more options (see [Settings (this fork)](#settings-this-fork)). Releases of this version are on the [releases page](https://github.com/sk2001/d2dx/releases). The text below comes from the original project unless it says otherwise.

D2DX is a Glide-wrapper and mod that makes the classic Diablo II/LoD run well on modern PCs, while honoring the original look and feel of the game.
Play in a window or in fullscreen, glitch-free, with or without enhancements like widescreen, true high framerate and anti-aliasing.

Original project version: 0.99.529

**Original project: want to help out?** Take the one-question game version poll: https://strawpoll.com/w4y72p4f6

Update July 2021: I have been too busy to work on D2DX for a while, but hope to resume shortly.

## Features
  - Turns the game into a well behaved DirectX 11 title on Windows 10 (also 7, 8 and 8.1).
  - High quality scaling to fit modern screen sizes, including [widescreen aspect ratios](https://raw.githubusercontent.com/sk2001/d2dx/main/screenshots/d2dx2.png).
  - High FPS mod using motion prediction, bypassing the internal 25 fps limit. Play at 60 fps and higher! ([video](https://imgur.com/a/J1F8Ctb))
  - [Anti-aliasing](https://github.com/bolrog/d2dx/wiki/Screenshots#anti-aliasing) (original wiki) of specific jagged edges in the game (sprites, walls, some floors).
  - Seamless windowed/fullscreen switching with (ALT-Enter).
  - Improved fullscreen: instant ALT-TAB and low latency.
  - Improved windowed mode.
  - Proper gamma/contrast.
  - Fixes a few window-related glitches in Diablo II itself.

### Video Showcasing Motion Prediction
  [FPS increase in menus, FPS increase for projectiles, monsters, +more](https://imgur.com/a/J1F8Ctb)

## Upcoming
  - Suggestions welcome!

## Requirements
  - Diablo 2: LoD (see Compatibility section below).
  - Windows 7 SP1 and above (10 recommended for latency improvements).
  - A CPU with SSE2 support.
  - Integrated graphics or discrete GPU with DirectX 10.1 support.

## Compatibility
Game versions supported:
  - All features: 1.09d, 1.13c, 1.13d and 1.14d.
  - Without resolution switching: 1.10f, 1.12.
  - Other versions are unsupported, will display a warning at startup and exhibit glitches.

For compatibility with mods, see the [original D2DX wiki](https://github.com/bolrog/d2dx/wiki/Compatibility-with-other-mods).

## Documentation
  This readme contains basic information to get you started. See the [original D2DX wiki](https://github.com/bolrog/d2dx/wiki/) for more documentation (this repository has no wiki; the settings added here are documented below).

## Installation
  Copy the included "glide3x.dll" into your Diablo II folder.
  
  Note that in some cases you may have to also download and install the Visual C++ runtime library from Microsoft: https://aka.ms/vs/16/release/vc_redist.x86.exe

## Usage
To start the game with D2DX enabled, just provide -3dfx, e.g.
  ```
  Game.exe -3dfx
  ```
Windowed/fullscreen mode can be switched at any time by pressing ALT-Enter (this fork cycles through framed window, borderless window and fullscreen). The normal -w command-line option works too.

Many of the default settings of D2DX can be changed. For a full list of command-line options and how to use a configuration file, see the [original D2DX wiki](https://github.com/bolrog/d2dx/wiki/) and [Settings (this fork)](#settings-this-fork) below.

## Settings (this fork)

This repository, [sk2001/d2dx](https://github.com/sk2001/d2dx), is a fork of [bolrog/d2dx](https://github.com/bolrog/d2dx) and adds an in-game settings menu and more options. Everything below is specific to this version; the original features are described above and in the [original wiki](https://github.com/bolrog/d2dx/wiki/).

### In-game menu

Press **CTRL-F1** during the game to open the settings menu (ESC or the same shortcut closes it). While it is open, the mouse and keyboard do not reach the game. Almost every setting can be changed live. A setting marked with `(restart)` takes effect the next time the game starts.

The menu is available in English (the default) and French. Choose the language in the list at the right of the profile bar: it is a setting of the profile (`language`), so save the profile to keep it.

The settings are grouped in tabs: **Display** (window, scaling, game size), **Image**, **Performance**, **Counter** (FPS counter and menu size), **Controls** (hotkeys, mouse) and **Advanced** (fixes, maintenance). Rest the mouse on a setting to read what it does. Settings that do not apply are hidden.

The menu also has:
  - **Save**: writes every setting to the profile in use (the previous file is kept as `<name>.cfg.bak`).
  - **Undo changes**: goes back to the settings of the profile.
  - **Default values**: restores the default settings, after a confirmation (not saved until you click Save; the language is kept).
  - **Export a diagnostic**: writes `logs\d2dx-diagnostic.txt` (version, Windows, GPU, sizes, settings), useful for bug reports.
  - The build version, an optional FPS counter with a graph, and a frame-rate limiter.

To change a hotkey, click it in **Controls** and press the new keys. Letters, digits and other keys the game uses need Ctrl or Alt.

### Hotkeys

| Action | Default | Key in `[keys]` |
|---|---|---|
| Open or close the menu | CTRL-F1 | `menu` |
| Save a screenshot of the game image to the `screenshots` folder | CTRL-F12 | `screenshot` |
| Confine the mouse cursor to the window, or release it | CTRL-F2 | `mouselock` |
| Cycle framed window, borderless window, fullscreen | ALT-Enter | (fixed) |

A hotkey is written as modifiers (`ctrl`, `alt`, `shift`) and one key joined by `+`, for example `"ctrl+alt+f9"`. Keys can be `f1` to `f24`, `a` to `z`, `0` to `9`, or `insert`, `delete`, `home`, `end`, `pageup`, `pagedown`, `pause`, `scrolllock`, `printscreen`, `tab`, `space`, `backspace`, `up`, `down`, `left`, `right`.

### Configuration file

The settings live in **profiles**, one file per profile in the `d2dx-profiles` folder of the game. The bar at the top of the menu shows the profile in use:

  - Choosing another profile loads it at once, and it is the one loaded at the next start. You are asked first if there are unsaved changes.
  - **New**: creates a profile from the settings on screen and switches to it.
  - **Delete**: deletes the profile in use and returns to `Default`, which cannot be deleted.

The first time, D2DX creates the `Default` profile. If there is a `d2dx.cfg` from an earlier version, its settings become `Default`, and the presets of the `d2dx-presets` folder become profiles. These older files are left in place and are not read again.

A profile file has the format of `d2dx-defaults.cfg`, which describes every setting. Missing settings keep their defaults.

**`[window]`**

| Key | Default | Description |
|---|---|---|
| `scale` | `2` | Integer scale of the framed window, 1 to 3. |
| `position` | `[-1,-1]` | Window position. `[-1,-1]` centers it. |
| `frameless` | `true` | Removes the frame of the framed window. |
| `windowed` | `false` | Starts windowed (same as `-w`). |
| `borderless` | `true` | In windowed mode, the window has no frame and fills the work area of the screen. |
| `monitor` | `0` | `0` is the primary monitor (a borderless window follows the monitor it is on). `N` uses the Nth monitor in system order. |
| `alwaysontop` | `false` | Keeps the window above others in windowed modes. |
| `rememberposition` | `true` | Saves the window position to the cfg file after the window is moved. |

**`[game]`**

| Key | Default | Description |
|---|---|---|
| `size` | `[1068,600]` | Game size. `[-1,-1]` lets D2DX choose a size that suits your screen. |
| `filtering` | `9` | `0` sharp, `1` bilinear, `2` Catmull-Rom, `3` sharp at integer scales and Catmull-Rom otherwise, `4` xBR (smooths jagged edges), `5` AMD FSR 1, `6` xBRZ, `7` CRT screen, `8` ScaleFX, `9` Anime4K, `10` Anime4K L (larger network, much more GPU work), `11` ArtCNN (another neural network, much more GPU work), `12` NNEDI3 (neural network that smooths diagonal edges, much more GPU work). In-game text is drawn again without the filter, so that it stays sharp. |
| `oversize` | `true` | Experimental: lets the game size exceed the desktop size. |
| `smoothtextures` | `true` | Smooths sprites and scenery with Scale2x and renders the game at twice its size. In-game text is left as it is. Uses more graphics power. Applies at the next start. |
| `hitchlog` | `true` | Logs the slow frames of a game in `logs\d2dx_hitches.txt` (see below). Advanced tab of the menu. |
| `smaa` | `true` | Uses SMAA instead of FXAA for anti-aliasing (unless `noaa`). Image tab of the menu. |
| `fpslimit` | `0` | Frame-rate cap. `0` means no limit. |
| `autofpslimit` | `false` | Caps the frame rate at the refresh rate of the monitor minus 3 (for example 117 on a 120 Hz screen), which keeps variable refresh rate engaged. Combined with `fpslimit` (the lower one applies). |
| `backgroundfpslimit` | `30` | Frame-rate cap while the window is not focused, 30 to 240. `0` means no limit. Only the display is slowed down, not the game logic. |
| `scaling` | `2` | `0` automatic, `1` integer scale with black bars, `2` proportional, `3` stretched to the window. |
| `sharpness` | `0` | 0 to 100 (percent). Sharpens the displayed image (CAS). With FSR 1, which always sharpens, makes it stronger. |
| `scanlines` | `0` | 0 to 100 (percent). Darkens the gaps between game pixel rows, from a 2x scale. |
| `brightness` | `9` | -50 to 50 (percent). |
| `contrast` | `120` | 50 to 150 (percent). |

**`[keys]`**: `menu`, `screenshot`, `mouselock` (see Hotkeys).

**`[overlay]`**

| Key | Default | Description |
|---|---|---|
| `language` | `"en"` | Language of the menu and of its notices: `"en"` (English) or `"fr"` (French). |
| `uiscale` | `97` | Size of the menu in percent, 50 to 400. `0` is automatic. |
| `showfps` | `true` | Shows the frame rate in a corner of the screen. |
| `fpsgraph` | `true` | With `showfps`, adds a graph of the frame rate over the last 10 seconds, with its minimum and maximum. |
| `fpsposition` | `[0,0]` | Place of the frame rate counter, 0 to 1000 across the free space of the screen on each axis (`-1` is the top left). Drag the counter with the mouse while the menu is open: the position is saved at once, without the other unsaved settings. |

**`[optouts]`**: each is `false` by default; `true` turns the behavior off.

| Key | Effect when `true` |
|---|---|
| `noclipcursor` | The mouse cursor is not confined to the game window. On by default; the other opt-outs are off. |
| `nofpsfix` | No basic fps fix (precludes high fps support). |
| `noresmod` | No built-in resolution mod (precludes widescreen support). |
| `nowide` | No widescreen game size. |
| `novsync` | No vertical sync. |
| `noaa` | No anti-aliasing of jagged edges. |
| `nocompatmodefix` | "Windows XP compatibility mode" is not blocked. |
| `notitlechange` | The window title is left alone. |
| `nomotionprediction` | The game graphics do not run at high fps. |

### Performance of the settings

The figures below were measured on one laptop (NVIDIA GeForce RTX 3060 Laptop) with a simple test scene: a game size of 800x600, `smaa` off and no vertical sync. They are a way to compare the settings, not a promise: on a hot laptop the same filter took up to twice as long, and a game size of 1068x600 (the default) has about a third more pixels. At 120 FPS a frame must take less than 8.3 ms, at 60 FPS less than 16.7 ms.

**Filters** (`filtering`), in milliseconds per frame for the whole frame:

| `filtering` | Filter | With `smoothtextures` | Without | GPU load |
|---|---|---|---|---|
| `0` to `3`, `7` | Sharp, bilinear, Catmull-Rom, automatic, CRT | 1.3 | 1.3 | Very low |
| `4`, `5` | xBR, FSR 1 | 1.3 to 1.5 | 1.3 | Very low |
| `6` | xBRZ | 1.5 to 1.8 | 1.5 to 1.7 | Low |
| `8` | ScaleFX | 2.2 to 2.6 | 2.0 | Low |
| `9` | **Anime4K** (default) | 1.8 to 2.0 | 1.5 to 1.8 | Low |
| `10` | Anime4K L | 3.8 to 5.5 | 2.2 to 3.2 | Medium |
| `12` | NNEDI3 | 7 to 14 | 2.5 to 5.4 | High: 60 FPS rather than 120 |
| `11` | ArtCNN | 26 to 46 | 7 to 12 | Very high: not playable with smoothed textures |

In a real game at 1068x600 with smoothed textures, on the same laptop, ArtCNN ran at about 17 FPS, while Anime4K and NNEDI3 were playable (NNEDI3 with a few frames just over 33 ms).

**Other settings**:

| Setting | Effect on performance |
|---|---|
| `smoothtextures` | Costs little with the simple filters. It makes the game image four times larger, so it multiplies the work of the neural network filters (see the table). Turn it off first when one of them is too slow. |
| `smaa` | About 0.1 ms more than FXAA. |
| `noaa` | Saves the small cost of FXAA or SMAA. |
| `sharpness` | One more pass over the image (not measured). |
| `fpslimit`, `autofpslimit` | Fewer frames to draw, so less work for the processor and the graphics card, and less heat. With vertical sync, a limit under the refresh rate of a screen without variable refresh rate can cause a regular judder. |
| `backgroundfpslimit` | The same, while the window is not focused. |
| `nomotionprediction` | The game draws at its own 25 FPS: much less work, much less smooth. |
| `hitchlog` | Not measured; a few numbers are read at each frame. |

**Suggestions**:

| Goal | Settings |
|---|---|
| Good quality at 120 FPS | The defaults: `filtering=9`, `smoothtextures=true`, `smaa=true`. |
| A cooler, quieter computer, or integrated graphics | `filtering=3`, `smoothtextures=false`, `smaa=false`, `fpslimit=60`. |
| A heavier filter | `filtering=10` or `12`, with `fpslimit=60` if the frame rate is irregular. |

To find what slows your game down, look at `logs\d2dx_hitches.txt`: each slow frame names the filter in use.

### Command line

| Switch | Effect |
|---|---|
| `-w` | Starts windowed. |
| `-dxwindowed`, `-dxborderless` | Same as `windowed=true`, `borderless=true`. |
| `-dxscale2`, `-dxscale3` | Window scale 2 or 3. |
| `-dxsmoothtextures` | Same as `smoothtextures=true`. |
| `-dxnoclipcursor`, `-dxnofpsfix`, `-dxnoresmod`, `-dxnowide`, `-dxnovsync`, `-dxnoaa`, `-dxnocompatmodefix`, `-dxnotitlechange`, `-dxnomop` | Same as the matching `[optouts]` keys (`-dxnomop` is `nomotionprediction`). |

Command-line switches are applied after the cfg file.

### Files written next to the game

| File or folder | Written by |
|---|---|
| `d2dx-profiles\` | D2DX and the menu: the profiles, their backups, and `active.txt` (the profile in use). |
| `screenshots\` | The screenshot hotkey. |
| `logs\d2dx_log.txt` | D2DX, at each start. |
| `logs\d2dx-diagnostic.txt` | The menu, diagnostic export. |
| `logs\d2dx_hitches.txt` | D2DX, unless `hitchlog` is `false`: each frame of a game slower than 33 ms, with where the time went, what was read from disk and the filter in use, and a memory and processor performance summary every minute (100% is the nominal frequency). |
| `logs\d2dx-crash.txt` | D2DX, after a fatal error or an unhandled exception. |

### Building from source

You need Visual Studio 2022 or the Build Tools with the C++ desktop workload. From the repository root:

```
msbuild src\d2dx\d2dx.vcxproj /p:Configuration=Release /p:Platform=Win32 /p:PostBuildEventUseInBuild=false
```

The DLL is written to `src\d2dx\Release\glide3x.dll`. Pass `/p:D2DXVersion=<text>` to set the version shown in the menu and in the file properties (default: `dev`). The unit tests are in `src\d2dxtests` (build it the same way and run the result with `vstest.console.exe`).

GitHub Actions builds the DLL and runs the tests on every push. Pushing a tag that starts with `v` publishes a release with the DLL, the default cfg, the readme, the license, the list of third-party components and their license texts. To release a version: give its date in the release history below, commit, then tag it (for example `git tag -a v1.8 -m "v1.8"`) and push the tag (`git push origin v1.8`).

### Adding a setting

Every setting saved in a profile is described once, in the table at the top of `src/d2dx/Options.cpp`. That table drives reading the file, writing it and the command-line switches. To add one: add a line to the table, add the getter and setter (or a flag in `OptionsFlag`), add it to `d2dx-defaults.cfg` and to the tables above, and add a widget to the menu in `src/d2dx/OverlayMenu.cpp` if it should be editable there.

## Troubleshooting

### I get a message box saying "Diablo II is unable to proceed. Unsupported graphics mode."
  You are running the download version of Diablo II from blizzard.com. This can be modified to work with D2DX (Wiki page about this to come).

### It's ugly/slow/buggy.
  Let me know by filing an issue! I'd like to keep improving D2DX (within the scope of the project).

## Credits
Main development/maintenance of the original D2DX: [bolrog](https://github.com/bolrog/d2dx)
Patch contributions: Xenthalon

The research of many people in the Diablo II community over twenty years made this project possible.

Thanks to Mir Drualga for making the fantastic SGD2FreeRes mod!
Thanks also to everyone who contributes bug reports.

The in-game menu uses [Dear ImGui](https://github.com/ocornut/imgui) (MIT license, in `thirdparty/imgui`).

The licenses of all included third-party components are listed in [THIRD-PARTY.md](THIRD-PARTY.md), and their texts are in [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt).

D2DX uses the following third party libraries:
- FNV1a hash reference implementation, which is in the public domain.
- Detours by Microsoft.
- SGD2FreeRes by Mir Drualga, licensed under Affero GPL v3.
- FXAA implementation by Timothy Lottes. (This software contains source code provided by NVIDIA Corporation.)
- stb_image by Sean Barrett
- pocketlzma by Robin Berg Pettersen
- 9-tap Catmull-Rom texture filtering by TheRealMJP.
- The xBR scaling algorithm by Hyllian.
- The xBRZ scaling algorithm by Zenju (GPL v3).
- ScaleFX by Sp00kyFox and Anime4K by bloc97 (both MIT).
- FidelityFX Super Resolution 1.0 and Contrast Adaptive Sharpening algorithms by AMD.
- ArtCNN by João Chrisóstomo (MIT), NNEDI3 from mpv-prescalers by bjin (LGPL v3) and SMAA by Jorge Jimenez et al. (MIT).

## Recent release history

Releases `v1.0`, `v1.1`, `v1.2`, `v1.3`, `v1.3.1`, `v1.4`, `v1.5`, `v1.6` and `v1.7` were published from the earlier repository of this version ([sk2001/diablo2](https://github.com/sk2001/diablo2/releases)); from `v1.8` on they are on the [releases page](https://github.com/sk2001/d2dx/releases) of this one. The `0.99.x` entries below are from the original [bolrog/d2dx](https://github.com/bolrog/d2dx) project.

### v1.8 (2026-12-26)

**Added**
  - Filters: Anime4K L, ArtCNN and NNEDI3 (`filtering` 10, 11 and 12). ArtCNN needs a very fast graphics card.
  - SMAA anti-aliasing, as an alternative to FXAA (`smaa`).
  - A log of stutters, `logs\d2dx_hitches.txt`: each slow frame with where the time went, what was read from disk and the filter in use, and a memory and processor summary every minute. It can be turned off (`hitchlog`, Advanced tab).
  - A guide to the performance of the settings in this readme.
  - The license texts of the included components in `THIRD-PARTY-LICENSES.txt`.

**Changed**
  - `d2dx_log.txt`, `d2dx-crash.txt` and `d2dx-diagnostic.txt` are written in a `logs` folder next to the game. Each line of the log is dated.
  - New default settings: SMAA anti-aliasing, and 30 FPS when the window is not focused.
  - Smooth the textures (`smoothtextures`) in the pixel shader instead of on the processor, and allocate only the texture memory that can be used.
  - Find textures in the cache with a hash table, use a smaller vertex buffer, and draw the sharp text pass only in frames that have text.
  - Motion prediction also applies to cropped, palette shifted and fast unit images, and to up to 512 moving texts.
  - Remove the SIMD lookup, no longer used.

**Fixed**
  - Recover from a graphics driver reset instead of closing the game.
  - The frame rate limiter no longer delays a frame that is already far too late.
  - Keep the shadow of a unit with it when the motion prediction list is compacted.
  - Motion prediction of units with large ids, and of texts that only differ at the end.
  - Cut log messages that are too long instead of crashing, keep the log lines in order, and write messages that can repeat only once.

### v1.7 (2026-12-25)
  - Add an option to smooth textures with Scale2x (`smoothtextures`, Image tab): sprites and scenery are doubled and the game is rendered at twice its size.
  - Keep in-game text sharp: it is not smoothed by Scale2x, and the display filters leave it alone.
  - Change the default settings of a new installation: game size 1068x600, Anime4K, smoothed textures, proportional scaling, more brightness and contrast, FPS counter with graph, and no mouse confinement. A setting missing from an existing profile takes the new default too.
  - Add unit tests for Scale2x and the new option (81 tests).

### v1.6 (2026-12-25)
  - Add filters that smooth jagged edges: xBR, xBRZ and ScaleFX (`filtering` 4, 6 and 8).
  - Add AMD FSR 1 upscaling, a CRT screen filter and the Anime4K neural network (`filtering` 5, 7 and 9).
  - Add a sharpness setting (`sharpness`) that applies to every filter.
  - Add unit tests for the new filters and the sharpness setting (77 tests).

### v1.5 (2026-12-25)
  - Translate the settings menu and its notices into English and French. The menu is now in English by default: choose French in the list at the right of the profile bar, then save.
  - Keep the language in the profile (`language`), also when the default values are restored.
  - Add unit tests for the texts and the language setting (75 tests).

### v1.4 (2026-12-25)
  - Replace `d2dx.cfg` and the presets with settings profiles: the last used profile is loaded at start, and Save writes to it. The first time, `d2dx.cfg` becomes the `Default` profile and the presets become profiles.
  - Reorganize the settings menu in tabs, with a new theme, tooltips, a Cancel button and confirmations. Hotkeys are set by pressing them.
  - Add a graph to the FPS counter (`fpsgraph`), and let the counter be moved with the mouse while the menu is open (`fpsposition`).
  - Apply the high frame rate motion prediction without restarting the game.
  - Fix the built-in resolution mod setting being turned off by the mod itself and then saved.
  - Remove the D2DX logo on the title screen, the `nologo` setting and the `-dxnologo` switch.
  - Remove the Donations section from the readme.
  - Add unit tests for the profiles, the frame rate history and the new settings (70 tests).

### v1.3.1 (2026-12-25)
  - Fix a small memory leak when a log message cannot be queued.
  - Detect file creation failures when writing the built-in resolution mod and other files.
  - Read the file passed to `ReadTextFile`.

### v1.3 (2026-12-25)
  - Add an automatic frame-rate cap based on the monitor refresh rate (`autofpslimit`).
  - Fix the game minimizing when clicking outside of it in fullscreen mode.
  - Remove dead code, use `std::string` for the status and notification texts of the menu, and split the window handling of the renderer into its own source file.
  - Add unit tests for the mouse mapping, the automatic frame-rate cap and vertices (58 tests).
  - Update GitHub Actions to versions running on Node.js 24.

### v1.2 (2026-12-24)
  - Update stb_image_write to 1.19 and replace tomlc99 with tomlc17 (R261116) for reading `d2dx.cfg`.
  - Enable buffer security checks (`/GS`) in the Release build and build with warning level 4 without warnings.
  - Make the folder where the build copies the DLL configurable (`D2DXGameDir` MSBuild property).

### v1.1 (2026-12-24)
  - Add a defaults button and an "unsaved changes" notice to the settings menu.
  - Add configurable hotkeys (`[keys]` section: `menu`, `screenshot`, `mouselock`) and CTRL-F2 to confine or release the mouse cursor.
  - Add scaling modes: automatic, integer, proportional or stretched (`scaling`). The mouse mapping now uses a scale and an offset on each axis.
  - Add scanlines (`scanlines`).
  - Add a frame-rate cap for when the window is not focused (`backgroundfpslimit`). Only the display is slowed down, not the game logic.
  - Allow changing the monitor (`monitor`) without restarting the game.
  - Add an adjustable menu size (`uiscale`).
  - Show the build version in the menu and in the file properties of the DLL.
  - Add a diagnostic export (`d2dx-diagnostic.txt`) and log fatal errors and unhandled exceptions to `d2dx-crash.txt`.
  - Describe every setting once, in a table that drives reading and writing `d2dx.cfg` and the command line. Rewrite the settings documentation in this readme.
  - Add `THIRD-PARTY.md`, listing the licenses of the included components.
  - Fix `GetRenderRect` producing asymmetric margins or an image one pixel too large for some window sizes. This also fixes two unit tests that were failing.
  - Build with the v143 toolset (Visual Studio 2022). The unit tests now all run in the build workflow (49 tests).

### v1.0 (2026-12-24)
  - Add an in-game settings menu (CTRL-F1, [Dear ImGui](https://github.com/ocornut/imgui)) that exposes every setting and can save them to `d2dx.cfg`.
  - Add borderless windowed mode (`borderless`), and the option to start windowed from the cfg file (`windowed`). ALT-Enter cycles through framed window, borderless window and fullscreen.
  - Keep the game running and visible when the window loses focus in windowed mode, instead of letting Diablo II minimize it.
  - Add monitor selection (`monitor`), always-on-top (`alwaysontop`) and remembering the window position after it is moved (`rememberposition`).
  - Add `oversize` to allow a game size larger than the desktop (experimental), and filtering mode 3 (sharp at integer scales, Catmull-Rom otherwise).
  - Add an FPS counter, a frame-rate limiter (`fpslimit`), and vsync that can be switched at runtime.
  - Add brightness and contrast settings, screenshots (CTRL-F12) and presets stored in the `d2dx-presets` folder.
  - Add GitHub Actions workflows that build the DLL, run the unit tests and publish a release when a `v*` tag is pushed.

### 0.99.529
  - Add motion prediction for 1.09d, complete except for hovering text (it's coming).
  - Fix low fps in the menus for 1.09d.

### 0.99.527b
  - Add 'filtering' option in cfg file, which allows using bilinear filtering or Catmull-Rom for scaling the game, 
    for those who prefer the softer look over the default integer-scale/sharp-bilinear.
  - Fix artifacts when vsync is off.

### 0.99.526b
  - Fix motion-predicted texts looking corrupted/being positioned wrong.

### 0.99.525
  - Fix motion prediction of shadows not working for some units.
  - Fix window size when window is scaled beyond the desktop dimensions.
  - Fix some black text in old versions of MedianXL.
  - Remove -dxtestsleepfix, this is now enabled by default (along with the fps fix).

### 0.99.521
  - Fix low fps in menu for 1.13d with basemod.
  - Fix low fps for 1.13c and 1.14 with basemod.
  - Fix basemod compatibility so that "BypassFPS" can be enabled without ill effects.

### 0.99.519
  - Unlock FPS in menus. (Known issue: char select screen animates too fast)
  - Add experimental "sleep fix" to reduce microstutter in-game. Can be enabled with -dxtestsleepfix.
    Let me know if you notice any improvements to overall smoothness in-game, or any problems!

### 0.99.518b
  - Fix size of window being larger than desktop area with -dxscaleN.

### 0.99.517
  - Fix in-game state detection.

### 0.99.516
  - High FPS (motion prediction) is now default enabled on supported game versions (1.12, 1.13c, 1.13d and 1.14d).
  - Fix crash when trying to host TCP/IP game.

### 0.99.512c
  - Add "frameless" window option in cfg file, for hiding the window frame.
  - Fix corrupt graphics in low lighting detail mode.
  - Fix corrupt graphics in perspective mode.
  - Fix distorted automap cross.
  - Fix mouse sometimes getting stuck on the edge of the screen when setting a custom resolution in the cfg file.

### 0.99.511
  - Change resolution mod from D2HD to the newer SGD2FreeRes (both by Mir Drualga).
    Custom resolutions now work in 1.09 and 1.14d, but (at this time) there is no support for 1.12. Let me know if this is a problem!
  - Some performance optimizations.
  - Remove sizing handles on the window (this was never intended).

### 0.99.510
  - Add the possibility to set a custom in-game resolution in d2dx.cfg. See the wiki for details.
  - Remove special case for MedianXL Sigma (don't limit to 1024x768).

### 0.99.508
  - Fix motion prediction of water splashes e.g. in Kurast Docks.

### 0.99.507
  - Add motion prediction to weather.
  - Improve visual quality of weather a bit (currently only with -dxtestmop).
  - Don't block Project Diablo 2 when detected.

### 0.99.506
  - Fix crash sometimes happening when using a town portal.
  - Add motion prediction to missiles.

### 0.99.505b
  - Fix bug causing crash when using config file.
  - Add option to set window position in config file. (default is to center)
  - Update: Fix tracking of belt items and auras.
  - Update: Fix teleportation causing "drift" in motion prediction.

### 0.99.504
  - Revamp configuration file support. NOTE that the old d2dx.cfg format has changed! See d2dx-defaults.cfg for instructions.

### 0.99.503
  - Add -dxnotitlechange option to leave window title alone. [patch by Xenthalon]
  - Fix -dxscale2/3 not being applied correctly. [patch by Xenthalon]
  - Improve the WIP -dxtestmop mode. Now handles movement of all units, not just the player.

### 0.99.430b
  - Add experimental motion prediction ("smooth movement") feature. This gives actual in-game fps above 25. It is a work in progress, see
    the Wiki page (https://github.com/bolrog/d2dx/wiki/Motion-Prediction) for info on how to enable it.
  - Updated: fix some glitches.

### 0.99.429
  - Fix AA being applied on merc portraits, and on text (again).

### 0.99.428
  - Fix AA sometimes being applied to the interior of text.

### 0.99.423b
  - Fix high CPU usage.
  - Improve caching.
  - Remove registry fix (no longer needed).
  - Updated: Fix AA being applied to some UI elements (it should not).

### 0.99.422
  - Fix missing stars in Arcane Sanctuary.
  - Fix AA behind some transparent effects, e.g. character behind aura fx.
  - Add -dxnocompatmodefix command line option (can be used in cases where other mods require XP compat mode).

### 0.99.419
  - Fix issue where "tooltip" didn't pop up immediately after placing an item in the inventory.
  - Add support for cfg file (named d2dx.cfg, should contain cmdline args including '-').
  - Further limit where AA can possibly be applied (only on relevant edges in-game and exclude UI surfaces).
  - Performance optimizations.

### 0.99.415
  - Add fps fix that greatly smoothes out frame pacing and mouse cursor movement. Can be disabled with -dxnofpsfix.
  - Improve color precision a bit on devices that support 10 bits per channel (this is not HDR, just reduces precision loss from in-game lighting/gamma).
  - To improve bug reports, a log file (d2dx_log.txt) will be written to the Diablo II folder.

### 0.99.414
  - The mouse cursor is now confined to the game window by default. Disable with -dxnoclipcursor.
  - Finish AA implementation, giving improved quality.
  - Reverted behavior: the mouse cursor will now "jump" when opening inventory like in the unmodded game. This avoids the character suddenly changing movement direction if holding LMB while opening the inventory.
  - Fix issue where D2DX was not able to turn off XP (etc) compatibility mode.
  - Fix issue where D2DX used the DX 10.1 feature level by default even on better GPUs.
  - Fix misc bugs.

### 0.99.413
  - Turn off XP compatibility mode for the game executables. It is not necessary with D2DX and causes issues like graphics corruption.
  - Fix initial window size erroneously being 640x480 during intro FMVs.

### 0.99.412
  - Added (tasteful) FXAA, which is enabled by default since it looked so nice. (It doesn't destroy any detail.)

### 0.99.411
  - D2DX should now work on DirectX 10/10.1 graphics cards.

### 0.99.410
  - Improved non-integer scaling quality, using "anti-aliased nearest" sampling (similar to sharp-bilinear).
  - Specifying -dxnowide will now select a custom screen mode that gives integer scaling, but with ~4:3 aspect ratio.
  - Added -dxnoresmod option, which turns off the built-in SlashDiablo-HD (no custom resolutions).
  - (For res mod authors) Tuned configurator API to disable the built-in SlashDiablo-HD automatically when used.
  - Other internal improvements.

### 0.99.408
  - Fix window size being squashed vertically after alt-entering from fullscreen mode.
  - Fix crash when running on Windows 7.

A full release history can be found on the Wiki.
