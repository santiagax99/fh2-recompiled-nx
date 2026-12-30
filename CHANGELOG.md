# Changelog

Changes for players and developers, newest first. "Tested on the console" means that a person played with the change on a
Switch. The other changes are only tested on Linux.

## Unreleased

- The repository has the Xbox One lighting mod by u/Miatazy in `mods/xbox_one_lighting` (#4).
  [docs/game-files.md](docs/game-files.md#lighting-mod) says how to use it. The program did not change.

## 0.1.2 (2026-12-29)

To update from 0.1.0 or 0.1.1, replace only `fh2.nro`. The shader files are the same, and there are no new settings.

- The films and the music of the start screen are as loud with `fh2_audio_estereo = true` as in the 5.1 mode. Before, the
  sound of the films was 8 to 9 dB too quiet (#1). Tested on the console.
- Fewer flashes of a single frame (#1). The renderer drew old copies of small vertex data that the game had written again.
  It now checks this data in every frame. In a pause in a town on the console, the old rule gave 3 flashes and the new
  rule gave none.
- The reflections on the cars use the correct side of the reflection cube at every detail level (#2). Before, the smaller
  levels of all six sides held the picture of one side. After the hood camera, the game also redraws all six sides at once
  again with `fh2_reflexo_faces` from 2 to 5. In photo mode on the console, the ragged patches on the hood and the roof are gone.

## 0.1.1 (2026-12-28)

- The game starts in the system language of the console, or in US English when the game does not have that language. The
  settings menu has a new page PROFILE with the row LANGUAGE and 12 choices. A choice needs a restart. This follows FH1-nx.
  - If your `fh2.toml` has the line `user_language = 1` from 0.1.0, that line counts as a choice. Remove it to get the
    language of the console.

## 0.1.0 (2026-12-28)

The first release. It is a test version.

- The sound no longer crackles during loads. Tested on the console. The thread of the game that makes the sound blocks now
  runs before the loader threads (`switch_guest_priority_entries` in the settings template), and the queue holds 85 ms of
  sound and not 53 ms. The template also mixes the sound in stereo at 32 kHz, which is less work for the CPU.
- FFmpeg decodes the films of the game, as in FH1-nx, also those with B frames. The game's own decoder ran some films at 16
  to 23 fps. With FFmpeg the first film ran at 30 fps on the console, at 11 ms a frame and not 38 ms. `fh1_video_wmv3_nativo = false` is the old way.
- The game needs no PCM sound banks for speed any more. The XMA decoder is now the one of FH1-nx: it keeps decoded sound in
  memory and opens fewer decoders. On the console the decoder thread took 5 % of a CPU core and not 24 %. A drive in free
  roam ran at 27 to 30 fps, after 21 to 25 fps in the first 20 seconds.
- The Switch program collects the original shaders from your own game files at the first start. You do not need
  `fh2_shaders.nfsp` and `fh2_shaders.nfsspv` any more. Tested on the console: it found all 3798 shaders in 2.5 seconds.
  - `prepare_game.py` makes the shader library only with `--shaders`.
- The Switch version draws with deko3d and not with Vulkan. The renderer is from FH1-nx. The Vulkan form for the Switch and
  the Mesa driver are gone. The program needs new shader files next to it. See [docs/deko3d.md](docs/deko3d.md).
  - `build_switch.sh` needs no Vulkan driver any more. `FH2_SWITCH_NVK_SDK` has no effect.
  - Eleven settings of the old template have no effect with deko3d, so the template does not list them any more. Among them are
    `fh2_nativo_escala` and `present_effect`. Use `fh1_dk_dr_min` and `fh1_upscale`.
  - Faster: a race with all opponents starts at 28.3 to 30 fps and then runs at 30 fps, with the CPU at 1020 MHz. This needs
    a PGO profile, less detail and the PCM sound banks. A person played the build with these changes on the console.
    - 11 files of hand-written code from FH1-nx replace functions of the game: sound mixer, Direct3D, visibility tests and
      physics (`app/src/fh1`, settings `fh1_nativo_*`).
    - The code generator makes shorter code, and `tools/codegen.sh` runs eight new steps. Build `rexglue` again and run it.
    - The renderer works out only what changed since the last draw (`fh2_dk_only_changes`), and the common GPU packets take
      a short path (`fh2_nativo_paquetes_rapidos`).
    - A late frame no longer moves all later frames back. The game's clock takes no lock.
  - Settings menu in the game: L + R + Minus. It saves into `fh2.toml`. Tested on the console, but not all pages.
  - The motion blur is off by default (`fh2_motion_blur`). It also smeared the cabin and the mirrors.
  - Option: no reflections on the cars of the opponents (`fh2_opponent_reflections`). Tested on the console.
  - The copies of the reflection levels go to the right place. They went over the levels of other faces, and the paint of
    your car flickered. The flicker on the roof is gone. Tested on the console.
  - Experimental, off by default: weather (`fh2_weather`). Overcast and rain worked on the console. The others are not
    finished.
  - Option: the game mixes its sound at 32 or 24 kHz and not at 48 kHz (`fh2_audio_mezcla_hz`). This is less work for the
    CPU, but it cuts the highest tones.
  - The background of the race menu and the pause menu fills the screen again when the dynamic resolution is active. You
    must make the shader files again. Checked on the console.
  - The renderer draws each headlight only on the part of the screen that it can reach. Ran on the console.
  - The settings template turns the reflections on the cars on. Ran on the console.
  - The reflections at the edge of your car flicker less: `fh2_reflexo_faces` is 3 in the template and not 2. Tested on the
    console. Some flicker stayed until the change of the copies above.
  - Race intro: the blurred background is no longer black. Tested on the console.
- Achievement messages show Russian letters on the Switch. Before, each letter was a "?". The program now takes the letters
  that its own font lacks from the system font of the console. This also covers Polish and Greek letters. Russian is
  tested on the console with the deko3d renderer. Chinese, Japanese and Korean letters still show as "?".
- Less work per draw for the renderer. A new resolved texture no longer drops all cached texture lookups
  (`fh2_nativo_texturas_por_direccion`), and the search for repeated constant blocks is off by default
  (`fh2_nativo_constantes_por_contenido`). Ran on the console in automatic races.
- Faster vector instructions of the game code on ARM, from the upstream project. Ran on the console in automatic races.
- The achievement message closes its dialog after the last message. Before, the dialog stayed open and cost frame rate
  until you closed the game. We did not get an achievement on the console yet to test this.
- The threads of the game no longer wait for one global lock when they look up a kernel object. The recorder thread and the
  copy thread no longer start on the core of the ring thread. Ran on the console, without a change of the frame rate.
- Option for the Switch, off by default: a read of a memory page that the renderer watches ends the watch
  (`switch_read_ends_watch`). Before, the program emulated each of these reads. In a race on the console, 7800 to 12900
  emulated reads per second fell to 0, and the game thread went from 60 to 49 % of a core. The frame rate stayed the same.
- The screen stays black until the first image of the game. A blue test color filled it for about 5 seconds before the
  first logo.
- The start shows what the program does: a line of text ("Reading game files...") with a progress bar, until the first
  image of the game. The bar shows the usual time of each stage, not the exact progress. Tested on the console.
- Option, off by default: the game mixes its sound in stereo and not in 5.1 (`fh2_audio_estereo`). The mixer thread uses
  about 36 % of a CPU core and not 52 %, measured at the normal CPU clock. The engine and the exhaust of your car keep the
  level that they have in 5.1. Tested on the console in a race.
- Faster start: the program looked up each replaced sound bank several times on the SD card and wrote a log line for it.
  With 1019 banks that took 23 seconds of black screen on the Switch. Measured in a console log: the banks now take 1.4
  seconds, and the first frame comes after about 8.5 seconds. Before, it came after about 36 seconds.
- Experiment, off by default: the recorder thread (`fh2_nativo_grabador`) makes the ring thread wait less often. On Linux
  the waits fell from 320 to 125 per second. Tested on Linux only.
- Long sessions: the native renderer releases cold textures when its texture memory pool gets full, not only when the
  textures themselves reach the limit. After 14 minutes the pool was full, and single frames took 100 to 1100 ms. The
  change worked in a console session of 14 minutes. A longer session is not tested yet.
- The minimap no longer breaks for single frames. The game got the signal that a draw was done before the copy thread had
  read the vertices of that draw, so icons showed the vertices of other icons. Tested on the console in a race.
- Fewer stutters while you drive: the program saves its pipeline cache on a loading screen, or after ten minutes. Each save
  writes about 20 MB to the SD card, and frames took 65 to 290 ms in that time. Tested on the console: three saves in 18
  minutes, all at loading pauses.
