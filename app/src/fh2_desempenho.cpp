// fh2 - game functions replaced for speed ("desempenho" means "performance").
//
// WAITING FOR ROOM IN THE COMMAND RING (sub_82B72A90)
//
// When the GPU command ring is full, the game's D3D waits for the command processor (CP) to move its read
// pointer: it SPINS, re-reading the read pointer copy in guest memory ([device+0x2B10]) and calling
// sub_82B72A90 on each turn (a short spin of priority hints, then the hang watchdog; it returns 0 when the
// pointer has not moved for too long). On the Xbox 360 that was cheap. Here the CP is the bottleneck, so the
// game's render thread spun the whole frame at 100 % of a core (simpleperf on the S23 Ultra, event menu:
// sub_823F94D0 + sub_82B72A90 were 15 % of all the app's samples), heating the phone into thermal throttling,
// which slows the CP and the GPU in turn.
//
// The hook: when the pointer has not moved since the last turn, sleep on a futex until the CP publishes a new
// one (rex_cp_rptr_seq, src/graphics/command_processor.cpp), at most 1 ms. The game learns of the progress as
// soon as before, without burning a core. Ported from NFSMW-Recompiled-Mobile (android/app/src/main/cpp/
// ganchos.cpp, where the same loop is sub_82597690 -> sub_825A5D18).
//
// Only for the four ring-room loops, told apart by the return address; the other callers of sub_82B72A90 wait
// for fences the CP writes mid-buffer, and sleeping there would add latency. Cvar fh2_espera_anel turns it off
// to compare.

#include <rex/platform.h>

#if !REX_PLATFORM_SWITCH
#include <dlfcn.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc/func.h>
#include <rex/thread/futex.h>

REXCVAR_DEFINE_BOOL(fh2_espera_anel, true, "FH2",
                    "Sleep instead of spinning while the game waits for room in the GPU command ring "
                    "(app/src/fh2_desempenho.cpp)");

REX_EXTERN(__imp__sub_82B72A90);

namespace {

// Return addresses of the calls from the four loops that wait for the ring's read pointer to move.
constexpr uint32_t kRingWaitReturns[] = {0x823F9568, 0x82419164, 0x8241C9F8, 0x82B6EC3C};

// Inside the D3D device: pointer to the guest copy of the CP read pointer (lwz rX, 0x2B10(device)).
constexpr uint32_t kDeviceReadPointerCopy = 0x2B10;

uint32_t LoadGuestU32(const uint8_t* base, uint32_t address) {
  uint32_t value;
  __builtin_memcpy(&value, base + address, sizeof(value));
  return __builtin_bswap32(value);
}

struct ReadPointerSignal {
  std::atomic<uint32_t>* sequence = nullptr;
  std::atomic<uint32_t>* waiters = nullptr;
};

}  // namespace

// The native renderer's ring (app/src/nativo/nfsmw_espera_anillo.cpp) gives the same signal.
extern std::atomic<uint32_t> g_fh2_anillo_seq;
extern std::atomic<uint32_t> g_fh2_anillo_esperando;

#if REX_PLATFORM_SWITCH
// The Switch NRO links the GPU plugin statically (cmake/rexglue_switch.cmake): its counters are ordinary symbols.
extern "C" std::atomic<uint32_t> rex_cp_rptr_seq;
extern "C" std::atomic<uint32_t> rex_cp_rptr_waiters;
#endif

namespace {

// The GPU plugin's counters, looked up once it is loaded; or the native renderer's ring, once it has returned a read
// pointer (its sequence has moved).
const ReadPointerSignal* Signal() {
  static ReadPointerSignal signal;
  static std::atomic<bool> ready{false};
  if (!ready.load(std::memory_order_acquire)) {
    if (g_fh2_anillo_seq.load(std::memory_order_relaxed) != 0) {
      signal.sequence = &g_fh2_anillo_seq;
      signal.waiters = &g_fh2_anillo_esperando;
      REXLOG_INFO("[fh2] espera do anel: dorme no futex do anel nativo");
      ready.store(true, std::memory_order_release);
      return &signal;
    }
#if REX_PLATFORM_SWITCH
    // Linked in, but only the emulated command processor moves it: until it does, the native ring may still be
    // the one in use.
    if (rex_cp_rptr_seq.load(std::memory_order_relaxed) == 0) {
      return nullptr;
    }
    signal.sequence = &rex_cp_rptr_seq;
    signal.waiters = &rex_cp_rptr_waiters;
    REXLOG_INFO("[fh2] espera do anel: dorme no futex do processador de comandos");
#else
    // dlopen and dlsym walk the dynamic loader's tables: not on every turn of the game's spin (in native mode the
    // plugin is never loaded, and that lookup alone was a third of the render thread's samples on the PC).
    static uint32_t intentos = 0;
    if ((intentos++ & 4095) != 0) {
      return nullptr;
    }
    void* plugin = dlopen("librexgpu-xenos.so", RTLD_NOW | RTLD_NOLOAD);
    if (!plugin) {
      return nullptr;
    }
    signal.sequence = static_cast<std::atomic<uint32_t>*>(dlsym(plugin, "rex_cp_rptr_seq"));
    signal.waiters = static_cast<std::atomic<uint32_t>*>(dlsym(plugin, "rex_cp_rptr_waiters"));
    REXLOG_INFO("[fh2] espera do anel: {}", signal.sequence && signal.waiters
                                                 ? "dorme no futex do processador de comandos"
                                                 : "contador do plugin ausente, gira como no console");
#endif
    ready.store(true, std::memory_order_release);
  }
  return signal.sequence && signal.waiters ? &signal : nullptr;
}

bool IsRingWait(uint32_t return_address) {
  for (uint32_t address : kRingWaitReturns) {
    if (return_address == address) {
      return true;
    }
  }
  return false;
}

}  // namespace

REX_HOOK_RAW(sub_82B72A90) {
  if (REXCVAR_GET(fh2_espera_anel) && IsRingWait(static_cast<uint32_t>(ctx.lr))) {
    if (const ReadPointerSignal* signal = Signal()) {
      // Sequence first, pointer second: if the CP publishes in between, the sequence has already changed and
      // the futex returns at once.
      signal->waiters->fetch_add(1, std::memory_order_seq_cst);
      const uint32_t before = signal->sequence->load(std::memory_order_seq_cst);
      // r3 points to the wait state: { device, ..., read pointer seen at +8 }.
      const uint32_t state = ctx.r3.u32;
      const uint32_t device = LoadGuestU32(base, state + 0);
      const uint32_t seen = LoadGuestU32(base, state + 8);
      const uint32_t read_pointer = LoadGuestU32(base, LoadGuestU32(base, device + kDeviceReadPointerCopy));
      if (read_pointer == seen) {
        rex::thread::FutexWait(*signal->sequence, before, 1000000);  // 1 ms
      }
      signal->waiters->fetch_sub(1, std::memory_order_seq_cst);
    }
  }
  __imp__sub_82B72A90(ctx, base);
}

// ONE TILE INSTEAD OF THREE (predicated tiling played back in one pass)
//
// With MSAA 4x the 1280x720 scene does not fit in the Xbox 360's 10 MB of EDRAM, so the game draws it in three
// 1280x256 tiles (predicated tiling): the game records the scene once, marking each draw with the tiles it touches
// (SET_BIN_MASK), and the D3D plays the recording back once per tile (SET_BIN_SELECT 0x3, 0xC, 0x30), resolving
// each tile into its rows of the scene texture. Here the GPU command processor (CP) is the bottleneck, so that is
// three times its work for one picture. With the MSAA cap at one sample (gpu_sin_msaa) the whole scene fits
// (1280x720 x 4 bytes, color and depth, 7.4 MB), so the playback runs once over the union of the tiles, and the CP
// ignores the predication (gpu_ignorar_predicacao): every draw marked for any tile runs in that single pass. Idea
// from NFSMW-Recompiled-Mobile (ganchos.cpp, nfsmw_una_franja), which hooks its game's BeginTiling.
//
// The game keeps culling and marking for three tiles; only the D3D is handed one tile, for the length of each call.
//
// sub_8247A868 is the BeginTiling of the playback (called by sub_8247C2F8): r5 tile count, r6 tile rects
// { x1, y1, x2, y2 }, both from a global table of tiling setups at 0x833F9380 + index * 0x4D0 (count at +0x10,
// rects at +0x20). The hook hands it one tile, the union, through that table entry, and restores the entry right
// after the call.
// The window offset and scissor the game records per tile, predicated, and its per-tile resolves are handled in
// the command processor (src/graphics/command_processor.cpp, gpu_ignorar_predicacao). PC, in race: ~3100-4200
// -> ~1900 draws per frame, 19 -> 22 fps; picture identical.
REXCVAR_DEFINE_BOOL(fh2_uma_faixa, true, "FH2",
                    "Play the scene back in one tile instead of three when the MSAA cap leaves one sample "
                    "(gpu_sin_msaa=true or gpu_msaa_muestras=1); app/src/fh2_desempenho.cpp");

namespace {

void StoreGuestU32(uint8_t* base, uint32_t address, uint32_t value) {
  value = __builtin_bswap32(value);
  __builtin_memcpy(base + address, &value, sizeof(value));
}

// The last tiling merged: its first tile as the game set it, and the union that replaced it (see the Clear hook).
std::atomic<uint64_t> g_first_tile_xy2{0};  // first tile's x2 << 32 | y2 (x1 = y1 = 0 in this game)
std::atomic<uint64_t> g_union_xy2{0};       // union's x2 << 32 | y2

// Whether one tile is in use: the MSAA cap (a GPU plugin cvar) leaves one sample, the only case in which the
// whole scene fits in the EDRAM. The first time it is, the CP is told to ignore the predication.
bool OneTile() {
  static const bool one = [] {
    // The native renderer (nfsmw_renderizador = nativo) draws MSAA targets with one sample and its render targets
    // have no EDRAM limit: one tile always fits, as NFSMW's nfsmw_render_sin_mosaico does for that game.
    const bool one_sample = rex::cvar::GetFlagByName("gpu_sin_msaa") == "true" ||
                            rex::cvar::GetFlagByName("gpu_msaa_muestras") == "1" ||
                            rex::cvar::GetFlagByName("nfsmw_renderizador") == "nativo";
    const bool result = REXCVAR_GET(fh2_uma_faixa) && one_sample;
    if (result) {
      rex::cvar::SetFlagByName("gpu_ignorar_predicacao", "true");
    }
    REXLOG_INFO("[fh2] uma faixa: {}", !REXCVAR_GET(fh2_uma_faixa) ? "desligada (fh2_uma_faixa=false)"
                                       : result ? "a cena em uma passada em vez de três"
                                                : "inativa, o MSAA não cabe na EDRAM em uma faixa");
    return result;
  }();
  return one;
}

}  // namespace

// The native renderer's ring asks whether the scene is played back in one tile (src/nativo, FH2_RECOMP): then it
// treats predicated packets as gpu_ignorar_predicacao does in the emulation.
bool Fh2UmaFaixaAtiva() { return OneTile(); }

namespace {

constexpr uint32_t kTilingSetupCount = 0x10;
constexpr uint32_t kTilingSetupRects = 0x20;

// Rewrites the first of 'count' tile rects at 'rects' to their union for the duration of 'call', then restores it.
// Notes the original first tile and the union for the Clear hook.
template <typename Call>
void WithOneTile(uint8_t* base, uint32_t rects, uint32_t count, Call call) {
  uint32_t saved[4];
  uint32_t x1 = UINT32_MAX, y1 = UINT32_MAX, x2 = 0, y2 = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t r = rects + 16 * i;
    x1 = std::min(x1, LoadGuestU32(base, r));
    y1 = std::min(y1, LoadGuestU32(base, r + 4));
    x2 = std::max(x2, LoadGuestU32(base, r + 8));
    y2 = std::max(y2, LoadGuestU32(base, r + 12));
  }
  for (uint32_t i = 0; i < 4; ++i) {
    saved[i] = LoadGuestU32(base, rects + 4 * i);
  }
  if (saved[0] == 0 && saved[1] == 0 && x1 == 0 && y1 == 0) {
    g_first_tile_xy2.store(uint64_t(saved[2]) << 32 | saved[3], std::memory_order_relaxed);
    g_union_xy2.store(uint64_t(x2) << 32 | y2, std::memory_order_relaxed);
  }
  StoreGuestU32(base, rects, x1);
  StoreGuestU32(base, rects + 4, y1);
  StoreGuestU32(base, rects + 8, x2);
  StoreGuestU32(base, rects + 12, y2);
  call();
  for (uint32_t i = 0; i < 4; ++i) {
    StoreGuestU32(base, rects + 4 * i, saved[i]);
  }
}

}  // namespace

// The recording side (sub_82478390: r9 tile count, r8 tile rects, from the game's renderer structure at +0x60,
// called from 0x82F66F50): the D3D gets one tile only for the call, so the window scissor and viewport it records
// cover the whole scene; the game's own structure is left as it was (rewriting it made the game cull most of the
// world, which it does per tile).
REX_EXTERN(__imp__sub_82478390);

REX_HOOK_RAW(sub_82478390) {
  const uint32_t count = ctx.r9.u32;
  if (count < 2 || count > 15 || !OneTile()) {
    __imp__sub_82478390(ctx, base);
    return;
  }
  ctx.r9.u64 = 1;
  WithOneTile(base, ctx.r8.u32, count, [&] { __imp__sub_82478390(ctx, base); });
}

REX_EXTERN(__imp__sub_8247A868);

REXCVAR_DEFINE_INT32(fh2_teste_r4_reproducao, -1, "FH2", "Debug: force r4 of sub_8247A868 (-1 = as is)");

REX_HOOK_RAW(sub_8247A868) {
  if (REXCVAR_GET(fh2_teste_r4_reproducao) >= 0) {
    ctx.r4.u64 = uint64_t(REXCVAR_GET(fh2_teste_r4_reproducao));
  }
  const uint32_t count = ctx.r5.u32;
  if (count < 2 || count > 15 || !OneTile()) {
    __imp__sub_8247A868(ctx, base);
    return;
  }
  const uint32_t count_field = ctx.r6.u32 - kTilingSetupRects + kTilingSetupCount;
  const uint32_t saved_count = LoadGuestU32(base, count_field);
  StoreGuestU32(base, count_field, 1);
  ctx.r5.u64 = 1;
  WithOneTile(base, ctx.r6.u32, count, [&] { __imp__sub_8247A868(ctx, base); });
  StoreGuestU32(base, count_field, saved_count);
}

// The first-tile clear (sub_82417A20, the D3D Clear: r6..r9 the rect x1, y1, x2, y2). With tiling the D3D clears
// only the first tile's area from sub_8241DF18 (0x8241E530): the other tiles were cleared by the resolve that ends
// the tile before them. In one tile that left everything under the first 256 rows uncleared (stale EDRAM: a
// blown-out band and black below). So while tiles are merged, a clear of exactly the original first tile covers
// the union.
REX_EXTERN(__imp__sub_82417A20);

REX_HOOK_RAW(sub_82417A20) {
  if (ctx.r6.u32 == 0 && ctx.r7.u32 == 0) {
    const uint64_t first = g_first_tile_xy2.load(std::memory_order_relaxed);
    const uint64_t merged = g_union_xy2.load(std::memory_order_relaxed);
    if (first && merged && first != merged && (uint64_t(ctx.r8.u32) << 32 | ctx.r9.u32) == first) {
      ctx.r8.u64 = merged >> 32;
      ctx.r9.u64 = merged & 0xFFFFFFFFu;
    }
  }
  __imp__sub_82417A20(ctx, base);
}

// SOUND MIXER BLOCK (sub_830753C8, FMOD Ex's System::setDSPBufferSize: r4 block length in samples, r5 blocks)
//
// The game asks for 8 blocks of 256 samples: the mixer thread walks the whole DSP graph 187 times a second, and on
// the Switch that thread takes half a core or more. The length and the number are traded for each other, so the
// samples mixed ahead (2048, the sound's latency) stay the same, and the walks per second go down with the block.
// The game changes volumes and pitches once per block: at 512 samples, every 10.7 ms instead of 5.3.
REXCVAR_DEFINE_INT32(fh2_audio_bloque, 256, "FH2",
                     "Samples per block of the game's sound mixer: 256 (the game's own), 512 or 1024. Longer blocks "
                     "take less CPU (app/src/fh2_desempenho.cpp)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

REX_EXTERN(__imp__sub_830753C8);

REX_HOOK_RAW(sub_830753C8) {
  const uint32_t length = uint32_t(REXCVAR_GET(fh2_audio_bloque));
  const uint32_t total = ctx.r4.u32 * ctx.r5.u32;
  if ((length == 512 || length == 1024) && ctx.r4.u32 == 256 && total % length == 0 && total / length >= 2) {
    ctx.r4.u64 = length;
    ctx.r5.u64 = total / length;
  }
  REXLOG_INFO("[fh2] sound mixer: {} blocks of {} samples", ctx.r5.u32, ctx.r4.u32);
  __imp__sub_830753C8(ctx, base);
}

// The game asks FMOD for 75 software voices (sub_8306E648, System::setSoftwareChannels). A limit of 32 or 16 did not
// change any thread's CPU time at the festival (Linux, 2026-12-23), so there is no setting for it. The mixer works
// in 6 channels (5.1): the reverb below gets 6 in and 6 out.
//
// The read callback of the game's own DSP in that graph, a reverb: r3 state, r4 input, r5 output (interleaved
// floats), r6 samples, r7 and r8 channels in and out. Its work buffers hold 256 samples (a longer block read past
// them, a null pointer), so it gets a longer block in pieces of that length.
REX_EXTERN(__imp__sub_8302CA08);

REX_HOOK_RAW(sub_8302CA08) {
  constexpr uint32_t kPiece = 256;
  const PPCRegister state = ctx.r3, in_channels = ctx.r7, out_channels = ctx.r8;
  const uint64_t return_address = ctx.lr;
  const uint32_t input = ctx.r4.u32, output = ctx.r5.u32, samples = ctx.r6.u32;
  for (uint32_t done = 0; done < samples; done += kPiece) {
    ctx.r3 = state;
    ctx.r4.u64 = input + done * in_channels.u32 * 4;
    ctx.r5.u64 = output + done * out_channels.u32 * 4;
    ctx.r6.u64 = std::min(kPiece, samples - done);
    ctx.r7 = in_channels;
    ctx.r8 = out_channels;
    ctx.lr = return_address;
    __imp__sub_8302CA08(ctx, base);
    if (ctx.r3.u32 != 0) {
      return;  // an FMOD error
    }
  }
}

// RENDER MODE (investigation): the game's table of render setups at 0x833E9380 (0x4D0 bytes each: name, width,
// height, MSAA level, tile count, tile rects): 0 "1280x720 4xMSAA Horizontal Split" (the default), 1 "1280x720
// 2xMSAA Horizontal Split", 2 "1280x720 1xMSAA No Split", 3 "Largest 2xMSAA No Split" (1120x584). The index is at
// +0x2438 of the structure sub_8247C2F8 gets in r3. fh2_modo_render >= 0 forces it.
//
// STATUS: forcing 2 (no MSAA, one tile: CPU of the command processor 24 ms per frame against 34 with fh2_uma_faixa)
// or 3 (1120x584, a lower render resolution) draws the world's static geometry (road, ground, walls) black: in
// those setups the scene's depth sits at EDRAM base 720 instead of 1024, over the screen-space shadow mask the game
// drew there just before. Unsolved; off by default.
REXCVAR_DEFINE_INT32(fh2_modo_render, -1, "FH2",
                     "Debug: force the game's render setup (0 4xMSAA 3 tiles, 1 2xMSAA 2 tiles, 2 no MSAA, 3 "
                     "1120x584 2xMSAA); -1 = the game's choice");
// The scene's setup index comes from sub_82482390 (called at 0x8246AE54 on the settings object at [0x83422068]); the
// game also switches to setup 2 for other passes and back. The forced value replaces that return value.
REX_EXTERN(__imp__sub_82482390);
REX_HOOK_RAW(sub_82482390) {
  __imp__sub_82482390(ctx, base);
  const int32_t forced = REXCVAR_GET(fh2_modo_render);
  if (forced >= 0 && forced <= 3) {
    ctx.r3.u64 = uint64_t(forced);
  }
}

// REFLECTION CUBE FACES PER FRAME (sub_824041C8)
//
// The game's render scenarios (media/renderscenarios.zip, CDynamicRender*Control, same system as Forza Horizon 1)
// have an EnvMapFrequencyScale control, id 30 (+364 in a scenario, offset table at 0x8333F928). sub_824041C8 reads
// its value (a debug override, then the scenario stack, then the default 1.0), and sub_82409D08 turns it into the
// number of faces of the car reflection cube redrawn this frame: int(value * 6) clamped to 1-6, unless it forces 6
// (+457 / +480 of its argument) or 1 (some camera modes). No FH2 scenario sets the control, so the game redraws all
// six faces, and their mip chains, every frame. Pinyon Shift measured the same control at a quarter rate on FH1
// (Odin 2, Adreno 740: 25.0 -> 22.7 ms a frame, reflections looking the same).
//
// With fh2_reflexo_faces at 1-5 the value read by sub_82409D08 (told apart by the return address) is capped so that
// it gives that many faces: the cube is still fully redrawn, over 6 / faces frames. The forced cases and the other
// readers of the value (which only compare it with 0) are left as they are.
//
// The camera modes with 1 face (the hood) draw only the sky into the cube. When the game leaves them it redraws the six
// faces at once, and photo mode then stops redrawing them: with the cap, the other faces kept the sky without the world.
// So the first readings after a forced 1 are not capped.
REXCVAR_DEFINE_INT32(fh2_reflexo_faces, 6, "FH2",
                     "Faces of the car reflection cube redrawn per frame, 1-6 (6: the game's own, all of them every "
                     "frame; app/src/fh2_desempenho.cpp)");

// A/B test within one game (same heat, same place): with fh2_reflexo_alternar_s > 0 the faces alternate every that
// many seconds between fh2_reflexo_faces (2 when it is 6) and the game's 6, starting with the reduced ones. Each switch
// is logged ("[fh2] reflejo A/B"), to be matched with the _uso.log samples and the C2 lines by their time.
REXCVAR_DEFINE_INT32(fh2_reflexo_alternar_s, 0, "FH2",
                     "Test: alternate the reflection cube faces per frame between fh2_reflexo_faces and 6 every this "
                     "many seconds (0: off)");

REX_EXTERN(__imp__sub_824041C8);
REX_EXTERN(__imp__sub_82409D08);

namespace {

// Readings still not capped: 4 callers a frame, so two frames.
constexpr int kFullCubeReadings = 8;
std::atomic<int> full_cube_readings{kFullCubeReadings};

// Return address of the call to sub_824041C8 in sub_82409D08 (the faces per frame).
constexpr uint32_t kReflectionFacesReturn = 0x82409DE0;

// The faces for this frame: the cvar, or the A/B alternation.
int32_t ReflectionFaces() {
  int32_t faces = REXCVAR_GET(fh2_reflexo_faces);
  const int32_t period = REXCVAR_GET(fh2_reflexo_alternar_s);
  if (period <= 0) {
    return faces;
  }
  using Clock = std::chrono::steady_clock;
  static const Clock::time_point start = Clock::now();
  static int64_t last_window = -1;
  const int64_t window = std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - start).count() / period;
  const int32_t reduced = faces >= 1 && faces < 6 ? faces : 2;
  faces = window % 2 == 0 ? reduced : 6;
  if (window != last_window) {
    last_window = window;
    REXLOG_INFO("[fh2] reflejo A/B: ventana {} de {} s, {} caras por fotograma", window, period, faces);
  }
  return faces;
}

}  // namespace

REX_HOOK_RAW(sub_824041C8) {
  const uint32_t from = static_cast<uint32_t>(ctx.lr);
  __imp__sub_824041C8(ctx, base);
  if (from != kReflectionFacesReturn) {
    return;
  }
  const int32_t faces = ReflectionFaces();
  if (faces < 1 || faces >= 6) {
    return;
  }
  if (full_cube_readings.load(std::memory_order_relaxed) > 0) {
    full_cube_readings.fetch_sub(1, std::memory_order_relaxed);
    return;
  }
  // fctiwz truncates: half a face of margin keeps faces * 6 / 6 from landing just under the integer.
  const double limit = (faces + 0.5) / 6.0;
  if (ctx.f1.f64 > limit) {
    static std::atomic<int> reported{0};
    if (reported.fetch_add(1, std::memory_order_relaxed) == 0) {
      REXLOG_INFO("[fh2] reflejo: EnvMapFrequencyScale {:.2f} -> {:.2f} ({} caras por fotograma)", ctx.f1.f64, limit,
                  faces);
    }
    ctx.f1.f64 = limit;
  }
}

REX_HOOK_RAW(sub_82409D08) {
  __imp__sub_82409D08(ctx, base);
  // 1 is the forced case, unless the cap itself is 1.
  if (ctx.r3.u32 == 1 && REXCVAR_GET(fh2_reflexo_faces) != 1) {
    full_cube_readings.store(kFullCubeReadings, std::memory_order_relaxed);
  }
}

// THE DISPLAY GAMMA RAMP (sub_82DAF5A0)
//
// Builds the piecewise linear gamma ramp (128 points, two pow() each) from f1 exponent, f2 offset, f3 contrast, r4 curve
// and r5 color space, and gives it to the D3D (sub_82B744E0), which converts it, compares it with the one the device
// holds and does nothing if they are equal. The game's main loop does this on every turn, also on those that only wait for
// the next frame (fh2_esperas.cpp): with its pow() it was 15-18 % of a core on the Switch.
//
// The hook skips the call while the inputs are those of this thread's last one and the device still holds the ramp that
// call left, which is when the D3D would have dropped the result.
REXCVAR_DEFINE_BOOL(fh2_gamma_repetida, true, "FH2",
                    "Do not compute the display gamma ramp again while nothing changed (app/src/fh2_desempenho.cpp)");

REX_EXTERN(__imp__sub_82DAF5A0);

REX_HOOK_RAW(sub_82DAF5A0) {
  constexpr uint32_t kDisplayFormat = 92;            // of the object in r3
  constexpr uint32_t kDisplayDevice = 20;            // D3D device
  constexpr uint32_t kFormatPiecewise = 0x28280136;  // the other formats use a 256-entry table (sub_82B74410)
  constexpr uint32_t kDeviceRamp = 15408;            // the device's piecewise linear ramp
  constexpr uint32_t kRampBytes = 1536;
  struct Last {
    uint32_t object = 0, device = 0, curve = 0, space = 0;
    double exponent = 0, offset = 0, contrast = 0;
    bool operator==(const Last&) const = default;
  };
  static thread_local Last last;
  static thread_local std::array<uint8_t, kRampBytes> ramp;
  static std::atomic<uint64_t> computed{0}, skipped{0};

  const uint32_t object = ctx.r3.u32;
  if (!REXCVAR_GET(fh2_gamma_repetida) || LoadGuestU32(base, object + kDisplayFormat) != kFormatPiecewise) {
    __imp__sub_82DAF5A0(ctx, base);
    return;
  }
  const Last now{object,         LoadGuestU32(base, object + kDisplayDevice), ctx.r4.u32, ctx.r5.u32, ctx.f1.f64,
                 ctx.f2.f64, ctx.f3.f64};
  if (now == last && std::memcmp(base + now.device + kDeviceRamp, ramp.data(), kRampBytes) == 0) {
    skipped.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  __imp__sub_82DAF5A0(ctx, base);
  last = now;
  std::memcpy(ramp.data(), base + now.device + kDeviceRamp, kRampBytes);
  if (const uint64_t n = computed.fetch_add(1, std::memory_order_relaxed) + 1; (n & (n - 1)) == 0) {
    REXLOG_INFO("[fh2] gamma ramp: {} computed, {} repeated calls skipped", n, skipped.load(std::memory_order_relaxed));
  }
}
