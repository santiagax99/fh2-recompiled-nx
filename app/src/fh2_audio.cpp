// fh2 - the mix format of the game's audio library.
//
// The game mixes its sound in software (FMOD Ex, guest code 0x82D2xxxx to 0x8311xxxx). On the Switch at the
// stock CPU clock that mixer thread takes 47 % of a core (console profile, 2026-12-23), and its inner loops
// are six channels wide: the library's default is 5.1, and our output is stereo.
//
// The init hooked here is reached through the library's virtual tables only, so the hook needs no change in
// the generated code (tools/llamadas_directas.py). The public "set speaker mode" (sub_8306E898) has a direct
// caller (sub_8303D630) and is not hooked: the mode is set from the init hook, after the game's own choice.
// The level matrix hook (sub_83088630) has direct callers and does need that tool run again.
//
// Measured on the console (lap of 2026-12-23): the mixer thread falls from about 52 % to about 36 % of a core.

#include <atomic>
#include <bit>
#include <cstdint>

#include <rex/audio/downmix.h>
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc/func.h>

REX_EXTERN(__imp__sub_83042518);
REX_EXTERN(__imp__sub_83078A18);
REX_EXTERN(__imp__sub_83088630);
REX_EXTERN(__imp__sub_83190920);

REXCVAR_DEFINE_BOOL(fh2_audio_estereo, false, "FH2",
                    "Make the game's audio library mix in stereo instead of 5.1: less work for the mixer thread. "
                    "Read once, when the game starts its audio (app/src/fh2_audio.cpp)");
REXCVAR_DEFINE_BOOL(fh2_audio_estereo_pliegue, true, "FH2",
                    "With fh2_audio_estereo: fold each channel's 5.1 levels to stereo with the output stage's "
                    "weights. Off, the library's own stereo levels are used (engine and exhaust quieter), to compare");
// The system object's constructor (sub_83078F30) stores 48000 at +1188 and nothing sets it later. The library's voice
// format, block timing and effects all read it, so this is a rate it supports (fh1-nx, fh1_audio_mezcla_hz).
REXCVAR_DEFINE_INT32(fh2_audio_mezcla_hz, 48000, "FH2",
                     "The rate the game's audio library mixes at: 48000 (its own), 32000 (two thirds of the mixing "
                     "work, no sound above 16 kHz) or 24000 (half, none above 12 kHz). Read once, at the start")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace {

constexpr uint32_t kEstereo = 2;  // the library's speaker mode for two channels (sub_83078A18 stores 2 at +1200)

uint32_t CargarU32(const uint8_t* base, uint32_t address) {
  uint32_t value;
  __builtin_memcpy(&value, base + address, sizeof(value));
  return __builtin_bswap32(value);
}

void GuardarU32(uint8_t* base, uint32_t address, uint32_t value) {
  value = __builtin_bswap32(value);
  __builtin_memcpy(base + address, &value, sizeof(value));
}

float CargarFloat(const uint8_t* base, uint32_t address) { return std::bit_cast<float>(CargarU32(base, address)); }

void GuardarFloat(uint8_t* base, uint32_t address, float value) {
  GuardarU32(base, address, std::bit_cast<uint32_t>(value));
}

// True once the library has taken the stereo mode.
std::atomic<bool> g_estereo{false};

void Informar(const char* cuando, const uint8_t* base, uint32_t sistema) {
  if (sistema < 0x10000) {
    REXLOG_INFO("[fh2 audio] {}: no system object yet ({:08X})", cuando, sistema);
    return;
  }
  REXLOG_INFO("[fh2 audio] {}: system {:08X}, speaker mode {}, output channels {}, input channels {}, rate {} Hz, "
              "block {} of {} samples",
              cuando, sistema, CargarU32(base, sistema + 22064), CargarU32(base, sistema + 1200),
              CargarU32(base, sistema + 1196), CargarU32(base, sistema + 1188), CargarU32(base, sistema + 1212),
              CargarU32(base, sistema + 1216));
}

}  // namespace

// The event system's init (r3 = event system, r4 = voices, r5 = flags); the mixer's system object is at +20.
// The speaker mode can only change before this runs (sub_83078A18 refuses once the byte at system+21 is set).
REX_HOOK_RAW(sub_83042518) {
  const uint32_t sistema = CargarU32(base, ctx.r3.u32 + 20);
  REXLOG_INFO("[fh2 audio] init from {:08X}: {} voices, flags {:08X}", static_cast<uint32_t>(ctx.lr), ctx.r4.u32,
              ctx.r5.u32);
  Informar("before init", base, sistema);
  if (REXCVAR_GET(fh2_audio_estereo) && sistema >= 0x10000) {
    const PPCContext guardado = ctx;
    ctx.r3.u64 = sistema;
    ctx.r4.u64 = kEstereo;
    __imp__sub_83078A18(ctx, base);
    const uint32_t resultado = ctx.r3.u32;
    ctx = guardado;
    // The output stage keeps its 5.1 fold scale: at full level everything but the engine was clearly louder than
    // in 5.1 (console lap of 2026-12-23).
    REXLOG_INFO("[fh2 audio] stereo asked before init: result {}", resultado);
    g_estereo.store(resultado == 0, std::memory_order_relaxed);
  }
  const int32_t hz = REXCVAR_GET(fh2_audio_mezcla_hz);
  if ((hz == 32000 || hz == 24000) && sistema >= 0x10000 && CargarU32(base, sistema + 1188) == 48000) {
    GuardarU32(base, sistema + 1188, uint32_t(hz));
  }
  __imp__sub_83042518(ctx, base);
  Informar("after init", base, sistema);
}

// XAudio2's CreateMasteringVoice (r5 = input channels, r6 = rate), from the library's output init (sub_830E8218) through
// the engine's virtual table only. The movies play their 5.1 sound on this same voice. With two channels XAudio2 folds
// them inside the game, and our output stage then scales the result again: 8 to 9 dB below the 5.1 mode (sound dumps of
// the T10 movie on the console, 2026-12-28). With six channels the movies arrive as in the 5.1 mode, at the same level in
// each channel, and the library's stereo stays on the two front channels.
REX_HOOK_RAW(sub_83190920) {
  if (g_estereo.load(std::memory_order_relaxed) && ctx.r5.u32 == kEstereo) ctx.r5.u64 = 6;
  REXLOG_INFO("[fh2 audio] mastering voice: {} channels, {} Hz", ctx.r5.u32, ctx.r6.u32);
  __imp__sub_83190920(ctx, base);
}

// The library's level matrix builder: it turns the eight speaker levels of a channel (f1 to f8) into the matrix
// "output channel by input channel" the mixer uses. On the stack: the speaker mode at r1+84, the matrix at
// r1+108 (room for 128 levels in both callers: the software channel's speaker mix and the real channel's
// level update) and a pointer to the input count at r1+116. Every path that sets a channel's levels ends here (speaker mix, pan, volume, 3D update).
//
// In stereo the library folds center and back into left and right by power (sqrt of the sum of squares). The
// output stage folds the game's 5.1 by amplitude (rex::audio::StereoFold). For the player's car, whose engine
// goes to front 0.6 0.6 and center 1.0 and whose exhaust goes to front, center and back at once, that made
// the engine 3 dB and the exhaust 5 dB quieter than in 5.1, with music and effects unchanged (matrix log of a
// 5.1 race and a stereo race, 2026-12-24; the user heard the engine almost gone on the console).
//
// So in stereo the 5.1 matrix is built and folded here with the output stage's own weights: the two rows are
// then what the 5.1 mix would give after the output stage, by construction.
// It has direct callers: tools/llamadas_directas.py must run again with this hook.
REX_HOOK_RAW(sub_83088630) {
  constexpr uint32_t kCincoUno = 5, kFilas = 6, kNivelesMax = 128;
  const uint32_t pila = ctx.r1.u32;
  const uint32_t matriz = CargarU32(base, pila + 108), pcuenta = CargarU32(base, pila + 116);
  if (!g_estereo.load(std::memory_order_relaxed) || !REXCVAR_GET(fh2_audio_estereo_pliegue) ||
      CargarU32(base, pila + 84) != kEstereo || matriz < 0x10000 || pcuenta < 0x10000) {
    __imp__sub_83088630(ctx, base);
    return;
  }
  GuardarU32(base, pila + 84, kCincoUno);
  __imp__sub_83088630(ctx, base);
  GuardarU32(base, pila + 84, kEstereo);
  const uint32_t entradas = CargarU32(base, pcuenta);
  // On an error the first two rows stay the front rows of the 5.1 matrix: center and back are lost, no more.
  if (ctx.r3.u32 != 0 || entradas == 0 || entradas * kFilas > kNivelesMax) return;
  const rex::audio::StereoFold pliegue = rex::audio::GetStereoFold();
  for (uint32_t e = 0; e < entradas; ++e) {
    float fila[kFilas];
    for (uint32_t s = 0; s < kFilas; ++s) fila[s] = CargarFloat(base, matriz + 4 * (s * entradas + e));
    const float comun = pliegue.center * fila[2] + pliegue.lfe * fila[3];
    const float izquierda = fila[0] + comun + pliegue.surround * fila[4];
    const float derecha = fila[1] + comun + pliegue.surround * fila[5];
    GuardarFloat(base, matriz + 4 * e, izquierda);
    GuardarFloat(base, matriz + 4 * (entradas + e), derecha);
    // The first folds with a center or back level go to the log: a check that the hook reads the right matrix.
    static std::atomic<uint32_t> avisos{0};
    if ((fila[2] != 0.0f || fila[4] != 0.0f || fila[5] != 0.0f) &&
        avisos.fetch_add(1, std::memory_order_relaxed) < 6) {
      REXLOG_INFO("[fh2 audio] stereo fold: input {} of {}: front {:.2f} {:.2f} center {:.2f} LFE {:.2f} back {:.2f} "
                  "{:.2f} -> left {:.2f} right {:.2f}",
                  e, entradas, fila[0], fila[1], fila[2], fila[3], fila[4], fila[5], izquierda, derecha);
    }
  }
}
