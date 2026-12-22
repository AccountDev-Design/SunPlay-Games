#!/bin/bash
# Compila y ejecuta el benchmark del motor propio.
#   build_bench.sh host DIR_SALIDA   -> PC (tiempos en ns, solo orientativos)
#   build_bench.sh qemu DIR_SALIDA   -> instrucciones RISC-V reales con el compilador del P4
#   build_bench.sh prof DIR_SALIDA   -> como qemu, con perfil por funcion y linea
#   build_bench.sh test DIR_SALIDA   -> pruebas automaticas de estabilidad grafica
#   build_bench.sh asan DIR_SALIDA   -> las mismas pruebas con detector de accesos invalidos
set -e; cd "$(dirname "$0")/.."; MODE=${1:-host}; X=""; [ "$MODE" = prof ] && { MODE=qemu; X="-DPROFILE -DPROFILE_FIRST=1 -g"; }; OUT=${2:-/tmp/gp4}; O=$OUT/$MODE${X:+p}; mkdir -p "$O"
CORE="model textures textures_world vehicles human pose buildings bake gfx gfx_raster pack hud"; W="-Wall -Wextra -Wno-misleading-indentation -Wno-sign-compare"
{
echo "O=$O"; echo "OUT=$OUT"; echo "INC=-Icore/include -Ibench"
echo "HF=-std=c++20 -O2 -g $W"
[ "$MODE" = asan ] && echo "HF+=-fsanitize=address,undefined -fno-sanitize-recover=undefined -O1"
if [ "$MODE" = qemu ]; then echo "CXX=$(ls /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin/riscv32-esp-elf-g++)"; echo "F=-DQEMU -march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu++2b -O2 -fno-rtti -fno-exceptions -fno-threadsafe-statics -ffunction-sections -fdata-sections $X $W"; else echo "CXX=g++"; echo 'F=$(HF)'; fi
echo "all: \$(OUT)/bench_$MODE"
for f in $CORE; do printf '$(O)/%s.o: core/src/%s.cpp\n\t$(CXX) $(F) $(INC) -MMD -c $< -o $@\n$(O)/h_%s.o: core/src/%s.cpp\n\tg++ $(HF) -DGP4_PITCH=480 $(INC) -MMD -c $< -o $@\n' $f $f $f $f; done
for f in test_gfx; do printf '$(O)/%s.o: tests/%s.cpp\n\t$(CXX) $(F) $(INC) -MMD -c $< -o $@\n' $f $f; done
for f in bench_scene report p4_main; do printf '$(O)/%s.o: bench/%s.cpp\n\t$(CXX) $(F) $(INC) -DOUTDIR=\\"$(OUT)\\" -MMD -c $< -o $@\n' $f $f; done
H=""; for f in $CORE; do H="$H \$(O)/h_$f.o"; done; R=""; for f in human pose vehicles buildings model gfx gfx_raster pack bench_scene p4_main; do R="$R \$(O)/$f.o"; done
printf '$(O)/h_packtool.o: tools/pack.cpp\n\tg++ $(HF) -DGP4_PITCH=480 $(INC) -MMD -c $< -o $@\n$(O)/pack:%s $(O)/h_packtool.o\n\tg++ $(HF) $^ -o $@\n$(OUT)/assets.gp4: $(O)/pack\n\t$(O)/pack $@ > $(OUT)/pack.txt\n' "$H"
if [ "$MODE" = qemu ]; then printf '$(OUT)/bench_qemu:%s $(OUT)/assets.gp4 tools/qemu/rt.cpp tools/qemu/start.S tools/qemu/virt.ld\n\tprintf ".section .rodata\\n.balign 16\\n.globl gp4_pack\\ngp4_pack: .incbin \\"$(OUT)/assets.gp4\\"\\n.balign 4\\n.globl gp4_pack_size\\ngp4_pack_size: .word gp4_pack_size - gp4_pack\\n" > $(O)/blob.S\n\t$(CXX) $(F) -nostartfiles -T tools/qemu/virt.ld -Wl,--gc-sections -Wl,--no-warn-rwx-segments tools/qemu/start.S tools/qemu/rt.cpp $(O)/blob.S %s -o $@\n' "$R" "$R"
else printf '$(OUT)/bench_%s:%s $(OUT)/assets.gp4\n\t$(CXX) $(F) %s -o $@\n' "$MODE" "$R" "$R"; T="${R/p4_main/test_gfx}"; printf 'all: $(OUT)/test_%s\n$(OUT)/test_%s:%s\n\t$(CXX) $(F) $^ -pthread -o $@\n' "$MODE" "$MODE" "$T"; fi
echo '-include $(wildcard $(O)/*.d)'
} > "$O/Makefile"
make -s -j"$(nproc)" -f "$O/Makefile" all
case $MODE in
  qemu) [ -n "$X" ] && { timeout 150 qemu-system-riscv32 -M virt -m 256M -cpu rv32 -icount shift=0 -semihosting -nographic -bios none -kernel "$OUT/bench_qemu" | tail -1; exec python3 tools/qemu/prof.py $(ls /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin/riscv32-esp-elf-addr2line) "$OUT/bench_qemu" "$OUT/prof.bin" ${3:-45}; }
    # una densidad por proceso; el numero se deja en la ultima pagina de la RAM
    for d in 1 2 3; do timeout 150 qemu-system-riscv32 -M virt -m 256M -cpu rv32 -icount shift=0 -semihosting -nographic -bios none -kernel "$OUT/bench_qemu" -device loader,addr=0x8F000000,data=$d,data-len=4 > "$O/d$d.txt" & done; wait
    cat "$O/d1.txt"; grep -hE '^(medium|dense) ' "$O/d2.txt" "$O/d3.txt";;
  asan|test) # cada prueba en su proceso, tantas a la vez como nucleos
    K=4; [ "$MODE" = asan ] && K=1
    seq 8 | xargs -P "$(nproc)" -I{} sh -c '"$0" "$1" "$2" {} > "$3/r{}.txt" 2>&1; echo $? > "$3/r{}.rc"' "$OUT/test_$MODE" "$OUT/assets.gp4" $K "$O"
    cat "$O"/r?.txt; if grep -qv '^0$' "$O"/r?.rc; then echo "RESULTADO: hay fallos"; exit 1; fi; echo "RESULTADO: todo correcto"
    [ "$MODE" = asan ] && { "$OUT/bench_asan" "$OUT/assets.gp4" "$OUT" > /dev/null; echo "benchmark con ASan/UBSan: sin avisos"; } || true;;
  *) "$OUT/bench_$MODE" "$OUT/assets.gp4" "$OUT";;
esac
