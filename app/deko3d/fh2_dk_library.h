// The library of the game's own shaders, which the console makes from the player's files at the first start.

#pragma once

#include <filesystem>

namespace rex::system {
class KernelState;
}

namespace fh2::dk {

// Where the library is or will be: cache/shaders_<package>.nfsspv next to the NRO, one for each GLSL package. Empty,
// with a log line, without a usable deko3d_glsl.bin.
const std::filesystem::path& LibraryPath();

// Makes it. Call it before the game's executable is loaded: the executables are read at their own guest addresses. If
// some shaders are missing, LibraryPath() becomes a file that the next start does not take, so it tries again.
bool MakeLibrary(rex::system::KernelState* kernel_state, const std::filesystem::path& game_root);

}  // namespace fh2::dk
