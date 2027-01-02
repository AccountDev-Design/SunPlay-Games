#!/bin/bash
# Graba todas las voces en el PC: descarga los modelos libres, saca las frases de la historia del propio juego y las lee; luego, las de la calle.
#   herramientas/voces.sh [CARPETA_DE_DATOS]
# Necesita g++, make, Python 3 con numpy y scipy, y `pip install "sherpa-onnx<2"`. Solo graba lo nuevo: lo anterior queda en build/lima/voces.
set -e; D=$(cd "$(dirname "$0")/.." && pwd); R=$(cd "$D/../../.." && pwd); B=$R/build/lima; O=$(realpath -m "${1:-$B/datos}")
M=${MODELOS:-$B/modelos}; mkdir -p "$M" "$B/voces" "$O"; U=https://github.com/k2-fsa/sherpa-onnx/releases/download
for m in tts-models/sherpa-onnx-supertonic-tts-int8-2026-03-06 tts-models/kokoro-multi-lang-v1_0 tts-models/vits-piper-es_MX-ald-medium asr-models/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8; do
  [ -d "$M/${m#*/}" ] || curl -fsSL "$U/$m.tar.bz2" | tar -xj -C "$M"
done
make -s -C "$D/sim" "$R/build/sim_lima/volcar_guion"
"$R/build/sim_lima/volcar_guion" "$(dirname "$O")" > "$B/guion.tsv"   # con el mapa: la megafonia dice los nombres que trae
python3 "$D/herramientas/voces.py" historia "$B/guion.tsv" "$O/voces.bin" "$M" "$B/voces"
python3 "$D/herramientas/voces.py" calle "$O" "$M" "$B/voces"
