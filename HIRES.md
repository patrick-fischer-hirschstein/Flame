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

The in-game fonts exist in a few fixed sizes. The original game enlarges them only for the screen
widths 800 and 1024, every other resolution gets the small fonts of 640x480 again, although the HUD
and the menus grow with the screen. Now every resolution the game does not know gets the fonts of
1024x768 scaled with the screen height and snapped to the nearest existing font size: 1920x1080
uses the sizes 20/26/28 instead of 10/14/18, 3840x2160 uses 36/48/48. `flame:hires:font-scale`
enlarges or shrinks them further.

### HUD fixes

The HUD is laid out for 4:3 and stretched to the screen, which shows on wide and high resolutions:

- The digits of the counters (mana, gold, creatures, option sliders) were drawn too big for their
  spacing on wide screens and ran into each other. They keep their proportions now.
- The lower limit left of an options slider was placed with a fixed offset of 33 pixels and covered
  the slider arrow above 640x480.
- Mana income and upkeep were drawn in a 4 pixel font on the border of the mana box. They are a
  second line in the box now, drawn with the digits of the mana counter.
- On 16:9 and wider the heart button covered the titles of the in-game menus. The titles are moved
  next to it.
- The key bindings list has columns at fixed pixel positions. They follow the font size now.
- The frame of the minimap is a square scaled with the screen height, but the map disc inside
  took a part of its size and its position from the screen width. Wider than 4:3 the disc and the
  view indicator were bigger than the frame and hung out of it to the right, the north marker
  circled around a point next to the center and clicks on the map were mapped with an offset. Disc,
  indicator, north marker and clicks use the scale of the frame now.
- The panels next to the minimap are placed with the screen width, which left a black gap between
  the minimap and the bottom panel on wide screens. The stone background of the panel continues
  behind the minimap now.

All of them can be switched off together with `flame:hires:hud-fixes`.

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

### Crash fix

With bump mapping enabled the game could stop with the Flame bug hunter and an exception from
`group_SceneObject2E_by_AtlasMeshGroup_andDraw`. The function contained a debug check that threw
when two objects share the texture atlas of their first stage, but not the atlases of the other
stages. The original game just tries the next mesh group in this case, and so does this build.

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
# font size in percent of the proportions of 1024x768, 0 disables the fix
font-scale = 100
# fixes of the in-game HUD numbers, menu titles and lists
hud-fixes = true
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
| `flame:hires:font-scale` | `100` | In-game font size in percent. `100` keeps the proportions of 1024x768, `0` disables the font fix. |
| `flame:hires:hud-fixes` | `true` | HUD fixes for wide and high resolutions, see above. |
| `flame:hires:zoom-min` | `8000` | Closest zoom level. |
| `flame:hires:zoom-max` | `150000` | Farthest zoom level. |
| `flame:hires:menu-resolutions` | `true` | Extended resolution list in the main menu. |

## Building

The build is the same as for Flame itself, see "Build requirements" and "How to build" in
[readme.md](readme.md): MSVC for x86, CMake, Ninja and Python. The release binaries of this fork were
built in the Release configuration with MSVC 19.44 running under Wine on Linux.

## Status

Tested with the GOG version 1.7 on Linux under Wine at 3840x2160, 1920x1080 and 1024x768: main menu,
resolution switch, first campaign level, in-game options menus, zoom range and scrolling.

Not tested: Windows, the Steam and disc versions, multiplayer, long play sessions and desktops with
a 4:3 aspect ratio.

## Credits

- [Flame](https://github.com/DiaLight/Flame) by DiaLight and contributors
- [dk2hires](https://github.com/TheMorpheus407/dk2hires) by TheMorpheus407 (Cedric Mössner), MIT
  license. The camera fix and the idea of the font fix are ported from it. The license text is in
  [third_party/dk2hires-LICENSE](third_party/dk2hires-LICENSE).

Dungeon Keeper 2 is a product of Bullfrog Productions / Electronic Arts. You need your own copy of
the game.
