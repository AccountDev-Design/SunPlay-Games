#!/bin/bash
# El mundo de GTA LIMA CITY desde los datos abiertos, territorio a territorio (territorios.py):   generar.sh [DATOS/]
#
#   descargar -> base -> ciudad -> vestir      de cada territorio, en build/lima/<territorio>/
#   mundo                                      los junta y escribe DATOS/mundo.bin
#   cobertura                                  el registro de cada distrito, en docs/data
#
# San Juan de Lurigancho no se rehace: sus paginas salen del paquete publicado (sunplay/bin/gta-sjl-stories-1.1.0.spg), byte a byte. Lo que se calcula de el sirve
# para coser el territorio de al lado. Solo se repite lo que haya cambiado. Baja unos 400 MB la primera vez; el calculo entero son unos diez minutos.
set -e; G=$(cd "$(dirname "$0")" && pwd); R=$(cd "$G/../../../../.." && pwd); T=$R/build/lima; O=${1:-$T/datos}; mkdir -p "$O"
VERSION=2026-12-16.0                               # de Overture Maps: fija, para que salga siempre la misma ciudad
nuevo() { [ ! -f "$1" ] || [ -n "$(find "${@:2}" -newer "$1" | head -1)" ]; }
territorio() { # nombre vecinos...
  local t=$1 D=$T/$1 v=() w=(); shift; mkdir -p "$D/geo"; export TERRITORIO=$t
  for q in "$@"; do v+=("$T/$q/ciudad.pkl"); done
  [ -f "$D/geo/origen.json" ] || python3 "$G/descargar.py" "$D/geo" $VERSION
  if nuevo "$D/base.pkl" "$G/base.py" "$G/comun.py" "$G/territorios.py" "$G/linea1.py" "$D/geo/origen.json" "${v[@]}"; then python3 "$G/base.py" "$D/geo" "$D/base.pkl" "${v[@]}"; fi
  if nuevo "$D/ciudad.pkl" "$G/ciudad.py" "$G/puentes.py" "$G/linea1.py" "$D/base.pkl"; then python3 "$G/ciudad.py" "$D/base.pkl" "$D/ciudad.pkl" "${v[@]}"; fi
  if nuevo "$D/vestida.pkl" "$G/vestir.py" "$G/locales.py" "$G/lugares.py" "$D/ciudad.pkl"; then python3 "$G/vestir.py" "$D/ciudad.pkl" "$D/vestida.pkl" "$R/docs/data"; fi
}
territorio sjl
territorio este sjl
P=$T/publicado; [ -f "$P/gp4/mundo.bin" ] || python3 "$R/sunplay/tools/spg.py" extraer "$R/sunplay/bin/gta-sjl-stories-1.1.0.spg" "$P" > /dev/null
export TERRITORIO=este
if nuevo "$O/mundo.bin" "$G/mundo.py" "$T/sjl/vestida.pkl" "$T/este/vestida.pkl"; then
  python3 "$G/mundo.py" "$O/mundo.bin.nuevo" "$T/sjl/vestida.pkl" "$T/este/vestida.pkl" --base "$P/gp4/mundo.bin" --mapa "$T/plano.png" && mv "$O/mundo.bin.nuevo" "$O/mundo.bin"
fi
python3 "$G/cobertura.py" "$T" "$R/docs"            # el registro de cada distrito, en docs/data
exit 0
