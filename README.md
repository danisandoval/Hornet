# Hornet

Hornet is a native Windows version of **Daytona USA** for the Sega Saturn, rebuilt for modern PCs: the original game,
field for field, with a high-resolution widescreen picture, a CRT mode and 60 Hz game logic.

### [Get the latest release here](https://github.com/danisandoval/Hornet/releases/latest)

### This repository and its releases contain no game data. You need your own copy of Daytona USA (USA) to play.

### How Hornet was made

Hornet was built by its author with AI coding agents (Anthropic's Claude) working under strict, automated checks. The
game's SH-2 program was decompiled with Ghidra and hand-ported, function by function, to new C++. Every screen and
every race was compared, frame by frame and by memory, against the original game running in an emulator (Mednafen's
Saturn core in BizHawk). Hornet grew from [Stratos](https://github.com/danisandoval/Stratos), the author's Sega Rally
Championship port, and shares its engine.

## Table of Contents

- [System Requirements](#system-requirements)
- [How to Install](#how-to-install)
- [Features](#features)
  - [Plug and Play](#plug-and-play)
  - [Settings Menu](#settings-menu)
  - [The Original Game, Exactly](#the-original-game-exactly)
  - [HD Version](#hd-version)
  - [CRT Version](#crt-version)
  - [60 Hz Game Logic](#60-hz-game-logic)
  - [Sound](#sound)
  - [Steam Deck](#steam-deck)
  - [Portable, and Updates](#portable-and-updates)
- [Known Issues](#known-issues)
- [FAQ](#faq)
- [Building](#building)
- [Libraries Used and Special Thanks](#libraries-used-and-special-thanks)

## System Requirements

- **Operating system:** Windows 10 or 11, 64-bit (or a Steam Deck through Proton).
- **Graphics:** a graphics card and driver with Direct3D 12 and Shader Model 6.5.
- **Game:** your Daytona USA (USA) disc image as a `.chd` file.

Keep your graphics driver up to date: most startup problems come from old drivers.

## How to Install

1. Make a `.chd` image of your own Daytona USA (USA) disc.
2. Download `Hornet-<version>-win64.zip` from the [releases](https://github.com/danisandoval/Hornet/releases/latest)
   and unzip it anywhere you can write to.
3. Put the `.chd` beside `hornet.exe`, or set its path as `disc = ...` under `[game]` in `hornet.ini`.
4. Start `hornet.exe`. Windows may warn that the program is not signed: choose **More info**, then **Run anyway**.
   (`Play.bat` starts it too, with a console that shows what it is doing.)

> **Note:** only the USA release is supported. If no image is found, Hornet lists every place it looked.

## Features

#### Plug and Play

Point Hornet at your disc image and play. There is no emulator to set up and no BIOS: Hornet is a native program
that reads the game's program data, models, textures, courses, sounds and music from your disc while it runs, and never
copies or unpacks it.

#### Settings Menu

Press **F1** on the keyboard or **Back** on the controller, anywhere in the game, to open the settings, drawn in the
game's own style with its fonts. The game pauses while it is open. Each row says what it does and whether it applies
now or after a restart; your changes are saved to `hornet.ini`, comments kept. Editing `hornet.ini` by hand still
works.

#### The Original Game, Exactly

Hornet's game code is a function-by-function port of the game's own program: the arcade and Saturn modes, the three
courses, time attack, the menus, the attract mode, rankings, name entry and saves, and the hidden extras, with every
screen checked against the original. The original picture is kept too: the Saturn renderer at the game's own
resolution, bit for bit.

#### HD Version

- Any internal resolution up to 8x the Saturn's, or the window's own size: 4K and beyond.
- Widescreen (16:9, 16:10, 21:9) with a Hor+ field of view. The HUD keeps its 4:3 proportions, anchored left, centre
  and right (`hud = race | fixed | stretch`). The game's black letterbox bands are left out when the picture fills the
  screen's height.
- A modern 3D renderer: perspective-correct textures, a real depth buffer, and every model drawn in floating point from
  the game's own model data, in place of the Saturn's integer screen maths. Round wheels in place of the Saturn's
  six-sided ones.
- The whole course drawn with no pop-in (`DRAW DISTANCE = FULL`), and the cars at their best level of detail at every
  distance.
- Nearest, bilinear or anisotropic texture filtering.

#### CRT Version

The game at its own resolution (1x, or 2x for less shimmer) shown through Hornet's own CRT shader: scanlines, an
aperture-grille, slot or shadow mask and an adjustable strength. Every picture is presented at a steady moment of the
refresh. On a 120 Hz or 240 Hz display, an experimental beam simulation draws the picture like a CRT's beam, for
sharper motion.

#### 60 Hz Game Logic

The Saturn game steps its world 20 times a second. With `GAME LOGIC = 60` (the default) the game's own step runs every
field, in thirds of the original's: real 60 Hz motion, not interpolation. Races, the cameras, the other cars and every
screen run at it; lap times stay close to the original's. `GAME LOGIC = ORIGINAL` is the console's rate. Analog
steering with a gamepad's left stick is one setting away (`STEERING = ANALOG`).

#### Sound

The game's sound driver is reimplemented natively: its commands and its sound data played by Hornet's own mixer, with
the console's effects approximated natively. The music plays from your disc's CD audio tracks.

#### Steam Deck

Add `hornet.exe` to Steam as a non-Steam game and run it with Proton. With the full draw distance it holds 60 frames a
second on the Deck.

#### Portable, and Updates

Settings (`hornet.ini`) and saves (`hornet.sav`, the console's backup memory) live beside `hornet.exe`, so the folder
can be moved or copied. Crash reports stay on your machine.

At a start, Hornet asks GitHub once whether there is a newer release, and if there is, asks you whether to update. Yes
downloads it from this project's releases, checks it against the release's SHA-256, replaces the program and starts
again; your settings and saves are kept. That is Hornet's only network connection; turn it off with the settings
menu's `UPDATE CHECK` row or `check_updates = false` under `[game]` in `hornet.ini`.

## Known Issues

- On a graphics card without rasterizer-ordered views, the modern renderer keeps its depth by a slower fallback, and
  with the full draw distance that fallback has stalled a graphics card. If the game freezes there, set
  `DRAW DISTANCE = GAME`. Cards with them (most since 2015) are not affected.
- The CRT beam simulation is experimental and needs a 120 Hz or faster display.
- Small timing differences from the console's CPU are not modelled: a few transitions can come one field early or late.
- The program is not code-signed, so Windows SmartScreen warns on the first start. Each release lists the SHA-256 of its
  files.

## FAQ

#### Is this an emulator?

No. Hornet emulates no Saturn CPU, video or sound chip. The game's logic is ported to new C++, its pictures are drawn
with Direct3D 12 and its sound by a native mixer; every model, texture, course and sound is read from your disc at run
time. The download contains no game data, no BIOS and no game binary.

#### Which version of the game do I need?

The USA release of Daytona USA, as a `.chd` disc image. Other regions are not supported.

#### Does it need the Saturn BIOS?

No.

#### The game does not start or reports a problem. What should I do?

Started from `hornet.exe`, it says what went wrong in a message box; started from `Play.bat`, its console stays open
with the details. Update your graphics driver. If it still fails, open an issue with that message and, if there is one,
the crash report from `local\logs`.

## Building

You don't need to build Hornet to play it: download a [release](https://github.com/danisandoval/Hornet/releases/latest).
To build it yourself, see [BUILDING.md](BUILDING.md). `SOURCE_COMMIT.txt` names the exact commit this source comes
from.

## Libraries Used and Special Thanks

- [SDL3](https://github.com/libsdl-org/SDL) for the window, input and sound.
- [libchdr](https://github.com/rtissera/libchdr) with its decoders ([dr_flac](https://github.com/mackron/dr_libs) and
  others) to read the disc image; its miniz also unpacks the updates.
- [DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler) to build the shaders.
- [Stratos](https://github.com/danisandoval/Stratos) and [Kamata](https://github.com/danisandoval/Kamata), the author's
  Sega Rally Championship and Ridge Racer V ports, for the engine and its Direct3D 12 layer.
- [Ghidra](https://github.com/NationalSecurityAgency/ghidra) to read the game's program, and
  [BizHawk](https://github.com/TASEmulators/BizHawk) with Mednafen's Saturn core as the reference Hornet was checked
  against; neither is part of Hornet.
- Third-party components and their licences: [third_party/PROVENANCE.md](third_party/PROVENANCE.md).

Hornet is free software under the GNU General Public License version 3, with an additional permission under its
section 7 for loading NVIDIA's Streamline and DLSS libraries at run time (see [LICENSE](LICENSE)). Hornet is not
affiliated with or endorsed by Sega. Daytona USA is a trademark of SEGA Corporation.
