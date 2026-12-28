// See fh2_dk_library_scan.h.

#include "fh2_dk_library_scan.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <optional>
#include <system_error>

#define XXH_INLINE_ALL
#include <xxhash.h>

#include "ui/hostui/fh1_archive.h"

namespace fh2::dk {
namespace {

constexpr size_t kHeader = 36;
constexpr uint32_t kPixelContainer = 0x102A1100, kVertexContainer = 0x102A1101;

uint32_t ReadBe(const uint8_t* p) {
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}

std::vector<uint32_t> Words(std::span<const uint8_t> data) {
  std::vector<uint32_t> words(data.size() / 4);
  for (size_t i = 0; i < words.size(); ++i) words[i] = ReadBe(data.data() + i * 4);
  return words;
}

// The vertex fetch instructions, from the exec clauses of the control flow.
std::vector<uint32_t> VertexFetches(const std::vector<uint32_t>& words) {
  std::vector<uint32_t> fetches;
  size_t first = SIZE_MAX;
  for (size_t i = 0; i + 2 < words.size() && (first == SIZE_MAX || i < first * 3); i += 3) {
    const uint64_t a = words[i], c = words[i + 1], d = words[i + 2];
    for (const uint64_t cf : {a | (c & 0xFFFF) << 32, c >> 16 | d << 16}) {
      const uint32_t opcode = (cf >> 44) & 0xF;
      if (opcode < 1 || opcode > 6) continue;
      const uint32_t address = cf & 0xFFF, count = (cf >> 12) & 0x7, sequence = (cf >> 16) & 0xFFF;
      first = std::min<size_t>(first, address);
      for (uint32_t k = 0; k < count; ++k) {
        const size_t at = size_t(address + k) * 3;
        if (((sequence >> (2 * k)) & 1) && at < words.size() && (words[at] & 0x1F) == 0) {
          fetches.push_back(address + k);
        }
      }
    }
  }
  std::sort(fetches.begin(), fetches.end());
  fetches.erase(std::unique(fetches.begin(), fetches.end()), fetches.end());
  return fetches;
}

std::string Lowercase(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return text;
}

// The files under `folder` with that extension.
std::vector<std::filesystem::path> Files(const std::filesystem::path& folder, const char* extension,
                                         std::vector<std::string>& errors) {
  std::vector<std::filesystem::path> files;
  std::error_code ec;
  for (std::filesystem::recursive_directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    if (it->is_regular_file(ec) && Lowercase(it->path().extension().string()) == extension) {
      files.push_back(it->path());
    }
  }
  if (ec || files.empty()) errors.push_back(folder.string());
  return files;
}

}  // namespace

std::vector<uint8_t> ReadFile(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  const std::streamoff size = file ? std::streamoff(file.tellg()) : 0;
  std::vector<uint8_t> data(size > 0 ? size_t(size) : 0);
  file.seekg(0);
  if (!file.read(reinterpret_cast<char*>(data.data()), std::streamsize(data.size()))) data.clear();
  return data;
}

void LibraryScan::Add(std::span<const uint8_t> container) {
  const uint64_t hash = XXH3_64bits(container.data(), container.size());
  if (std::binary_search(wanted_.begin(), wanted_.end(), hash)) {
    containers_.try_emplace(hash, container.begin(), container.end());
  }
}

void LibraryScan::Scan(std::span<const uint8_t> data) {
  for (size_t i = 0; i + kHeader <= data.size();) {
    const uint8_t* p = data.data() + i;
    if (p[0] != 0x10 || p[1] != 0x2A || p[2] != 0x11 || p[3] > 1) {
      i += 4;
      continue;
    }
    const uint64_t virtual_size = ReadBe(p + 4), physical_size = ReadBe(p + 8);
    const uint64_t size = virtual_size + physical_size;
    // The renderer takes containers up to 64 KB (kMaxOriginal). FH2's largest has 4656 bytes.
    if (virtual_size < kHeader || !physical_size || size % 4 || size > 64 * 1024 || size > data.size() - i) {
      i += 4;
      continue;
    }
    Add({p, size_t(size)});
    /*
     * One shader of the package is a tree's vertex shader as Direct3D changes it: for a pass that reads no colours it
     * sets the vertex formats and empties three exports. The ring loads that form, so the package was made with it.
     */
    if (p[3] == 1 && physical_size == 54 * 4) {
      std::vector<uint32_t> words = Words({p + virtual_size, size_t(physical_size)});
      words[9] = 0x1DF81000, words[10] = 0x00393E88, words[11] = 4;
      words[13] = 0x40190FC1, words[14] = 0x304;
      for (size_t k = 39; k < 48; k += 3) words[k] = 0xC8000000, words[k + 1] = 0, words[k + 2] = 0x02000000;
      AddMicrocode(std::move(words), true);
    }
    i += size_t(size);
  }
}

// The same container that tools/xenos/d3d_internos.py makes for microcode without one.
void LibraryScan::AddMicrocode(std::vector<uint32_t> microcode, bool vertex) {
  const uint32_t bytes = uint32_t(microcode.size() * 4);
  std::vector<uint32_t> w = {vertex ? kVertexContainer : kPixelContainer, 0, bytes, 0, 0, 0, uint32_t(kHeader), 0, 0};
  // The shader part: a pixel shader has no register for the pixel's position (4), and four interpolators.
  w.insert(w.end(), {0, bytes, 0, vertex ? 0u : 4u, 0, 4u << 5, 0});
  if (vertex) {
    const std::vector<uint32_t> fetches = VertexFetches(microcode);
    w.insert(w.end(), {uint32_t(fetches.size()), 0});
    // POSITION0, then TEXCOORD0 and up.
    for (uint32_t n = 0; n < fetches.size(); ++n) {
      w.push_back(n ? fetches[n] | 5u << 12 | (n - 1) << 16 : fetches[n]);
    }
  } else {
    w.push_back(1);  // it writes COLOR0
  }
  for (uint32_t i = 0; i < 4; ++i) w.push_back(i << 8 | 5u << 4 | i);
  w[1] = uint32_t(w.size() * 4);
  w.insert(w.end(), microcode.begin(), microcode.end());
  std::vector<uint8_t> container;
  container.reserve(w.size() * 4);
  for (const uint32_t v : w) {
    container.insert(container.end(), {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)});
  }
  Add(container);
}

void LibraryScan::ScanD3d(std::span<const uint8_t> image) {
  struct Microcode {
    uint32_t offset, words;
    bool vertex;
  };
  // default.xex is always the same one: the program is its translated code.
  for (const Microcode& m : {Microcode{0xD36F8, 24, true}, {0xD3758, 9, false}, {0xD39F0, 27, true},
                             {0xD3E20, 15, true}}) {
    if (m.offset + m.words * 4 <= image.size()) {
      AddMicrocode(Words(image.subspan(m.offset, m.words * 4)), m.vertex);
    }
  }
}

void LibraryScan::ScanGameFolder(const std::filesystem::path& game_root, void (*tick)()) {
  for (const auto& path : Files(game_root / "media" / "shaders", ".fxobj", errors_)) {
    const std::vector<uint8_t> data = ReadFile(path);
    if (data.empty()) errors_.push_back(path.string());
    Scan(data);
    tick();
  }
  for (const auto& path : Files(game_root / "media" / "tracks", ".zip", errors_)) {
    const auto archive = pinyon_shift::hostui::Fh1Archive::Open(path);
    if (!archive) {
      errors_.push_back(path.string());
      continue;
    }
    for (const std::string& name : archive->names()) {
      if (!Lowercase(name).ends_with(".fxobj")) continue;
      if (const auto data = archive->Read(name)) {
        Scan(*data);
      } else {
        errors_.push_back(path.string() + ": " + name);
      }
      tick();
    }
  }
}

std::vector<uint8_t> LibraryScan::Pack() const {
  std::vector<uint8_t> file;
  const auto put = [&file](uint64_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) file.push_back(uint8_t(value >> (i * 8)));
  };
  for (const char c : {'N', 'F', 'S', 'S', 'P', 'V', '\0', '\0'}) file.push_back(uint8_t(c));
  put(2, 4);
  put(containers_.size(), 4);
  put(0, 8);  // the hash of the rest, below
  for (const auto& [hash, container] : containers_) {
    put(container.size(), 4);
    put(0, 4);  // no SPIR-V
    put(hash, 8);
    file.insert(file.end(), container.begin(), container.end());
  }
  const uint64_t hash = XXH3_64bits(file.data() + 24, file.size() - 24);
  for (int i = 0; i < 8; ++i) file[size_t(16 + i)] = uint8_t(hash >> (i * 8));
  return file;
}

}  // namespace fh2::dk
