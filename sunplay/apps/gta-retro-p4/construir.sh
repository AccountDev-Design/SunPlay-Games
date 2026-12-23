#!/bin/bash
# Construye gta-retro-p4-VERSION.spg: modulo del juego, recursos, portada e icono en un solo archivo.
#   apps/gta-retro-p4/construir.sh [SALIDA.spg] [--clave privada.pem]
set -e; D=$(cd "$(dirname "$0")" && pwd); R=$(cd "$D/../../.." && pwd); B=$R/build/apps/gta-retro-p4
V=$(python3 -c "import json;print(json.load(open('$D/manifest.json'))['version'])")
OUT=$R/build/gta-retro-p4-$V.spg; if [ -n "$1" ] && [[ $1 != --* ]]; then OUT=$(realpath -m "$1"); shift; fi
mkdir -p "$B/paquete"; cd "$R"
SRC=$(ls game/*.cpp game/*/*.cpp | grep -vE 'posix_fs.cpp|input_hid.cpp|remote.cpp')
"$R/sunplay/sdk/compilar.sh" "$B/paquete/juego.spx" "$B/o" -pila 16384 -cflags "-I$R -I$R/core/include -DGP4_VERSION='\"$V\"' -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-format-truncation" \
  "$D/puerto.cpp" core/src/{gfx,gfx_raster,pack,hud,pose,props,vehicles,model,buildings,human}.cpp $SRC
python3 "$R/sunplay/tools/preparar_juego.py" "$OUT" --modulo "$B/paquete/juego.spx" "$@"
