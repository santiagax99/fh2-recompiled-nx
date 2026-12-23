/**
 * @file        rexcodegen/single_floats.h
 * @brief       Does the single-precision math of an emitted function in float instead of double
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <string>

namespace rex::codegen {

/**
 * The guest's float registers hold doubles, so "fmadds" is emitted as double(float(std::fma(a, b, c))) with doubles: on
 * the host a conversion before and after each operation, which doubles the latency of a chain of them (audio filters,
 * matrices).
 *
 * This follows which registers hold a value that is exactly a float (loaded with lfs, or the result of another single
 * operation) and gives each a float copy, fs0 to fs31, that the operations use. The register itself is still written,
 * and the compiler drops the conversion where nothing reads it. A float operation on float operands rounds once, as the
 * guest's does: the same result as before for + - * / and sqrt, and the guest's own (the double fma rounded twice) for
 * the fused ones.
 */
void NarrowSingles(std::string& body);

}  // namespace rex::codegen
