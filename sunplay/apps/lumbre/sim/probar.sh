#!/bin/bash
# Lanza todas las pruebas a la vez, un proceso por grupo.   sim/probar.sh DATOS CARPETA_TEMPORAL [grupos...]     (SAN=1 o TSAN=1: con sanitizadores)
set -e; D=$(realpath "$1"); T=$(realpath -m "$2"); shift 2; cd "$(dirname "$0")"; B=${O:-$(realpath ../../../..)/build/lumbre${SAN:+_san}${TSAN:+_tsan}}
G=${*:-hilos campana largo vista3 vista1 vista2 vista4 vista5 vista6 saltar puntos dibujo valle sonido guardado mandos recursos pies movimiento vecinos entes unidad}
export ASAN_OPTIONS=detect_leaks=0   # la memoria del motor no se suelta: al cerrar, la recoge el sistema
mkdir -p "$T"; export T B; cp -n "$D/comun.lbz" "$T/" 2>/dev/null || true; export D
echo $G | tr ' ' '\n' | xargs -P "$(nproc)" -I{} bash -c 'P=$(mktemp -d $T/{}.XXXX); timeout ${TO:-600} $B/pruebas $D $P {} > $T/{}.txt 2>&1 || echo "salida $?" >> $T/{}.txt'
for g in $G; do cat "$T/$g.txt"; done > "$T/todo.txt"
grep -E "FALLO|salida|ERROR|WARNING: Thread|runtime error" "$T/todo.txt" || true
echo "$(grep -c '^  ok' "$T/todo.txt") correctas, $(grep -cE '^  FALLO|^salida' "$T/todo.txt" || true) con problemas; detalle en $T/todo.txt"
! grep -qE "^  FALLO|^salida" "$T/todo.txt"
