#!/usr/bin/env python3
"""Crea la lista de archivos (contenido.man) y el paquete de instalacion GTARETRO.PKG.

  paquete.py CARPETA            escribe CARPETA/contenido.man
  paquete.py CARPETA SALIDA.PKG ademas, un unico archivo para instalar desde la placa

La carpeta debe contener comun.gp4, mundo.gp4 y audio.gp4. El formato lo lee
game/storage/content.cpp: cabecera con nombre, tamano y suma de cada archivo."""
import os
import struct
import sys
import zlib

MAGIC, VERSION, MAXF = 0x4D475047, 2, 12
FILES = ["comun.gp4", "audio.gp4", "mundo.gp4"]


def crc_file(path):
    c = 0
    with open(path, "rb") as f:
        while b := f.read(1 << 20):
            c = zlib.crc32(b, c)
    return c


def manifest(folder, names=FILES):
    body = b""
    for n in names:
        p = os.path.join(folder, n)
        body += struct.pack("<40sII", n.encode(), os.path.getsize(p), crc_file(p))
    body = body.ljust(MAXF * 48, b"\0")
    crc = zlib.crc32(struct.pack("<4I", MAGIC, VERSION, len(names), 0) + body)
    return struct.pack("<4I", MAGIC, VERSION, len(names), crc) + body


def read_manifest(data):
    """Devuelve [(nombre, tamano, suma)] o lanza ValueError."""
    if len(data) < 16 + MAXF * 48:
        raise ValueError("lista incompleta")
    magic, ver, n, crc = struct.unpack_from("<4I", data)
    body = data[16:16 + MAXF * 48]
    if magic != MAGIC or not 1 <= n <= MAXF or zlib.crc32(struct.pack("<4I", magic, ver, n, 0) + body) != crc:
        raise ValueError("lista danada")
    if ver != VERSION:
        raise ValueError(f"contenido de la version {ver}; esta herramienta usa la {VERSION}")
    out = []
    for i in range(n):
        name, size, c = struct.unpack_from("<40sII", body, i * 48)
        out.append((name.split(b"\0")[0].decode(), size, c))
    return out


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    folder = sys.argv[1]
    m = manifest(folder)
    with open(os.path.join(folder, "contenido.man"), "wb") as f:
        f.write(m)
    for n, s, c in read_manifest(m):
        print(f"  {n:12} {s / 1e6:7.2f} MB  {c:08x}")
    if len(sys.argv) == 3:
        with open(sys.argv[2], "wb") as o:
            o.write(m)
            for n in FILES:
                with open(os.path.join(folder, n), "rb") as f:
                    while b := f.read(1 << 20):
                        o.write(b)
        print(f"{sys.argv[2]}: {os.path.getsize(sys.argv[2]) / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
