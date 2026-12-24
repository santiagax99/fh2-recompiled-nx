/**
 * A hook for the long loops of the startup (mounting the game folder, loading shaders): each pass calls
 * StartupTick(), and while the app shows its startup stage (rex/ui/startup_stage.h) the tick repaints the
 * progress bar. Header only, so the lower layers need no link to the UI.
 */
#pragma once

#include <atomic>

namespace rex {

inline std::atomic<void (*)()> g_startup_tick{nullptr};

inline void StartupTick() {
  if (auto* tick = g_startup_tick.load(std::memory_order_relaxed)) {
    tick();
  }
}

}  // namespace rex
