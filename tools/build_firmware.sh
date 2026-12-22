#!/bin/bash
# Compila un firmware con ESP-IDF 5.5 (ya activado) y crea un unico fichero para grabar en 0x0.
#   build_firmware.sh juego     [DIR_COMPILACION]   -> firmware/bin/gta-retro-p4.bin
#   build_firmware.sh benchmark [DIR_COMPILACION]   -> firmware/bin/gta-retro-p4-fase2.bin
set -e; cd "$(dirname "$0")/../firmware"; BIN=$PWD/bin
case ${1:-juego} in
  juego) DIR=.; NAME=gta_retro_p4; OUT=gta-retro-p4.bin;;
  benchmark) DIR=benchmark; NAME=gta_retro_p4_benchmark; OUT=gta-retro-p4-fase2.bin;;
  *) sed -n 2,4p "../tools/$(basename "$0")"; exit 2;;
esac
cd "$DIR"; B=${2:-build}
idf.py -B "$B" -DSDKCONFIG="$B/sdkconfig" build
mkdir -p "$BIN"; cd "$B"
python -m esptool --chip esp32p4 merge_bin --flash_mode dio --flash_size 16MB --flash_freq 80m -o "$BIN/$OUT" \
  0x2000 bootloader/bootloader.bin 0x8000 partition_table/partition-table.bin 0x10000 $NAME.bin
ls -la "$BIN/$OUT"
