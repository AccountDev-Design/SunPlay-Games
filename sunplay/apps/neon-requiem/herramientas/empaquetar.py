#!/usr/bin/env python3
"""Comprime los recursos (deflate) y los comprueba.   empaquetar.py DIR_DATOS DIR_PAQUETE

Cabecera de 12 bytes: "NRZ1", tamano original y CRC-32. Asi el juego instalado cabe en el almacenamiento
interno de la consola y se lee en la mitad de tiempo por un concentrador USB."""
import pathlib
import struct
import sys
import zlib

src, out = map(pathlib.Path, sys.argv[1:3])
total = 0
for n in ("ciudad.bin", "comun.gp4", "audio.bin"):
    d = (src / n).read_bytes()
    c = zlib.compressobj(9, zlib.DEFLATED, -15)
    z = struct.pack("<4sII", b"NRZ1", len(d), zlib.crc32(d)) + c.compress(d) + c.flush()
    assert zlib.decompress(z[12:], -15) == d
    (out / n).write_bytes(z)
    total += len(z)
    print(f"{n}: {len(d) / 1024:.0f} KB -> {len(z) / 1024:.0f} KB")
print(f"recursos: {total / 1024:.0f} KB")
