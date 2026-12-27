#!/bin/bash
# Construye lumbre-VERSION.spg: modulo, valle, voces, musica, guiones, portada e icono en un solo archivo.
#   apps/lumbre/construir.sh [SALIDA.spg] [--clave privada.pem]
# Recursos: g++, zlib, Python 3 con numpy y scipy, y pico2wave (libttspico-utils) para las voces. Modulo: ESP-IDF 5.5.
set -e; D=$(cd "$(dirname "$0")" && pwd); R=$(cd "$D/../../.." && pwd); B=$R/build/apps/lumbre; P=$B/paquete
V=$(python3 -c "import json;print(json.load(open('$D/manifest.json'))['version'])")
OUT=$R/build/lumbre-$V.spg; if [ -n "$1" ] && [[ $1 != --* ]]; then OUT=$(realpath -m "$1"); shift; fi
mkdir -p "$P"; make -s -C "$D/herramientas" -j"$(nproc)" O="$B/datos"
cd "$R"
F="-DGP4_NEON -DGP4_LUZ -I$D -I$D/src -I$R/core/include -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-format-truncation"
# La carpeta de objetos lleva la huella de las opciones: mezclar objetos de opciones distintas da un modulo que se cuelga
"$R/sunplay/sdk/compilar.sh" "$P/juego.spx" "$B/o$(echo "$F" | cksum | cut -d' ' -f1)" -pila 16384 -cflags "$F" \
  "$D/puerto.cpp" core/src/{gfx,gfx_raster,pack,hud,pose}.cpp "$D"/src/*.cpp
python3 "$D/herramientas/empaquetar.py" "$B/datos" "$P"
cp "$D/manifest.json" "$D/arte/icon.png" "$D/arte/cover.png" "$P"
python3 "$R/sunplay/tools/spg.py" crear "$P" "$OUT" "$@"
