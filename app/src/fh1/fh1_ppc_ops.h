// Four PowerPC operations that FH1-nx's SDK has in rex/ppc/diet_ops.h and FH2's writes out in the translated code:
// the same results, saturation and NaN included.
#pragma once

#include <cstdint>

namespace rex::ppc {

// Truncate to int32; NaN gives 0x80000000 with zeros above it. (fcvtzs saturates like the PowerPC.)
[[gnu::always_inline]] inline int64_t fctiwz(double v) noexcept {
  int32_t r;
  asm("fcvtzs %w0, %d1" : "=r"(r) : "w"(v));
  return __builtin_isnan(v) ? int64_t(0x80000000U) : int64_t(r);
}

[[gnu::always_inline]] inline int64_t fctidz(double v) noexcept {
  int64_t r;
  asm("fcvtzs %x0, %d1" : "=r"(r) : "w"(v));
  return __builtin_isnan(v) ? INT64_MIN : r;
}

// Round in the current mode.
[[gnu::always_inline]] inline int64_t fctid(double v) noexcept {
  double integral;
  asm("frinti %d0, %d1" : "=w"(integral) : "w"(v));
  return fctidz(integral);
}

// 0 for a zero divisor and for INT32_MIN / -1.
[[gnu::always_inline]] inline uint32_t divw(int32_t n, int32_t d) noexcept {
  return uint32_t((d && !(n == INT32_MIN && d == -1)) ? n / d : 0);
}

}  // namespace rex::ppc
