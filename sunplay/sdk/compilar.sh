#!/bin/bash
# Compila un juego como modulo .spx con el compilador de ESP-IDF 5.5.
#   sdk/compilar.sh SALIDA.spx DIR_OBJETOS [-pila N] [-cflags "..."] fuentes.cpp...
# Variable CROSS: prefijo del compilador (por defecto riscv32-esp-elf- del PATH, o el de /opt/esp).
# La carpeta de objetos se usa siempre en absoluto: si no, las dependencias no casan y quedan objetos viejos.
set -e
SDK=$(cd "$(dirname "$0")" && pwd); OUT=$1; O=$(realpath -m "$2"); shift 2; PILA=16384; CF=""
while [[ $1 = -* ]]; do case $1 in -pila) PILA=$2;; -cflags) CF=$2;; *) echo "opcion $1"; exit 2;; esac; shift 2; done
if [ -z "$CROSS" ]; then
  if command -v riscv32-esp-elf-g++ > /dev/null; then CROSS=riscv32-esp-elf-; else CROSS=$(ls -d /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-; fi
fi
ARCH="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f"
F="$ARCH -std=gnu++2b -O2 -fno-rtti -fno-exceptions -ffunction-sections -fdata-sections -msmall-data-limit=0 -DSUNPLAY=1 -I$SDK/include $CF"
mkdir -p "$O"
{ echo "all: $O/modulo.elf"; L=""
  for f in "$SDK/crt/crt.cpp" "$@"; do b=$O/$(echo "$f" | tr '/.' __).o; L="$L $b"; printf '%s: %s\n\t%sg++ %s -MMD -c $< -o $@\n' "$b" "$f" "$CROSS" "$F"; done
  printf '%s/modulo.elf: %s %s/module.ld\n\t%sg++ %s -nostartfiles -static -T %s/module.ld -Wl,-q -Wl,--no-relax -Wl,--gc-sections -Wl,--no-warn-rwx-segments $(EXTRA) %s -o $@\n' "$O" "$L" "$SDK" "$CROSS" "$ARCH" "$SDK" "$L"
  echo "-include \$(wildcard $O/*.d)"; } > "$O/Makefile"
# El enlazador avisa de funciones que la biblioteca menciona y nadie llama: no aporta nada.
( make -s -j"$(nproc)" -f "$O/Makefile" 2>&1 >&3 | { grep -v "is not implemented\|does not take linker\|: in function" >&2 || true; }; exit "${PIPESTATUS[0]}" ) 3>&1
python3 "$SDK/../tools/spx.py" "$O/modulo.elf" "$OUT" --pila "$PILA"
