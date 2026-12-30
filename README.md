# FH2 Recompiled NX

A native Nintendo Switch port of Forza Horizon 2 (Xbox 360), made by static recompilation.

It is not an emulator. A code generator translates the PowerPC code of the game to C++ on a PC, and a compiler builds that
for the Switch. A native renderer reads the game's GPU commands and draws them with deko3d, the low-level graphics library
of devkitPro.

This project is a fork of [FH2 Recompiled](https://github.com/Gabrick75/fh2-recompiled) by Gabrick75, which runs the game on
Android and Linux. Its Switch build started in [antoxa2584x's fork](https://github.com/antoxa2584x/fh2-recompiled-sw).
The Android and Linux versions are still in this repository. [README.upstream.md](README.upstream.md)
([Português](README.pt-BR.md)) describes them.

Based on FH1-nx (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3. The renderer, some of the game code
and the settings menu are modified versions of parts of FH1-nx. This project is not an official FH1-nx release.

## Status

Work in progress. The game starts, you can drive in free roam and race, with sound, and it saves. A race with all opponents
ran at 28 to 30 fps in a test of an earlier build. See [Performance](#performance). Known problems:

- The cars of the opponents reflect a sky that is too bright. The settings template turns these reflections off.
- The sound can crackle for a moment when all CPU cores are full.
- Nobody checked long sessions, the screens after a race, the car dealer, the paint shop, docked mode or online play.

[docs/deko3d.md](docs/deko3d.md) has the full list.

> [!WARNING]
> **Official source:** this repository only. FH2 Recompiled NX is free and never comes with the game's files. If you paid for
> it, or got it as an NSP with the game inside, it is a pirated repack. It is not official, somebody may have changed it,
> and it gets no support.

## What you need

- **Your own copy of the game:** Forza Horizon 2 for Xbox 360, title ID `4D530AA4`, as an ISO or as its extracted files.
  We tested version 0.0.0.6. The USA edition (0.0.0.12) should work too, but nobody tested it on the Switch. See
  [Editions](docs/game-files.md#editions).
- **A Switch that runs homebrew** (Atmosphère).
- **A start with title takeover.** Hold R while you start any game, then choose FH2 Recompiled in the homebrew menu. Album
  (applet) mode does not have enough memory.
- **About 9.5 GB free** on the SD card.
- **A PC** with Chrome or Edge, or with Python, for the game files.

## Installing

1. **The program.** Extract `fh2-recompiled-nx-<version>.zip` from the
   [releases](https://github.com/santiagax99/fh2-recompiled-nx/releases) into `sdmc:/switch/`. It has the program, the
   settings and the two translated shader files. If you build from source, make the shader files too
   ([docs/deko3d.md](docs/deko3d.md#shaders)).
2. **Your game files.** Open the [installer page](https://santiagax99.github.io/fh2-nx-installer/) in Chrome or Edge on a PC
   and give it your ISO. It works in the browser and uploads nothing. Extract its `fh2-game-files.zip` into
   `sdmc:/switch/`.

   Or run the preparation tool. Without `--no-sound` it also converts the sound banks to PCM, which is optional:

   ```sh
   python3 tools/switch/prepare_game.py /path/to/ForzaHorizon2.iso /path/to/new-folder --no-sound
   ```

   Copy `new-folder/fh2` into `sdmc:/switch/` too. The tool sends nothing over the network.
   [docs/game-files.md](docs/game-files.md) says what the tool needs and what it makes.

The first start also collects the original shaders from your game files. This takes some seconds.

At the end you have:

```text
sdmc:/switch/fh2/
  fh2.nro              the program
  fh2.toml             the settings
  deko3d_glsl.bin      the shaders for deko3d
  shadercache_dksh.bin compiled shaders (optional, saves time while you play)
  game_root/           your game files
  overrides/           files that replace files of the game (optional)
```

`overrides` can hold the sound banks as PCM or a mod, such as the [lighting mod](docs/game-files.md#lighting-mod).

### Updating

1. Close the game.
2. Make a copy of your saves, the folder `sdmc:/switch/fh2/fh2/`. Do not delete that folder.
3. Copy `fh2.nro` and the two shader files from the new zip into `sdmc:/switch/fh2/` and replace the old ones. From 0.1.0 or
   0.1.1 to 0.1.2 you need only `fh2.nro`.

Keep `fh2.toml` if you changed it: a full extract of the zip replaces it. `game_root` and `overrides` stay as they are, so you
do not need the installer page again. You can delete `fh2_shaders.nfsp` and `fh2_shaders.nfsspv` from older builds.

## Settings

Press L + R + Minus in the game for the settings menu. It changes the resolution, the detail, the picture, the language
and an experimental weather, and it saves into `fh2.toml`.

`fh2.toml` next to the program lists the settings and says what each one does. The program reads it at start. The settings
that you probably want:

| Setting | What it does |
|---|---|
| `nfsmw_renderizador` | must be `"nativo"`, or the game shows no picture |
| `user_language`, `user_country` | the language of the game. Without them it is the system language of the console. Choose it in the settings menu: PROFILE, LANGUAGE. It needs a restart. |
| `fh1_dk_dr_min` | the lowest scale of the dynamic resolution. 1.0 is 720p. The template uses 0.9. |
| `fh1_upscale` | how the picture is scaled: `"fsr_lite"`, `"fsr_full"`, `"sharpen"`, `"bilinear"` or `"nearest"` |
| `fh2_mundo_objetos`, `_multidao`, `_reflexos`, `_grama`, `_sombras` | the detail of objects, crowd, reflections, grass and shadows. 1.0 is the Xbox 360. |
| `fh2_opponent_reflections`, `fh2_motion_blur` | `true` turns on the reflections on the cars of the opponents and the motion blur |
| `nfsmw_switch_gpu_mhz` | the GPU in handheld mode: 460 (default, a profile of the console's own system) or 0 for the system's choice |
| `input_xbox_layout` | `true` maps the buttons by position, as on an Xbox pad |

Some names are Portuguese or Spanish, because the projects that this one comes from use them.

## Reporting a problem

Make the problem happen, then attach the newest `sdmc:/switch/fh2/logs/fh2_NNN.log` to the issue. After a crash, attach
`sdmc:/switch/rex_crash.log` too. Read the files before you post them, and remove what is private. For a picture problem, add a
screenshot. Say where in the game it happened and which settings you changed.

Never attach game files or anything that is made from them.

## Performance

The target is 30 fps. Measured in handheld mode in one race with all opponents and clear weather:

| Part of the race | Frame rate |
|---|---|
| Start | 28.3 to 30 fps |
| Later | 30 fps |

A clock tool set the clocks:

| Clock | Our test | Normal in handheld mode |
|---|---|---|
| CPU | 1020 MHz | 1020 MHz |
| Memory | **1600 MHz** | 1331.2 MHz |
| GPU | 460.8 MHz | 307.2 or 460.8 MHz (a profile of the console's own system, which the program asks for) |

That build used a profile of the game code (PGO), less detail than on the Xbox 360, extra settings and the PCM sound banks.
[docs/deko3d.md](docs/deko3d.md#speed) lists them.

A newer build without PCM banks, with sound in 5.1 at 48 kHz, drove six minutes in free roam. It ran at 27 to 30 fps, but the
first 20 seconds after the load ran at 21 to 25 fps. The CPU and the GPU had no overclock. We did not
measure a race with that build.

[docs/performance-history.md](docs/performance-history.md) has the steps and numbers of the older builds, which used Vulkan.

The program itself does not overclock by default. To get the clocks of our test, use a clock tool such as sys-clk, or the
clock settings in `fh2.toml`. We did not test the settings in `fh2.toml`.

## Building from source

[docs/switch.md](docs/switch.md) has the steps. In short: Linux with Clang 20, CMake, Ninja and Python. devkitPro with
devkitA64, libnx and deko3d. Your own extracted disc in `assets/game_root`. The code generator writes the
translated game code on your machine, and it stays there. Git ignores everything that is made from the game.

## Documents

- [docs/switch.md](docs/switch.md): how to build and run the Switch version, and how to make a release
- [docs/deko3d.md](docs/deko3d.md): the renderer, its state, the shader files, the settings menu and the weather
- [docs/game-files.md](docs/game-files.md): the files on the SD card and the preparation tool
- [docs/performance-history.md](docs/performance-history.md): what we did for speed, with the numbers
- [docs/renderizador_nativo.md](docs/renderizador_nativo.md): the native renderer (Portuguese, from upstream)
- [docs/fh2_disco.md](docs/fh2_disco.md): the files of the disc (Portuguese, from upstream)
- [README.upstream.md](README.upstream.md): Android and Linux

## Credits

- Playground Games and Turn 10 Studios made Forza Horizon 2. This is an unofficial fan port.
- [Gabrick75](https://github.com/Gabrick75) for [FH2 Recompiled](https://github.com/Gabrick75/fh2-recompiled): the
  recompiled game, its fixes and its native renderer. Nearly everything here stands on it.
- [antoxa2584x](https://github.com/antoxa2584x/fh2-recompiled-sw) for the first Switch build of FH2 Recompiled
- [StevensND](https://github.com/StevensND/nfsmw-nx) for nfsmw-nx: the Switch backend of the SDK and the native renderer
- [codepdbh](https://github.com/codepdbh/nfsmw-android) for nfsmw-android, and madelrandel-blip for
  [NFSMW Recompiled](https://github.com/madelrandel-blip/NFSMW-Recompiled)
- Tom Clay for the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk), built on [Xenia](https://xenia.jp)
- [arcanite24](https://github.com/arcanite24/shiftglue-sdk) for the ShiftGlue SDK
- hedge-dev for [XenosRecomp](https://github.com/hedge-dev/XenosRecomp)
- devkitPro for devkitA64 and deko3d, and switchbrew for libnx
- [KazekiKitten](https://github.com/KazekiKitten/fh1-nx) and the FH1-nx contributors for FH1-nx: the deko3d renderer, game
  code, the settings menu and the model for these documents. [app/deko3d/README.md](app/deko3d/README.md) has the credits of
  the renderer.

[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists all projects and libraries with their licenses.

## Legal

Forza, Forza Horizon, Xbox and Xbox 360 are trademarks of the Microsoft group of companies. Nintendo Switch is a trademark
of Nintendo. This project is not affiliated with Microsoft, Playground Games, Turn 10 Studios or Nintendo.

You need your own copy of the game. This repository contains no original game files and no code generated from the game.
The settings files of the [lighting mod](docs/game-files.md#lighting-mod) are changed versions of files of the game. A built
program contains the game's program code, translated and compiled. It contains no data files, pictures, sound, video or
shaders of the game, and it does nothing without the files of your own copy.

FH2 Recompiled NX is free software under the [GNU GPL v3](LICENSE). The SDK in `sdk/` is under the
[BSD 3-Clause license](sdk/LICENSE). Forks are welcome. Please give them another name ([TRADEMARK.md](TRADEMARK.md)).

If you hold rights and think that something here infringes them, please open an issue.

Contributing: see [CONTRIBUTING.md](CONTRIBUTING.md).
