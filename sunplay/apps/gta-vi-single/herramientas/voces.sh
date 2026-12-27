#!/bin/bash
# Graba voces.bin en el PC: descarga los tres modelos libres, saca las frases del propio juego y las lee.
#   herramientas/voces.sh [CARPETA_DE_DATOS]
# Necesita g++, make, Python 3 con numpy y scipy, y `pip install "sherpa-onnx<2"` (la 2.x ya no trae el paso de letra a sonido).
# Solo graba las frases nuevas: las anteriores quedan en build/apps/gta-vi-single/voces.
set -e; D=$(cd "$(dirname "$0")/.." && pwd); R=$(cd "$D/../../.." && pwd); B=$R/build/apps/gta-vi-single; O=$(realpath -m "${1:-$B/datos}")
M=${MODELOS:-$B/modelos}; mkdir -p "$M" "$B/voces"
for m in vits-piper-es_MX-ald-medium vits-piper-es_MX-claude-high vits-piper-es_AR-daniela-high; do
  [ -d "$M/$m" ] || curl -fsSL "https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models/$m.tar.bz2" | tar -xj -C "$M"
done
make -s -C "$D/sim" "$R/build/sim_vi/volcar_guion"
"$R/build/sim_vi/volcar_guion" > "$B/guion.tsv"
python3 "$D/herramientas/voces.py" "$B/guion.tsv" "$O/voces.bin" "$M" "$B/voces"
