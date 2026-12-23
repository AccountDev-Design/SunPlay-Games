#!/bin/bash
# Juega la medicion de rendimiento dentro de QEMU con el codigo maquina del P4 y estima los tiempos.
#   qemu_juego.sh CARPETA_USB/gp4 DIR_SALIDA                tabla de tiempos de los 10 sitios
#   qemu_juego.sh CARPETA_USB/gp4 DIR_SALIDA perfil SITIO   en que funciones se va el tiempo
#   qemu_juego.sh CARPETA_USB/gp4 DIR_SALIDA cache [SITIOS]  esperas a la memoria (modelo de caches)
#   qemu_juego.sh CARPETA_USB/gp4 DIR_SALIDA crimen          la misma escena en calma y con cinco estrellas
set -e; cd "$(dirname "$0")/.."; R=$PWD; U=$(realpath "$1"); O=$(realpath -m "$2"); mkdir -p "$O/o"
X=$(ls -d /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf
P=""; [ "$3" = perfil ] && { P="-DPROFILE -g"; mkdir -p "$O/p"; }; D=$O/o; [ -n "$P" ] && D=$O/p
F="-DQEMU -DGP4_MAX_TRIS=28000 -march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu++2b -O2 -fno-rtti -fno-exceptions -fno-threadsafe-statics -ffunction-sections -fdata-sections $P -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-format-truncation -I. -Icore/include"
{ echo "all: $D/juego"
  L="$D/rt.o $D/start.o"
  for f in core/src/{gfx,gfx_raster,pack,hud,pose,props,vehicles,model,buildings}.cpp game/*.cpp game/*/*.cpp tools/qemu/game_main.cpp; do
    [[ $f = *posix_fs.cpp || $f = *input_hid.cpp ]] && continue
    b=$D/$(echo "$f" | tr / _).o; L="$L $b"; printf '%s: %s\n\t%s-g++ %s -MMD -c $< -o $@\n' "$b" "$f" "$X" "$F"; done
  printf '%s: tools/qemu/rt.cpp\n\t%s-g++ %s -c $< -o $@\n%s: tools/qemu/start.S\n\t%s-g++ %s -c $< -o $@\n' "$D/rt.o" "$X" "$F" "$D/start.o" "$X" "$F"
  printf '%s/juego: %s tools/qemu/virt.ld\n\t%s-g++ %s -nostartfiles -T tools/qemu/virt.ld -Wl,--gc-sections -Wl,--no-warn-rwx-segments %s -o $@ 2>&1 | { grep -v "is not implemented\|gthr\|does not take\|in function" || true; }\n' "$D" "$L" "$X" "$F" "$L"
  echo "-include \$(wildcard $D/*.d)"; } > "$D/Makefile"
make -s -j"$(nproc)" -f "$D/Makefile"
if [ "$3" = cache ]; then
  gcc -O2 -fPIC -shared -fvisibility=hidden tools/qemu/cache.c -o "$O/cache.so"
  a() { "$X-nm" "$D/juego" | awk -v s="$1" '$3==s{print $1}'; }
  G="-plugin $O/cache.so,fast=$(a __iram_start)-$(a __iram_end),fast=$(a __bss_start)-$(a __bss_end),fast=8ff00000-90000000"
  export G
fi
corre() { # primero cuantos capturas perfil carpeta
  mkdir -p "$O/r$1"; cd "$O/r$1"; python3 -c "import struct,sys;open('arg','wb').write(struct.pack('<4I',*map(int,sys.argv[1:5])))" "$1" "$2" "$3" "$4"
  timeout "${TO:-900}" qemu-system-riscv32 -M virt -m 512M -cpu rv32 -icount shift=0 -semihosting $G -nographic -bios none -kernel "$D/juego" \
    -device loader,file="$U/mundo.gp4",addr=0x90000000,force-raw=on -device loader,file="$U/comun.gp4",addr=0x96000000,force-raw=on \
    -device loader,file="$U/audio.gp4",addr=0x97000000,force-raw=on -device loader,file="$U/contenido.man",addr=0x98000000,force-raw=on \
    -device loader,file=arg,addr=0x9FF00000,force-raw=on > salida.txt 2>&1 || true; }
export -f corre; export O D U TO
if [ -n "$P" ]; then corre "$4" 1 0 1; tail -3 "$O/r$4/salida.txt"; cd "$R"; exec python3 tools/qemu/prof.py "$X-addr2line" "$D/juego" "$O/r$4/prof.bin" 45; fi
if [ "$3" = crimen ]; then
  seq 100 103 | xargs -P "$(nproc)" -I{} bash -c 'corre {} 1 0 0'
  echo "escena;media ms;peor;% lentas;logica;logica peor;geometria;relleno;resto;triangulos;patrullas;agentes;proyectiles;gente;coches"
  grep -h "estrellas;\|calma;\|busqueda;" "$O"/r10[0-3]/salida.txt; exit
fi
if [ "$3" = cache ]; then
  L=${4:-0 1 2 3 4 5 6 7 8 9}
  echo "$L" | tr ' ' '\n' | xargs -P "$(nproc)" -I{} bash -c 'corre {} 1 0 0'
  cd "$R"; exec python3 tools/qemu/cache.py "$X-addr2line" "$D/juego" "$O" $L
fi
seq 0 9 | xargs -P "$(nproc)" -I{} bash -c 'corre {} 1 1 0'
sed -n '3p;5p' "$O/r0/salida.txt"
for k in $(seq 0 9); do n=$(sed -n '6,20p' "$O/r$k/salida.txt" | tr -d '\r' | grep -vE ';0\.0;0\.0;0\.0' | grep ';' || true); echo "${n:-sitio $k: $(tail -2 "$O/r$k/salida.txt" | tr '\n' ' ')}"; done
grep -h "carga en segundo" "$O"/r?/salida.txt | sort -t'(' -k2 | tail -2
