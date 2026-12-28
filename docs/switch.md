# Nintendo Switch: build, run, release

The Switch version is one static NRO, made with devkitPro's devkitA64 (GCC) and libnx. Mesa's NVK, the Vulkan driver, is
linked in. The Switch backend of the SDK (memory, threads, audio, input, window, NRO packaging) comes from
[nfsmw-nx](https://github.com/StevensND/nfsmw-nx).

## What you need

- Linux with everything that [Building from source](../README.upstream.md#building-from-source) needs. The code generator
  runs on the PC, never in the Switch build. WSL2 can work too, but we did not test it.
- devkitPro with devkitA64 and libnx, and the libraries that NVK links against:

  ```sh
  sudo dkp-pacman -S switch-dev switch-zlib switch-libzstd switch-libexpat
  ```

- The static NVK driver. See [The Vulkan driver](#the-vulkan-driver).
- RAM: GCC needs a few GB for each file of translated code. `JOBS` limits the number of files at a time. Upstream's advice
  is about 20 GB of RAM.

### The Vulkan driver

Nobody publishes a finished build, so you must make it. The build needs the folder that holds `lib/libvulkan.a`. The base
is [danfromtico/mesa-switch](https://github.com/danfromtico/mesa-switch). Two recipes exist:

- **The driver of our console tests:** commit `d4a00ea0ab3` (Mesa 26.2.3), with `mesa/mesa-switch-masseffect.patch` from
  [masseffect-nx](https://github.com/nebadasSwifty/masseffect-nx) (commit `650e14e`) and then the four patches in
  `tools/switch/mesa/`. `mesa/build_mesa_docker.sh` of masseffect-nx builds it, and `APPLY_ONLY=1` only applies its patch.
- **The driver of the first Switch build:** commit `1a8c1a66d6f` with `mesa/mesa-switch-nfsmw.patch` from nfsmw-nx. The
  document `docs/mesa.md` of nfsmw-nx explains the build. We did not test this driver.

| Patch in `tools/switch/mesa/` | What it does |
|---|---|
| `mesa-switch-rust-target.patch` | sets the Rust target on an x86-64 Linux PC |
| `mesa-switch-va-low.patch` | an option for emulators that reject high GPU addresses. Off by default. |
| `mesa-switch-build-opt2.patch` | builds the driver with `-O2` |
| `mesa-switch-zcull-load.patch` | an option (`nvk_zcull_load`) for ZCULL in passes that load their depth |

## Build

1. Extract your disc into `assets/game_root` and run the code generator: steps 1 to 3 of
   [Building from source](../README.upstream.md#building-from-source). `./build_pc.sh` does steps 1 and 3 in one go.
   `tools/codegen.sh` also runs two passes that the Switch build needs:
   - `tools/llamadas_directas.py`: calls to game functions without a hook go straight to the function, so GCC can inline
     them. After you add a hook, run it with `--deshacer` first and then again without it.
   - `tools/nomes_modulos.py`: the two DLL modules of the game get their own names for the functions that every module
     has, because the NRO links all modules into one program.

   Then it runs eight steps that make the translated code faster. The head of each script says what it does. After an
   update of this branch, build `rexglue` again and run `tools/codegen.sh` again, because the generator can change too.
2. Build the NRO:

   ```sh
   FH2_SWITCH_NVK_SDK=/path/to/nvk JOBS=8 ./build_switch.sh
   ```

   It writes `app/out/switch/fh2.nro`. You can add these options:
   - `-DFH2_SWITCH_RECOMP_O2=ON` (default): the translated code with `-O2`. It is smaller than with `-O3`, which helps the
     instruction cache of the CPU.
   - `-DFH2_SWITCH_LTO=ON` (off by default): link-time optimization. The link needs much RAM. We did not use it.

An icon for the homebrew menu can be in `tools/switch/icon.jpg` (JPEG, 256x256). The repository has none.

### Profile-guided optimization (PGO)

All frame rates in [performance-history.md](performance-history.md) from the festival on are from builds with a profile. GCC then
orders and inlines the game code by how the game really runs. The profile is made from the game's code, so it is not in this
repository. You must record your own:

1. Make an instrumented build in a folder of its own. GCC finds the profile by the path of the object files, so both
   builds must use the same folder and the same `app/generated`. The code generator can put the same functions into other
   files in another checkout, and a profile from there does not fit:

   ```sh
   SAIDA=$PWD/app/out/switch-pgo FH2_SWITCH_NVK_SDK=... ./build_switch.sh -DFH2_SWITCH_PGO=generar
   ```

2. Play it. It is slower, because it counts every branch. It writes its counters to `sdmc:/switch/fh2/pgo/` every 2 minutes
   and starts over. One write takes more than a minute. Play for 8 to 10 minutes at least. What you play after the last
   write is lost.
3. Copy `sdmc:/switch/fh2/pgo/*.gcda` to `pgo/switch` (Git ignores it) and build with the profile:

   ```sh
   SAIDA=$PWD/app/out/switch-pgo FH2_SWITCH_NVK_SDK=... ./build_switch.sh -DFH2_SWITCH_PGO=usar
   ```

## Run

[game-files.md](game-files.md) says which files belong in `sdmc:/switch/fh2/` and how to make them.

- Start with **title takeover**: hold R while you open a game, then choose the program in the homebrew menu. In applet mode
  the program gets about 400 MB, and the game cannot start.
- The game must be extracted. The program refuses a disc image (.iso) on the Switch.
- `fh2.toml` must set `nfsmw_renderizador = "nativo"`. The template [config/switch/fh2.toml](../config/switch/fh2.toml) does.
- The logs are in `sdmc:/switch/fh2/logs/`. A crash leaves `sdmc:/switch/rex_crash.log`.

## Clocks

All our console tests ran with an overclock from a clock tool: CPU 1785 MHz, memory 1600 MHz, GPU 460.8 MHz. We did not
measure the normal clocks.

The program leaves the CPU and memory clocks to the system. In handheld mode it asks for the GPU profile of 460.8 MHz
(`nfsmw_switch_gpu_mhz`), which is a profile of the console's own system.

`fh2_switch_boost = true` raises the clocks to 1785 MHz (CPU), 768 MHz (GPU) and 1600 MHz (memory) in both modes. This gives
more heat and uses more battery. A thread sets the clocks again after the system resets them (dock, HOME button, sleep). The
old clocks come back when the program ends. The template lists the other clock settings. While sys-clk or Horizon OC runs,
the program changes nothing unless `fh2_switch_clock_force` is on.

## Make a release

A release is one zip with the NRO, the settings template, the license and the notices. It holds no game files, no shaders
and no converted sound.

1. Raise `VERSION` in `rexglue_switch_add_nro` in `app/CMakeLists.txt`, commit, and tag the commit. The GPL asks for the
   source of exactly this build.
2. Build the NRO from that commit, with a profile if you have one.
3. Test the NRO on a console with the template settings.
4. Make the zip in the same tree:

   ```sh
   python3 tools/switch/make_release.py --nro app/out/switch-pgo/fh2.nro
   ```

   It writes `app/out/release/fh2-recompiled-nx-<version>.zip` with a folder `fh2/`, so a player extracts it into
   `sdmc:/switch/`. The version comes from the NRO. The tool stops if the NRO holds the path of your home folder. It prints the SHA-256 of the
   zip and the edition of the game in `assets/game_root`.
5. Write the edition into the release notes, and say which editions somebody tested. See
   [Editions](game-files.md#editions). Say also if players must make the shader library again: they must when `tools/xenos/` or the shader code in `app/src/nativo` changed.

The NRO contains the game's program code in translated form, as the APK of upstream does. Decide if you want to publish that
before you upload it.

## Emulators

Eden starts the NRO but then stops: it does not emulate the memory mapping that the program uses for the game's memory. Use a
console to test.

## Differences from the other platforms

- The DLL modules of the game are linked into the program and found by name (`RegisterStaticLibrary`,
  `sdk/src/core/dynlib_switch.cpp`).
- Waits that use a futex on Linux use the address arbiter of the kernel (`rex/thread/futex.h`).
- Debug tools that need Linux are off: the sampling profiler (`fh2_perfil_s`) and the argument reads of the census
  (`fh2_censo`). The Switch has its own stack sampler.
