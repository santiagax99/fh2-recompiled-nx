/**
 * @file        rexcodegen/single_floats.cpp
 * @brief       Does the single-precision math of an emitted function in float instead of double
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#include "single_floats.h"

#include <cstdint>
#include <string_view>
#include <vector>

#include <fmt/format.h>

#include "body_blocks.h"

namespace rex::codegen {
namespace {

// A float register named in a line: "ctx.f1.f64" or "f31.f64".
struct Mention {
  size_t begin = 0, end = 0;  // of the whole name, field included
  int reg = -1;
  bool context = false;     // a field of ctx, which a called function can change
  std::string_view field;  // empty: the register itself, passed to a hook by reference
};

// The first mention at or after "from"; reg is -1 if there is none.
Mention NextMention(std::string_view s, size_t from = 0) {
  for (size_t i = s.find('f', from); i != std::string_view::npos; i = s.find('f', i + 1)) {
    size_t j = i + 1;
    int number = 0;
    while (j < s.size() && s[j] >= '0' && s[j] <= '9' && number < 100) {
      number = number * 10 + (s[j++] - '0');
    }
    if (j == i + 1 || number > 31 || (j < s.size() && IsWord(s[j]))) {
      continue;
    }
    Mention m{i, j, number, false, {}};
    if (i >= 4 && s.substr(i - 4, 4) == "ctx." && (i == 4 || !IsWord(s[i - 5]))) {
      m.begin = i - 4;
      m.context = true;
    } else if (i > 0 && (IsWord(s[i - 1]) || s[i - 1] == '.')) {
      continue;  // "temp.f32" and other names
    }
    if (j < s.size() && s[j] == '.') {
      m.end = j + 1;
      while (m.end < s.size() && IsWord(s[m.end])) {
        ++m.end;
      }
      m.field = s.substr(j + 1, m.end - j - 1);
    }
    return m;
  }
  return {};
}

enum class Result {
  kNone,    // writes no float register, or not in a way this follows
  kLoad,    // lfs
  kSingle,  // the result of a single operation
  kCopy,    // a move, a sign change or a selection: a float when its sources are
};

struct FloatLine {
  Result result = Result::kNone;
  int written = -1;
  size_t value = 0;       // where the value starts in the line
  uint32_t reads = 0;     // registers in the value
  uint32_t sources = 0;   // kCopy: those the result can come from
  uint32_t clobbers = 0;  // registers that hold something unknown after the line
  bool calls = false;
};

constexpr std::string_view kSingleOpen = "double(float(";
constexpr std::string_view kSelect = " >= 0.0 ? ";

uint32_t RegistersIn(std::string_view s) {
  uint32_t mask = 0;
  for (Mention m = NextMention(s); m.reg >= 0; m = NextMention(s, m.end)) {
    mask |= uint32_t(1) << m.reg;
  }
  return mask;
}

FloatLine ParseFloatLine(std::string_view s) {
  FloatLine line;
  const size_t start = s.find_first_not_of('\t');
  if (start == std::string_view::npos || s.substr(start, 2) == "//") {
    return line;
  }
  line.calls = s.find("(ctx,") != std::string_view::npos || s.find("(ctx)") != std::string_view::npos ||
               s.find("REX_CALL_INDIRECT_FUNC") != std::string_view::npos;

  const Mention target = NextMention(s, start);
  size_t rest = start;
  if (target.reg >= 0 && target.begin == start && s.substr(target.end, 3) == " = ") {
    line.written = target.reg;
    line.value = rest = target.end + 3;
    const std::string_view value = s.substr(line.value);
    line.reads = RegistersIn(value);
    if (target.field == "f64") {
      if (value == "double(temp.f32);") {
        line.result = Result::kLoad;
      } else if (value.starts_with(kSingleOpen) && value.ends_with("));")) {
        line.result = Result::kSingle;
      } else {
        const size_t select = value.find(kSelect);
        std::string_view moved = value.substr(select == std::string_view::npos ? 0 : select + kSelect.size());
        line.sources = RegistersIn(moved);
        if (select == std::string_view::npos) {
          // "f1.f64;", "-f1.f64;", "std::fabs(f1.f64);", "-std::fabs(f1.f64);"
          moved.remove_prefix(moved.starts_with('-') ? 1 : 0);
          const bool absolute = moved.starts_with("std::fabs(");
          moved.remove_prefix(absolute ? 10 : 0);
          const Mention source = NextMention(moved);
          const std::string_view after = absolute ? ");" : ";";
          if (source.reg >= 0 && source.begin == 0 && source.field == "f64" && moved.substr(source.end) == after) {
            line.result = Result::kCopy;
          }
        } else {
          line.result = Result::kCopy;
        }
      }
    }
    if (line.result == Result::kNone) {
      line.clobbers |= uint32_t(1) << target.reg;
    }
  }
  // Anything else that may write a register: a hook's argument, an assignment inside the line.
  for (Mention m = NextMention(s, rest); m.reg >= 0; m = NextMention(s, m.end)) {
    const std::string_view after = s.substr(m.end, 4);
    const size_t equals = after.find('=');
    const bool assigned = after.starts_with(' ') && (equals == 1 || (equals == 2 && !after.starts_with(" >=") &&
                                                                     !after.starts_with(" <=") &&
                                                                     !after.starts_with(" !="))) &&
                          after.substr(equals, 2) != "==";
    if (m.field.empty() || assigned) {
      line.clobbers |= uint32_t(1) << m.reg;
    }
  }
  return line;
}

uint32_t After(const FloatLine& line, uint32_t singles, uint32_t context) {
  if (line.calls) {
    singles &= ~context;
  }
  singles &= ~line.clobbers;
  if (line.result != Result::kNone && !((line.clobbers >> line.written) & 1)) {
    const uint32_t bit = uint32_t(1) << line.written;
    const bool single = line.result != Result::kCopy || (line.sources & ~singles) == 0;
    singles = single ? singles | bit : singles & ~bit;
  }
  return singles;
}

// The text with each register that holds a float replaced by its copy, or by double(copy).
std::string Replace(std::string_view s, uint32_t singles, bool as_double) {
  std::string out;
  size_t copied = 0;
  for (Mention m = NextMention(s); m.reg >= 0; m = NextMention(s, m.end)) {
    if (m.field == "f64" && (singles >> m.reg) & 1) {
      out.append(s, copied, m.begin - copied);
      out += as_double ? fmt::format("double(fs{})", m.reg) : fmt::format("fs{}", m.reg);
      copied = m.end;
    }
  }
  out.append(s, copied);
  return out;
}

// The expression of a single operation, all its operands being floats.
std::string SingleOperation(std::string_view expression, uint32_t singles) {
  const std::string narrow = Replace(expression, singles, false);
  if (const size_t times = narrow.find(" * "); times != std::string::npos) {
    // GCC would fuse the product with a later addition.
    return fmt::format("REX_FMULS({}, {})", narrow.substr(0, times), narrow.substr(times + 3));
  }
  if (narrow.starts_with("sqrt(")) {
    return "std::" + narrow;
  }
  if (narrow.starts_with("1.0 / ")) {
    return "1.0f" + narrow.substr(3);
  }
  return narrow;
}

std::string Rewrite(std::string_view s, const FloatLine& line, uint32_t singles, uint32_t& copies) {
  const auto assign = [&](std::string_view value) {
    copies |= uint32_t(1) << line.written;
    return fmt::format("{}double(fs{} = {});", s.substr(0, line.value), line.written, value);
  };
  switch (line.result) {
    case Result::kLoad:
      return assign("temp.f32");
    case Result::kSingle: {
      const std::string_view value = s.substr(line.value);
      const std::string_view expression = value.substr(kSingleOpen.size(), value.size() - kSingleOpen.size() - 3);
      if (line.reads & ~singles) {
        return assign(fmt::format("float({})", expression));
      }
      return assign(SingleOperation(expression, singles));
    }
    case Result::kCopy: {
      if (line.sources & ~singles) {
        break;
      }
      const std::string_view value = s.substr(line.value, s.size() - line.value - 1);
      const size_t select = value.find(kSelect);
      if (select == std::string_view::npos) {
        return assign(Replace(value, singles, false));
      }
      const size_t chosen = select + kSelect.size();
      return assign(Replace(value.substr(0, chosen), singles, true) + Replace(value.substr(chosen), singles, false));
    }
    case Result::kNone:
      break;
  }
  if (line.calls) {
    return std::string(s);
  }
  const size_t start = s.find_first_not_of('\t');
  const std::string_view text = start == std::string_view::npos ? std::string_view() : s.substr(start);
  if (text.starts_with("temp.f32 = float(")) {
    const Mention m = NextMention(s);
    if (m.reg >= 0 && (singles >> m.reg) & 1) {
      return fmt::format("{}temp.f32 = fs{};", s.substr(0, start), m.reg);
    }
  } else if (text.find(".compare(") != std::string_view::npos) {
    return Replace(s, singles, true);
  }
  return std::string(s);
}

}  // namespace

void NarrowSingles(std::string& body) {
  if (body.find(kSingleOpen) == std::string::npos) {
    return;
  }
  const auto [text, blocks] = SplitBody(body);
  std::vector<FloatLine> lines;
  lines.reserve(text.size());
  uint32_t context = 0;  // registers that live in ctx
  for (std::string_view s : text) {
    lines.push_back(ParseFloatLine(s));
    for (Mention m = NextMention(s); m.reg >= 0; m = NextMention(s, m.end)) {
      context |= m.context ? uint32_t(1) << m.reg : 0;
    }
  }

  // Which registers hold a float at the start of each block: on every way there.
  std::vector<uint32_t> at_start(blocks.size(), ~uint32_t(0)), at_end(blocks.size(), ~uint32_t(0));
  for (bool changed = true; changed;) {
    changed = false;
    for (size_t b = 0; b < blocks.size(); ++b) {
      uint32_t singles = b == 0 || blocks[b].preds.empty() ? 0 : ~uint32_t(0);
      for (size_t pred : blocks[b].preds) {
        singles &= at_end[pred];
      }
      at_start[b] = singles;
      for (size_t i = blocks[b].first; i < blocks[b].last; ++i) {
        singles = After(lines[i], singles, context);
      }
      changed |= singles != at_end[b];
      at_end[b] = singles;
    }
  }

  uint32_t copies = 0;
  std::string narrowed;
  narrowed.reserve(body.size() + body.size() / 8);
  for (size_t b = 0; b < blocks.size(); ++b) {
    uint32_t singles = at_start[b];
    for (size_t i = blocks[b].first; i < blocks[b].last; ++i) {
      narrowed += Rewrite(text[i], lines[i], singles, copies);
      narrowed += '\n';
      singles = After(lines[i], singles, context);
    }
  }
  std::string declarations;
  for (int reg = 0; reg < 32; ++reg) {
    if ((copies >> reg) & 1) {
      declarations += fmt::format("{} fs{} = 0.0f", declarations.empty() ? "\t[[maybe_unused]] float" : ",", reg);
    }
  }
  body = declarations + ";\n" + narrowed;
}

}  // namespace rex::codegen
