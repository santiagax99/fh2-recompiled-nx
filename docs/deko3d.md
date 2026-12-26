# The deko3d renderer

Based on FH1-nx (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3. This is a modified version and not
an official FH1-nx release. [app/deko3d/README.md](../app/deko3d/README.md) lists our changes, the credits and the licenses.

**Work in progress.** This branch draws the game with deko3d, the low-level graphics library of devkitPro, and not with
Vulkan. The NRO then has no Mesa driver. The code that reads the game's GPU commands stays the same. Only the Switch has this
renderer.

## State

- Checked on the console: the open world by day with the sun shadows and all cameras, a race in the evening, and the open
  world at night.
- Not checked yet: the car dealer, the photos of cars and the paint shop.

Measured on the console with the CPU at 1020 MHz, the GPU at 460.8 MHz and the memory at 1600 MHz. A script drove the race:

| Place | deko3d | Vulkan |
|---|---|---|
| Race, average | 28.6 fps | 28.3 fps |
| Start spot in the open world | 30 fps | 26.5 fps |

These runs had no live reflections on the cars. The settings template of this branch turns them on
(`fh2_mundo_reflexos = 0.5`, `fh2_reflexo_faces = 2`).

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
