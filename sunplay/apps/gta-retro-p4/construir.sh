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
python3 - "$R" "$B/paquete" <<'P'
# Los recursos salen del paquete del juego autonomo (datos/GTARETRO.PKG.xz), sin cambios
import lzma, os, sys, zlib
R, O = sys.argv[1:]
sys.path.insert(0, R + "/tools")
from paquete import MAXF, read_manifest
src, stamp = R + "/datos/GTARETRO.PKG.xz", O + "/../recursos.ok"
if os.path.exists(stamp) and os.path.getmtime(stamp) > os.path.getmtime(src): sys.exit()
os.makedirs(O + "/gp4", exist_ok=True)
with lzma.open(src) as f:
    head = f.read(16 + MAXF * 48)
    open(O + "/gp4/contenido.man", "wb").write(head)
    for name, size, crc in read_manifest(head):
        c, left = 0, size
        with open(f"{O}/gp4/{name}", "wb") as o:
            while left:
                b = f.read(min(left, 1 << 20)); o.write(b); c = zlib.crc32(b, c); left -= len(b)
        if c != crc: sys.exit(f"{name}: suma incorrecta")
open(stamp, "w").close()
P
cp "$D/manifest.json" "$D/arte/icon.png" "$D/arte/cover.png" "$B/paquete/"
python3 "$R/sunplay/tools/spg.py" crear "$B/paquete" "$OUT" "$@"
