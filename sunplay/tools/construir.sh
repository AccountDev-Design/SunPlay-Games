#!/bin/bash
# Construye SunPlay OS y deja en sunplay/bin lo que hace falta para la placa. Necesita ESP-IDF 5.5 en marcha.
#   sunplay/tools/construir.sh [--clave privada.pem] [-DSUNPLAY_STORE_URL=https://...] [-DSUNPLAY_PUBLIC_KEY=...]
#
#   bin/sunplay-os.bin           todo lo que se graba por cable (tools/grabar.py --sunplay)
#   bin/sunplay-os-VERSION.spg   lo mismo como actualizacion, desde una unidad o la tienda
#   bin/gta-retro-p4.spx         codigo del juego; tools/preparar_juego.py le anade los recursos
set -e; D=$(cd "$(dirname "$0")/.." && pwd); R=$(cd "$D/.." && pwd); B=${SUNPLAY_BUILD:-$R/build/firmware_sunplay}
SIGN=(); if [ "$1" = --clave ]; then SIGN=(--clave "$(realpath "$2")"); shift 2; fi
V=$(sed -n 's/^const char kOsVersion.*"\([0-9.]*\)";.*/\1/p' "$D/os/package/spg.cpp"); [ -n "$V" ] || { echo "no encuentro la version"; exit 1; }
python3 "$D/tools/dependencias.py"
mkdir -p "$B/act" "$D/bin"
(cd "$D/firmware" && idf.py -B "$B" -DSDKCONFIG="$B/sdkconfig" "$@" build)
(cd "$B" && python -m esptool --chip esp32p4 merge_bin -o "$D/bin/sunplay-os.bin" @flash_args)
cp "$B/sunplay_os.bin" "$B/act/"
cat > "$B/act/manifest.json" <<J
{"format": 1, "type": "system", "id": "sunplay-os", "name": "SunPlay OS", "version": "$V", "developer": "SunPlay", "description": "Sistema de la consola SunPlay.", "arch": "esp32p4", "firmware": "sunplay_os.bin"}
J
python3 "$D/tools/spg.py" crear "$B/act" "$D/bin/sunplay-os-$V.spg" "${SIGN[@]}"
"$D/apps/gta-retro-p4/construir.sh" "${SIGN[@]}"
cp "$R/build/apps/gta-retro-p4/paquete/juego.spx" "$D/bin/gta-retro-p4.spx"
ls -l "$D/bin"
