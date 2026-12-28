# The deko3d renderer (work in progress)

Based on FH1-nx (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3.

**This is a modified version.** It is not an official FH1-nx release, and the FH1-nx authors do not support it. Report
problems to this repository and not to them. [NOTICE.md](NOTICE.md) and [LICENSE](LICENSE) are the files of FH1-nx.
`NOTICE.md` links to pages of the FH1-nx repository that are not in this folder.

[docs/deko3d.md](../../docs/deko3d.md) says how to build it.

## What comes from where

`renderer/`, `live/`, `thirdparty/`, `fh1_dk_apoyo.cpp` and the two `fh1_fps_overlay` headers are copies from FH1-nx, commit
`d4ba17e` (2026-12-26). So are the headers in `weather/`, from `app/src` of FH1-nx. FH2 Recompiled NX changed these files on
2026-12-26, 2026-12-27 and 2026-12-28:

| File in `renderer/` | Change |
|---|---|
| `fh1_ajustes_graficos.cpp` | anti-aliasing is off by default |
| `fh1_dk_destinos.cpp`, `fh1_dk_render.h`, `fh1_nativo_destinos.h` | resolves in strips and to shared addresses, read-back of single resolves, a scaled copy of 16-bit resolves, the place of the joined reflection levels, other defaults |
| `fh1_dk_dibujos.cpp` | FH2's condition for the reset of the headlight mask, FH2's shader and conditions for the cut of the headlight passes, the state after a copy inside a draw |
| `fh1_dk_geometria.cpp` | large ranges from the end of the store, a pause for ranges that find no room |
| `fh1_dk_nucleo.cpp`, `fh1_dk_nucleo.h` | a wait for one submitted work |
| `fh1_dk_texturas.cpp` | the mip bias of the game's textures, byte reads of depth in more formats, the exponent of the fetch for 16-bit resolves, a new check of textures that were not drawn for a while |
| `fh1_nativo_xenos.h` | the join of the two halves of the fingerprint |
| `fh1_rain_core.h`, `fh1_weather_sky.h` | FH2's shaders and the sign of its near plane |

FH2 Recompiled NX added `fh2_dk_destinos.cpp`, `fh2_dk_destinos.h` and `fh2_dk_stubs.cpp`. They connect FH2's command reader
to the renderer. `fh2_dk_weather.cpp` connects the weather to FH2. It is based on two files of FH1-nx, and its head names
them.

## Credits

From the credits of FH1-nx, for the parts in this folder:

- KazekiKitten and the FH1-nx contributors for the renderer
- depende3000 for the nfsmw-nx deko3d renderer that it is based on
- StevensND for [nfsmw-nx](https://github.com/StevensND/nfsmw-nx), the first ReXGlue Switch port
- banjo-nx for the deko3d back end and the shader chain
- [ChanseyIsTheBest](https://github.com/ChanseyIsTheBest) for
  [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base), with SMAA and passes of the shader
  optimizer, and for [sa2-nx](https://github.com/ChanseyIsTheBest/sa2-nx) and its shader tools
- masterspike52 for [reNut](https://github.com/masterspike52/reNut) and its XenosRecomp fork, and hedge-dev for XenosRecomp
- SwitchWakerHD for the uam patches
- fincs and devkitPro for deko3d and uam, and the Mesa project

## Licenses

| Folder | Project | License |
|---|---|---|
| `renderer/`, `live/`, `weather/` | FH1-nx | GPL-3.0 with the additional terms in [NOTICE.md](NOTICE.md) |
| `thirdparty/uam/` | [uam](https://github.com/devkitPro/uam) by fincs, with the changes in `PATCHES.md` | zlib style, and Mesa's licenses for `mesa-imported/` |
| `thirdparty/lsfg-deko3d/` | lsfg-deko3d by PalindromicBreadLoaf | GPL-3.0-or-later |
| `thirdparty/smaa/` | [SMAA](https://github.com/iryoku/smaa) | MIT |

The frame generation of `lsfg-deko3d` needs shaders from a commercial program (Lossless Scaling). They are not in this
repository. FH2 Recompiled NX did not test it.
