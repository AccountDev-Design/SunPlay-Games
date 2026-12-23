#!/bin/bash
# Construye SunPlay OS y deja en sunplay/bin lo que hace falta para la placa. Necesita ESP-IDF 5.5 en marcha.
#   sunplay/tools/construir.sh [--clave privada.pem] [-DSUNPLAY_STORE_URL=https://...] [-DSUNPLAY_PUBLIC_KEY=...]
#
#   bin/sunplay-os.bin      el sistema: se graba desde un PC (tools/grabar.py --sunplay)
#   bin/gta-retro-p4.spx    codigo del juego; tools/preparar_juego.py le anade los recursos
set -e; D=$(cd "$(dirname "$0")/.." && pwd); R=$(cd "$D/.." && pwd); B=${SUNPLAY_BUILD:-$R/build/firmware_sunplay}
SIGN=(); if [ "$1" = --clave ]; then SIGN=(--clave "$(realpath "$2")"); shift 2; fi
python3 "$D/tools/dependencias.py"
mkdir -p "$B" "$D/bin"
(cd "$D/firmware" && idf.py -B "$B" -DSDKCONFIG="$B/sdkconfig" "$@" build)
(cd "$B" && python -m esptool --chip esp32p4 merge_bin -o "$D/bin/sunplay-os.bin" @flash_args)
"$D/apps/gta-retro-p4/construir.sh" "${SIGN[@]}"
cp "$R/build/apps/gta-retro-p4/paquete/juego.spx" "$D/bin/gta-retro-p4.spx"
ls -l "$D/bin"
