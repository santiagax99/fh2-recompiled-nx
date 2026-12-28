# The deko3d renderer

Based on FH1-nx (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3. This is a modified version and not
an official FH1-nx release. [app/deko3d/README.md](../app/deko3d/README.md) lists our changes, the credits and the licenses.

**Work in progress.** This branch draws the game with deko3d, the low-level graphics library of devkitPro, and not with
Vulkan. The NRO then has no Mesa driver. The code that reads the game's GPU commands stays the same. Only the Switch has this
renderer.

## State

- Checked on the console: the open world by day with the sun shadows and all cameras, a race in the evening with its intro,
  and the open world at night.
- Not checked yet: the screens after a race, the car dealer, the photos of cars, the paint shop and long sessions.

Known problems:

- The reflections at the edge of your car flickered in some places. A copy to the wrong place caused it, and this branch
  corrects that. Nobody confirmed on the console yet that the flicker is gone.
- The cars of the opponents reflect a sky that is too bright, also in the evening. The template turns these reflections off
  (`fh2_opponent_reflections = false`).
- The motion blur also smears the cabin and the mirrors in the cockpit view. It is off by default (`fh2_motion_blur`).
- The log can say that two sound banks are missing (`AMB_Park.fsb`, `AMB_SanGimino.fsb`). The cause is not known.
- An older build had a music stutter after a world load. Nobody checked it again.

## Speed

Measured on the console with the CPU at 1020 MHz, the GPU at 460.8 MHz and the memory at 1600 MHz, in one race with all
opponents and clear weather:

| Part of the race | Frame rate |
|---|---|
| Start | 28.3 to 30 fps |
| Later | 30 fps |

These numbers need all of this:

- a build with a PGO profile of the game code ([switch.md](switch.md) says how to record one)
- the settings of the template of this branch, with less detail than on the Xbox 360, and also `fh2_audio_estereo = true`,
  `fh2_audio_mezcla_hz = 32000`, `fh2_nativo_grabador = true` and `switch_read_ends_watch = true`
- the sound banks as PCM ([game-files.md](game-files.md))

Without them the game is slower, and we did not measure how much. At the start of a race the three CPU cores are at 92 to
100 %. Rain costs about 2 ms of GPU time per frame.

## Settings menu

Hold L and R and press Minus. The menu changes the weather, the dynamic resolution, the detail and the picture, and it saves
into `fh2.toml`. The game pauses while the menu is open. A row says so when it needs a restart. Nobody checked the page
CONTROLS, the rows that need a restart, and the menu during a race. The menu draws its text with the fonts of your own game
files.

## Weather (experimental)

`fh2_weather` adds the weather of FH1-nx to the game. It is off by default. It changes the look and the sound, not the grip.

- `overcast` and `rain` worked on the console.
- `storm`, `snow`, `blizzard`, `changing` and `winter` are not finished. Nobody checked them, the wind, the thunder, the roofs
  or rain in a race.
- The mirrors show no rain. On a wet road there is a bright patch with a ragged edge under your car.

If you made the shader files with the first commit of this branch (`28f89c1`), make them again from the stage `glsl`. The old
files draw the background of the menus too small when the dynamic resolution is active.

## Build

You need everything in [switch.md](switch.md), but not the Vulkan driver. deko3d is a part of devkitPro.

```sh
DEKO3D=1 SAIDA=$PWD/app/out/switch-dk JOBS=8 ./build_switch.sh
```

Use a folder of its own (`SAIDA`), because the two forms have different options. Without `DEKO3D=1` the script builds the
Vulkan form as before.

## Shaders

The renderer cannot use the shader library of the Vulkan form. It needs these files next to the NRO:

| File | Content |
|---|---|
| `deko3d_glsl.bin` | the game's shaders as GLSL |
| `fh2_shaders.nfsspv` | the table that finds a shader |
| `shadercache_dksh.bin` | compiled shaders. The console compiles what is not in this file, and that takes time while you play. |

These files are made from the game. Do not share them.

`tools/deko3d/shader_package.sh` makes them from the containers that `tools/xenos/biblioteca.sh` extracts. It is a script for
developers: you must build its tools yourself. The head of the script lists its inputs:

| Input | What it is |
|---|---|
| `TOOLS` | a folder with `dxc/`, `spirv-cross-build/`, `uam/` (uam built for the PC), `xenosrecomp-src/` and `xenosrecomp-build/` |
| `FH1NX` | the folder `tools/` of FH1-nx, commit `d4ba17e` |
| `PRECOMPILE` | the program of `tools/dksh_precompile` in FH1-nx |
| `CONTAINERS` | the extracted shader containers |
| `OUT` | the output folder |

The source for `xenosrecomp-src` is `tools/deko3d/xenosrecomp`, a modified copy of XenosRecomp. Its folder `thirdparty/` is not
in this repository. Take it from `thirdparty/reblue-XenosRecomp/thirdparty` of FH1-nx, or from the repositories in
`tools/deko3d/xenosrecomp/.gitmodules`.
