# FH2 Recompiled NX

A native Nintendo Switch port of Forza Horizon 2 (Xbox 360), made by static recompilation.

It is not an emulator. A code generator translates the PowerPC code of the game to C++ on a PC, and a compiler builds that
for the Switch. A native renderer reads the game's GPU commands and draws them with Vulkan (Mesa's NVK driver, linked
into the program).

This project is a fork of [FH2 Recompiled](https://github.com/Gabrick75/fh2-recompiled) by Gabrick75, which runs the game on
Android and Linux. Its Switch build started in [antoxa2584x's fork](https://github.com/antoxa2584x/fh2-recompiled-sw).
The Android and Linux versions are still in this repository. [README.upstream.md](README.upstream.md)
([Português](README.pt-BR.md)) describes them.

## This branch: the deko3d renderer

Based on FH1-nx (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3.

The branch `deko3d` adds a second renderer for the Switch, which draws with deko3d and not with Vulkan. It is work in
progress. The renderer is a modified version of the one in FH1-nx. This project is not an official FH1-nx release.
[docs/deko3d.md](docs/deko3d.md) has the state, the known problems and the build steps.

The rest of this page describes the Vulkan form, as in the branch `main`.

## Status

Work in progress. The game starts, you can drive in free roam and race, with sound, and it saves. Known problems:

- It does not hold 30 fps everywhere, not even with an overclock. With the CPU at 1785 MHz, less detail and 75 % resolution,
  country roads run at 28 to 30 fps, the festival at 22 to 26 fps and the start of a race at about 24 fps. A newer build
  drove a race at 28.3 fps on average with the CPU at 1020 MHz. See [Performance](#performance).
- A race has single frames of 60 to 75 ms. You see them as short stutters. The cause is not known.
- Four of the game's shaders do not translate. The native renderer still has image errors in some places.
- Nobody checked long sessions, night, rain, smoke, docked mode or online play.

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
- **A Linux PC** for the shader library. The program does not include it, because it is made from the game's own files.

## Installing

1. **The program.** Extract `fh2-recompiled-nx-<version>.zip` into `sdmc:/switch/`. If there is no release yet, build it from
   source.
2. **Your game files.** Run the preparation tool on the PC:

   ```sh
   python3 tools/switch/prepare_game.py /path/to/ForzaHorizon2.iso /path/to/new-folder
   ```

   Copy `new-folder/fh2` into `sdmc:/switch/` too. The tool sends nothing over the network.
   [docs/game-files.md](docs/game-files.md) says what the tool needs and what it makes.

At the end you have:

```text
sdmc:/switch/fh2/
  fh2.nro              the program
  fh2.toml             the settings
  fh2_shaders.nfsp     the game's shaders, translated for the native renderer
  game_root/           your game files
  overrides/           the sound banks as PCM (optional, saves CPU time)
```

### Updating

Replace `fh2.nro`. Keep `fh2.toml` if you changed it: a full extract of the zip replaces it. `game_root` and `overrides`
stay as they are. The release notes say when you must make the shader library again.

Your saves are in `sdmc:/switch/fh2/fh2/`. Do not delete that folder. Make a copy of it before an update.

## Settings

`fh2.toml` next to the program lists the settings and says what each one does. The program reads it at start. The settings
that you probably want:

| Setting | What it does |
|---|---|
| `nfsmw_renderizador` | `"nativo"` is the native renderer. Without this line the program uses the emulated GPU, at about 1 fps. |
| `user_language` | the language of the game: 1 English, 4 French, 5 Spanish, 9 Portuguese, 12 Russian and others |
| `fh2_nativo_escala` | the resolution of the 3D scene in percent of 720p. The template uses 75. |
| `present_effect` | how the picture is scaled: `"bilinear"`, `"cas"` (sharper) or `"fsr"` |
| `fh2_mundo_objetos`, `_multidao`, `_reflexos`, `_grama`, `_sombras` | the detail of objects, crowd, reflections, grass and shadows. 1.0 is the Xbox 360. |
| `fh2_nativo_profundidad_previa` | `false` leaves out a depth pass and saves time. Set `true` if something looks wrong. |
| `nfsmw_switch_gpu_mhz` | the GPU in handheld mode: 460 (default, a profile of the console's own system) or 0 for the system's choice |
| `input_xbox_layout` | `true` maps the buttons by position, as on an Xbox pad |

Some names are Portuguese or Spanish, because the projects that this one comes from use them.

## Reporting a problem

Make the problem happen, then attach the newest `sdmc:/switch/fh2/logs/fh2_NNN.log` to the issue. After a crash, attach
`sdmc:/switch/rex_crash.log` too. Read the files before you post them, and remove what is private. For a picture problem, add a
screenshot. Say where in the game it happened and which settings you changed.

Never attach game files or anything that is made from them.

## Performance

**The table of places is from an overclocked console.** A clock tool set these clocks, in handheld mode:

| Clock | Our tests | Normal in handheld mode |
|---|---|---|
| CPU | **1785 MHz** | 1020 MHz |
| Memory | **1600 MHz** | 1331.2 MHz |
| GPU | 460.8 MHz | 307.2 or 460.8 MHz (a profile of the console's own system, which the program asks for) |

With the CPU at 1020 MHz, the GPU at 460.8 MHz and the memory at 1600 MHz, a newer build drove a race at 28.3 fps on average
(2026-12-26). A script drove the car, and the build used a profile of the game code (PGO). We did not measure the other
places with these clocks.

The target is 30 fps. Measured on 2026-12-23 with these clocks and the settings of the template:

| Place | Frame rate |
|---|---|
| Country roads | 28 to 30 fps |
| Festival and camp | 22 to 26 fps |
| Start of a race with all opponents | 23.9 to 24.8 fps |
| The same race, later | 26 to 29.6 fps |

With the detail and resolution of the Xbox 360 the festival gives about 19 to 22 fps.

The CPU is the limit in heavy scenes: the thread that reads the game's GPU commands needs 37 to 39 ms per frame at the
start of a race. The largest gains so far:

- the native renderer in place of GPU emulation: 1.2 fps became 7 to 9 fps
- vertex shaders with fixed formats and without unread outputs: 93 to 96 ms of GPU time became 50 to 54 ms
- no global lock for short atomic sections of the game code: 14.9 fps became 17.6 fps at the festival
- vertex and index caches that do not stay full: no more slowdown after some minutes of driving

[docs/performance-history.md](docs/performance-history.md) has all steps and numbers.

The program itself does not overclock by default. To get the clocks of our tests, use a clock tool such as sys-clk, or the
clock settings in `fh2.toml`. We did not test the settings in `fh2.toml`. An overclock gives more heat and uses more battery.

## Building from source

[docs/switch.md](docs/switch.md) has the steps. In short: Linux with Clang 20, CMake, Ninja and Python. devkitPro with
devkitA64 and libnx. The static NVK driver. Your own extracted disc in `assets/game_root`. The code generator writes the
translated game code on your machine, and it stays there. Git ignores everything that is made from the game.

## Documents

- [docs/switch.md](docs/switch.md): how to build and run the Switch version, and how to make a release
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
- [danfromtico](https://github.com/danfromtico/mesa-switch) for Mesa on the Switch, and the Mesa project for NVK
- devkitPro for devkitA64, and switchbrew for libnx
- [KazekiKitten](https://github.com/KazekiKitten/fh1-nx) and the FH1-nx contributors for FH1-nx: the deko3d renderer of this
  branch and the model for these documents. [app/deko3d/README.md](app/deko3d/README.md) has the credits of that renderer.

[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists all projects and libraries with their licenses.

## Legal

Forza, Forza Horizon, Xbox and Xbox 360 are trademarks of the Microsoft group of companies. Nintendo Switch is a trademark
of Nintendo. This project is not affiliated with Microsoft, Playground Games, Turn 10 Studios or Nintendo.

You need your own copy of the game. This repository contains no game files and no code generated from the game. A built
program contains the game's program code, translated and compiled. It contains no data files, pictures, sound, video or
shaders of the game, and it does nothing without the files of your own copy.

FH2 Recompiled NX is free software under the [GNU GPL v3](LICENSE). The SDK in `sdk/` is under the
[BSD 3-Clause license](sdk/LICENSE). Forks are welcome. Please give them another name ([TRADEMARK.md](TRADEMARK.md)).

If you hold rights and think that something here infringes them, please open an issue.

Contributing: see [CONTRIBUTING.md](CONTRIBUTING.md).
