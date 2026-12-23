/**
 * @file        rexcodegen/body_blocks.cpp
 * @brief       Splits an emitted function body into lines and basic blocks
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#include "body_blocks.h"

#include <unordered_map>
#include <utility>

namespace rex::codegen {

bool IsWord(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

BodyBlocks SplitBody(std::string_view body) {
  BodyBlocks result;
  std::vector<std::string_view>& lines = result.lines;
  std::vector<LineBlock>& blocks = result.blocks;
  std::unordered_map<std::string_view, size_t> labels;     // label -> block
  std::vector<std::pair<size_t, std::string_view>> jumps;  // block -> label
  bool open = false, falls = false;  // a block is open; the previous one runs into the next

  for (size_t at = 0; at < body.size();) {
    size_t end = body.find('\n', at);
    if (end == std::string_view::npos) {
      end = body.size();
    }
    const std::string_view s = body.substr(at, end - at);
    const bool label = s.starts_with("loc_");
    if (label || !open) {
      if (open) {
        blocks.back().last = lines.size();
        falls = true;
      }
      blocks.push_back({lines.size(), lines.size(), {}, {}});
      if (falls && blocks.size() > 1) {
        blocks[blocks.size() - 2].succs.push_back(blocks.size() - 1);
      }
      open = true;
    }
    if (label) {
      labels.emplace(s.substr(0, s.find(':')), blocks.size() - 1);
    }
    lines.push_back(s);
    const size_t jump = s.starts_with("\t//") ? std::string_view::npos : s.find("goto loc_");
    const bool leaves = s.starts_with("\treturn;");
    if (jump != std::string_view::npos || leaves) {
      if (jump != std::string_view::npos) {
        jumps.push_back({blocks.size() - 1, s.substr(jump + 5, s.find(';', jump) - jump - 5)});
      }
      blocks.back().last = lines.size();
      open = false;
      falls = !leaves && !s.starts_with("\tgoto ");  // a switch's gotos have one more tab
    }
    at = end + 1;
  }
  if (open) {
    blocks.back().last = lines.size();
  }
  for (const auto& [from, label] : jumps) {
    if (const auto it = labels.find(label); it != labels.end()) {
      blocks[from].succs.push_back(it->second);
    }
  }
  for (size_t b = 0; b < blocks.size(); ++b) {
    for (size_t to : blocks[b].succs) {
      blocks[to].preds.push_back(b);
    }
  }
  return result;
}

}  // namespace rex::codegen
