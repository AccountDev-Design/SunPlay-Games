#!/bin/bash
# Graba las voces de la calle (gp4/voces_N.voz) a partir de herramientas/guion. Solo graba lo nuevo.
#   herramientas/voces2.sh [CARPETA_DE_DATOS] [BANCO...]
# Necesita gcc, Python 3 con numpy y scipy, y `pip install "sherpa-onnx<2"`. Descarga los modelos: Supertonic 2 (codigo MIT, modelo OpenRAIL-M) y Kokoro 1.0
# (Apache 2.0) para hablar, y Parakeet TDT 0.6B v3 (CC BY 4.0) para comprobar que cada toma se entiende; este ultimo no se distribuye.
set -e; D=$(cd "$(dirname "$0")/.." && pwd); R=$(cd "$D/../../.." && pwd); B=$R/build/apps/gta-vi-single; O=$(realpath -m "${1:-$B/datos}"); shift || true
M=${MODELOS:-$B/modelos}; mkdir -p "$M" "$B/voces2"; U=https://github.com/k2-fsa/sherpa-onnx/releases/download
for m in tts-models/sherpa-onnx-supertonic-tts-int8-2026-03-06 tts-models/kokoro-multi-lang-v1_0 asr-models/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8; do
  [ -d "$M/${m#*/}" ] || curl -fsSL "$U/$m.tar.bz2" | tar -xj -C "$M"
done
python3 "$D/herramientas/voces2.py" "$D/herramientas/guion" "$O" "$M" "$B/voces2" "$@"
