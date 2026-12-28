// See fh2_dk_library.h.

#include "fh2_dk_library.h"

#include <chrono>
#include <fstream>
#include <span>
#include <string>
#include <system_error>
#include <vector>

#include <fmt/format.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/startup_tick.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xex_module.h>
#include <rex/system/xmemory.h>
#include <rex/ui/startup_stage.h>

#define XXH_INLINE_ALL
#include <xxhash.h>

#include "fh1_dk_shaders.h"
#include "fh2_dk_library_scan.h"

namespace fh2::dk {
namespace {

std::vector<uint64_t> g_wanted;  // the package's shaders, set by LibraryPath

std::filesystem::path FindPath() {
  const std::filesystem::path folder = rex::filesystem::GetExecutableFolder();
  fh1::deko::PaqueteGlsl package;
  std::string reason;
  if (!package.Cargar(folder / "deko3d_glsl.bin", reason)) {
    REXLOG_ERROR("[fh2-dk] GLSL package deko3d_glsl.bin: {}; nothing will be drawn", reason);
    return {};
  }
  for (const auto& entry : package.entradas()) g_wanted.push_back(entry.hash);
  return folder / "cache" /
         fmt::format("shaders_{:016X}.nfsspv", XXH3_64bits(g_wanted.data(), g_wanted.size() * sizeof(uint64_t)));
}

std::filesystem::path& Path() {
  static std::filesystem::path path = FindPath();
  return path;
}

// Decompresses an executable into guest memory, runs `use` on its image and frees it. None of its code runs.
template <typename Use>
bool WithImage(rex::system::KernelState* kernel_state, const std::filesystem::path& path, Use&& use) {
  const std::vector<uint8_t> xex = ReadFile(path);
  rex::StartupTick();
  rex::runtime::XexModule module(kernel_state->function_dispatcher(), kernel_state);
  const std::string name = path.filename().string();
  if (xex.empty() || !module.Load(name, name, xex.data(), xex.size())) {
    return false;
  }
  use(std::span<const uint8_t>(kernel_state->memory()->TranslateVirtual(module.base_address()), module.image_size()));
  rex::StartupTick();
  return module.Unload();
}

}  // namespace

const std::filesystem::path& LibraryPath() { return Path(); }

bool MakeLibrary(rex::system::KernelState* kernel_state, const std::filesystem::path& game_root) {
  if (Path().empty()) {
    return false;
  }
  rex::ui::SetStartupStage("Preparing the game's shaders (first start only)...");
  const auto start = std::chrono::steady_clock::now();
  LibraryScan scan(g_wanted);
  scan.ScanGameFolder(game_root, &rex::StartupTick);
  std::vector<std::string> errors = scan.errors();
  if (!WithImage(kernel_state, game_root / "default.xex", [&scan](std::span<const uint8_t> image) {
        scan.Scan(image);
        scan.ScanD3d(image);
      })) {
    errors.push_back("default.xex");
  }
  if (!WithImage(kernel_state, game_root / "XMediaFacade_default.xex",
                 [&scan](std::span<const uint8_t> image) { scan.Scan(image); })) {
    errors.push_back("XMediaFacade_default.xex");
  }
  for (const std::string& error : errors) {
    REXLOG_ERROR("[fh2-dk] shader library: cannot read {}", error);
  }
  REXLOG_INFO("[fh2-dk] shader library: {} of {} shaders found in the game's files in {} ms", scan.found(),
              scan.wanted(),
              std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
  if (scan.found() < scan.wanted()) {
    REXLOG_ERROR("[fh2-dk] shader library: {} shaders are missing, so parts of the picture will be missing. Copy the "
                 "game's files again",
                 scan.wanted() - scan.found());
    Path().replace_filename("shaders_incomplete.nfsspv");
  }

  const std::vector<uint8_t> data = scan.Pack();
  std::filesystem::path temporary = Path();
  temporary += ".new";
  std::error_code ec;
  std::filesystem::create_directories(Path().parent_path(), ec);
  std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
  file.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
  file.close();
  if (file) {
    std::filesystem::remove(Path(), ec);  // the console's rename does not replace a file
    std::filesystem::rename(temporary, Path(), ec);
  }
  if (!file || ec) {
    REXLOG_ERROR("[fh2-dk] shader library: cannot write {}", Path().string());
    return false;
  }
  return true;
}

}  // namespace fh2::dk
