// Edits of fh2.toml for the in-game menu: one setting's line changes, every other line and comment stays. Standard
// library only, so tools/tests/fh2_menu_toml_test.cpp runs it on the PC.
#pragma once

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace fh2::menu {

// `text` with `name = literal` (the literal as written in TOML). Only the root table is read and written (the lines
// before the first [table]): the line of `name` is replaced and keeps its comment, or a new line goes at the end of
// the root table.
inline std::string SetTomlValue(std::string_view text, std::string_view name, std::string_view literal) {
  const std::string_view newline = text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
  const std::string line = std::string(name) + " = " + std::string(literal);
  size_t begin = text.starts_with("\xEF\xBB\xBF") ? 3 : 0;
  size_t insert = text.size();
  while (begin < text.size()) {
    size_t end = text.find('\n', begin);
    end = end == std::string_view::npos ? text.size() : end;
    const size_t content_end = end > begin && text[end - 1] == '\r' ? end - 1 : end;
    const std::string_view content = text.substr(begin, content_end - begin);
    const size_t at = content.find_first_not_of(" \t");
    if (at != std::string_view::npos && content[at] == '[') {
      insert = begin;
      break;
    }
    if (at != std::string_view::npos && content.substr(at).starts_with(name)) {
      const size_t equals = content.find_first_not_of(" \t", at + name.size());
      if (equals != std::string_view::npos && content[equals] == '=') {
        // The comment, if any: the first '#' outside quotes.
        size_t comment = content.size();
        char quote = 0;
        for (size_t i = equals + 1; i < content.size(); ++i) {
          if (quote) {
            if (content[i] == quote) quote = 0;
          } else if (content[i] == '"' || content[i] == '\'') {
            quote = content[i];
          } else if (content[i] == '#') {
            comment = i;
            break;
          }
        }
        while (comment < content.size() && comment > 0 && (content[comment - 1] == ' ' || content[comment - 1] == '\t')) {
          --comment;
        }
        std::string out(text.substr(0, begin));
        out += line;
        out += content.substr(comment);
        out += text.substr(content_end);
        return out;
      }
    }
    begin = end + 1;
  }
  std::string out(text.substr(0, insert));
  if (!out.empty() && out.back() != '\n') {
    out += newline;
  }
  out += line;
  out += newline;
  out += text.substr(insert);
  return out;
}

// The copy of the old file kept only while it is being replaced.
inline std::filesystem::path BackupOf(const std::filesystem::path& path) {
  std::filesystem::path backup = path;
  backup += ".bak";
  return backup;
}

// Puts back the old file if a save was cut between its two renames. Before the file is read.
inline void RecoverToml(const std::filesystem::path& path) {
  std::error_code ec;
  if (!std::filesystem::exists(path, ec) && !ec && std::filesystem::exists(BackupOf(path), ec)) {
    std::filesystem::rename(BackupOf(path), path, ec);
  }
}

// Writes the settings into the file through a temporary file. A missing file is created. On any failure the file
// stays as it was and false comes back.
inline bool SaveToml(const std::filesystem::path& path,
                     const std::vector<std::pair<std::string, std::string>>& settings) {
  std::error_code ec;
  std::string text;
  const bool existed = std::filesystem::exists(path, ec);
  if (ec) {
    return false;
  }
  if (existed) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
      return false;
    }
    text.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    if (input.bad() || text.size() != std::filesystem::file_size(path, ec) || ec) {
      return false;
    }
  }
  for (const auto& [name, literal] : settings) {
    text = SetTomlValue(text, name, literal);
  }
  std::filesystem::path temporary = path;
  temporary += ".tmp";
  {
    std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
    output.write(text.data(), std::streamsize(text.size()));
    output.close();
    if (!output) {
      std::filesystem::remove(temporary, ec);
      return false;
    }
  }
  std::filesystem::rename(temporary, path, ec);
  if (!ec) {
    return true;
  }
  // Horizon does not rename over an existing file: move the old one away first.
  const std::filesystem::path backup = BackupOf(path);
  std::filesystem::remove(backup, ec);
  std::filesystem::rename(path, backup, ec);
  if (ec) {
    std::filesystem::remove(temporary, ec);
    return false;
  }
  std::filesystem::rename(temporary, path, ec);
  if (ec) {
    std::filesystem::rename(backup, path, ec);
    return false;
  }
  std::filesystem::remove(backup, ec);
  return true;
}

}  // namespace fh2::menu
