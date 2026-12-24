#!/bin/bash
# Lanza todas las pruebas a la vez, un proceso por grupo.   sim/probar.sh DATOS CARPETA_TEMPORAL [grupos...]
set -e; D=$(realpath "$1"); T=$(realpath -m "$2"); shift 2; cd "$(dirname "$0")"; B=${O:-$(realpath ../../../..)/build/neon${SAN:+_san}}
G=${*:-recursos guardado mandos armas botin percepcion precision destruccion vehiculos atasco escala identidad modos largo tienda mono usb sonido escena medicion huecos guerra conducta choques tacticas rutas atropellos pies ocultacion malherido}
mkdir -p "$T"; export D T B
echo $G | tr ' ' '\n' | xargs -P "$(nproc)" -I{} bash -c 'mkdir -p $T/{}; timeout ${TO:-600} $B/pruebas $D $T/{} {} > $T/{}.txt 2>&1 || echo "salida $?" >> $T/{}.txt'
for g in $G; do cat "$T/$g.txt"; done > "$T/todo.txt"
grep -E "FALLO|salida|ERROR|runtime error" "$T/todo.txt" || true
echo "$(grep -c '^  ok' "$T/todo.txt") correctas, $(grep -cE '^  FALLO|^salida' "$T/todo.txt" || true) con problemas; detalle en $T/todo.txt"
! grep -qE "^  FALLO|^salida" "$T/todo.txt"
