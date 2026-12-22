#!/bin/bash
# Comparativa de motores, incremental y en paralelo.
# Uso: build_compare.sh host|qemu DIR_FUENTES_MOTORES DIR_SALIDA [motores]
set -e; cd "$(dirname "$0")/.."; MODE=$1; SRC=$2; OUT=$3; ENG=${4:-"nice a3d jet gp4"}; O=$OUT/obj_$MODE; mkdir -p "$O"
{
echo "OUT=$OUT"; echo "O=$O"
if [ "$MODE" = qemu ]; then
  echo "CXX=$(ls /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin/riscv32-esp-elf-g++)"
  echo 'F=-DQEMU -march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu++2b -fno-rtti -fno-threadsafe-statics -ffunction-sections -fdata-sections'
  echo 'L=-nostartfiles -T tools/qemu/virt.ld -Wl,--gc-sections -Wl,--no-warn-rwx-segments tools/qemu/start.S tools/qemu/rt.cpp'
else echo 'CXX=g++'; echo 'F=-std=c++20'; fi
echo "FL=\$F -O2 -w -MMD -Icore/include -Ibench/compare -DOUTDIR=\\\"$OUT\\\""
CORE="core/src/model.cpp core/src/textures.cpp core/src/vehicles.cpp core/src/human.cpp core/src/buildings.cpp bench/compare/compare_scene.cpp bench/compare/compare_main.cpp"
rule() { local tag=$1 inc=$2; shift 2; local o=""; for f in "$@"; do local b="\$O/${tag}__$(basename "$f" .cpp).o"; o="$o $b"; printf '%s: %s\n\t$(CXX) $(FL) %s -c %s -o $@\n' "$b" "$f" "$inc" "$f" >> "$O/rules"; done; echo "$o"; }
: > "$O/rules"; C=$(rule core "" $CORE); T=""
for e in $ENG; do case $e in
  nice) X=$(rule nice "-I$SRC/nice_gfx_3d/src -fno-exceptions" bench/compare/engine_nice.cpp $(ls $SRC/nice_gfx_3d/src/*.cpp | grep -v Presenter));;
  a3d) X=$(rule a3d "-I$SRC/0015_a3d/src -fno-exceptions" bench/compare/engine_a3d.cpp);;
  gp4) X=$(rule gp4 "" bench/compare/engine_gp4.cpp core/src/gfx.cpp core/src/gfx_raster.cpp core/src/bake.cpp);;
  jet) X=$(rule jet "-Ibench/compare/jet -I$SRC/CubeCoders_Jet/src" bench/compare/engine_jet.cpp $(ls $SRC/CubeCoders_Jet/src/*.cpp | grep -v -E 'Example|Sample'));;
  esac; T="$T \$(OUT)/${MODE}_$e"; printf '$(OUT)/%s_%s: %s %s\n\t$(CXX) $(FL) $^ $(L) -o $@\n' "$MODE" "$e" "$C" "$X" >> "$O/rules"; done
echo "all:$T"; sed 's/\$O/$(O)/g' "$O/rules"; echo '-include $(wildcard $(O)/*.d)'
} > "$O/Makefile"
make -s -j"$(nproc)" -f "$O/Makefile" all
