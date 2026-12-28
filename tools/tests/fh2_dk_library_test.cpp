// Host test of the shader library that the console makes at the first start (app/deko3d/fh2_dk_library_scan.cpp). It
// needs the game's files, so it takes them as arguments, and compares the result with the PC tool's library:
//
//   fh2_dk_library_test <game_root> <image of default.xex> <image of XMediaFacade_default.xex> <reference .nfsspv>
//
// The images come from --xex_despejar_imagem. tools/tests/fh2_dk_library_test.sh builds and runs it.
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "fh2_dk_library_scan.h"

static std::vector<uint8_t> Read(const char* path) {
  std::vector<uint8_t> data = fh2::dk::ReadFile(path);
  assert(!data.empty());
  return data;
}

static uint64_t Little(const uint8_t* p, int bytes) {
  uint64_t value = 0;
  for (int i = bytes; i--;) value = value << 8 | p[i];
  return value;
}

int main(int argc, char** argv) {
  assert(argc == 5);
  const std::vector<uint8_t> reference = Read(argv[4]);
  std::vector<uint64_t> wanted;
  for (size_t at = 24; at < reference.size(); at += 16 + Little(&reference[at], 4)) {
    wanted.push_back(Little(&reference[at + 8], 8));
  }

  fh2::dk::LibraryScan scan(wanted);
  scan.ScanGameFolder(argv[1], [] {});
  std::printf("game files: %zu of %zu\n", scan.found(), scan.wanted());
  const std::vector<uint8_t> image = Read(argv[2]);
  scan.Scan(image);
  scan.ScanD3d(image);
  std::printf("and default.xex: %zu\n", scan.found());
  scan.Scan(Read(argv[3]));
  std::printf("and XMediaFacade: %zu\n", scan.found());
  for (const std::string& error : scan.errors()) std::printf("error: %s\n", error.c_str());
  assert(scan.errors().empty());
  assert(scan.Pack() == reference);

  // A folder without the game: errors, no crash, and nothing found.
  fh2::dk::LibraryScan empty(wanted);
  empty.ScanGameFolder("/nonexistent", [] {});
  assert(empty.errors().size() == 2 && empty.found() == 0 && fh2::dk::ReadFile("/nonexistent").empty());
  std::puts("the same bytes as the PC tool's library");
}
