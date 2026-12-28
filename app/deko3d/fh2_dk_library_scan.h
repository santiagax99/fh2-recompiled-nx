// Collects the game's shader containers from the player's own files, for the library that the deko3d renderer needs.
//
// The GLSL package (deko3d_glsl.bin) names each shader by the XXH3-64 of its original container. The renderer also
// needs the container itself: its microcode, vertex elements and samplers. It is the game's data, so it is not
// distributed. The console collects it at the first start (fh2_dk_library.cpp).
//
// No SDK beyond the LZX code: tools/tests/fh2_dk_library_test.cpp runs it on the PC.

#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace fh2::dk {

// The whole file; empty if it cannot be read.
std::vector<uint8_t> ReadFile(const std::filesystem::path& path);

class LibraryScan {
 public:
  // `wanted`: the container hashes of the GLSL package, in ascending order.
  explicit LibraryScan(std::vector<uint64_t> wanted) : wanted_(std::move(wanted)) {}

  // Takes the wanted containers out of a file or of an executable's image.
  void Scan(std::span<const uint8_t> data);
  // Direct3D's own shaders in the image of default.xex. They are microcode without a container.
  void ScanD3d(std::span<const uint8_t> image);
  // The .fxobj files under media/shaders, and those in the zips under media/tracks. `tick` runs after each file.
  // An unreadable file is added to errors().
  void ScanGameFolder(const std::filesystem::path& game_root, void (*tick)());

  size_t found() const { return containers_.size(); }
  size_t wanted() const { return wanted_.size(); }
  const std::vector<std::string>& errors() const { return errors_; }

  // The library file: NFSSPV version 2 (containers only), as tools/deko3d/shader_package.sh writes it.
  std::vector<uint8_t> Pack() const;

 private:
  void Add(std::span<const uint8_t> container);
  void AddMicrocode(std::vector<uint32_t> microcode, bool vertex);

  std::vector<uint64_t> wanted_;
  std::map<uint64_t, std::vector<uint8_t>> containers_;
  std::vector<std::string> errors_;
};

}  // namespace fh2::dk
