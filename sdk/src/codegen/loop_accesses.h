/**
 * @file        rexcodegen/loop_accesses.h
 * @brief       Marks the guest memory accesses a C++ compiler could move out of a loop
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <string>

namespace rex::codegen {

/**
 * The REX_LOAD_* and REX_STORE_* macros are plain accesses, not volatile ones: around a volatile access GCC writes every
 * guest register it holds back to ctx and reads it again, about a third of the instructions of a hot function. But a
 * loop that waits for another thread to change a word must read it on every turn, and the compiler may read it once,
 * before the loop, when the address is the same on every turn and nothing in the loop is a barrier to it.
 *
 * This finds those accesses in an emitted function body and turns REX_LOAD_U32 into REX_LOAD_U32_L (likewise the other
 * sizes and the stores), whose address the compiler cannot follow. When in doubt it marks: that only costs speed.
 *
 * A call to a guest function on a loop gets REX_LOOP_CALL() before it: the compiler may inline the function, or see that
 * it writes nothing, and the accesses inside it ("while (!IsDone(job))") have the same problem.
 */
void MarkLoopAccesses(std::string& body);

}  // namespace rex::codegen
