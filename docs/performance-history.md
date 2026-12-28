# Performance history

This page tells how the speed of the Switch port came to where it is: what we measured, what we changed and what it gave.
Steps that gave nothing are here too.

**These builds drew with Vulkan.** The Switch version now draws with deko3d. Its numbers are in [deko3d.md](deko3d.md#speed).

**The console was overclocked.** All numbers are from a console in handheld mode, unless a line says "Linux". A clock tool
held the CPU at 1785 MHz (normal: 1020 MHz) and the memory at 1600 MHz (normal: 1331.2 MHz). The GPU ran at 460.8 MHz, a
profile of the console's own system. We have no numbers for the normal clocks. The CPU is the limit in heavy scenes, so
expect clearly fewer fps there without the overclock.

The program can use three CPU cores. "Ring thread" is the thread that reads the game's GPU commands and records the
Vulkan commands. "Festival" is the place in the game where the car stands when the save is loaded.

Two runs of one build differ by up to 2 fps. So a small difference between two runs proves nothing.

## In short

| Step | What it gave |
|---|---|
| 1. Emulated Xbox 360 GPU | 1.2 fps |
| 2. Native renderer, first run | 7 to 9 fps |
| 3. Cache of immediate shader loads fixed | ring thread 112 to 48 ms per frame |
| 4. Vertex formats as constants of the pipeline | GPU 93 to 96 ms, then 72 ms per frame |
| 5. Vertex shaders without unread outputs | GPU 72 ms, then 50 to 54 ms per frame |
| 6. No partial submits | GPU 26 to 28 ms at 75 % resolution. The CPU is the limit. |
| 7. No global lock for short atomic sections | festival 14.9 to 17.6 fps |
| 8. Caches for small vertex and index ranges | 17.6 to 18.5 fps |
| 9. The main loop sleeps while it waits | 18.5 to 20.0 fps |
| 10. No wait for the vblank after a late frame | wait 7 ms per frame before. Linux: 6.2 to 0.3 ms. |
| 11. Cheaper translated code | all threads 311 to 298 % of a core, no more fps |
| 12. Less detail and 75 % resolution | 18.7 to 19.0 fps, then 22.4 to 24.1 fps |
| 13. Larger vertex and index caches that do not stay full | the open road no longer slows down after some minutes |
| 14. Depth-only pass off | about 2 ms of CPU and 2.3 ms of GPU per frame |

## Where it stands (2026-12-23)

With the CPU at 1785 MHz, the memory at 1600 MHz and the settings of [the template](../config/switch/fh2.toml):

| Place | Frame rate |
|---|---|
| Festival and camp | 22 to 26 fps |
| Country roads | 28 to 30 fps |
| Start of a race with all opponents | 23.9 to 24.8 fps |
| The same race, later | 26 to 29.6 fps |

The festival and country numbers are from builds before step 14.

With the detail and resolution of the Xbox 360 the festival gave 20.9 to 22.2 fps with the bumper camera and 18.7 to
19.0 fps with the camera behind the car.

The ring thread is the limit in heavy scenes. At the start of the race it needs 37 to 39 ms per frame and is busy 96 % of
the time. 30 fps needs 33 ms. A race also has single frames of 60 to 75 ms, one to five in 20 seconds. We do not know
their cause.

Not checked: the normal clocks, long sessions, driving at night, rain, smoke and docked mode.

## 1. The emulated GPU: 1.2 fps

The first build used the SDK's emulation of the Xenos GPU. The game started, but at 1.2 fps. All later steps use the
native renderer. It reads the same command list and draws it in Vulkan, with shaders translated on a PC.

## 2 and 3. The first drive, and a cache that switched itself off

| Build | Resolution | Ring thread per frame | GPU per frame | fps |
|---|---|---|---|---|
| first native run | 100 % | 112 ms | 112 ms | 7 to 9 |
| shader cache fixed | 100 % | 48 ms | 105 ms | 9 to 10 |
| the same | 50 % | 42 to 44 ms | 61 to 65 ms | 12 to 19 |

The game loads many shaders straight from the command list. A cache for these loads stored a shader as unknown, the game
identified it later, and the self-check of the cache took that for an error and switched the cache off. Then each load
searched memory for 0.4 ms. That was 71 % of the ring thread. After the fix 99.9 % of the loads hit the cache.

## 4 and 5. The vertex shaders

We measured one fixed scene at 1280x720 and left out parts of the drawing. With a scissor of one pixel the scene still
needed about 49 of its 62 ms. So the pixels were not the cost. The vertex work was.

- **Vertex formats.** The translated shaders decoded the format of each vertex element while they ran, for each vertex.
  Now the format words are specialization constants, and the driver's compiler removes the decoder. GPU time per
  frame: 93 to 96 ms before, 72 ms after.
- **Unread outputs.** Each translated vertex shader wrote 22 outputs, and the pixel shaders read 0 to 9 of them. The
  driver does not remove the rest. The renderer now removes them when it creates the shader. GPU time per frame: 72 ms
  before, 50 to 54 ms after.

## 6. The GPU was not the limit

The renderer sent its work to the GPU in parts while it still recorded. The GPU waited between the parts, and the timers
counted that as work. Without partial submits the festival needs 26 to 28 ms of GPU time at 75 % resolution. The timers
had shown 55 to 59 ms. The frame rate went from 14 to 16 up to 15 to 18 fps, and all three CPU cores were at 98 %.

## 7. No global lock for short atomic sections

Stack samples showed that two game threads spent 49 % of their time in the lock of the kernel. The translated code
took one global lock for each section that the game runs with interrupts off. Nearly all of these sections change one
memory cell with a load-reserve and store-conditional pair, which is safe without the lock. 1363 of 1420 sections now
run without it.

## 8 and 9. Small ranges, and a loop without a pause

The mean frame rate over 20 seconds at the festival, 75 % resolution, with the stack sampler on:

| Change | fps |
|---|---|
| before | 14.9 |
| no global lock (step 7) | 17.6 |
| index cache from 128 bytes and vertex cache from 256 bytes, both 4096 before | 18.5 |
| the main loop sleeps, and the gamma ramp is computed only when it changes | 20.0 |

The main loop of the game turned without a pause while it waited for the next frame, 67,000 turns a second on Linux. Each
turn computed the gamma table of the display again. It now sleeps 1 ms in each turn. The main thread fell from 60 to
38 % of a core.

## 10. Frames rounded up to the vblank

At the end of a frame the game's command list waits for the next vblank. So a frame of 42 ms lasted 50 ms. The ring
thread lost 7 ms per frame there. The renderer now ends the wait when more than 34 ms passed since the last frame. The
limit of 30 fps stays. On Linux, with the game held to one core, the wait fell from 6.2 to 0.3 ms.

## 11. Cheaper translated code

- The translated code accessed the game's memory through `volatile` pointers. Now only the accesses that a compiler could
  move out of a loop stay protected. All threads together fell from 311 to 298 % of a core.
- Operations on single floats ran in double with a conversion before and after. 52,806 of 64,143 operations now run in
  single. A test ran 600 functions, old and new, on random data (6744 runs) and found no different result.

Neither change gave more fps at the festival.

## 12. Less detail

| Camera | Xbox 360 detail | Less detail, 75 % resolution |
|---|---|---|
| bumper | 20.9 to 22.2 fps | 24.1 to 26.8 fps |
| behind the car | 18.7 to 19.0 fps | 22.4 to 24.1 fps |

Less detail means objects 0.5, crowd 0, reflections 0, grass 0.5 and shadows 0.5. On Linux this cuts the draws at the
festival from 2787 to 2146. The resolution alone gives no more fps there, because the CPU is the limit.

CAS sharpening of the 75 % picture cost no measurable fps at the festival. We did not measure its cost where the GPU is
near its limit.

## 13. Caches that stayed full

After some minutes of driving the frame rate fell and did not come back. The vertex cache had 64 MB. Each of its parts
held one range that every frame used, so no part was ever free, and the renderer copied up to 400 MB of vertices each
second. The index cache had the same problem in a race: more than a million failed reservations in four minutes.

The vertex cache now has 192 MB and the index cache 32 MB. When no part is free, the oldest one goes out of use, and the
renderer stores its live ranges again. In a drive of three minutes the vertex copies fell from at least 2332 MB to at
most 212 MB per 20 seconds.

## 14. The depth-only pass

The game draws the depth of the scene once before the scene itself: 653 of 3040 draws at the start of a race. The native
renderer can leave this pass out (`fh2_nativo_profundidad_previa = false`).

| Same place, same build | Ring thread per frame | GPU per frame |
|---|---|---|
| with the pass | 24.9 to 25.0 ms | 28.7 to 28.9 ms |
| without the pass | 22.5 to 23.3 ms | 25.4 to 26.5 ms |

Start of a race: 19.5 to 21.2 fps with the pass, 23.9 to 24.8 fps without it. These are two drives and not the same
frames. The daylight pictures look the same. We do not know what else reads this depth, so the option is on by default
in the program and off in the template.

## Tried, without a gain

| What | Result |
|---|---|
| A separate thread that records the Vulkan commands (`fh2_nativo_grabador`) | no more fps on the console |
| Two faces of the reflection cube per frame instead of six (`fh2_reflexo_faces`) | ring thread 6 % less, no more fps |
| Longer blocks of the sound mixer (`fh2_audio_bloque`) | small gain on Linux, sound 2 dB lower between 2 and 12 kHz |
| Vertex work without waits (`fh2_nativo_vertices_sin_espera`) | about 1 % of GPU time |
| A native `pow` function | no change, removed again |

## Sound banks as PCM

The console decoded XMA sound on the CPU while driving. With the converted banks the decoder has almost nothing to do:
58 ms of work in 10 seconds. See [game-files.md](game-files.md).
