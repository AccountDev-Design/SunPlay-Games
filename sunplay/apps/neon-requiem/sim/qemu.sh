#!/bin/bash
# Coste estimado de NEON REQUIEM con el codigo maquina del P4 en QEMU. No es una medida de la placa.
#   sim/qemu.sh DATOS SALIDA                       las 14 situaciones con 800 NPC
#   sim/qemu.sh DATOS SALIDA npc                   el centro con 50, 100, 200, 400, 700 y 900 NPC
#   sim/qemu.sh DATOS SALIDA cache [ESCENAS]       con el modelo de caches de tools/qemu/cache.c
#   sim/qemu.sh DATOS SALIDA perfil ESCENA         en que funciones se va el tiempo
#   sim/qemu.sh DATOS SALIDA solo "8 9"             solo esas situaciones
#   VIDA=20 delante: el jugador, herido. DESDE=180 N=40: empezar a medir mas tarde y cuantas imagenes
set -e; U=$(realpath "$1"); O=$(realpath -m "$2"); cd "$(dirname "$0")/.."; A=$PWD; R=$(realpath ../../..); mkdir -p "$O"
X=$(ls -d /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf
P=""; [ "$3" = perfil ] && P="-DPROFILE"; D=$O/o$P; mkdir -p "$D"
F="$MAS -fno-access-control -DQEMU -DGP4_NEON -march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu++2b -O2 -g -fno-rtti -fno-exceptions -fno-threadsafe-statics -ffunction-sections -fdata-sections $P -w -I$R/core/include -Isrc -I."
{ echo "all: $D/juego"; L=""
  for f in "$R"/core/src/{gfx,gfx_raster,pack,hud,pose}.cpp src/*.cpp sim/qemu.cpp "$R/tools/qemu/rt.cpp" "$R/tools/qemu/start.S"; do b=$D/$(basename "$f").o; L="$L $b"; printf '%s: %s\n\t%s-g++ %s -MMD -c $< -o $@\n' "$b" "$f" "$X" "$F"; done
  printf '%s/juego: %s\n\t%s-g++ %s -nostartfiles -T %s/tools/qemu/virt.ld -Wl,--gc-sections -Wl,--no-warn-rwx-segments %s -o $@ 2>&1 | { grep -v "is not implemented\|gthr\|does not take\|in function" || true; }\n' "$D" "$L" "$X" "$F" "$R" "$L"
  echo "-include \$(wildcard $D/*.d)"; } > "$D/Makefile"
make -s -j"$(nproc)" -f "$D/Makefile"
python3 - "$U" "$O" <<'P'
import pathlib, struct, sys
for n in ("ciudad.bin", "comun.gp4", "audio.bin"):
    d = (pathlib.Path(sys.argv[1]) / n).read_bytes()
    (pathlib.Path(sys.argv[2]) / (n + ".q")).write_bytes(struct.pack("<4I", len(d), 0, 0, 0) + d)
P
if [ "$3" = cache ]; then
  gcc -O2 -fPIC -shared -fvisibility=hidden "$R/tools/qemu/cache.c" -o "$O/cache.so"
  a() { "$X-nm" "$D/juego" | awk -v s="$1" '$3==s{print $1}'; }
  G="-plugin $O/cache.so,fast=$(a __iram_start)-$(a __iram_end),fast=$(a __bss_start)-$(a __bss_end),fast=8ff00000-90000000"; export G
fi
corre() { # escena imagenes npc nombre
  mkdir -p "$O/r$4"; cd "$O/r$4"; python3 -c "import struct,sys;open('arg','wb').write(struct.pack('<6I',int(sys.argv[1]),int(sys.argv[2]),1,int(sys.argv[3]),int(sys.argv[4]),int(sys.argv[5])))" "$1" "$2" "$3" "${VIDA:-0}" "${DESDE:-0}"
  L="-device loader,force-raw=on"
  timeout "${TO:-900}" qemu-system-riscv32 -M virt -m 512M -cpu rv32 -icount shift=0 -semihosting $G -nographic -bios none -kernel "$D/juego" $L,file="$O/ciudad.bin.q",addr=0x90000000 $L,file="$O/comun.gp4.q",addr=0x91000000 $L,file="$O/audio.bin.q",addr=0x92000000 $L,file=arg,addr=0x9FF00000 > salida.txt 2>&1 || true; }
export -f corre; export O D TO
H="situacion;NPC;media ms;peor;lentas;logica;geometria;relleno;menus;triangulos;cerca/medio/lejos;detalle"
case "$3" in
  perfil) corre "$4" "${N:-120}" 800 "p$4"; tail -1 "$O/rp$4/salida.txt"; cd "$R"; python3 tools/qemu/prof.py "$X-addr2line" "$D/juego" "$O/rp$4/prof.bin" 45;;
  cache) L=${4:-0 1 2 3 4 5 6 7 8 9 10 11}; echo "$L" | tr ' ' '\n' | xargs -P "$(nproc)" -I{} bash -c 'corre {} 60 800 {}'; cd "$R"; python3 tools/qemu/cache.py "$X-addr2line" "$D/juego" "$O" $L;;
  npc) for n in 50 100 200 400 700 900; do echo "0 200 $n n$n"; done | xargs -P "$(nproc)" -L1 bash -c 'corre "$@"' _; echo "$H"; for n in 50 100 200 400 700 900; do grep -h '^FILA' "$O/rn$n/salida.txt" | tr -d '\r' | cut -c6-; done;;
  solo) echo "$4" | tr ' ' '\n' | xargs -P "$(nproc)" -I{} bash -c 'corre {} 240 800 {}'; echo "$H"; for k in $4; do grep -h '^FILA' "$O/r$k/salida.txt" | tr -d '\r' | cut -c6-; done;;
  *) seq 0 13 | xargs -P "$(nproc)" -I{} bash -c 'corre {} 240 800 {}'; echo "$H"; for k in $(seq 0 13); do grep -h '^FILA' "$O/r$k/salida.txt" | tr -d '\r' | cut -c6- || tail -2 "$O/r$k/salida.txt"; done; head -3 "$O/r0/salida.txt";;
esac
