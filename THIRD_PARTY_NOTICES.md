# Third-party notices

FH2 Recompiled NX and FH2 Recompiled are built on the work of other open-source projects. Their licenses apply to their code and to
the parts of this repository derived from it. The rest of this repository is licensed under the GNU General
Public License v3.0 (see [LICENSE](LICENSE)).

## Projects this one is derived from

| Project | Authors | Used for | License |
|---|---|---|---|
| [FH2 Recompiled](https://github.com/Gabrick75/fh2-recompiled) | Gabrick75 and contributors | The project that FH2 Recompiled NX is a fork of: the game's hooks and fixes, the native renderer for FH2, the Android and Linux versions, the tools | GPL-3.0 |
| [fh2-recompiled-sw](https://github.com/antoxa2584x/fh2-recompiled-sw), branch `switch-nro` | antoxa2584x | The first Switch build of FH2 Recompiled: `build_switch.sh`, clocks, PGO, the static DLL modules | GPL-3.0 |
| [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) v0.10.0 | Tom Clay, with portions from [Xenia](https://xenia.jp) by Ben Vanik and the Xenia contributors | `sdk/`: the PowerPC to C++ code generator, the Xbox 360 kernel and runtime, the Xenos GPU command processing and the Vulkan backend | BSD-3-Clause ([sdk/LICENSE](sdk/LICENSE)) |
| [NFSMW Recompiled](https://github.com/madelrandel-blip/NFSMW-Recompiled) | madelrandel-blip | The recompilation project layout this one started from: application setup, code generation setup and tools | GPL-3.0 |
| [nfsmw-nx](https://github.com/StevensND/nfsmw-nx) | StevensND | Changes to the SDK and tools inherited through nfsmw-android; the native renderer (through nfsmw-android) and the shader translator's changes (`tools/xenos/recomp`, from commit `4e3ffc2`) | GPL-3.0 |
| [nfsmw-android](https://github.com/codepdbh/nfsmw-android) | codepdbh | The Android application shell (launcher, SDL3 activity, touch controls, diagnostics) this one was adapted from; the native renderer in `app/src/nativo` (from commit `a7e6e4c`) | GPL-3.0 |
| [NFS-CARBON-360-ANDROID-RECOMP](https://github.com/codepdbh/NFS-CARBON-360-ANDROID-RECOMP) | codepdbh | The way the native renderer is built for another game (`NFSC_RECOMP`, game hooks and links) followed by `FH2_RECOMP`, and its NFS Carbon translator changes | GPL-3.0 |
| [XenosRecomp](https://github.com/hedge-dev/XenosRecomp) | hedge-dev and contributors | The shader translator in `tools/xenos/recomp` | MIT ([tools/xenos/recomp/LICENSE.md](tools/xenos/recomp/LICENSE.md)) |
| [FH1-nx](https://github.com/KazekiKitten/fh1-nx) | KazekiKitten and the FH1-nx contributors | The deko3d renderer and the weather in `app/deko3d`, the hand-written game functions in `app/src/fh1`, the settings menu in `app/src/menu`, the language selection in `app/src/fh2_system_language.*` and steps of the code generator in `tools`, from commit `d4ba17e`, modified. The film decoder `app/src/fh1/fh1_video_*`, first from nfsmw-nx, is from commit `b2f0a1b`, modified. FH2 Recompiled NX is not an official FH1-nx release. Its credits are in [app/deko3d/README.md](app/deko3d/README.md). | GPL-3.0 with additional terms ([app/deko3d/NOTICE.md](app/deko3d/NOTICE.md)) |
| [KazekiKitten/shiftglue-sdk](https://github.com/KazekiKitten/shiftglue-sdk), the SDK of FH1-nx, commit `9211ce28` | KazekiKitten and contributors. Its comments name parts from blur-nx, renut_nx_ultimate_base, edge_of_time_nx and xenia-edge. | The XMA sound decoder: `sdk/src/audio/xma/context.cpp`, `sdk/include/rex/audio/xma/context.h` and `codec_pool.h`, the changes to `wmaprodec.c` of FFmpeg, `tools/tests/xma_codec_pool_test.cpp` | BSD-3-Clause ([sdk/LICENSE](sdk/LICENSE)), LGPL-2.1-or-later for `wmaprodec.c` |
| [XenosRecomp](https://github.com/hedge-dev/XenosRecomp), in the version of [reNut](https://github.com/masterspike52/reNut) and FH1-nx | hedge-dev, masterspike52, KazekiKitten and contributors | The shader translator in `tools/deko3d/xenosrecomp`, modified. Its `thirdparty` folder is not included. | MIT ([tools/deko3d/xenosrecomp/LICENSE.md](tools/deko3d/xenosrecomp/LICENSE.md)) |
| [NFSMW-Recompiled-Mobile](https://github.com/victorgbd/NFSMW-Recompiled-Mobile) | victorgbd | Performance changes ported to this project: MSAA cap, futex wait for the command ring, FPS counter, launcher menu layout | GPL-3.0 |
| [ShiftGlue SDK](https://github.com/arcanite24/shiftglue-sdk), the ReXGlue SDK fork of [Pinyon Shift](https://github.com/arcanite24/pinyon-shift) | arcanite24 and the Pinyon Shift contributors | The HDR output of the presenter (`present_hdr` in `sdk/src/ui/vulkan/vulkan_presenter.cpp`, `sdk/src/ui/shaders/hdr_output.ps.glsl`) | BSD-3-Clause |
| [Pinyon Shift](https://github.com/arcanite24/pinyon-shift) | the Pinyon Shift contributors | The drawing code of the settings menu in `app/src/menu/ui/hostui`, from commit `f1d085c`, `host_ui.*` modified | BSD-3-Clause ([app/src/menu/ui/hostui/LICENSE](app/src/menu/ui/hostui/LICENSE)) |
| ForzaHorizon1-ReImagined, pull request 1023, through FH1-nx | its authors | The light under clouds in `app/deko3d/weather/fh1_world_lighting.h` | GPL-3.0-or-later |

The deko3d renderer: Based on FH1-nx (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3. This is a
modified version. The folder `app/deko3d/thirdparty` holds three more projects in source form:

| Project | License |
|---|---|
| [uam](https://github.com/devkitPro/uam) by fincs, with parts of [Mesa](https://mesa3d.org), modified | zlib style, and Mesa's licenses ([app/deko3d/thirdparty/uam/LICENSE](app/deko3d/thirdparty/uam/LICENSE)) |
| lsfg-deko3d by PalindromicBreadLoaf | GPL-3.0-or-later ([app/deko3d/thirdparty/lsfg-deko3d/LICENSE](app/deko3d/thirdparty/lsfg-deko3d/LICENSE)) |
| [SMAA](https://github.com/iryoku/smaa) by Jorge Jimenez and others | MIT ([app/deko3d/thirdparty/smaa/LICENSE.txt](app/deko3d/thirdparty/smaa/LICENSE.txt)) |

Changes made by this project to files under `sdk/` are distributed under the SDK's BSD-3-Clause license, so
they can be reused by other projects built on the ReXGlue SDK.

## Libraries

Libraries used by the SDK and the Android application. Except for the few files this project modified (listed
below), they are not stored in this repository: `tools/fetch_thirdparty.py` fetches them from the submodules of
ReXGlue SDK v0.10.0.

| Library | License |
|---|---|
| [SDL3](https://libsdl.org) | zlib |
| [FFmpeg](https://ffmpeg.org) (libavcodec, libavutil), built without GPL-only parts | LGPL-2.1-or-later |
| [libmspack](https://www.cabextract.org.uk/libmspack/) by Stuart Caie | LGPL-2.1 |
| [glslang](https://github.com/KhronosGroup/glslang) | BSD-3-Clause and others (see its license file) |
| [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools) | Apache-2.0 |
| [SPIRV-Headers](https://github.com/KhronosGroup/SPIRV-Headers), [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers) | MIT, Apache-2.0 |
| [Vulkan Memory Allocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) | MIT |
| [fmt](https://github.com/fmtlib/fmt), [spdlog](https://github.com/gabime/spdlog) | MIT |
| [xxHash](https://github.com/Cyan4973/xxHash) | BSD-2-Clause |
| [SIMDe](https://github.com/simd-everywhere/simde) | MIT |
| [toml++](https://github.com/marzer/tomlplusplus) | MIT |
| [Dear ImGui](https://github.com/ocornut/imgui) | MIT |
| [o1heap](https://github.com/pavel-kirienko/o1heap) | MIT |
| [utfcpp](https://github.com/nemtrif/utfcpp) | BSL-1.0 |
| [CLI11](https://github.com/CLIUtils/CLI11) | BSD-3-Clause |
| [inja](https://github.com/pantor/inja) | MIT |
| [Tracy](https://github.com/wolfpld/tracy) | BSD-3-Clause |
| AES-128 by LuoPeng | MIT |
| [AndroidX](https://developer.android.com/jetpack/androidx) (core, documentfile, appcompat) | Apache-2.0 |
| [Material Components for Android](https://github.com/material-components/material-components-android) | Apache-2.0 |
| [libadrenotools](https://github.com/bylaws/libadrenotools) by Billy Laws, with linkernsbypass (custom Vulkan drivers on Android), stored whole in `sdk/thirdparty/libadrenotools` as in nfsmw-android: it is not part of ReXGlue SDK | BSD-2-Clause |

### Linked into the Switch program

The NRO is one static program. The zip of a release has the license texts of its libraries in the folder `licenses`. The
program also contains these parts. They are not in this repository, and
[docs/switch.md](docs/switch.md) says where to get them.

| Part | License |
|---|---|
| [deko3d](https://github.com/devkitPro/deko3d) by fincs | zlib |
| [libnx](https://github.com/switchbrew/libnx) | ISC |
| [newlib](https://sourceware.org/newlib/) and the runtime of devkitA64 | BSD and others |
| The GCC runtime libraries (libgcc, libstdc++) | GPL-3.0 with the GCC Runtime Library Exception |
| [zlib](https://zlib.net) | zlib |
| [Zstandard](https://github.com/facebook/zstd) | BSD-3-Clause |

### FFmpeg and libmspack (LGPL)

This project uses these files of the SDK's third-party tree in a modified form; the modified copies are in
`sdk/thirdparty`:

- `FFmpeg/libavcodec/fft_template.c` and `FFmpeg/libavcodec/mdct_template.c`
- `FFmpeg/libavcodec/wmaprodec.c`: changed by FH1-nx and added here on 2026-12-28. An open XMA decoder can start again
  without a new open (`xmaframes_flush`), a table replaces a power function, and the decoder uses its output buffer again
- `FFmpeg/config.h`, `FFmpeg/config_nfsmw_wmv3.h` and `FFmpeg/config_switch_aarch64.h`: build configuration
  limited to the WMV3 video decoder
- `ffmpeg-overlay/codec_list.c`: registers the WMV3 decoder
- `CMakeLists.txt`: builds the libraries

The rest of FFmpeg and libmspack is the unmodified upstream source at the commits pinned by ReXGlue SDK v0.10.0.
Everything needed to rebuild and relink the application with a modified version of either library is in this
repository and its build instructions.

## Community mods

- **FH2 Xbox One Lighting** by [u/Miatazy](https://www.reddit.com/user/Miatazy/), in `mods/xbox_one_lighting`: five settings
  files (XML), changed versions of files of the game. They are unchanged copies from
  [FH2 Recompiled](https://github.com/Gabrick75/fh2-recompiled), commit `8a7af7f`. The mod belongs to its creator. It states
  no licence, so the license of this project does not cover it.
