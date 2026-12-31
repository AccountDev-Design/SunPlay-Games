#!/bin/bash
# El modulo del paquete, con codigo del P4, cargado y reubicado por el cargador de SunPlay OS dentro de QEMU.
#   sim/spx.sh [DIR]     (antes: construir.sh)      deja en DIR las capturas q0..q6.565 y salida.txt
# El guion es el de sunplay/tests/spx/juego_qemu.cpp; aqui solo cambian la lista de archivos (el distrito no cabe en las direcciones de GTA VI) y el identificador.
set -e; T=$(realpath -m "${1:-/tmp/sjl_spx}"); cd "$(dirname "$0")/../../.."; mkdir -p "$T"
X=${CROSS:-$(ls -d /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-}; P=$(realpath ../build/apps/gta-sjl-stories/paquete)
LISTA="mundo.bin:0x90000000 coches.bin:0x93800000 comun.gp4:0x94E00000 interiores.bin:0x95300000 interfaz.bin:0x95400000 figuras.bin:0x95500000 audio.gp4:0x95800000 poblacion.bin:0x95E00000 voces.bin:0x96000000 voces_1.voz:0x97000000 voces_2.voz:0x97600000 voces_3.voz:0x97A00000 voces_4.voz:0x97D00000"
CARGA=""; TABLA=""
for f in $LISTA; do
  TABLA="$TABLA{\"gp4/${f%:*}\", (uint8_t*)${f#*:}, $(stat -Lc %s "$P/gp4/${f%:*}")}, "; CARGA="$CARGA -device loader,force-raw=on,file=$P/gp4/${f%:*},addr=${f#*:}"
done
python3 - "$TABLA" > "$T/juego_qemu.cpp" <<'Y'
import re, sys
s = open("tests/spx/juego_qemu.cpp", encoding="utf8").read()
s, n = re.subn(r'(static File app\[\] = )\{\{"gp4/mundo\.bin".*?\}\};', lambda m: m.group(1) + "{" + sys.argv[1] + "};", s, count=1, flags=re.S)
assert n == 1 and '"gta-vi-single-edition"' in s, "ha cambiado tests/spx/juego_qemu.cpp"
print(s.replace('"gta-vi-single-edition"', '"gta-sjl-stories"'))
Y
F="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu++2b -O2 -fno-rtti -fno-exceptions -fno-threadsafe-statics -I. -Isdk/include -DVI"
printf '.section .data\n.balign 16\n.globl spx_file\nspx_file: .incbin "%s"\n.balign 4\n.globl spx_file_size\nspx_file_size: .word %s\n' "$P/juego.spx" "$(stat -c %s "$P/juego.spx")" > "$T/file.S"
"${X}g++" $F -w -nostartfiles -T ../tools/qemu/virt.ld -Wl,--no-warn-rwx-segments ../tools/qemu/start.S ../tools/qemu/rt.cpp "$T/file.S" "$T/juego_qemu.cpp" os/games/spx.cpp os/base/crc.cpp tests/spx/texto.cpp -o "$T/juego.elf" 2>&1 | { grep -i " error\|undefined" || true; }
cd "$T"
timeout "${TO:-300}" qemu-system-riscv32 -M virt -m 512M -cpu rv32 -icount shift=0 -semihosting -nographic -bios none -kernel juego.elf $CARGA | tr -d '\r' | tee salida.txt; grep -q '^OK' salida.txt
