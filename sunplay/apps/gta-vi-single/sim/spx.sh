#!/bin/bash
# El modulo del paquete, con codigo del P4, cargado y reubicado por el cargador de SunPlay OS dentro de QEMU.
#   sim/spx.sh [DIR]     (antes: construir.sh)      deja en DIR las capturas q0..q3.565 y salida.txt
set -e; T=$(realpath -m "${1:-/tmp/vi_spx}"); cd "$(dirname "$0")/../../.."; mkdir -p "$T"
X=${CROSS:-$(ls -d /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-}; P=$(realpath ../build/apps/gta-vi-single/paquete)
DEF="-DVI"; CARGA=""; i=1
for f in mundo.bin:0x90000000 comun.gp4:0x91000000 coches.bin:0x92000000 interiores.bin:0x95000000 interfaz.bin:0x95800000 audio.gp4:0x96000000 voces.bin:0x97000000 figuras.bin:0x95C00000 voces_1.voz:0x98000000 voces_2.voz:0x99400000 voces_3.voz:0x9A200000 voces_4.voz:0x9AC00000; do
  DEF="$DEF -DVI_$i=$(stat -Lc %s "$P/gp4/${f%:*}")"; CARGA="$CARGA -device loader,force-raw=on,file=$P/gp4/${f%:*},addr=${f#*:}"; i=$((i + 1))
done
F="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu++2b -O2 -fno-rtti -fno-exceptions -fno-threadsafe-statics -I. -Isdk/include $DEF"
printf '.section .data\n.balign 16\n.globl spx_file\nspx_file: .incbin "%s"\n.balign 4\n.globl spx_file_size\nspx_file_size: .word %s\n' "$P/juego.spx" "$(stat -c %s "$P/juego.spx")" > "$T/file.S"
"${X}g++" $F -w -nostartfiles -T ../tools/qemu/virt.ld -Wl,--no-warn-rwx-segments ../tools/qemu/start.S ../tools/qemu/rt.cpp "$T/file.S" tests/spx/juego_qemu.cpp os/games/spx.cpp os/base/crc.cpp tests/spx/texto.cpp -o "$T/juego.elf" 2>&1 | { grep -i " error\|undefined" || true; }
cd "$T"
timeout "${TO:-300}" qemu-system-riscv32 -M virt -m 512M -cpu rv32 -icount shift=0 -semihosting -nographic -bios none -kernel juego.elf $CARGA | tr -d '\r' | tee salida.txt; grep -q '^OK' salida.txt
