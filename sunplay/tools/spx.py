#!/usr/bin/env python3
"""Convierte un ELF enlazado con sdk/module.ld y -q (--emit-relocs) en un modulo .spx.

    python sunplay/tools/spx.py juego.elf juego.spx [--pila 16384]

El formato esta en sdk/include/sunplay/spx.h."""
import struct
import sys
import zlib

MAGIC, RV32, API_MAJOR, API_MINOR = 0x31585053, 1, 1, 0
ABS32, HI20, PCREL = 0, 1, 2
# Las que no cambian al mover un segmento entero en multiplos de 4096: saltos cortos, mitades bajas,
# diferencias entre etiquetas y avisos al enlazador.
INERT = {16, 17, 24, 25, 27, 28, *range(33, 41), 43, 44, 45, 51, 52, 53, 54, 55, 56}


class Elf:
    def __init__(self, d):
        if d[:4] != b"\x7fELF" or d[4] != 1 or struct.unpack_from("<H", d, 18)[0] != 243:
            raise ValueError("no es un ELF RISC-V de 32 bits")
        self.d = d
        self.entry, _, shoff = struct.unpack_from("<3I", d, 24)
        n, stri = struct.unpack_from("<HH", d, 48)
        self.sh = [struct.unpack_from("<10I", d, shoff + 40 * i) for i in range(n)]
        self.names = self.sh[stri]

    def name(self, tab, o):
        s = tab[4] + o
        return self.d[s:self.d.index(b"\0", s)].decode()

    def sec(self, s):
        return self.name(self.names, s[0])


def convert(d, stack=16384):
    e = Elf(d)
    alloc = [(i, s) for i, s in enumerate(e.sh) if s[2] & 2 and s[5]]
    base = [min(s[3] for _, s in alloc), None]
    far = [s[3] for _, s in alloc if s[3] - base[0] >= 0x02000000]  # cada segmento mide como mucho 16 MB
    if not far:
        raise ValueError("falta el segundo segmento")
    base[1] = min(far)
    seg_of = {i: int(s[3] >= base[1]) for i, s in alloc}
    seg = []
    for k in (0, 1):
        mine = [s for i, s in alloc if seg_of[i] == k]
        data = bytearray()
        end = 0
        for s in sorted(mine, key=lambda s: s[3]):
            o = s[3] - base[k]
            end = max(end, o + s[5])
            if s[1] != 8:  # NOBITS
                data.extend(b"\0" * (o - len(data)))
                data.extend(d[s[4]:s[4] + s[5]])
        if base[k] % 4096:
            raise ValueError("segmento sin alinear")
        seg.append((base[k], bytes(data), end))
    out = []
    for s in e.sh:
        if s[1] != 4 or s[7] not in seg_of:  # RELA de una seccion cargada
            continue
        site_seg, tab = seg_of[s[7]], e.sh[s[6]]
        for o in range(s[4], s[4] + s[5], 12):
            at, info, add = struct.unpack_from("<IIi", d, o)
            t = info & 0xFF
            if t in INERT or t == 0:
                continue
            _, val, _, sinfo, _, shn = struct.unpack_from("<IIIBBH", d, tab[4] + 16 * (info >> 8))
            nm = lambda: e.name(e.sh[tab[6]], struct.unpack_from("<I", d, tab[4] + 16 * (info >> 8))[0])
            to = 2 if shn in (0, 0xFFF1) else seg_of.get(shn)
            ofs = at - base[site_seg]
            if to is None:
                raise ValueError(f"{nm()}: apunta a una seccion descartada")
            word = struct.unpack_from("<I", seg[site_seg][1], ofs)[0]
            if t == 1:
                if to != 2:
                    out.append((site_seg, ABS32, to, ofs))
            elif t == 26:
                if to != 2:
                    if word & 0x7F != 0x37:
                        raise ValueError(f"HI20 sin lui en {at:#x}")
                    out.append((site_seg, HI20, to, ofs))
            elif t in (18, 19, 23):
                if word & 0x7F == 0x37 and to == 2:
                    continue  # simbolo debil sin definir: el enlazador ya lo dejo absoluto
                if word & 0x7F != 0x17:
                    raise ValueError(f"tipo {t} sin auipc en {at:#x} ({nm()})")
                if to != site_seg:
                    out.append((site_seg, PCREL, to, ofs))
            else:
                raise ValueError(f"reubicacion {t} no admitida en {at:#x} ({nm()})")
    for i, s in alloc:  # la tabla de direcciones, si la hay, no trae reubicaciones
        if e.sec(s) == ".got":
            for o in range(0, s[5], 4):
                v = struct.unpack_from("<I", d, s[4] + o)[0]
                k = next((k for k in (0, 1) if seg[k][0] <= v < seg[k][0] + max(seg[k][2], 1)), None)
                if v and k is not None:
                    out.append((seg_of[i], ABS32, k, s[3] + o - base[seg_of[i]]))
    if any(o >= 1 << 27 for *_, o in out):
        raise ValueError("modulo demasiado grande")
    rel = b"".join(struct.pack("<I", a << 31 | k << 29 | t << 27 | o) for a, k, t, o in sorted(set(out)))
    H = struct.calcsize("<IHHHHII4I4IIIIII")
    pad = lambda b: b + b"\0" * (-len(b) % 16)
    b0, b1 = pad(seg[0][1]), pad(seg[1][1])
    o0 = H
    o1, o2 = o0 + len(b0), o0 + len(b0) + len(b1)
    body = b0 + b1 + rel
    head = struct.pack("<IHHHHII4I4IIIIII", MAGIC, H, RV32, API_MAJOR, API_MINOR, e.entry, stack, seg[0][0], len(seg[0][1]), seg[0][2], o0,
                       seg[1][0], len(seg[1][1]), seg[1][2], o1, o2, len(rel) // 4, H + len(body), zlib.crc32(body), 0)
    return head + body


def main():
    a = sys.argv[1:]
    stack = 16384
    if "--pila" in a:
        i = a.index("--pila")
        stack = int(a[i + 1])
        del a[i:i + 2]
    if len(a) != 2:
        sys.exit(__doc__)
    m = convert(open(a[0], "rb").read(), stack)
    open(a[1], "wb").write(m)
    h = struct.unpack_from("<IHHHHII4I4IIIIII", m)
    print(f"{a[1]}: {len(m) / 1024:.0f} KB; PSRAM {h[9] / 1024:.0f} KB, interna {h[13] / 1024:.0f} KB, {h[16]} reubicaciones")


if __name__ == "__main__":
    main()
