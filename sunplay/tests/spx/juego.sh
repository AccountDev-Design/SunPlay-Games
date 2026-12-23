#!/bin/bash
# El modulo del paquete de GTA Retro P4 ejecutado en QEMU (antes: apps/gta-retro-p4/construir.sh).
#   tests/spx/juego.sh [DIR]      deja en DIR las capturas q0..q2.565 y salida.txt
set -e; cd "$(dirname "$0")/../.."; T=$(realpath -m "${1:-../build/spx_juego}"); mkdir -p "$T"
X=${CROSS:-$(ls -d /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-}; P=$(realpath ../build/apps/gta-retro-p4/paquete)
F="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu++2b -O2 -fno-rtti -fno-exceptions -fno-threadsafe-statics -I. -Isdk/include"
printf '.section .data\n.balign 16\n.globl spx_file\nspx_file: .incbin "%s"\n.balign 4\n.globl spx_file_size\nspx_file_size: .word %s\n' "$P/juego.spx" "$(stat -c %s "$P/juego.spx")" > "$T/file.S"
${X}g++ $F -w -nostartfiles -T ../tools/qemu/virt.ld -Wl,--no-warn-rwx-segments ../tools/qemu/start.S ../tools/qemu/rt.cpp "$T/file.S" tests/spx/juego_qemu.cpp os/games/spx.cpp os/base/crc.cpp tests/spx/texto.cpp -o "$T/juego.elf" 2>&1 | { grep -i " error\|undefined" || true; }
cd "$T"; L="-device loader,force-raw=on"
timeout "${TO:-400}" qemu-system-riscv32 -M virt -m 512M -cpu rv32 -icount shift=0 -semihosting -nographic -bios none -kernel juego.elf $L,file="$P/gp4/mundo.gp4",addr=0x90000000 $L,file="$P/gp4/comun.gp4",addr=0x96000000 \
  $L,file="$P/gp4/audio.gp4",addr=0x97000000 $L,file="$P/gp4/contenido.man",addr=0x98000000 | tr -d '\r' | tee salida.txt; grep -q '^OK' salida.txt
