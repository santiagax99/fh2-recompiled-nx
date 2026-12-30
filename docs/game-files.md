# Game files on the SD card

The program needs files that are made from your own copy of the game. This page says which files, how big they are, and
how to make them. This repository and its releases contain none of them. Never share them. The [lighting mod](#lighting-mod)
is optional, and its files are in this repository.

## What the console needs

| Path in `sdmc:/switch/fh2/` | What it is | Size | Needed |
|---|---|---|---|
| `fh2.nro` | the program | about 80 MB | yes |
| `fh2.toml` | the settings | small | yes: without it the game shows no picture |
| `game_root/` | the files of the disc (2988 files) | 7.3 GB | yes |
| `deko3d_glsl.bin` | the game's shaders, translated for deko3d ([deko3d.md](deko3d.md#shaders)) | 4 MB | yes |
| `shadercache_dksh.bin` | the same shaders, compiled | 45 MB | no, but it saves time while you play |
| `overrides/` | files that replace files of the game: the sound banks as PCM, or a mod such as the [lighting mod](#lighting-mod) | 2.1 GB for the sound banks | no |

The program makes these files itself:

| Path in `sdmc:/switch/fh2/` | What it is |
|---|---|
| `fh2/` | the saves and the cache. The cache is in a `cache` folder in it. Keep this folder when you update. |
| `cache/` | the shader library, about 6 MB. The first start makes it from your game files. It holds the original shaders of the game, so never share it. |
| `logs/` | the last 20 logs |

Together they need about 9.5 GB on the SD card, or 7.5 GB without the PCM banks.

The folder `$SystemUpdate` of the disc (147 MB) holds an update of the Xbox 360 system. The game does not need it.

### The sound banks

**You do not have to convert the sound banks.** The disc has 1029 FMOD banks. Most of them hold XMA sound, and the console
decodes that while you drive. On the console the decoder thread took about 5 % of a CPU core. The PCM version of a bank
needs no decoder. The other banks (radio music and most voices) are MPEG and stay as they are.

The program looks for a folder `overrides` next to the NRO. A file in it replaces the file with the same path in
`game_root`. The setting `game_data_overrides` in `fh2.toml` can name another folder. On the Switch that setting works only
when there is no folder `overrides` next to the NRO.

### Lighting mod

FH2 Xbox One Lighting by [u/Miatazy](https://www.reddit.com/user/Miatazy/) changes the sun, the sky, the fog, the exposure
and the post-processing. The renderer stays the one of the Xbox 360 version.

The mod is five XML files in the folder [`mods/xbox_one_lighting/Anthem`](../mods/xbox_one_lighting/Anthem) of this
repository: `TrackSettings.xml`, and in `Ribbon_00` the files `TimeOfDay.xml`, `TimeOfDayA.xml`, `TimeOfDayB.xml` and
`PostProcessingZones_Safe.xml`. They are unchanged copies from
[FH2 Recompiled](https://github.com/Gabrick75/fh2-recompiled). The zip of the program does not have them. Release 0.1.2 has
the mod as a separate zip,
[fh2-xbox-one-lighting-mod.zip](https://github.com/santiagax99/fh2-recompiled-nx/releases/download/nx-v0.1.2/fh2-xbox-one-lighting-mod.zip).

To install it:

1. Close the game.
2. If the folder `sdmc:/switch/fh2/overrides/media/tracks/Anthem` is already there, make a copy of it.
3. Extract `fh2-xbox-one-lighting-mod.zip` into `sdmc:/switch/`. If you have no `overrides` folder and `game_data_overrides`
   is set in `fh2.toml`, do not extract it there, because a new `overrides` folder turns that setting off. Put the folder
   `Anthem` from the zip in `media/tracks/` in the folder of that setting instead. If an `Anthem` folder is already there,
   make a copy of it first.
4. Start the game. The log then has the line `Runtime::SetupVfs: 5 arquivo(s) do jogo substituido(s)`. The number is higher
   when the folder holds other replacement files too.

To remove the mod, close the game and delete that `Anthem` folder. If you made a copy, put it back. The files in
`game_root` do not change.

The `fh2_mundo_*` settings still apply on top of the mod. For example, shadows reach 85 m with the mod and 202 m without it.
With `fh2_mundo_sombras = 0.5` they reach about 42 m with the mod.

I tested the mod with version 0.1.2 on the console, at one place in daylight. The game ran at 30 fps with an overclock (CPU
1785 MHz, GPU 768 MHz, memory 1600 MHz). The paint of the car had thin stripes that I saw only with the mod. Stock clocks,
night and races are not tested.

### The shader library

**A player on the Switch does not need this library.** The Switch program makes its own at the first start
([deko3d.md](deko3d.md#shaders)). The Linux and Android versions need it as `fh2_shaders.nfsp`.

The native renderer cannot use the Xbox 360 shaders directly. `tools/xenos/biblioteca.sh` extracts them, translates them to
SPIR-V and packs them. The library has 3729 shaders. Four shaders do not translate.

One more shader exists only while the game runs, because the game puts it together in memory
(`v_7DF2D08F4E839FB6_54`). A Linux run with `--fh2_nativo_volcar_sueltos=FOLDER` writes it. Set `SUELTOS=FOLDER` for
the preparation tool to add it. With the library of 3729 shaders a Linux run showed a correct picture in free roam.

## Editions

The program holds code that was made from one edition of `default.xex`. We know two editions. Their program code is very
probably the same, so a program made from one should run with the files of the other. Nobody tested that yet.

| Edition | SHA-256 of `default.xex` | State |
|---|---|---|
| version 0.0.0.6, media ID `15E4FA3D` | `dbbe28a8023b1a39dd9adbbc3cf38ec0d5dc26d85aeef056a6005ad17bbbd684` | all console tests of this port used it |
| USA, version 0.0.0.12, media ID `7C7779D1` | `516b04d7c69313cc581062e44030af3636f689e7f09eed1a709e4319f031feb7` | the upstream project uses it. Not tested on the console. |

Both have the title ID `4D530AA4`, the same entry points and the same image sizes. The files `app/overrides*.toml` hold
instructions and pointers that the upstream project recorded from the USA edition. We compared them with version 0.0.0.6:
all 629 instructions and all 57 pointers are the same, at the same addresses, in all three program files. This is a
sample and not the whole code.

## The preparation tool

`tools/switch/prepare_game.py` makes `game_root` and `overrides` in one step.

```sh
python3 tools/switch/prepare_game.py /path/to/ForzaHorizon2.iso /path/to/new-folder
```

The source can also be a folder with the extracted files. The tool only reads it. It sends nothing over the network,
except that the shader step downloads its compiler. The result is `new-folder/fh2`. Copy that folder into
`sdmc:/switch/`, next to the files of the release.

| Step | Needs | Time on our server | Option |
|---|---|---|---|
| Copy the files, check the edition | Python 3.8 or later | about 10 s | |
| Sound banks to PCM, optional | `ffmpeg` with the decoder `xma2` | about 5.5 minutes | `--no-sound` leaves it out |
| Shader library, for developers | Linux x86-64, this repository, `rexglue` | about 5.5 minutes | `--shaders` adds it |

The server also compiled the program during these measurements. A free computer can be faster.

The tool stops when `default.xex` is not in the table of editions. `--any-edition` lets it go on.

### What the shader step needs

1. `gcc` and `g++` with C++23.
2. The third-party sources: `python3 tools/fetch_thirdparty.py`.
3. The code generator `rexglue`. It reads the program images from the XEX files:

   ```sh
   cmake -S sdk -B sdk/out/linux-amd64 -G Ninja -DCMAKE_BUILD_TYPE=Release \
         -DCMAKE_C_COMPILER=clang-20 -DCMAKE_CXX_COMPILER=clang++-20 \
         -DCMAKE_C_FLAGS=-march=x86-64-v3 -DCMAKE_CXX_FLAGS=-march=x86-64-v3
   cmake --build sdk/out/linux-amd64 --target rexglue
   ```

4. The shader compiler DXC v1.9.2607. The script downloads it (about 490 MB) and checks its SHA-256.
5. SPIRV-Tools. The script takes them from the Android NDK 29.0.14206865 and installs that with `sdkmanager`. To use
   your own SPIRV-Tools, name them and the text that `spirv-val --version` must contain:

   ```sh
   SPIRV_VAL=/usr/bin/spirv-val SPIRV_OPT=/usr/bin/spirv-opt FH2_SPIRV_MARCA=v2025.1 \
     python3 tools/switch/prepare_game.py --shaders ...
   ```

   Our library was made with v2025.1.

We ran the tool only on Linux. The files and the sound steps are plain Python and `ffmpeg`.

## The installer page

The [installer page](https://santiagax99.github.io/fh2-nx-installer/) makes `game_root` in the browser from your ISO, and
uploads nothing. It does not convert the sound banks, because the game plays the original ones. Its
source is [fh2-nx-installer](https://github.com/santiagax99/fh2-nx-installer), a modified copy of the installer of FH1-nx.
