# Game files on the SD card

The program needs files that are made from your own copy of the game. This page says which files, how big they are, and
how to make them. This repository and its releases contain none of them. Never share them.

## What the console needs

| Path in `sdmc:/switch/fh2/` | What it is | Size | Needed |
|---|---|---|---|
| `fh2.nro` | the program | about 80 MB | yes |
| `fh2.toml` | the settings | small | yes: without it the game shows no picture |
| `game_root/` | the files of the disc (2988 files) | 7.3 GB | yes |
| `fh2_shaders.nfsp` | the shader library: tells the program which shader the game loads | 78 MB | yes |
| `fh2_shaders.nfsspv`, `deko3d_glsl.bin`, `shadercache_dksh.bin` | the game's shaders for deko3d ([deko3d.md](deko3d.md#shaders)) | | yes. The last one only saves time. |
| `overrides/` | sound banks as PCM | 2.1 GB | no, but they save CPU time |

The program makes these files itself:

| Path in `sdmc:/switch/fh2/` | What it is |
|---|---|
| `fh2/` | the saves and the cache. The cache is in a `cache` folder in it. Keep this folder when you update. |
| `logs/` | the last 20 logs |

Together they need about 9.5 GB on the SD card.

The folder `$SystemUpdate` of the disc (147 MB) holds an update of the Xbox 360 system. The game does not need it.

### The sound banks

The disc has 1029 FMOD banks. Most of them hold XMA sound, and the console must decode that while you drive. The PCM
version of a bank needs no decoder. The other banks (radio music and most voices) are MPEG and stay as they are.

The program looks for a folder `overrides` next to the NRO. A file in it replaces the file with the same path in
`game_root`. The setting `game_data_overrides` can name another folder.

### The shader library

The native renderer cannot use the Xbox 360 shaders directly. `tools/xenos/biblioteca.sh` extracts them, translates them to
SPIR-V and packs them. The Switch program uses this library only to recognize the shaders, and it draws with the files for
deko3d. The library has 3729 shaders. Four shaders do not translate.

One more shader exists only while the game runs, because the game puts it together in memory
(`v_7DF2D08F4E839FB6_54`). A Linux run with `--fh2_nativo_volcar_sueltos=FOLDER` writes it. Set `SUELTOS=FOLDER` for
the preparation tool to add it. The library that we use on the console has it. With the library
of 3729 shaders a Linux run showed a correct picture in free roam. We did not test that library on the console.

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

`tools/switch/prepare_game.py` makes everything in one step, except the three shader files for deko3d. For those, run
`tools/deko3d/shader_package.sh` after it ([deko3d.md](deko3d.md#shaders)).

```sh
python3 tools/switch/prepare_game.py /path/to/ForzaHorizon2.iso /path/to/new-folder
```

The source can also be a folder with the extracted files. The tool only reads it. It sends nothing over the network,
except that the shader step downloads its compiler. The result is `new-folder/fh2`. Copy that folder into
`sdmc:/switch/`, next to the files of the release.

| Step | Needs | Time on our server | Option to skip it |
|---|---|---|---|
| Copy the files, check the edition | Python 3.8 or later | about 10 s | |
| Sound banks to PCM | `ffmpeg` with the decoder `xma2` | about 5.5 minutes | `--no-sound` |
| Shader library | Linux x86-64, this repository, `rexglue` | about 5.5 minutes | `--no-shaders` |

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
     python3 tools/switch/prepare_game.py ...
   ```

   Our library was made with v2025.1.

## An installer for everybody

[fh1-nx](https://github.com/KazekiKitten/fh1-nx) has a web page that reads the ISO in the browser and gives a zip for
the SD card. Its releases contain the translated shaders, so the page only has to copy game files. This project does not
do that now. This section says what such a page would need here.

**Design.** A static page with no server part. The user picks the ISO or a folder. The page reads the disc's file table
(as `tools/fase1_extraer.py` does), checks the SHA-256 of `default.xex`, and writes `fh2/game_root` into a folder or a
zip. All data stays on the computer.

**What is missing:**

- **Shaders.** The chain needs a C++ translator (XenosRecomp), DXC and SPIRV-Tools. For a page, all three must become
  WebAssembly, or the releases must contain the finished library. The library is made from the game's shaders, so this
  is a legal decision and not a technical one.
- **The Direct3D shaders in the program image.** `rexglue` unpacks the XEX files now. A page needs its own code for that.
- **Sound.** The XMA decoder of FFmpeg as WebAssembly. A page can also leave this step out, because the game plays the
  original banks too.
- **Windows and macOS.** The files and the sound steps are plain Python and `ffmpeg`. We ran them only on Linux. The
  shader step is a Bash script for Linux. It can work in WSL2, but nobody tested that.
