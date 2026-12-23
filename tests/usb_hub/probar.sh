#!/bin/sh
# Compila y ejecuta la prueba del controlador de puertos en el PC.  probar.sh [ext_port.c alternativo]
set -e; cd "$(dirname "$0")"; U=../../firmware/components/usb; O=$(mktemp -d); S=$(realpath "${1:-$U/src/ext_port.c}")
cp "$S" "$O/ext_port.c"
gcc -std=gnu17 -g -O1 -fsanitize=address,undefined -fno-sanitize=alignment -Istubs -I$U/private_include -I$U/include -I"$O" prueba_puertos.c -o "$O/p"
ASAN_OPTIONS=detect_leaks=0 "$O/p"
