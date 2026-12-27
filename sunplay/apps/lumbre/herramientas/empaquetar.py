#!/usr/bin/env python3
"""Prepara los recursos del paquete.   empaquetar.py CARPETA_DATOS CARPETA_PAQUETE

Lo que se carga entero va comprimido (cabecera LBZ1: magia, tamano y CRC-32 del original). Lo que se lee a trozos
mientras se juega (valle, voces, musica y guiones) lleva dentro sus propios bloques y se copia tal cual."""
import pathlib
import shutil
import struct
import sys
import zlib

src, out = map(pathlib.Path, sys.argv[1:3])
total = 0
for n in ("comun.gp4", "sonido.bin"):
    d = (src / n).read_bytes()
    c = zlib.compressobj(9, zlib.DEFLATED, -15)
    z = struct.pack("<4sII", b"LBZ1", len(d), zlib.crc32(d)) + c.compress(d) + c.flush()
    assert zlib.decompress(z[12:], -15) == d
    (out / n).write_bytes(z)
    total += len(z)
    print(f"{n}: {len(d) / 1024:.0f} KB -> {len(z) / 1024:.0f} KB")
for n in ("mundo.bin", "campana.bin", "voces.bin", "musica.bin"):
    shutil.copyfile(src / n, out / n)
    total += (src / n).stat().st_size
    print(f"{n}: {(src / n).stat().st_size / 1024:.0f} KB")
print(f"recursos: {total / 1e6:.1f} MB")
