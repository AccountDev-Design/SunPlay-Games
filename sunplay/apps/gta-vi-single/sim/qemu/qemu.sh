#!/bin/bash
# Coste estimado de GTA VI The Single Edition con el codigo maquina del P4 en QEMU. No es una medida de la placa.
#   sim/qemu/qemu.sh SALIDA                      las 12 situaciones con la resolucion automatica
#   sim/qemu/qemu.sh SALIDA solo "0 7"           solo esas
#   sim/qemu/qemu.sh SALIDA solo "12 13 14 15 16 17 18"   el banco de conduccion (game/opt/banco), con el coste de cada subsistema
#   sim/qemu/qemu.sh SALIDA perfil ESCENA        en que funciones se va el tiempo
#   sim/qemu/qemu.sh SALIDA cache "0 7"          con el modelo de caches de tools/qemu/cache.c
#   sim/qemu/qemu.sh SALIDA objetos ESCENA       que objetos cuesta mas pintar
#   sim/qemu/qemu.sh SALIDA memoria              que pide cada parte del juego en la PSRAM
#   sim/qemu/qemu.sh SALIDA atomicas ["0 7"]     operaciones atomicas compuestas sobre PSRAM, que en la placa no funcionan
#   MODO=0..6 delante, y 10..16 con la ampliacion nitida, que se suma a la interfaz: el juego a 320x192, 360x216, 400x240 (2, la de fabrica), 480x288, 600x360, 640x384 u 800x480. FIJO=1: sin detalle automatico
#   LENTO=235: ciclos por instruccion en centesimas (170 si no se dice): un P4 mas lento, para ver el detalle automatico apurado
#   CALOR=120 N=90: imagenes antes de medir y medidas
set -e; O=$(realpath -m "$1"); cd "$(dirname "$0")/../.."; A=$PWD; R=$(realpath ../../..); U=$R/build/apps/gta-vi-single/datos; mkdir -p "$O"; cd "$R"; S=${A#"$R/"}
X=${CROSS:-$(ls -d /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf}
P=""; [ "$2" = perfil ] && P="-DPROFILE"; [ "$2" = objetos ] && P="-DOBJETOS"; [ "$2" = memoria ] && P="-DMAPA"; D=$O/o$P; mkdir -p "$D"
lista() { printf 'R := .\nA := %s\ninclude %s/fuentes.mk\nx: ; @echo $(%s)\n' "$S" "$S" "$1" | make -s -f - x; }
F="-fno-access-control -DQEMU $(lista OPC) -march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu++2b -O2 -g -fno-rtti -fno-exceptions -fno-threadsafe-statics -ffunction-sections -fdata-sections $P -w"
{ echo "all: $D/juego"; L=""
  for f in $(lista GAME) $(lista CORE) $(lista MUNDO) core/src/{vehicles,props,model}.cpp "$S/sim/qemu/coste.cpp" tools/qemu/rt.cpp tools/qemu/start.S; do b=$D/$(echo "$f" | tr '/' _).o; L="$L $b"; printf '%s: %s\n\t%s-g++ %s -MMD -c $< -o $@\n' "$b" "$f" "$X" "$F"; done
  printf '%s/juego: %s\n\t%s-g++ %s -nostartfiles -T tools/qemu/virt.ld -Wl,--gc-sections -Wl,--no-warn-rwx-segments %s -o $@ 2>&1 | { grep -v "is not implemented\|gthr\|does not take\|in function" || true; }\n' "$D" "$L" "$X" "$F" "$L"
  echo "-include \$(wildcard $D/*.d $D/.*.d)"; } > "$D/Makefile"
make -s -j"$(nproc)" -f "$D/Makefile"
python3 - "$U" "$O" <<'Y'
import pathlib, struct, sys
for n in ("mundo.bin", "comun.gp4", "coches.bin", "interiores.bin", "interfaz.bin", "figuras.bin", "audio.gp4", "voces.bin", "voces_1.voz", "voces_2.voz", "voces_3.voz", "voces_4.voz"):
    d = (pathlib.Path(sys.argv[1]) / n).read_bytes()
    (pathlib.Path(sys.argv[2]) / (n + ".q")).write_bytes(struct.pack("<4I", len(d), 0, 0, 0) + d)
Y
if [ "$2" = cache ]; then
  gcc -O2 -fPIC -shared -fvisibility=hidden tools/qemu/cache.c -o "$O/cache.so"
  a() { "$X-nm" "$D/juego" | awk -v s="$1" '$3==s{print $1}'; }
  G="-plugin $O/cache.so,fast=$(a __iram_start)-$(a __iram_end),fast=$(a __bss_start)-$(a __bss_end),fast=8ff00000-90000000"; export G
fi
if [ "$2" = atomicas ]; then
  gcc -O2 -fPIC -shared -fvisibility=hidden "$S/sim/qemu/atomicas.c" -o "$O/atomicas.so"
  a() { "$X-nm" "$D/juego" | awk -v s="$1" '$3==s{print $1}'; }
  G="-plugin $O/atomicas.so,fast=$(a __iram_start)-$(a __iram_end),fast=$(a __bss_start)-$(a __bss_end),fast=8ff00000-90000000"; export G
fi
corre() ( # escena nombre
  mkdir -p "$O/r$2"; cd "$O/r$2"; python3 -c "import struct,sys;open('arg','wb').write(struct.pack('<6I',*map(int,sys.argv[1:])))" "$1" "${N:-90}" "${CALOR:-150}" "${MODO:-2}" "${FIJO:-0}" "${LENTO:-0}"
  L="-device loader,force-raw=on,file=$O"
  timeout "${TO:-300}" qemu-system-riscv32 -M virt -m 512M -cpu rv32 -icount shift=0 -semihosting $G -nographic -bios none -kernel "$D/juego" $L/mundo.bin.q,addr=0x90000000 $L/comun.gp4.q,addr=0x91000000 $L/coches.bin.q,addr=0x92000000 \
    $L/interiores.bin.q,addr=0x95000000 $L/interfaz.bin.q,addr=0x95800000 $L/figuras.bin.q,addr=0x95C00000 $L/audio.gp4.q,addr=0x96000000 $L/voces.bin.q,addr=0x97000000 \
    $L/voces_1.voz.q,addr=0x98000000 $L/voces_2.voz.q,addr=0x99400000 $L/voces_3.voz.q,addr=0x9A200000 $L/voces_4.voz.q,addr=0x9AC00000 -device loader,force-raw=on,file=arg,addr=0x9FF00000 > salida.txt 2>&1 || true )
export -f corre; export O D
H="situacion;imagen;media ms;peor;lentas;logica;preparar;geometria;relleno;interfaz;triangulos;detalle"
T="situacion;p95;p99;trafico us;max;coches;max;dinamica;max;suelo;max;paredes;max;contactos;max;vecinos;max;efectos;max;completa;simple;dormidos"
L=${3:-0 1 2 3 4 5 6 7 8 9 10 11}
case "$2" in
  perfil) corre "$3" "p$3"; tail -2 "$O/rp$3/salida.txt"; python3 tools/qemu/prof.py "$X-addr2line" "$D/juego" "$O/rp$3/prof.bin" 45;;
  memoria) corre 0 mem; grep '^MEM;' "$O/rmem/salida.txt" | tr -d '\r' | awk -F';' '{s[$2]+=$3; n[$2]++; t+=$3} END {for (a in s) printf "%s %d %d\n", a, s[a], n[a]; printf "total %d\n", t}' | sort -k2 -rn | while read -r a b n; do [ "$a" = total ] && echo "$((b / 1024)) KB en total" || printf '%7d KB %3d  %s\n' $((b / 1024)) "$n" "$("$X-addr2line" -Cfse "$D/juego" "0x$a" | paste -sd' ' | cut -c1-110)"; done;;
  objetos) corre "$3" "o$3"; cat "$O/ro$3/salida.txt";;
  cache) echo "$L" | tr ' ' '\n' | xargs -P "$(nproc)" -I{} bash -c 'corre {} {}'; python3 tools/qemu/cache.py "$X-addr2line" "$D/juego" "$O" $L;;
  atomicas) echo "$L" | tr ' ' '\n' | xargs -P "$(nproc)" -I{} bash -c 'corre {} {}'; for k in $L; do echo "escena $k: $(head -1 "$O/r$k/atomicas.txt")"; tail -n +2 "$O/r$k/atomicas.txt" | while read -r pc resto; do echo "  $("$X-addr2line" -Cfse "$D/juego" "0x$pc" | paste -sd' ') $resto"; done; done;;
  *) echo "$L" | tr ' ' '\n' | xargs -P "$(nproc)" -I{} bash -c 'corre {} {}'; echo "$H"; for k in $L; do grep -h '^FILA' "$O/r$k/salida.txt" | tr -d '\r' | cut -c6- || tail -2 "$O/r$k/salida.txt"; done; echo "$T"; for k in $L; do grep -h '^TRAMOS' "$O/r$k/salida.txt" | tr -d '\r' | cut -c8-; done; head -2 "$O/r${L%% *}/salida.txt";;
esac
