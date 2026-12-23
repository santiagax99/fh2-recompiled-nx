/**
 * @file        rexcodegen/loop_accesses.cpp
 * @brief       Marks the guest memory accesses a C++ compiler could move out of a loop
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#include "loop_accesses.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "body_blocks.h"

namespace rex::codegen {
namespace {

struct Access {
  size_t suffix;     // offset in the body where "_L" goes
  uint32_t address;  // general registers in the address, one bit each
};

struct Line {
  int written = -1;       // general register it writes, -1 if none
  bool varying = false;   // that register gets a value that differs on every turn of a loop
  bool barrier = false;   // the compiler keeps guest accesses on their side of it
  size_t call = 0;        // offset in the body of a call to a guest function, 0 if none
  uint32_t sources = 0;   // registers the written value comes from
  std::vector<Access> accesses;
};

// The general register named at s[i] ("r11."), or -1.
int RegisterAt(std::string_view s, size_t i, size_t* end = nullptr) {
  if (s[i] != 'r' || (i > 0 && IsWord(s[i - 1]))) {
    return -1;
  }
  size_t j = i + 1;
  int number = 0;
  while (j < s.size() && s[j] >= '0' && s[j] <= '9') {
    number = number * 10 + (s[j++] - '0');
  }
  if (j == i + 1 || number > 31 || j >= s.size() || s[j] != '.') {
    return -1;
  }
  if (end) {
    *end = j;
  }
  return number;
}

uint32_t RegistersIn(std::string_view s) {
  uint32_t mask = 0;
  for (size_t i = 0; i < s.size(); ++i) {
    if (const int reg = RegisterAt(s, i); reg >= 0) {
      mask |= uint32_t(1) << reg;
    }
  }
  return mask;
}

bool HasEa(std::string_view s) {
  for (size_t i = s.find("ea"); i != std::string_view::npos; i = s.find("ea", i + 1)) {
    if ((i == 0 || !IsWord(s[i - 1])) && (i + 2 >= s.size() || !IsWord(s[i + 2]))) {
      return true;
    }
  }
  return false;
}

// One emitted line. ea_sources: registers of the last "ea = ..." before it, updated here.
Line ParseLine(std::string_view text, size_t offset, uint32_t& ea_sources) {
  Line line;
  const size_t start = text.find_first_not_of('\t');
  if (start == std::string_view::npos || text.substr(start, 2) == "//") {
    return line;
  }
  std::string_view s = text.substr(start);
  offset += start;

  if (s.find("(ctx, base);") != std::string_view::npos) {
    line.call = offset;
  }
  line.barrier = line.call || s.find("REX_CALL_INDIRECT_FUNC") != std::string_view::npos ||
                 s.find("__sync_") != std::string_view::npos ||
                 s.find("__atomic_thread_fence") != std::string_view::npos;

  for (std::string_view macro : {std::string_view("REX_LOAD_U"), std::string_view("REX_STORE_U")}) {
    for (size_t i = s.find(macro); i != std::string_view::npos; i = s.find(macro, i + 1)) {
      const size_t open = s.find('(', i);
      if (open == std::string_view::npos) {
        break;
      }
      size_t end = open + 1;
      for (int depth = 0; end < s.size(); ++end) {
        if (s[end] == '(') {
          ++depth;
        } else if (s[end] == ')' && depth-- == 0) {
          break;
        } else if (s[end] == ',' && depth == 0) {
          break;
        }
      }
      const std::string_view address = s.substr(open + 1, end - open - 1);
      line.accesses.push_back({offset + open, RegistersIn(address) | (HasEa(address) ? ea_sources : 0)});
    }
  }

  if (s.starts_with("ea = ")) {
    ea_sources = RegistersIn(s.substr(5));
    return line;
  }
  size_t field = 0;
  const int reg = RegisterAt(s, s.starts_with("ctx.") ? 4 : 0, &field);
  if (reg < 0) {
    return line;
  }
  const size_t equals = s.find("= ", field);
  if (equals == std::string_view::npos || equals > field + 8) {
    return line;  // not an assignment (a comparison, a hook's argument)
  }
  const std::string_view value = s.substr(equals + 2);
  const uint32_t own = uint32_t(1) << reg;
  line.written = reg;
  line.sources = RegistersIn(value) | (HasEa(value) ? ea_sources : 0);
  if (s[equals - 1] != ' ') {
    line.sources |= own;  // "|= " and the like
  }
  const bool steps = HasEa(value) || ((value.find(" + ") != std::string_view::npos ||
                                       value.find(" - ") != std::string_view::npos) &&
                                      !value.ends_with(" + 0;"));
  line.varying = value.find("REX_LOAD_") != std::string_view::npos ||
                 value.find("REX_MM_LOAD_") != std::string_view::npos || ((line.sources & own) && steps);
  return line;
}

// Blocks that are on some loop, by their strongly connected component (0: on none).
std::vector<uint32_t> LoopComponents(const std::vector<LineBlock>& blocks) {
  const size_t n = blocks.size();
  std::vector<uint32_t> component(n, 0), order(n, 0), low(n, 0);
  std::vector<bool> on_stack(n, false);
  std::vector<size_t> stack;
  std::vector<std::pair<size_t, size_t>> calls;
  uint32_t counter = 0, components = 0;
  for (size_t root = 0; root < n; ++root) {
    if (order[root]) {
      continue;
    }
    calls.push_back({root, 0});
    while (!calls.empty()) {
      auto& [b, next] = calls.back();
      if (next == 0) {
        order[b] = low[b] = ++counter;
        stack.push_back(b);
        on_stack[b] = true;
      }
      if (next < blocks[b].succs.size()) {
        const size_t to = blocks[b].succs[next++];
        if (!order[to]) {
          calls.push_back({to, 0});
        } else if (on_stack[to]) {
          low[b] = std::min(low[b], order[to]);
        }
        continue;
      }
      const size_t done = b;
      if (low[done] == order[done]) {
        const bool loop = stack.back() != done ||
                          std::find(blocks[done].succs.begin(), blocks[done].succs.end(), done) !=
                              blocks[done].succs.end();
        const uint32_t id = loop ? ++components : 0;
        size_t member;
        do {
          member = stack.back();
          stack.pop_back();
          on_stack[member] = false;
          component[member] = id;
        } while (member != done);
      }
      calls.pop_back();
      if (!calls.empty()) {
        low[calls.back().first] = std::min(low[calls.back().first], low[done]);
      }
    }
  }
  return component;
}

// Follows the address registers backwards over lines [first, last). False when the walk ends there: the address
// changes on every turn, or a barrier keeps the access in the loop.
bool WalkBack(const std::vector<Line>& lines, size_t first, size_t last, uint32_t& regs) {
  for (size_t i = last; i-- > first;) {
    const Line& line = lines[i];
    if (line.barrier) {
      return false;
    }
    if (line.written >= 0 && (regs >> line.written) & 1) {
      if (line.varying) {
        return false;
      }
      regs = (regs & ~(uint32_t(1) << line.written)) | line.sources;
    }
  }
  return true;
}

// Whether some way around a loop leads from the access back to it with the same address and no barrier.
bool CanLeaveLoop(const std::vector<Line>& lines, const std::vector<LineBlock>& blocks,
                  const std::vector<uint32_t>& component, size_t block, size_t line, uint32_t regs) {
  if (!WalkBack(lines, blocks[block].first, line, regs)) {
    return false;
  }
  std::unordered_set<uint64_t> seen;
  std::vector<std::pair<size_t, uint32_t>> pending{{block, regs}};
  while (!pending.empty()) {
    const auto [at, wanted] = pending.back();
    pending.pop_back();
    for (size_t pred : blocks[at].preds) {
      if (component[pred] != component[block] || !seen.insert((uint64_t(pred) << 32) | wanted).second) {
        continue;
      }
      if (seen.size() > 20000) {
        return true;
      }
      uint32_t before = wanted;
      if (pred == block) {
        // From the end of the block to the access, its own line included: "lwz r11,0(r11)" changes the address.
        if (WalkBack(lines, line, blocks[pred].last, before)) {
          return true;
        }
        before = wanted;
      }
      if (WalkBack(lines, blocks[pred].first, blocks[pred].last, before)) {
        pending.push_back({pred, before});
      }
    }
  }
  return false;
}

}  // namespace

void MarkLoopAccesses(std::string& body) {
  const auto [text, blocks] = SplitBody(body);
  std::vector<Line> lines;
  lines.reserve(text.size());
  uint32_t ea_sources = 0;
  for (std::string_view s : text) {
    lines.push_back(ParseLine(s, size_t(s.data() - body.data()), ea_sources));
  }

  const std::vector<uint32_t> component = LoopComponents(blocks);
  std::vector<std::pair<size_t, std::string_view>> marks;
  for (size_t b = 0; b < blocks.size(); ++b) {
    if (!component[b]) {
      continue;
    }
    for (size_t i = blocks[b].first; i < blocks[b].last; ++i) {
      if (lines[i].call) {
        marks.push_back({lines[i].call, "REX_LOOP_CALL(); "});
      }
      for (const Access& access : lines[i].accesses) {
        if (CanLeaveLoop(lines, blocks, component, b, i, access.address)) {
          marks.push_back({access.suffix, "_L"});
        }
      }
    }
  }
  if (marks.empty()) {
    return;
  }
  std::sort(marks.begin(), marks.end());
  std::string marked;
  marked.reserve(body.size() + marks.size() * 17);
  size_t copied = 0;
  for (const auto& [at, added] : marks) {
    marked.append(body, copied, at - copied);
    marked += added;
    copied = at;
  }
  marked.append(body, copied);
  body = std::move(marked);
}

}  // namespace rex::codegen
