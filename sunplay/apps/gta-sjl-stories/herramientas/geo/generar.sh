#!/bin/bash
# Mundo de San Juan de Lurigancho desde los datos abiertos: descarga (si falta), limpieza, ciudad y paginas.   generar.sh DATOS/
set -e; G=$(cd "$(dirname "$0")" && pwd); R=$(cd "$G/../../../../.." && pwd); T=$R/build/sjl; O=${1:-$T/datos}; mkdir -p "$T/geo" "$O"
[ -f "$T/geo/origen.json" ] || python3 "$G/descargar.py" "$T/geo"
nuevo() { [ ! -f "$1" ] || [ -n "$(find "${@:2}" -newer "$1" | head -1)" ]; }
nuevo "$T/base.pkl" "$G/base.py" "$G/comun.py" "$G/linea1.py" "$T/geo/origen.json" && python3 "$G/base.py" "$T/geo" "$T/base.pkl"
nuevo "$T/ciudad.pkl" "$G/ciudad.py" "$G/linea1.py" "$T/base.pkl" && python3 "$G/ciudad.py" "$T/base.pkl" "$T/ciudad.pkl"
nuevo "$O/mundo.bin" "$G/mundo.py" "$G/locales.py" "$G/lugares.py" "$T/ciudad.pkl" && python3 "$G/mundo.py" "$T/ciudad.pkl" "$O/mundo.bin" "$T/plano.png"
exit 0
