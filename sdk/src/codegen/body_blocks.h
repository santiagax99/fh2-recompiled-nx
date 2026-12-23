/**
 * @file        rexcodegen/body_blocks.h
 * @brief       Splits an emitted function body into lines and basic blocks
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace rex::codegen {

bool IsWord(char c);

struct LineBlock {
  size_t first = 0, last = 0;  // lines [first, last)
  std::vector<size_t> preds;
  std::vector<size_t> succs;
};

struct BodyBlocks {
  std::vector<std::string_view> lines;  // without the line end
  std::vector<LineBlock> blocks;        // the first one is the function's entry
};

BodyBlocks SplitBody(std::string_view body);

}  // namespace rex::codegen
