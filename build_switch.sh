#!/usr/bin/env bash
# Builds the Nintendo Switch homebrew (app/out/switch/fh2.nro) with devkitPro's devkitA64 and libnx.
#
#   JOBS=8 ./build_switch.sh
#
# Needs:
#   - the generated game code in app/generated (./build_pc.sh, or tools/codegen.sh with a host rexglue): a cross
#     build cannot run the code generator;
#   - devkitPro (DEVKITPRO, default /opt/devkitpro) with devkitA64, libnx, deko3d, switch-zlib and switch-libzstd
#     (dkp-pacman -S switch-dev switch-zlib switch-libzstd).
# JOBS limits the parallel compiles (default 4): GCC needs several GB per file of translated code.
set -euo pipefail

RAIZ=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITPRO
JOBS=${JOBS:-4}
BUILD_TYPE=${BUILD_TYPE:-Release}
SAIDA=${SAIDA:-$RAIZ/app/out/switch}

[ -x "$DEVKITPRO/devkitA64/bin/aarch64-none-elf-g++" ] || {
  echo "ERROR: devkitA64 not found in $DEVKITPRO (set DEVKITPRO)." >&2; exit 1; }
[ -f "$RAIZ/app/generated/default/sources.cmake" ] || {
  echo "ERROR: no generated code in app/generated; run ./build_pc.sh (or tools/codegen.sh app) first." >&2; exit 1; }
if [ ! -f "$RAIZ/sdk/thirdparty/CMakeLists.txt" ] || [ ! -d "$RAIZ/sdk/thirdparty/fmt" ]; then
  echo "[info] fetching the SDK's third-party sources..."
  python3 "$RAIZ/tools/fetch_thirdparty.py"
fi

cmake -S "$RAIZ/app" -B "$SAIDA" -G Ninja -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
  -DCMAKE_TOOLCHAIN_FILE="$RAIZ/tools/switch/switch-devkitA64.cmake" \
  -DDEVKITPRO="$DEVKITPRO" -DREXSDK_DIR="$RAIZ/sdk" -DFH2_DEKO3D=ON -DREXGLUE_SWITCH_NO_NVK=ON "$@"
cmake --build "$SAIDA" -j "$JOBS"

echo "[ok] $SAIDA/fh2.nro"
echo "     Copy it to sdmc:/switch/fh2/ with the extracted game in sdmc:/switch/fh2/game_root/, and start it"
echo "     with title takeover (hold R while opening a game)."
