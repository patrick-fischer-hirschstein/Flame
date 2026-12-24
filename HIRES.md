# Flame Hellfire in detail

Flame Hellfire is a fork of [Flame](https://github.com/DiaLight/Flame) that makes Dungeon Keeper 2
playable in high resolutions such as 3840x2160 and in widescreen. It is based on Flame commit
`033726e` and lives in the branch `hellfire`. [readme.md](readme.md) gives the overview: the limits of
the original game, what Flame fixes and what Flame Hellfire adds. This file describes the additions in detail:

- [camera fix](#camera-fix-hor), [font fix](#font-fix) and [HUD fixes](#hud-fixes) for high and
  wide resolutions. The camera fix and the idea of the font fix come from
  [dk2hires](https://github.com/TheMorpheus407/dk2hires) by TheMorpheus407 and are reimplemented
  inside Flame instead of a separate `dsound.dll` proxy
- [sharper textures](#sharper-textures) for the HUD, the dungeon, the 3D map and the main menu, made
  from the files of the own game with a button in the launcher
- [calm water and lava](#calm-water-and-lava) with bump mapping
- [any resolution up to the desktop resolution](#any-resolution-up-to-the-desktop-resolution),
  selectable in the [graphics options of the main menu](#resolution-switch-in-the-main-menu)
- the [main menu in the game resolution](#main-menu-in-the-game-resolution), with scaled movies
  and loading screens
- an [extended camera zoom range](#extended-zoom) and an adjustable
  [scroll speed](#scroll-speed)
- ["Quit to Desktop"](#quit-to-desktop) in the end game menu, [Escape](#escape-in-the-main-menu) as the
  way back in the main menu, a fix for [switching to the desktop](#switching-to-the-desktop) and a
  [crash fix](#crash-fix) for bump mapping

Everything is switchable in the [launcher](#configuration) and in `flame/config.toml`. Existing Flame fixes and features are left untouched.

This is an unofficial fork. Please report problems with it in the [issues](../../issues) of this
repository and not to the Flame project.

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
- Mana income and upkeep were drawn in a 4 pixel font on the border of the mana box. They are
  drawn with the digits of the mana counter now. From 16:10 on the box has room for them left of
  the counter: income above upkeep, both left aligned. On narrower screens they are a second line
  below the counter.
- Mana and gold stand in one line, in the middle of their boxes and with the same distance to the
  right edge. The game put the gold a bit lower and further left than the mana.
- The sliders of the options are drawn with the height of the screen width, their knob with the
  one of the screen height. Wider than 4:3 the knob filled only the upper part of the bar, the bar
  reached into the next line and its right end was drawn over the arrow. Bar, arrows and knob use
  one scale now, and the knob fills the bar.
- The wooden bars end at the right in a dark piece: a tube on the bottom bar, where the alarms
  are shown, and a cap on the top bar. The game computes the width of the tube from the screen
  width in pixels in a way that is only right at 640x480. On bigger screens the tube was stretched
  far over the edge of the screen and only a blurred part of it was visible. On wide screens the
  cap was too high for its bar. Both have their shape now.
- The box behind a text input, like the name of a savegame or a chat message, had a fixed height
  of 32 pixels. On bigger screens the text was higher than its box. The box grows with the
  resolution now.
- The entries of the options menus have more room between them. The icon of an entry with a
  second line (a value or a slider) starts in a line with the capital letters of its name.
- On 16:9 and wider the heart button covered the titles of the in-game menus. The titles are moved
  next to it.
- The key bindings list has columns at fixed pixel positions. They follow the font size now.
- The frame of the minimap is a square scaled with the screen height, but the map disc inside
  took a part of its size and its position from the screen width. Wider than 4:3 the disc and the
  view indicator were bigger than the frame and hung out of it to the right, the north marker
  circled around a point next to the center and clicks on the map were mapped with an offset. Disc,
  indicator, north marker and clicks use the scale of the frame now.
- The four buttons in the corners of the minimap are painted with its frame, but their areas were
  placed with the screen width. On wide screens the frame that lights up under the cursor was
  stretched and shifted, and the two buttons on the right (sell, zoom) reacted only right of their
  picture. The areas follow the frame now.
- The panels next to the minimap are placed with the screen width, which left a black gap between
  the minimap and the bottom panel on wide screens. The stone background of the panel continues
  behind the minimap now.
- The red sector that shows the progress on a button (research, construction, recharge) was computed
  as a part of a square with the width of the button. Wider than 4:3 a button is lower than wide, so
  the sector hung out at the bottom. It has the shape of the button now.

All of them can be switched off together with `flame:hires:hud-fixes`. The
[readme](readme.md#before-and-after) shows them before and after.

### Sound after a return from the desktop

The game closes the sound mixer on every return from another window and opens it again, but did not
look whether that worked. After a failure it stayed silent or crashed. Now a failed opening is
repeated every two seconds, and the failure is written to `flame/sound.log`.

### Sharper textures

**HUD.** The textures of the HUD are small. An icon of the room list has 64x64 pixels and is drawn three
times as big at 1080p and six times as big at 2160p, so it gets blurry. The engine can not use
textures with more than 128x128 pixels, but a texture with twice the size and clean edges already
looks clearly sharper: icons, buttons, digits, frames and the stone background of the panel.

![HUD textures before and after](doc/hires-4k/hud-textures-1to1.png)

**Dungeon, 3D map and main menu.** Their textures have 128x128 pixels, the limit of the engine. This
build can use larger ones: the engine goes on working with the 128x128 texture, only the surface on
the graphics card behind it is replaced by one with 256, 512 or 1024 pixels. The walls, floors and
creatures get 256 pixels, the 3D map and the hall of the main menu, which are seen from close up,
get 512. The land of the 3D map consists of 3x3 textures. They are enlarged as one picture, so there
is no seam between them, and the chiselled stone of the water around the land gets its relief back.

The earth, gold, gems, claimed floors, the tops of the walls and the dungeon heart (60 textures) cover
most of the screen and get 512 pixels as well. Enlarging alone only makes smooth areas out of them,
because the original has no grain. So the launcher adds a fine relief of crumbs and grains to the earth
and of chisel marks to the stone, see `src/patches/ground_textures.cpp`.

The game has no such textures and this build does not contain any, because they would be derived
from the graphics of the game. They are made from the files of the own game instead.

**With the button of the launcher.** `Sharper textures: create` does everything in one go:

![The button of the launcher: create, progress, on](doc/hires-4k/launcher-textures.png)

- It reads 536 HUD textures and 629 textures with 128x128 pixels from `DK2TextureCache`, runs the
  upscaler in `flame/waifu2x` and puts the results into `Data/EngineTextures/upscaled`. The game does
  not have to be started for it. It takes about seven minutes on an integrated GPU and about 110 MB, `Play` is
  locked for that time. After a cancel the finished files are kept and the next click goes on.
- Only missing files are made. A file that is already in the folder is never replaced, so textures
  of your own are safe. Delete the folder to make all of them again. This is also the way to get the
  sharper earth and dungeon heart if the folder was made by build 10 or older.
- When all files are there the button switches `flame:hires:upscaled-textures` on and off.
- The upscaler needs a graphics card with Vulkan. If it fails the button says so, its tooltip gives
  the reason and the output of the upscaler is in `flame/texture-upscale.log`. Wine may show a crash
  message of the upscaler in addition, it can be closed.
- `flame/waifu2x` is a part of the Windows release 20250915 of
  [waifu2x-ncnn-vulkan](https://github.com/nihui/waifu2x-ncnn-vulkan) by nihui (MIT license): the
  program, `vcomp140.dll` and the models `noise1_scale2.0x` and `scale2.0x` of `models-cunet`. Without the
  folder the button is gray, everything else works.

**By hand**, for example with another upscaler:

1. Set `export-hud-textures = true` in the section `[flame.hires]` of `flame/config.toml` and start
   the game once. It writes the 536 HUD textures that can be doubled as png files into
   `flame/texture-export` in the game folder. Set the option back to `false` afterwards.
2. Double them with an upscaler into `Data/EngineTextures/upscaled`. With waifu2x
   installed on the system, run in the game folder:

   ```
   waifu2x-ncnn-vulkan -i flame/texture-export -o Data/EngineTextures/upscaled -n 1 -s 2
   ```

3. Start the game. A png in `Data/EngineTextures/upscaled` is used in place of the texture of the
   same name.

The file of the texture `GUI\Rooms\lair` is `gui~rooms~lair.png`: lower case, `~` in place of the
backslash. Width and height have to be 16, 32, 64 or 128 pixels. For a texture with 128x128 pixels
they have to be 256, 512 or 1024, `export-full-textures = true` writes these textures into
`flame/texture-export-128`. Other files are ignored. HUD textures that have 128 pixels in only one
direction, like the wooden bars, are not exported and stay as they are. A classic filter like Lanczos does not help, it
only makes the pixel grid of the source visible.

Deleting the folder or `flame:hires:upscaled-textures = false` brings back the original textures.
No game file is changed. With a reduced texture quality of the game (`Texture_Reduction_Level` above
0) some of the upscaled textures are drawn in the small size again.

### Calm water and lava

With `-EnableBumpMapping` the game does not draw its animated water. It adds a picture of a cave with
torches (`BumpWaterEnvMap0`, 128x128 pixels over several tiles) to a plain colour, and a bump map should
break it up into waves. Wine and Proton offer no texture format for bump maps, so only the blurred
picture with its orange and green spots is left. Every splash moves it by up to its whole size in steps
of 50 ms, which makes the spots jump.

`flame:hires:calm-water` draws this water with two layers of soft wave crests that slide slowly over each
other, over the colour of deep water with a faint rest of the glow. The wave textures (1024x1024 with
mipmaps) are computed at the start of the game, no file is needed. The movement depends on the time and not on the
frame rate, and splashes only bend the waves a little. `false` brings back the water of the game.

The lava has the same weakness: two round glows (`BumpLavaEnvMap0`) are added to the crust and moved by a wave
that goes on with every frame, so they jump faster the faster the game runs. `flame:hires:calm-lava` keeps
the crust and lets two layers of heat (512x512, also computed) slide slowly over it. The wave takes 10
seconds with every frame rate. `false` brings back the lava of the game.

Both options are in the tab `Hellfire` of the [launcher](#configuration) too. Without bump mapping they change
nothing.

![Water before and after](doc/hires-4k/water-1to1.png)

![Lava before and after](doc/hires-4k/lava-1to1.png)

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

### Main menu in the game resolution

The original main menu always runs in 640x480 and gets stretched to the screen, which makes it
blurry and, on a wide screen, distorted. With `flame:hires:menu-fullres` (on by default) the main
menu uses the resolution of the game instead:

- The 3D hall is rendered in the full resolution and fills a wide screen. The field of view is
  extended to the sides, the part that was visible in 4:3 stays in the middle.
- The 2D layer (buttons, lists, sliders, dialogs) keeps its 640x480 layout and is drawn scaled into
  the 4:3 part in the middle of the screen. Mouse positions are converted accordingly.
- Text is not stretched. It is drawn again with a bigger font of the game (the fonts go up to
  72 pixels), so it is sharp. If no font has the needed size, the next bigger one is drawn and
  resized; only above 72 pixels (titles at 1440p and more) a font has to be enlarged. The glow of
  the titles and of the hovered buttons is made from the sharp text. The fonts do not have exactly
  the same proportions in every size: a text that would need one more line than at 640x480 is
  drawn slightly smaller, so that the layout stays the same.
- Pictures of the 2D layer (button frames, check boxes, map preview, briefing pictures, title
  screen) only exist in their original size. They are resized with a bilinear filter.
- Movies are scaled to the height of the screen and keep their 4:3 shape. Before, a menu resolution
  above 640x480 stopped the game with an assertion of the DirectDraw replacement as soon as a
  movie started.
- The game has loading screen pictures for 400x300 up to 1600x1200 only, at every other resolution
  the loading screen was black. Now the best fitting picture is shown scaled in the 4:3 part of the
  screen, with the progress bar at its place.

The mouse cursor keeps its size, as it does in the game.

`flame:menu-res` still forces a menu resolution of its own (for example `-menu-res 640x480` for the
original look). With `flame:hires:menu-fullres = false` the menu behaves like in Flame 1.7.0.

### Escape in the main menu

Escape goes back one level in the main menu, like a click on the cross, or on the check mark in a menu
without a cross. In the top menu it leaves the game without asking. The entry "Quit" still asks. In a
text field the first Escape only ends the input, and while a key is assigned Escape is taken as the key.
`flame:menu-escape = false` switches it off.

### Switching to the desktop

After switching from the main menu to another window and back all graphics were gone and the game could
not be left any more. The surfaces that the graphics driver takes away in the meantime are restored now
and the textures are loaded again.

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

### Quit to Desktop

The end game menu (Esc, Quit Game) offered "Quit to Windows(R)". The entry now reads "Quit to
Desktop" (German: "Zurück zum Desktop"). Languages without a text of their own in Flame show the
text "Quit to operating system", which the game has in all its languages. No game file is changed.
`flame:desktop-quit-text = false` brings back the original text.

### Crash fix

With bump mapping enabled the game could stop with the Flame bug hunter and an exception from
`group_SceneObject2E_by_AtlasMeshGroup_andDraw`. The function contained a debug check that threw
when two objects share the texture atlas of their first stage, but not the atlases of the other
stages. The original game just tries the next mesh group in this case, and so does this build.

## Installation

Take the zip file from the [releases](../../releases) page of Flame Hellfire, or build the branch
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
- If the game closes under Proton right after the progress bars of the loader, the launcher could not be
  opened. It uses Direct3D 9, which needs a working 32 bit Vulkan driver there. `Failed to create Vulkan
  instance` in the log of Proton is the sign for it.

## Configuration

The launcher shows the additions of Flame Hellfire in its settings (`S`) in the tab `Hellfire`: sorted
by topic, with a description under the cursor and `D` for the default value. `Ok` saves them.

![The tab Hellfire in the settings of the launcher](doc/hires-4k/launcher-settings.png)

All options live in `flame/config.toml` in the game directory. Every option can also be passed on
the command line, for example `-game-res 3840x2160 -scroll-speed 35`.

```toml
[flame]
# resolution of the game, also set by the resolution switch of the main menu
game-res = "3840x2160"
# keyboard / screen edge scroll speed in percent, 100 = original
scroll-speed = 35
# end game menu: "Quit to Desktop" instead of "Quit to Windows"
desktop-quit-text = true
# Escape goes back one level in the main menu and leaves the game in the top menu
menu-escape = true

[flame.hires]
# camera fix reference height, 0 disables the fix
camera-ref-height = 768
# font size in percent of the proportions of 1024x768, 0 disables the fix
font-scale = 100
# fixes of the in-game HUD numbers, menu titles and lists
hud-fixes = true
# use the png files of Data/EngineTextures/upscaled in place of the textures of the game
upscaled-textures = true
# write the HUD textures as png files into flame/texture-export, for an upscaler
export-hud-textures = false
# write the textures with 128x128 pixels into flame/texture-export-128
export-full-textures = false
# sharp water with slow waves, only with bump mapping. false: water of the game
calm-water = true
# lava with a slow glow, only with bump mapping. false: lava of the game
calm-lava = true
# zoom limits in 1/4096 tiles, 0 keeps the value of the data file
zoom-min = 8000
zoom-max = 150000
# additional resolutions in the graphics options of the main menu
menu-resolutions = true
# main menu in the resolution of the game: wide 3D hall, sharp text
menu-fullres = true
```

| Option | Default | Meaning |
|---|---|---|
| `flame:game-res` | empty | Game resolution as `WIDTHxHEIGHT`. Any size up to the desktop resolution works. |
| `flame:scroll-speed` | `100` | Scroll speed in percent, allowed range 10..400. |
| `flame:desktop-quit-text` | `true` | "Quit to Desktop" instead of "Quit to Windows" in the end game menu. |
| `flame:menu-escape` | `true` | Escape goes back one level in the main menu and leaves the game in the top menu, see above. |
| `flame:hires:camera-ref-height` | `768` | Above this screen height the vertical field of view stays the one of `<height * 4/3>x<height>`. |
| `flame:hires:font-scale` | `100` | In-game font size in percent. `100` keeps the proportions of 1024x768, `0` disables the font fix. |
| `flame:hires:hud-fixes` | `true` | HUD fixes for wide and high resolutions, see above. |
| `flame:hires:upscaled-textures` | `true` | Use the png files of `Data/EngineTextures/upscaled` in place of the textures of the same name. Without the folder nothing changes. |
| `flame:hires:calm-water` | `true` | Sharp water with slow waves in place of the blurred one, see above. Only with bump mapping. |
| `flame:hires:calm-lava` | `true` | Lava with a slow glow in place of the jumping one, see above. Only with bump mapping. |
| `flame:hires:export-hud-textures` | `false` | Write the HUD textures as png files into `flame/texture-export`, see above. |
| `flame:hires:export-full-textures` | `false` | Write the textures with 128x128 pixels into `flame/texture-export-128`, see above. |
| `flame:hires:zoom-min` | `8000` | Closest zoom level. |
| `flame:hires:zoom-max` | `150000` | Farthest zoom level. |
| `flame:hires:menu-resolutions` | `true` | Extended resolution list in the main menu. |
| `flame:hires:menu-fullres` | `true` | Main menu in the game resolution instead of 640x480, see above. Ignored if `flame:menu-res` is set. |

## Building

The build is the same as for Flame itself, see "Build requirements" and "How to build" in
[readme.md](readme.md): MSVC for x86, CMake, Ninja and Python. The release binaries of Flame Hellfire were
built in the Release configuration with MSVC 19.44 running under Wine on Linux.

## Status

Tested with the GOG version 1.7 on Linux under Wine at 3840x2160, 1920x1080 and 1024x768: main menu,
resolution switch, first campaign level, in-game options menus, zoom range and scrolling.

The main menu in the game resolution was tested at 3840x2160, 2560x1440, 1920x1080, 1280x1024 and
1024x768 (1920x1080 also with 16 bit colors): the sub menus for skirmish, loading, graphics and
control options, high scores, My Pet Dungeon, the multiplayer service list and the mission
briefing, the intro movies, the loading screen, a skirmish started from the menu and the way back
to the menu.

The upscaled HUD textures were tested at 1920x1080 and 3840x2160 with all 536 exported textures
doubled by waifu2x-ncnn-vulkan: game view, room and creature panels, the in-game options menus and
files with a wrong size or content. The larger textures were tested in the main menu, on the 3D map and
in the first campaign level. The button of the launcher was tested under Wine: making all files,
making missing ones, cancelling and going on, switching on and off, and a system without Vulkan. Making
all files was also tested under Proton.

The calm water was tested at 1920x1080 with a saved game under Wine and Proton, near and far, with
artificial splashes and without bump mapping. The calm lava was tested on a changed skirmish map under Wine
and Proton. Both switches of the launcher were tested. Not tested with them: 4K, switching to the
desktop, long play sessions, splashes made by creatures and lava in a campaign level.

Escape in the main menu was tested in most sub menus, in a text input, while assigning a key and during
the start of the game. Switching to the desktop was tested in the main menu and in a level, also
with an artificial failure of the sound. A real loss of the sound could not be reproduced.

Not tested: Windows, the Steam and disc versions, multiplayer (also its lobby in the main menu),
text input fields of the main menu, languages other than German, long play sessions and desktops
with a 4:3 aspect ratio.

## Credits

- [Flame](https://github.com/DiaLight/Flame) by DiaLight and contributors
- [dk2hires](https://github.com/TheMorpheus407/dk2hires) by TheMorpheus407 (Cedric Mössner), MIT
  license. The camera fix and the idea of the font fix are ported from it. The license text is in
  [third_party/dk2hires-LICENSE](third_party/dk2hires-LICENSE).
- [waifu2x-ncnn-vulkan](https://github.com/nihui/waifu2x-ncnn-vulkan) by nihui, MIT license, the
  upscaler in `flame/waifu2x`. Its license is in the same folder

Dungeon Keeper 2 is a product of Bullfrog Productions / Electronic Arts. You need your own copy of
the game.
