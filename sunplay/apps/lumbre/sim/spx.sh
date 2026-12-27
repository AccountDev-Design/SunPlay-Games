#!/bin/bash
# El modulo del paquete, con codigo del P4, cargado y reubicado por el cargador de SunPlay OS dentro de QEMU.
#   sim/spx.sh [DIR]     (antes: construir.sh)      deja en DIR las capturas q0..q2.565 y salida.txt
set -e; T=$(realpath -m "${1:-/tmp/lumbre_spx}"); cd "$(dirname "$0")/../../.."; mkdir -p "$T"
X=$(ls -d /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-; P=$(realpath ../build/apps/lumbre/paquete); n() { stat -c %s "$P/$1"; }
F="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu++2b -O2 -fno-rtti -fno-exceptions -fno-threadsafe-statics -I. -Isdk/include -DLUMBRE -DLUMBRE_A=$(n comun.gp4) -DLUMBRE_B=$(n mundo.bin) -DLUMBRE_C=$(n campana.bin) -DLUMBRE_D=$(n voces.bin) -DLUMBRE_E=$(n musica.bin) -DLUMBRE_F=$(n sonido.bin)"
printf '.section .data\n.balign 16\n.globl spx_file\nspx_file: .incbin "%s"\n.balign 4\n.globl spx_file_size\nspx_file_size: .word %s\n' "$P/juego.spx" "$(n juego.spx)" > "$T/file.S"
${X}g++ $F -w -nostartfiles -T ../tools/qemu/virt.ld -Wl,--no-warn-rwx-segments ../tools/qemu/start.S ../tools/qemu/rt.cpp "$T/file.S" tests/spx/juego_qemu.cpp os/games/spx.cpp os/base/crc.cpp tests/spx/texto.cpp -o "$T/juego.elf" 2>&1 | { grep -i " error\|undefined" || true; }
cd "$T"; L="-device loader,force-raw=on"; Q=""; at=$((0x90000000))
for f in comun.gp4 mundo.bin campana.bin voces.bin musica.bin sonido.bin; do Q="$Q $L,file=$P/$f,addr=$(printf 0x%x $at)"; at=$((at + 0x1000000)); done
timeout "${TO:-300}" qemu-system-riscv32 -M virt -m 512M -cpu rv32 -icount shift=0 -semihosting -nographic -bios none -kernel juego.elf $Q | tr -d '\r' | tee salida.txt; grep -q '^OK' salida.txt
