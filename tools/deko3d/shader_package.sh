#!/bin/bash
# FH2's shaders for the deko3d renderer: containers -> XenosRecomp (Renut) -> SPIR-V -> GLSL -> package, library and
# DKSH cache. Input: the containers that tools/xenos/biblioteca.sh extracts. Everything it writes is made from the
# game: never commit it. The console needs deko3d_glsl.bin and shadercache_dksh.bin. fh2_shaders.nfsspv holds the
# original shaders and is only the reference for tools/tests/fh2_dk_library_test.sh: never share it.
#
#   TOOLS=<uam, SPIRV-Cross, dxc, XenosRecomp> FH1NX=<fh1-nx tools> CONTAINERS=<dir> OUT=<dir> shader_package.sh [stage...]
#
# Stages, in order: translate glsl package dksh. All of them without an argument.
set -u
: "${TOOLS:?}" "${FH1NX:?}" "${CONTAINERS:?}" "${OUT:?}"
JOBS=${JOBS:-10}
mkdir -p "$OUT/spirv" "$OUT/hlsl" "$OUT/logs" "$OUT/glsl_ae" "$OUT/sd"
cd "$OUT" || exit 1
export FH1NX_SPIRV_CROSS=$TOOLS/spirv-cross-build/spirv-cross FH1NX_UAM=$TOOLS/uam/uam
STAGES=${*:-translate glsl package dksh}

run() {  # run NAME SECONDS COMMAND...
  local name=$1 limit=$2 t0=$SECONDS rc
  shift 2
  timeout "$limit" nice "$@" > "logs/$name.log" 2>&1
  rc=$?
  echo "$name: rc $rc, $((SECONDS - t0)) s: $(tail -1 "logs/$name.log" | cut -c1-200)"
  return $rc
}

for stage in $STAGES; do
  case $stage in
    translate)
      # Not fatal: it returns an error when any shader fails, and the count below says how many came out.
      BANJO_DEKO3D_SPIRV_DIR=$OUT/spirv LD_LIBRARY_PATH=$TOOLS/dxc/lib run translate 3000 \
        "$TOOLS/xenosrecomp-build/XenosRecomp/XenosRecomp" "$CONTAINERS" "$OUT/shader_cache.cpp" \
        "$TOOLS/xenosrecomp-src/XenosRecomp/shader_common.h" "$OUT/hlsl"
      echo "containers $(find "$CONTAINERS" -name '*.bin' | wc -l), spirv $(find spirv -name '*.spv' | wc -l)"
      ;;
    glsl)
      run glsl 2400 python3 "$FH1NX/deko3d_shaders.py" --spirv "$OUT/spirv" --out "$OUT/out" --jobs "$JOBS" || exit 1
      # txq: a texture's size from the renderer. Without it dynamic resolution shrinks the pause menu's background into
      # a corner (its blur divides pixel coordinates by the size).
      run glsl_opt 2400 python3 -I "$FH1NX/deko3d_glsl_opt.py" --in out/glsl --out glsl_ae --passes alpha,txq,earlyz \
        --check --jobs "$JOBS" || exit 1
      ;;
    package)
      run package 900 python3 -I "$FH1NX/deko3d_shader_package.py" --glsl glsl_ae --cache shader_cache.cpp --out sd || exit 1
      PYTHONPATH=${XXHASH_SHIM:-} run library 600 python3 "$FH1NX/fh1_shader_library.py" --containers "$CONTAINERS" \
        --glsl glsl_ae --out sd/fh2_shaders.nfsspv || exit 1
      ;;
    dksh)
      list=()
      [ -s "${VARIANTS:-}" ] && list=(--list "$VARIANTS")
      run dksh 3000 "${PRECOMPILE:?}" sd/deko3d_glsl.bin sd/shadercache_dksh.bin --jobs "$JOBS" "${list[@]}" || exit 1
      ;;
    *) echo "unknown stage $stage"; exit 1 ;;
  esac
done
ls -la sd
