# Flame Hellfire – Dungeon Keeper 2 in 4K and widescreen

Flame Hellfire is an unofficial fork of [Flame](https://github.com/DiaLight/Flame), the community
patch for Dungeon Keeper 2. It adds what the game needs to be played at today's resolutions:
widescreen, readable fonts, a HUD that fits, sharper textures and a main menu in the full resolution.

Up to build 9 it had no name of its own and was called "Flame hires-4k", after the
name its branch had at that time.

Three things are involved here, and it helps to keep them apart:

| | What it is | What you get from it |
|---|---|---|
| **Dungeon Keeper 2** | The game by Bullfrog from 1999, last official version 1.7. | The game itself, made for Windows 95/98, 4:3 monitors and at most 1600x1200. |
| **Flame** | A patch by DiaLight and contributors that recompiles parts of the game code. | Bug fixes for single and multiplayer, a game that runs on current systems, a config file and comfort features. |
| **Flame Hellfire** | This fork: Flame 1.7.0 (commit `033726e`) plus the work of the branch `hellfire`. | Any resolution up to the desktop resolution, widescreen, readable fonts, a HUD that fits, sharper textures, and the main menu in the full resolution. |

Everything Flame does is kept. Flame Hellfire only adds to it, and its additions can be switched off
[in the launcher](#settings-in-the-launcher) or in `flame/config.toml`.

- **Download:** [releases of Flame Hellfire](../../releases)
- **Sharper textures with one click:** [the button in the launcher](#sharper-textures-with-one-click)
- **All details and options:** [HIRES.md](HIRES.md)
- **Problems with Flame Hellfire:** please report them in the [issues of this repository](../../issues),
  not to the Flame project

## 1. The limits of the original game

Dungeon Keeper 2 version 1.7 without any patch:

**Display**

- Seven fixed 4:3 resolutions from 400x300 to 1600x1200, no widescreen.
- The field of view is tied to the screen width: the higher the resolution, the closer the camera
  and the less of the dungeon is visible.
- The in-game fonts are enlarged for a screen width of 800 and 1024 only. Every other resolution
  gets the small fonts of 640x480 again.
- The HUD is laid out for 4:3 and stretched to the screen. On a wide screen the digits of the
  counters run into each other, the minimap hangs out of its frame, its buttons react next to
  their picture and the menu titles are covered.
- The icons of the HUD have at most 64x64 pixels. They are drawn three times as big at 1080p and six
  times as big at 2160p. The textures of the dungeon can not have more than 128x128 pixels.
- The main menu always runs at 640x480 and is stretched to the screen.
- Loading screen pictures exist for the seven resolutions only.

**Controls**

- The zoom range of the camera is narrow.
- Escape does nothing in most menus of the main menu.
- The map scrolls by a fixed step per frame, so the scroll speed depends on the frame rate.

**Technology**

- The game was written for Windows 95/98. On a current system it does not run correctly without
  help: it has to be kept on one CPU core, and its game loop has no limit for fast displays.
- A number of bugs and crashes in single and multiplayer were never fixed officially.

## 2. What Flame fixes

Flame takes care of the game code. The list below is a summary of the Flame source at commit
`033726e`; the [Flame project](https://github.com/DiaLight/Flame) is the reference for it.

- **Running on current systems:** support for current Windows versions, the limit to one CPU core,
  a limit of the game loop (60 ticks per second by default), a windowed mode, a correct keyboard
  state after Alt+Tab. Flame contains the DirectDraw replacement of the GOG release.
- **Gameplay bugs:** fixes for backstabbing, the manufacturing time of the workshop, the reaction
  of creatures to threats, creatures setting up their lair, burning wooden bridges, the spawn limit
  of hero parties, dropping things from the hand, possessing a sleeping creature and the limit of
  the room count.
- **Stability:** fixes for buffer overruns, an invalid memory access in the chat, missing surfaces
  and the luminance of bump mapping. A crash is written to a report file.
- **Multiplayer:** works with several network adapters, fixes the host port numbers, shows why a
  session is incompatible, and has a mode that stays compatible with the unpatched game
  (`-original-compatible`).
- **Comfort:** autosave, W/A/S/D scrolling by default, zoom with the mouse wheel, a title screen
  that can be skipped, all settings in `flame/config.toml` instead of the registry.
- **Resolution:** `flame:game-res` and `flame:menu-res` can force any resolution. Flame does not
  adapt the game to it, though: the limits of the display listed above stay. This is where
  Flame Hellfire starts.

## 3. What Flame Hellfire adds

| Topic | Original game and Flame 1.7.0 | Flame Hellfire |
|---|---|---|
| Resolution | Seven 4:3 modes in the menu. Other sizes have to be forced with `flame:game-res`, in some cases with registry edits. | Any resolution up to the desktop resolution. The graphics options of the main menu list the desktop resolution and common sizes with its aspect ratio. |
| Camera | The higher the resolution, the closer the camera. | Hor+: the same area as at 1024x768 from top to bottom, more to the sides on a wide screen. |
| In-game fonts | Tiny at every resolution the game does not know. | Scaled with the screen height at every resolution, size adjustable. |
| HUD | Overlapping digits, minimap out of its frame, buttons of the minimap that react next to their picture, covered menu titles, distorted sliders and bar ends on wide screens, text inputs with a box that is too low, a progress sector that hangs out of its button. | Counters, sliders, progress sectors, mana box, options menus, key list, minimap with its buttons, bar ends and text inputs fit. |
| Textures | HUD icons of 64x64 and dungeon textures of 128x128 pixels, blurry on a large screen. | [A button in the launcher](#sharper-textures-with-one-click) enlarges them with an AI upscaler from the files of the own game. The earth, the gold and the dungeon heart also get a fine structure that the original does not have. |
| Main menu | 640x480 stretched to the screen. A forced menu resolution stops the game when a movie starts. | Runs in the game resolution: the 3D hall fills a wide screen, text is drawn sharp, movies are scaled. |
| Loading screen | Black at every resolution without a picture, for example 1920x1080. | The best fitting picture is shown scaled, with the progress bar. |
| Zoom | Narrow range; Flame widens it a little. | Limits of 8000..150000 for every way to zoom, adjustable. |
| Scroll speed | Depends on the frame rate, very fast at 60 fps. | `flame:scroll-speed` in percent. |
| Quit entry | "Quit to Windows". | "Quit to Desktop". |
| Escape in the main menu | Does nothing in most menus. | Goes back one level, in the top menu it leaves the game. |
| Settings | All options of Flame in one list, with the names of the config file. | [A tab of its own](#settings-in-the-launcher) for the additions, sorted by topic and with sliders. |
| Sound after switching to the desktop | Is opened again without a check. After a failure the game stays silent or crashes. | Is tried again until it works. |
| Bump mapping | Could stop the game with an exception in Flame. | Fixed. |
| Water and lava with bump mapping | Blurred water with coloured spots, lava with round glows. Both jump, the lava faster with a higher frame rate. Seen under Wine and Proton. | [Sharp water with slow waves and lava with a slow glow](#water-and-lava), the same at every frame rate. |

No game file is changed by any of this. The high resolution fixes for the camera and the idea of
the font fix come from [dk2hires](https://github.com/TheMorpheus407/dk2hires) by TheMorpheus407 and
are reimplemented inside Flame. Each point is described in [HIRES.md](HIRES.md).

## Sharper textures with one click

The textures of the game are small pictures from 1999. The launcher that opens before the game has a
button that enlarges 1165 of them with the AI upscaler
[waifu2x](https://github.com/nihui/waifu2x-ncnn-vulkan): the icons, buttons and frames of the HUD, the
dungeon with its creatures, the 3D map and the main menu.

![Earth, gold and walls before and after](doc/hires-4k/earth-textures-1to1.png)

The earth, the gold, the claimed floor and the dungeon heart fill most of the screen, but their
originals have no grain that could be enlarged. They get four times the width and height, and the
launcher adds a fine relief of crumbs and chisel marks.

![HUD textures before and after, enlarged twice](doc/hires-4k/hud-textures-2x.png)

![The button of the launcher: create, progress, on](doc/hires-4k/launcher-textures.png)

- It is done once, takes about seven minutes on an integrated GPU and needs about 110 MB. A click on
  the running button cancels it, the next one goes on with the rest.
- **Textures of build 10 or older:** the button never replaces a file. For the sharper earth and
  dungeon heart delete the folder `Data/EngineTextures/upscaled` in the game directory and click the
  button again. Keep a copy if you put textures of your own there.
- Afterwards the same button switches between the original and the sharper textures.
- It needs a graphics card with Vulkan. Without one nothing changes and the game stays as it is.
- The textures are made on your computer from your own game. The download contains the upscaler, but
  no graphics of the game, and no game file is changed.

How it works, and how to use another upscaler, is described in
[HIRES.md](HIRES.md#sharper-textures).

## Settings in the launcher

The button `S` of the launcher opens the settings. The tab `Hellfire` has all options that this fork
adds. The description of an option is shown under the cursor, `D` sets it back to its default value.

![The tab Hellfire in the settings of the launcher](doc/hires-4k/launcher-settings.png)

## Before and after

The pictures are screenshots at 1920x1080 with the German version of the game, if nothing else is
said. The cut-outs show the pixels of the screenshot without any scaling; if they look resized,
open the picture itself.

### Main menu

"Before" is the original main menu: rendered at 640x480 and stretched to the screen. "After" is the
same place of the menu rendered at 1920x1080.

![Main menu, cut-out: 640x480 stretched compared to 1920x1080](doc/hires-4k/mainmenu-1to1.png)

![Control options of the main menu, cut-out: 640x480 stretched compared to 1920x1080](doc/hires-4k/mainmenu-options-1to1.png)

The whole screen. The 3D hall fills a wide screen now. Full size screenshots:
[before](doc/hires-4k/mainmenu-before-1920x1080.png), [after](doc/hires-4k/mainmenu-after-1920x1080.png).

![Main menu, whole screen before and after](doc/hires-4k/mainmenu-overview.png)

### In the game

"Before" is this build with its additions switched off in the config file, which is how Flame 1.7.0
and the original game draw a resolution of 1920x1080.

Mana and gold counters, and the font of the info bar:

![Mana and gold counters before and after](doc/hires-4k/ingame-counters-1to1.png)

![Info text of the top bar before and after](doc/hires-4k/ingame-topbar-1to1.png)

Options menu: font, sliders and the room between the entries:

![Options menu in the game before and after](doc/hires-4k/ingame-options-1to1.png)

Minimap and the panel next to it:

![Minimap before and after](doc/hires-4k/ingame-minimap-1to1.png)

The buttons in the corners of the minimap. Before, the frame under the cursor is stretched and the
sell button does not react on its picture:

![Buttons of the minimap before and after](doc/hires-4k/ingame-minimap-buttons-1to1.png)

The dark ends of the wooden bars:

![Ends of the wooden bars before and after](doc/hires-4k/ingame-bar-ends-1to1.png)

A text input with its box:

![Text input before and after](doc/hires-4k/ingame-text-input-1to1.png)

<a id="water-and-lava"></a>
Water and lava with bump mapping (`-EnableBumpMapping`), here under Wine. The coloured spots of the water and the
round glows of the lava are pictures that the game adds. They jump, while the new waves and the new glow
slide slowly. [HIRES.md](HIRES.md#calm-water-and-lava) explains the cause and how to switch it off:

![Water before and after](doc/hires-4k/water-1to1.png)

![Lava before and after](doc/hires-4k/lava-1to1.png)

HUD textures doubled by the [button in the launcher](#sharper-textures-with-one-click), at
1920x1080 and at 3840x2160:

![HUD textures before and after](doc/hires-4k/hud-textures-1to1.png)

The dungeon, the dungeon heart and the 3D map with the larger textures of the same button, at
1920x1080:

![Dungeon before and after](doc/hires-4k/dungeon-textures-1to1.png)

![Dungeon heart before and after](doc/hires-4k/heart-textures-1to1.png)

![3D map before and after](doc/hires-4k/map-textures-1to1.png)

The whole screen. The camera shows the same height of the dungeon as at 1024x768 and more to the
sides:

![Game screen before and after](doc/hires-4k/ingame-overview.png)

## Installation

1. Download the zip file of the newest [release of Flame Hellfire](../../releases).
2. Make a backup of the `PATCH.dll` in your Dungeon Keeper 2 directory.
3. Extract `PATCH.dll` and the `flame` directory into the game directory. `Data` is optional.
4. Start `DKII-DX.exe`. For sharper textures click `Sharper textures: create` in the launcher and
   wait until it says `on`.
5. Click `Play` and pick your resolution in `Options -> Graphics Options -> Resolution`.

An existing `flame/config.toml` can stay, also the one of an older build or of Flame itself. Notes for Linux (Wine / Proton), all options and the build
are described in [HIRES.md](HIRES.md).

## Status

Tested with the German GOG version 1.7 on Linux under Wine from 1024x768 to 3840x2160. Not tested:
Windows, the Steam and disc versions, multiplayer and other languages. The calm water and lava were not
tested in 4K, in long sessions and with a switch to the desktop. The details are in the
[status section of HIRES.md](HIRES.md#status). Use it at your own risk and keep a backup of your
saves.

Saves and network sessions of Flame and of the unpatched game are incompatible, see the Flame
readme below.

---

# Flame

> The rest of this file is the readme of the Flame project, unchanged. Its installation section
> points to the releases of Flame itself, which do not contain the additions of Flame Hellfire.

Flame modifies the Dungeon Keeper 2 code to fix the bugs found in both single and multiplayer.
It works with the Disk, Steam and GOG versions of the game.

Warning: Saves and network sessions between Flame and non-Flame Dungeon Keeper 2 versions are [incompatible](https://github.com/DiaLight/Flame/issues/57).
But you can use `-original-compatible` flag to disable some patches that breaks compatibility.

## How to report a bug

1) If you have any bugs in the game, please describe them in the discord channel: https://discord.gg/RvrQpCFUZc or in the GitHub issues.
2) It helps a lot if you include steps how to reproduce found bug
3) Attaching a good test map is welcome

If you reporting several bugs, please split them to several Discord messages / GitHub issues. Please, be sure to have followed the recommended installation steps.

### What bugs are in priority to fix?
Imagine you are playing through a storyline campaign and there are moments
that are extremely frustrating or simply prevent you from progressing further in the game.
These bugs, I consider them critical, and those are the ones I will focus on fixing.

You can vote for an bug that you consider critical at your discretion by placing a rocket emoji(?) on the corresponding issue


## How to install
1) Go to the [releases](https://github.com/DiaLight/Flame/releases) page and download the Flame-1.7.0-*.zip file of the newest release
2) Extract the zip file into your Dungeon Keeper 2 game directory
3) That's it. Now you can run `DKII-DX.exe` as usual

Note: It is possible to find newer test builds on [github actions](https://github.com/DiaLight/Flame/actions)

Note 2: The `Data` directory are not required for this to work, but are recommended.

## Files explained

The `Data` folder in the zip file contains patches by Quuz for level editor

# For Software Developers

## How it is done

Flame is a new approach to modifying the compiled code of Dungeon Keeper 2

Flame recompiles some functions of `DKII.EXE` into a separate `flame/Flame.dll` file.
`DKII-DX.EXE` depends on `PATCH.dll`. I decompiled whole `PATCH.dll` functional and included it into `flame/Flame.dll`.
Flame comes with its own `PATCH.dll` which handles loading `flame/Flame.dll` and replacing the references to
the original functions with the references to recompiled functions.
Recompiled functions are supplemented with switchable changes that fix some game bugs and add some functionality

### History

[Earlier](https://github.com/DiaLight/Flame/tree/93e04efaba41bb3a574b33a0a8d91d2f63d4b31d "Exe merge approach"), this project implemented an approach to recompiles some functions of `DKII.EXE` into a separate `.exe` file.
Then it merges this file with the original `.exe` file, replacing the references to the original functions with the references to recompiled functions. Due to development and debug complexity the exe merge method was replaced by the dll dynamic loading with function replacement.

Also [Earlier](https://github.com/DiaLight/Flame/tree/46e5b0c1df93060bd01a83bb6d14d064e9c8c3dc "Full relinking approach"), this project implemented an approach to fully relinking `DKII.EXE`,
which contains false positive references that caused new bugs. Due to problems with false positive references, the relinking method was replaced by the exe merge method.

## Build requirements
- CMake 3.25 or higher https://cmake.org/download/
- Visual Studio 2022
- Dungeon Keeper II v1.70 (GOG/Steam version)
- Python 3 https://www.python.org/downloads/windows/

## How to build
cmd (instructions is not for powershell):
- `mkdir build && cd build`
- `"D:\Program Files\Visual Studio Community\2022\VC\Auxiliary\Build\vcvars32.bat"`
- `cmake -DCMAKE_BUILD_TYPE=Debug -GNinja -DCMAKE_INSTALL_PREFIX=../install ..`
- `cmake --build .`
- `cmake --install .`
- `copy /Y "..\install\PATCH.dll" "<Dungeon Keeper2 dir>\PATCH.dll"`
- `copy /Y "..\install\flame" "<Dungeon Keeper2 dir>\flame"`