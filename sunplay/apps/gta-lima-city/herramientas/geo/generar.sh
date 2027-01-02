#!/bin/bash
# El mundo de GTA LIMA CITY desde los datos abiertos, territorio a territorio (territorios.py):   generar.sh [DATOS/]
#
#   descargar -> base -> ciudad -> vestir      de cada territorio, en build/lima/<territorio>/
#   mundo                                      los junta y escribe DATOS/mundo.bin
#   cobertura                                  el registro de cada distrito, en docs/data
#
# Lo ya publicado no se rehace: las paginas de los diez primeros distritos salen de la 3.0.0, byte a byte. Lo que se calcula de esos tres territorios sirve para coser el de
# al lado. Solo se repite lo que haya cambiado. Baja unos 900 MB la primera vez; el calculo entero son unos veinticinco minutos.
set -e; G=$(cd "$(dirname "$0")" && pwd); R=$(cd "$G/../../../../.." && pwd); T=$R/build/lima; O=${1:-$T/datos}; mkdir -p "$O"
VERSION=2026-12-16.0                               # de Overture Maps: fija, para que salga siempre la misma ciudad
nuevo() { [ ! -f "$1" ] || [ -n "$(find "${@:2}" -newer "$1" | head -1)" ]; }
territorio() { # nombre vecinos...
  local t=$1 D=$T/$1 v=() w=(); shift; mkdir -p "$D/geo"; export TERRITORIO=$t
  for q in "$@"; do v+=("$T/$q/ciudad.pkl"); done
  [ -f "$D/geo/origen.json" ] || python3 "$G/descargar.py" "$D/geo" $VERSION
  if nuevo "$D/base.pkl" "$G/base.py" "$G/comun.py" "$G/territorios.py" "$G/linea1.py" "$D/geo/origen.json" "${v[@]}"; then python3 "$G/base.py" "$D/geo" "$D/base.pkl" "${v[@]}"; fi
  if nuevo "$D/ciudad.pkl" "$G/ciudad.py" "$G/puentes.py" "$G/linea1.py" "$G/estaciones.py" "$G/linea1_sur.py" "$G/estaciones_sur.py" "$D/base.pkl"; then python3 "$G/ciudad.py" "$D/base.pkl" "$D/ciudad.pkl" "${v[@]}"; fi
  if nuevo "$D/vestida.pkl" "$G/vestir.py" "$G/locales.py" "$G/lugares.py" "$D/ciudad.pkl"; then python3 "$G/vestir.py" "$D/ciudad.pkl" "$D/vestida.pkl" "$R/docs/data"; fi
}
territorio sjl
territorio este sjl
territorio centro sjl este
territorio sur sjl este centro
B=$T/base_3.0.0; [ -f "$B/gp4/mundo.bin" ] || "$G/base_anterior.sh" 3.0.0 "$T"
export TERRITORIO=sur
V=("$T/sjl/vestida.pkl" "$T/este/vestida.pkl" "$T/centro/vestida.pkl" "$T/sur/vestida.pkl")
if nuevo "$O/mundo.bin" "$G/mundo.py" "$G/correr.py" "${V[@]}"; then
  python3 "$G/mundo.py" "$O/mundo.bin.nuevo" "${V[@]}" --base "$B/gp4/mundo.bin" --mapa "$T/plano.png" && mv "$O/mundo.bin.nuevo" "$O/mundo.bin"
fi
python3 "$G/cobertura.py" "$T" "$R/docs"            # el registro de cada distrito, en docs/data
