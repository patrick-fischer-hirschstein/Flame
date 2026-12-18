# Flame hires-4k branch

This branch of [Flame](https://github.com/DiaLight/Flame) makes Dungeon Keeper 2 playable in high
resolutions such as 3840x2160 and in widescreen. It is based on Flame commit `033726e` and adds:

- the high resolution fixes of [dk2hires](https://github.com/TheMorpheus407/dk2hires) by TheMorpheus407,
  reimplemented inside Flame instead of a separate `dsound.dll` proxy
- an extended camera zoom range
- more resolutions, including widescreen, in the graphics options of the main menu
- an adjustable keyboard / screen edge scroll speed

Everything is switchable in `flame/config.toml`. Existing Flame fixes and features are left untouched.

This is an unofficial fork. Please report problems with this branch in the issues of this fork and
not to the Flame project.

## What it changes

### Camera fix (Hor+)

The original game ties the field of view to the screen width, so the camera gets closer the higher
the resolution is. With the fix the camera shows vertically the same area as at 1024x768 and more
to the sides on wider screens.

### Font fix

The in-game fonts exist only in a few fixed sizes that are chosen for resolutions up to 1600x1200.
Above 1080 lines the fonts are now scaled with the screen height and rounded up to the next existing
font size, which doubles them at 3840x2160.

### Any resolution up to the desktop resolution

The display mode list of the built-in GOG DirectDraw replacement additionally reports the requested
game resolution, the desktop resolution and common resolutions with the aspect ratio of the desktop.
Registry edits are not needed anymore.

### Resolution switch in the main menu

`Options -> Graphics Options -> Resolution` in the main menu offers, in addition to the classic 4:3
modes, the desktop resolution and smaller common resolutions with the same aspect ratio
(16:9, 16:10, 21:9, 32:9 or 4:3, depending on the desktop). Left click selects the next entry, right
click the previous one. After confirming the dialog the choice is stored in `flame:game-res` and is
used for every following start.

The graphics options that are reachable while a level is running are not extended.

### Extended zoom

The zoom limits of the game camera are widened from 16384..53248 to 8000..150000 at runtime. These
are the values of the well known `GlobalVariables.kwd` hex fix, but no game file is modified. Far
away from the dungeon the fog of war leaves large parts of the screen black, this is expected.

### Scroll speed

The game moves the camera by a fixed step per frame. At 60 frames per second the map therefore
scrolls very fast with the keyboard (W/A/S/D by default) and at the screen edges. The new option
`flame:scroll-speed` scales that step in percent. The default of 100 keeps the original behaviour,
values around 30..40 give a calm scroll speed at 60 fps. The factor is applied on top of the scroll
speed slider of the game options.

## Installation

Take the zip file from the [releases](../../releases) page of this fork, or build the branch
yourself (see below).

1. Make a backup of the `PATCH.dll` that is in your Dungeon Keeper 2 directory.
2. Copy `PATCH.dll` and the `flame` directory into the game directory.
3. Optional: copy the `Data` directory as well. It contains the level editor patches by Quuz that
   are part of every Flame release.
4. Start `DKII-DX.exe` as usual.

If `flame/config.toml` already exists, keep it. Flame adds missing keys by itself on the next start.

Notes for Linux (Wine / Proton):

- On the first start Flame may ask you to set the registry value `VideoMemorySize` for
  `DKII-DX.exe`. Do that and start the game again. This is standard Flame behaviour.
- The launcher window of Flame can be skipped with the start argument `-skip-launcher`.

## Configuration

All options live in `flame/config.toml` in the game directory. Every option can also be passed on
the command line, for example `-game-res 3840x2160 -scroll-speed 35`.

```toml
[flame]
# resolution of the game, also set by the resolution switch of the main menu
game-res = "3840x2160"
# keyboard / screen edge scroll speed in percent, 100 = original
scroll-speed = 35

[flame.hires]
# camera fix reference height, 0 disables the fix
camera-ref-height = 768
# font fix reference height, 0 disables the fix
font-ref-height = 1080
# zoom limits in 1/4096 tiles, 0 keeps the value of the data file
zoom-min = 8000
zoom-max = 150000
# additional resolutions in the graphics options of the main menu
menu-resolutions = true
```

| Option | Default | Meaning |
|---|---|---|
| `flame:game-res` | empty | Game resolution as `WIDTHxHEIGHT`. Any size up to the desktop resolution works. |
| `flame:scroll-speed` | `100` | Scroll speed in percent, allowed range 10..400. |
| `flame:hires:camera-ref-height` | `768` | Above this screen height the vertical field of view stays the one of `<height * 4/3>x<height>`. |
| `flame:hires:font-ref-height` | `1080` | Above this screen height fonts are scaled by `screen height / value`. |
| `flame:hires:zoom-min` | `8000` | Closest zoom level. |
| `flame:hires:zoom-max` | `150000` | Farthest zoom level. |
| `flame:hires:menu-resolutions` | `true` | Extended resolution list in the main menu. |

## Building

The build is the same as for Flame itself, see "Build requirements" and "How to build" in
[readme.md](readme.md): MSVC for x86, CMake, Ninja and Python. The release binaries of this fork were
built in the Release configuration with MSVC 19.44 running under Wine on Linux.

## Status

Tested with the GOG version 1.7 on Linux under Wine at 3840x2160, 1920x1080 and 1024x768: main menu,
resolution switch, first campaign level, zoom range and scrolling.

Not tested: Windows, the Steam and disc versions, multiplayer, long play sessions and desktops with
a 4:3 aspect ratio.

## Credits

- [Flame](https://github.com/DiaLight/Flame) by DiaLight and contributors
- [dk2hires](https://github.com/TheMorpheus407/dk2hires) by TheMorpheus407 (Cedric Mössner), MIT
  license. The camera fix and the idea of the font fix are ported from it. The license text is in
  [third_party/dk2hires-LICENSE](third_party/dk2hires-LICENSE).

Dungeon Keeper 2 is a product of Bullfrog Productions / Electronic Arts. You need your own copy of
the game.
