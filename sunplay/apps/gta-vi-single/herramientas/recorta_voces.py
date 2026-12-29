#!/usr/bin/env python3
"""Deja en voces.bin solo las voces de la historia, sin volver a grabarlas: cada grabacion se copia tal cual, byte a byte.

    recorta_voces.py GUION.tsv ENTRADA.bin SALIDA.bin

Las de vecinos, conductores, dependientes y policias estan ahora en los bancos voces_N.voz (voces2.py).
"""
import os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import voces


def key(v, t): return (zlib.crc32(t.encode()) ^ (v + 1) * 2654435761) & 0xFFFFFFFF


def main():
    lines = [l.rstrip("\n").split("\t", 1) for l in open(sys.argv[1], encoding="utf8")]
    want = {key(v, t): (v, t) for v, t in [(int(v), t) for v, t in lines if int(v) >= 0] + voces.crime_lines()}
    b = open(sys.argv[2], "rb").read()
    magic, n, rate, _ = struct.unpack_from("<4I", b)
    assert magic == 0x315A4F56 and rate == voces.RATE
    old = {k: (o, m, ms, nv) for k, o, m, ms, nv in struct.iter_unpack("<IIIHH", b[16:16 + 16 * n])}
    lost = [want[k] for k in want if k not in old]
    assert not lost, f"faltan {len(lost)} frases de la historia: {lost[:5]}"
    ofs, table, data, most = 16 + 16 * len(want), b"", bytearray(), 0
    for k in sorted(want):
        o, m, ms, nv = old[k]
        while (ofs + len(data)) % 16: data.append(0)
        table += struct.pack("<IIIHH", k, ofs + len(data), m, ms, nv)
        data += b[o:o + m]
        most = max(most, m)
    out = struct.pack("<4I", magic, len(want), rate, most) + table + data
    open(sys.argv[3], "wb").write(out)
    print(f"voces.bin: {len(want)} de {n} frases, {len(out) / 1048576:.1f} de {len(b) / 1048576:.1f} MB")


main()
