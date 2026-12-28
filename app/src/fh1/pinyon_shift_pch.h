// The physics natives include FH1's generated header by this name. FH2 has its own, without these macros, and its
// REX_FMULS takes floats, not the registers' doubles.
#pragma once

#include "generated/default/fh2_pch.h"

#include <rex/ppc/fma_single.h>

#include "fh1_ppc_ops.h"

#undef REX_FMULS
#define REX_FADDS(a, b) double(float(a) + float(b))
#define REX_FSUBS(a, b) double(float(a) - float(b))
#define REX_FMULS(a, b) double(float(a) * float(b))
#define REX_FDIVS(a, b) double(float(a) / float(b))
#define REX_FRSP_SINGLE(a) (a)
#define REX_FMADDS(a, b, c) rex::ppc::FmaddsSingle((a), (b), (c))
