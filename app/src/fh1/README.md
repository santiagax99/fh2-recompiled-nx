# FH1-nx's natives in FH2

Based on FH1-nx (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3. This is a modified version and not
an official FH1-nx release. The additional terms are in [app/deko3d/NOTICE.md](../../deko3d/NOTICE.md).

These files come from FH1-nx (GPL-3.0), commit `d4ba17e`, `app/src`. They replace functions of the game's FMOD and
Direct3D libraries with hand-written code.

Forza Horizon 2 has the same functions. Each one was compared with its Forza Horizon 1 twin, instruction by
instruction. Only the addresses differ. `fh1_tu4_natives.h` is ours: it gives FH2's names and addresses.

`fh1_tu4_natives_2.h` is its second part. `pinyon_shift_pch.h` and `fh1_ppc_ops.h` are ours too: they give the macros
and operations that FH1-nx has in its generated header and its SDK.

The other files are FH1-nx's, with these changes (marked `FH2_RECOMP` in the code):

- `fh1_d3d_registros_nativo.cpp` goes without the crowd shadow loop (`fh1_publico_nativo.h`). That function is
  different in FH2. It also reports each step that the render thread takes (`fh2_passos.cpp`).
- `fh1_cull_nativo.*`: `sub_824501A0` goes without one test that FH2 does not have. Three functions without a twin and
  the distance cut under a high draw count are off. FH2 draws every object that the game wants.
- `fh1_marco_nativo.*`: two functions without an exact twin are off.
- `fh1_fisica_nativo.*`: six functions without an exact twin are off. The slower physics for AI cars is off.
- `fh1_fisica_nativo2.*`: FH2 has the wheel record of FH1's Title Update 4 (`FH1_WHEEL_RECORD_1040`).
- `fh1_video_nativo.cpp` and `fh1_video_wmv3.*` (commit `b2f0a1b`, first from nfsmw-nx): the movies through FFmpeg, on the
  Switch only. The CPU boost and the diagnostic file reader are left out. The name of the movie comes from the SDK. B frames
  are added: 17 of FH2's 19 movies have them.

Settings (read at the start, 1 = native, 0 = translated code):

- `fh1_nativo_mezcla`: mixing kernels. 2 runs both and compares them.
- `fh1_nativo_reverb`: the reverb. 2 runs both and compares them.
- `fh1_nativo_fmod`: resampler, channel mix, MPEG window.
- `fh1_nativo_dsp_grafo`: the walk over the sound units.
- `fh1_nativo_d3d_constantes`, `fh1_nativo_d3d_registros`: Direct3D state and constants, visibility tests.
- `fh1_nativo_cull`: visibility tests, sorting, particles, two sound filters.
- `fh1_nativo_marco`: UI property search, state copies, command queue, SetTexture, collision triangles.
- `fh1_nativo_streamer_purga`: the streamer's list walks.
- `fh1_nativo_fisica`: physics matrices and box planes. The first 512 calls also run the game's code and compare.
- `fh1_nativo_fisica2`: atan2, tyre forces, wheel contacts, time of day.
- `fh1_video_wmv3_nativo`: the movies. `fh1_video_wmv3_comparar` runs both decoders and compares them.

`fh1_cull_nativo`, `fh1_marco_nativo`, `fh1_fisica_nativo` and `fh1_fisica_nativo2` use ARM instructions. A build for
another processor leaves them out and runs the translated functions.

After a change to the list of replaced functions, run `tools/codegen.sh` again. The direct calls have to go through
the replacements.
