#!/bin/bash
# Compila el firmware con ESP-IDF 5.5 (ya activado) y crea un unico fichero para
# grabar en la direccion 0x0.   Uso: build_firmware.sh [DIR_COMPILACION]
set -e; cd "$(dirname "$0")/../firmware"; B=${1:-build}
idf.py -B "$B" -DSDKCONFIG="$B/sdkconfig" build
mkdir -p bin; cd "$B"
python -m esptool --chip esp32p4 merge_bin --flash_mode dio --flash_size 16MB --flash_freq 80m -o "$OLDPWD/bin/gta-retro-p4-fase2.bin" \
  0x2000 bootloader/bootloader.bin 0x8000 partition_table/partition-table.bin 0x10000 gta_retro_p4.bin
ls -la "$OLDPWD/bin"
