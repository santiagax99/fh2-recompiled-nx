// FH2: stand-ins for the parts of the Forza Horizon game layer that FH1-nx's deko3d renderer calls (online code,
// photo mode, FPS overlay, Pinyon Shift settings). Each one says what the real code does.

#include <atomic>
#include <cstdint>

#include <rex/cvar.h>

#include "fh1_fps_overlay.h"
#include "fh1_nativo_sistema.h"
#include "live/readback_wait.h"
#include "live/switch_keyboard.h"

// Real: Pinyon Shift's switch for FH1's shadow pass.
REXCVAR_DEFINE_BOOL(pinyon_shift_fh1_shadows, true, "FH2", "deko3d renderer: FH1's shadow switch, always on in FH2");

namespace forza::readback_wait {
// Real (FH1-nx live/readback_wait.cpp): photo mode, thumbnails and livery bakes register the guest range that the CPU
// reads, and the renderer then writes that resolve back before the game goes on. No owner registers here.
// shortcut: FH2's photo mode and car thumbnails may read a resolve too early, add FH2's owners when one shows it.
std::atomic<uint64_t> g_active_color_range{0};
std::atomic<uint64_t> g_active_livery_range{0};
std::atomic<uint64_t> g_active_depth_range{0};
bool Request(Owner, uint64_t) { return false; }
void ClearAll() {}
}  // namespace forza::readback_wait

namespace forza::kbd {
// Real: true while the Switch's software keyboard is open, so that the presenter stands still.
bool IsKeyboardActive() { return false; }
}  // namespace forza::kbd

namespace fh1::fps_overlay {
// Real: an FPS overlay drawn with FH1's own fonts.
bool Activo() { return false; }
void AlSwap(uint64_t, float, float, float, float, float, uint32_t) {}
CuadroOverlay PrepararCuadro(uint32_t, uint32_t, int32_t, int32_t, uint32_t, uint32_t, bool) { return {}; }
}  // namespace fh1::fps_overlay

// Real: FH1-nx's SDK functions for clocks, SaltyNX and the frame interval. Only AplicarAjustesGraficos calls them, and
// FH2 never calls that: its own code sets the clocks (src/fh2_switch_relojes.cpp).
extern "C" {
void RexSwitchPerfIntervalSwap(unsigned) {}
void RexSwitchSaltyNxEnable(int) {}
void RexSwitchClocksReverseEnable(int) {}
void RexSwitchApmRequestGpuMhz(int) {}
void RexSwitchApmAllowRam1600(int) {}
void RexSwitchApmApply(void) {}
}

// Real: the draws of the frame, for FH1-nx's hook that culls small props in heavy frames.
void Fh1NotificarDibujosFotograma(uint32_t) {}

namespace fh1::nativo {
// Real: whether the native renderer is chosen. This build has no other one.
bool Activo() { return true; }
}  // namespace fh1::nativo
