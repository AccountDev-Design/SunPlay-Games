#!/bin/bash
# Descarga, en la version exacta que se comparo, los tres motores evaluados.
# Uso: get_engines.sh DIR   (despues: tools/build_compare.sh qemu DIR DIR_SALIDA)
set -e; mkdir -p "$1"; cd "$1"
get() { [ -d "$2" ] || git clone -q "https://github.com/$1" "$2"; git -C "$2" checkout -q "$3"; echo "$2 @ $3"; }
get ailyProject/nice_gfx_3d nice_gfx_3d 26fc7b9
get 0015/a3d 0015_a3d c007e42
get CubeCoders/Jet CubeCoders_Jet 601143f
