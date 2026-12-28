// fh2 - the check behind the constants that tools/ro_constants.py and tools/ro_constants_cfg.py fold into the
// generated code. The Switch build uses the constants. Every other build still loads the value and compares it.

#include <atomic>

#include <rex/logging.h>

extern "C" {
volatile unsigned long long g_rex_ro_checked = 0;

void RexRoMismatch(unsigned address) noexcept {
  static std::atomic<int> reported{0};
  if (reported.fetch_add(1, std::memory_order_relaxed) < 50)
    REXLOG_ERROR("[ro] the word at {:08X} differs from the constant in the generated code", address);
}
}
