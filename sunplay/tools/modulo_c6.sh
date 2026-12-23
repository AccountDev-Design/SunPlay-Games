#!/bin/bash
# Construye el firmware del ESP32-C6 (ESP-Hosted 2.13.1, sin cambios) y lo deja en sunplay/bin.
# Solo hace falta si el Wi-Fi falla con el que trae la placa: docs/CONECTIVIDAD_C6.md. Necesita ESP-IDF 5.5.
set -e; D=$(cd "$(dirname "$0")/.." && pwd); W=${1:-$D/../build/c6}; V=2.13.1
mkdir -p "$W"; W=$(cd "$W" && pwd)
[ -d "$W/src/slave" ] || python3 - "$D/tools" "$W/src" <<'P'
import pathlib, sys
sys.path.insert(0, sys.argv[1])
import dependencias as d
out = pathlib.Path(sys.argv[2])
d.fetch(d.LIBS["esp_hosted"][0], d.C6, out)
url, keep, want = d.LIBS["esp_hosted/common/protobuf-c"]
d.fetch(url, keep, out / "common/protobuf-c")
P
cd "$W/src/slave" && idf.py -B "$W/b" -DSDKCONFIG="$W/sdkconfig" -DIDF_TARGET=esp32c6 build
(cd "$W/b" && python -m esptool --chip esp32c6 merge_bin -o "$D/bin/esp32-c6-$V.bin" @flash_args)
