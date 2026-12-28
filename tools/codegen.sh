#!/bin/bash
# Runs the code generator on one edition tree, the two steps the build depends on and the ones that make it faster.
#
#   REXGLUE=out/host/rexglue tools/codegen.sh app
#   REXGLUE=out/host/rexglue tools/codegen.sh app_usa app_usa/enganchadas.txt app_usa/tabla.tsv
#
# The second and third arguments are for the trees made by tools/editions/crear_arbol.py: the list of hooked
# functions of that edition and the address table used to create it (see docs/editions.md).
# Set PYTHON if the Python launcher is neither "python3" nor "python" (on Windows it is usually "py").
set -e
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
APP=$RAIZ/${1:?usage: tools/codegen.sh <app folder> [hooked functions] [address table]}
REXGLUE=${REXGLUE:?set REXGLUE to the rexglue executable built from sdk/}
if [ -n "${PYTHON:-}" ]; then
  PY="$PYTHON"
elif command -v python3 >/dev/null 2>&1; then
  PY=python3
else
  PY=python
fi
cd "$APP"
echo "== codegen ($APP)"
if [ -f fh2_manifest.toml ]; then
  MANIFIESTO=fh2_manifest.toml
else
  MANIFIESTO=nfsmw_manifest.toml
fi
# The steps below change the generated files, so the generator always starts again (its stamps say "up to date").
rm -f generated/*/codegen.stamp generated/*/codegen.build.stamp
IMAGENES=$RAIZ/out/images
mkdir -p "$IMAGENES"
REXGLUE_DUMP_IMAGE=$IMAGENES "$REXGLUE" codegen "$MANIFIESTO" > codegen.log 2>&1 || { echo "codegen failed, see $APP/codegen.log"; exit 1; }
cd "$RAIZ"
echo "== direct calls"
if [ -n "${2:-}" ]; then
  "$PY" tools/llamadas_directas.py --gen "$APP/generated/default" --enganchadas "$RAIZ/$2"
else
  "$PY" tools/llamadas_directas.py --gen "$APP/generated/default"
fi
echo "== module names"
"$PY" tools/nomes_modulos.py "$APP/generated"
if [ "$1" = app ]; then
  # fh1-nx's steps over the finished code (each script explains its own). The order matters: the copies of
  # inline_leaves.py come last. The hooks they look for are app/src's, so the trees of other editions go without.
  echo "== faster forms"
  GEN=$APP/generated/default
  IMAGEN=$IMAGENES/image_82000000.bin
  XEX=$RAIZ/assets/game_root/default.xex
  "$PY" tools/vec_byteswap.py --gen "$GEN"
  "$PY" tools/pch_neon_shuffles.py "$GEN/fh2_pch.h"
  "$PY" tools/ro_constants.py --gen "$GEN" --image "$IMAGEN" --xex "$XEX"
  "$PY" tools/ro_constants_cfg.py --gen "$GEN" --image "$IMAGEN" --xex "$XEX"
  "$PY" tools/dead_ctx_defs.py --gen "$GEN" --image "$IMAGEN"
  "$PY" tools/vmx_float_macros.py --gen "$GEN"
  "$PY" tools/vsel_neon.py --gen "$GEN"
  "$PY" tools/inline_leaves.py --gen "$GEN"
fi
echo "== literal copies"
if [ ! -f "$RAIZ/tools/copia_literal.py" ]; then
  echo "[aviso] sin tools/copia_literal.py; omitiendo copias literales."
elif [ -n "${3:-}" ]; then
  "$PY" tools/copia_literal.py "$APP/generated/default" "$APP/src/copias_literales" --tabla "$RAIZ/$3"
else
  "$PY" tools/copia_literal.py "$APP/generated/default" "$APP/src/copias_literales"
fi
echo "done"
