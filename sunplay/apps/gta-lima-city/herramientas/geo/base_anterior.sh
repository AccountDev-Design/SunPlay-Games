#!/bin/bash
# Saca el paquete publicado de una version anterior y lo deja abierto en CARPETA/base_VERSION:   base_anterior.sh 3.0.0 CARPETA
# Lo busca por este orden: los trozos que haya en sunplay/bin, los mismos trozos en la historia del repositorio, y la version publicada en GitHub Releases.
set -e; V=$1; T=$(realpath "$2"); R=$(cd "$(dirname "$0")/../../../../.." && pwd); N=gta-lima-city-$V; B=$T/base_$V; cd "$R"
if [ -f "sunplay/bin/$N.spg.parte1" ]; then python3 sunplay/tools/partir.py juntar "$N" "$T" > /dev/null
elif C=$(git log --format=%H --diff-filter=AM -1 -- "sunplay/bin/$N.spg.parte1") && [ -n "$C" ]; then
  rm -f "$T/$N.spg"; for k in 1 2 3 4 5; do git cat-file -e "$C:sunplay/bin/$N.spg.parte$k" 2>/dev/null && git cat-file blob "$C:sunplay/bin/$N.spg.parte$k" >> "$T/$N.spg"; done
  [ "$(sha256sum < "$T/$N.spg" | cut -d' ' -f1)" = "$(git cat-file blob "$C:sunplay/bin/$N.spg.sha256" | cut -d' ' -f1)" ] || { echo "El paquete $V de la historia no cuadra con su SHA-256"; exit 1; }
else curl -fL -o "$T/$N.spg" "https://github.com/AccountDev-Design/SunPlay-Games/releases/download/$N/$N.spg"; fi
python3 sunplay/tools/spg.py extraer "$T/$N.spg" "$B" > /dev/null; rm -f "$T/$N.spg"; ls "$B/gp4/mundo.bin"
