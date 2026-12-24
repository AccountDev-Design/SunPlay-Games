#!/bin/bash
# Construye neon-requiem-VERSION.spg: modulo, recursos, portada e icono en un solo archivo.
#   apps/neon-requiem/construir.sh [SALIDA.spg] [--clave privada.pem]
# Recursos: Python 3 con numpy, scipy, pillow y shapely 2.1, y g++. Modulo: el compilador de ESP-IDF 5.5.
set -e; D=$(cd "$(dirname "$0")" && pwd); R=$(cd "$D/../../.." && pwd); B=$R/build/apps/neon-requiem; P=$B/paquete
V=$(python3 -c "import json;print(json.load(open('$D/manifest.json'))['version'])")
OUT=$R/build/neon-requiem-$V.spg; if [ -n "$1" ] && [[ $1 != --* ]]; then OUT=$(realpath -m "$1"); shift; fi
mkdir -p "$P"; "$D/herramientas/recursos.sh" "$B/datos"
cd "$R"
F="-DGP4_NEON -I$D -I$D/src -I$R/core/include -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-format-truncation"
# La carpeta de objetos lleva la huella de las opciones: make no se entera de que cambian, y mezclar objetos
# compilados con opciones distintas da un modulo que se cuelga
"$R/sunplay/sdk/compilar.sh" "$P/juego.spx" "$B/o$(echo "$F" | cksum | cut -d' ' -f1)" -pila 24576 -cflags "$F" \
  "$D/puerto.cpp" core/src/{gfx,gfx_raster,pack,hud,pose}.cpp "$D"/src/*.cpp
python3 "$D/herramientas/empaquetar.py" "$B/datos" "$P"
cp "$D/manifest.json" "$D/arte/icon.png" "$D/arte/cover.png" "$P"
python3 "$R/sunplay/tools/spg.py" crear "$P" "$OUT" "$@"
