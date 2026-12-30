#!/bin/bash
# Construye gta-vi-single-edition-VERSION.spg: modulo, recursos, voces, portada e icono en un solo archivo.
#   apps/gta-vi-single/construir.sh [SALIDA.spg] [--clave privada.pem]
#   apps/gta-vi-single/construir.sh --modulo      solo compila el modulo
# Recursos: Python 3 con numpy, scipy, pillow y shapely 2.1, y g++. Modulo: el compilador de ESP-IDF 5.5 (en el PATH, en /opt/esp o en CROSS).
# Voces: si no estan grabadas, se toman del paquete de sunplay/bin; para grabarlas otra vez, herramientas/voces.sh (la historia) y
# herramientas/voces2.sh (la calle: lee herramientas/guion y solo graba lo nuevo).
set -e; D=$(cd "$(dirname "$0")" && pwd); R=$(cd "$D/../../.." && pwd); B=$R/build/apps/gta-vi-single; P=$B/paquete; O=$B/datos
V=$(python3 -c "import json;print(json.load(open('$D/manifest.json'))['version'])")
SOLO=; if [ "$1" = --modulo ]; then SOLO=1; shift; fi
OUT=$R/build/gta-vi-single-edition-$V.spg; if [ -n "$1" ] && [[ $1 != --* ]]; then OUT=$(realpath -m "$1"); shift; fi
mkdir -p "$P/gp4" "$O"; cd "$R"; S=${D#"$R/"}
lista() { printf 'R := .\nA := %s\ninclude %s/fuentes.mk\nx: ; @echo $(%s)\n' "$S" "$S" "$1" | make -s -f - x; }
F="$(lista OPC) -DGP4_VERSION='\"$V\"' -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-format-truncation"
# La carpeta de objetos lleva la huella de las opciones: make no se entera de que cambian
"$R/sunplay/sdk/compilar.sh" "$P/juego.spx" "$B/o$(echo "$F" | cksum | cut -d' ' -f1)" -pila 16384 -cflags "$F" "$S/puerto.cpp" $(lista GAME) $(lista CORE) $(lista MUNDO) core/src/{vehicles,props,model}.cpp
# El segmento interno tiene que salir de una pieza en la placa. La 1.6.0 abria con 57696 bytes; la 1.7.0, con 69968, ya no. Si se pasa: GP4_HOT solo para
# lo que se lleva tiempo, y las tablas de poco uso con GP4_FRIO
python3 - "$P/juego.spx" 57696 <<'Y'
import struct, sys
n, tope = struct.unpack_from("<IHHHHII4I4I", open(sys.argv[1], "rb").read(64))[13], int(sys.argv[2])
if n > tope: sys.exit(f"memoria interna del modulo: {n} bytes, y el tope son {tope}. En la placa no abriria")
Y
[ -n "$SOLO" ] && exit 0
make -s -C "$D/herramientas" O="$O"
if [ ! -f "$O/voces.bin" ] || ! ls "$O"/voces_?.voz > /dev/null 2>&1; then
  python3 "$R/sunplay/tools/spg.py" extraer "$(ls -v "$R"/sunplay/bin/gta-vi-single-edition-*.spg | tail -1)" "$B/anterior" > /dev/null
  for f in "$B/anterior/gp4"/voces*; do [ -f "$O/$(basename "$f")" ] || cp "$f" "$O"; done
fi
# Figuras de la multitud: se dibujan con el propio motor a partir de los modelos
if [ ! -f "$O/figuras.bin" ] || [ "$O/comun.gp4" -nt "$O/figuras.bin" ] || [ "$O/coches.bin" -nt "$O/figuras.bin" ]; then
  make -s -C "$D/sim" "$R/build/sim_vi/figurar"; T=$(mktemp -d); ln -s "$O" "$T/gp4"; "$R/build/sim_vi/figurar" "$T" "$O/figuras.bin"; rm -rf "$T"
fi
rm -f "$P"/gp4/voces_*.voz
for f in audio.gp4 coches.bin comun.gp4 figuras.bin interfaz.bin interiores.bin mundo.bin voces.bin $(cd "$O" && ls voces_?.voz); do cp -u "$O/$f" "$P/gp4/$f"; done
cp "$D/manifest.json" "$D/arte/icon.png" "$D/arte/cover.png" "$P"
python3 "$R/sunplay/tools/spg.py" crear "$P" "$OUT" "$@"
ls -l "$OUT"
