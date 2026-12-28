#!/bin/bash
# Builds and runs fh2_dk_library_test.cpp: tools/tests/fh2_dk_library_test.sh <the test's four arguments>
set -euo pipefail
R=$(cd "$(dirname "$0")/../.." && pwd)
B=$(mktemp -d)
trap 'rm -r "$B"' EXIT
M=$R/sdk/thirdparty/libmspack/libmspack/mspack
I=(-I "$R/app/deko3d" -I "$R/app/src/menu" -I "$R/sdk/include" -I "$R/sdk/thirdparty/xxHash" -I "$M"
   -I "$R/sdk/thirdparty/fmt/include" -I "$R/sdk/thirdparty/spdlog/include")
"${CC:-gcc}" -O2 -c "$M/lzxd.c" -I "$M" -o "$B/lzxd.o"
"${CC:-gcc}" -O2 -c "$M/system.c" -I "$M" -o "$B/system.o"
"${CXX:-g++}" -std=c++23 -O2 -Wall "${I[@]}" "$R/tools/tests/fh2_dk_library_test.cpp" \
  "$R/app/deko3d/fh2_dk_library_scan.cpp" "$R/app/src/menu/ui/hostui/fh1_archive.cpp" "$R/sdk/src/system/lzx.cpp" \
  "$R/sdk/src/core/math_gcc.cpp" "$B/lzxd.o" "$B/system.o" -o "$B/test"
"$B/test" "$@"
