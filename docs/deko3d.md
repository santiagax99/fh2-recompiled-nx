# The deko3d renderer

Based on FH1-nx (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3. This is a modified version and not
an official FH1-nx release. [app/deko3d/README.md](../app/deko3d/README.md) lists our changes, the credits and the licenses.

**Work in progress.** The Switch version draws the game with deko3d, the low-level graphics library of devkitPro. The first
Switch builds used Vulkan. We do not make that form any more. The code that reads the game's GPU commands is the same as in
the Linux and Android versions, which still use Vulkan.

## State

- Checked on the console: the open world by day with the sun shadows and all cameras, a race in the evening with its intro,
  and the open world at night.
- Not checked yet: the screens after a race, the car dealer, the photos of cars, the paint shop and long sessions.

Known problems:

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

These numbers are from a build with all of this:

- a build with a PGO profile of the game code ([switch.md](switch.md) says how to record one)
- the settings of the [template](../config/switch/fh2.toml), with less detail than on the Xbox 360, and also
  `fh2_audio_estereo = true`, `fh2_audio_mezcla_hz = 32000` and `switch_read_ends_watch = true`
- the sound banks as PCM ([game-files.md](game-files.md))

At the start of a race the three CPU cores are at 92 to 100 %. Rain costs about 2 ms of GPU time per frame.

A newer build has the sound decoder of FH1-nx. A person drove it for six minutes in free roam with the template as it is and
the original sound banks. The CPU and the GPU had no overclock:

| Part of the drive | Frame rate, average of 10 seconds |
|---|---|
| First 20 seconds after the load | 21.2 and 24.5 fps |
| Later | 27.2 to 30.1 fps |

Nobody measured the start of a race with that build. It also used a PGO profile. Without the profile the game is slower, and
we did not measure how much.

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

## Build

[switch.md](switch.md) has the steps.

## Shaders

The program needs these files next to the NRO:

| File | Content |
|---|---|
| `deko3d_glsl.bin` | the game's shaders, translated to GLSL |
| `shadercache_dksh.bin` | compiled shaders. The console compiles what is not in this file, and that takes time while you play. |

Both files are made from the game's shaders. `tools/deko3d/shader_package.sh` makes them.

The renderer also needs the original shaders of the game. At the first start the program collects them from your own game
files and writes them to `cache/shaders_<number>.nfsspv` next to the NRO. This took 2.5 seconds on the console. It reads
these files, so do not remove them from `game_root`:

- the `.fxobj` files in `media/shaders`
- the zips in `media/tracks`
- `default.xex` and `XMediaFacade_default.xex`

If shaders are missing, the log says how many, and the next start tries again. Never share the file in `cache`: it holds the
original shaders. Older builds read `fh2_shaders.nfsp` and `fh2_shaders.nfsspv` next to the NRO. The Switch version does not
use them any more.

### Make the two files

The script runs three optimizer passes. The files on our console, which gave the numbers in [Speed](#speed), had 40 passes
for most shaders. Files from the script draw the same picture but need more GPU time. We did not measure how much.

`shader_package.sh` is a script for developers: you must build its tools yourself. Run
`tools/switch/prepare_game.py --shaders` first ([game-files.md](game-files.md)). It leaves the extracted shader containers
in `app/out/shaders_fh2/contenedores`. The head of the script lists its inputs:

| Input | What it is |
|---|---|
| `TOOLS` | a folder with `dxc/`, `spirv-cross-build/`, `uam/` (uam built for the PC), `xenosrecomp-src/` and `xenosrecomp-build/` |
| `FH1NX` | the folder `tools/` of FH1-nx, commit `d4ba17e` |
| `PRECOMPILE` | the program of `tools/dksh_precompile` in FH1-nx |
| `CONTAINERS` | the extracted shader containers |
| `OUT` | the output folder. The two files are in its folder `sd`. |

The folder `sd` also gets `fh2_shaders.nfsspv`. It is only the reference for the test `tools/tests/fh2_dk_library_test.sh`,
which checks that the program makes the same bytes. It holds the original shaders, so never share it.

The source for `xenosrecomp-src` is `tools/deko3d/xenosrecomp`, a modified copy of XenosRecomp. Its folder `thirdparty/` is not
in this repository. Take it from `thirdparty/reblue-XenosRecomp/thirdparty` of FH1-nx, or from the repositories in
`tools/deko3d/xenosrecomp/.gitmodules`.
