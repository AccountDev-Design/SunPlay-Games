#!/usr/bin/env python3
"""Letra, iconos y rotulos para la unica resolucion del juego, 400 x 240.   interfaz.py SALIDA/interfaz.bin [muestra.png]

Es el interfaz.py de GTA VI TSE -letra con bordes suaves (Figtree, SIL OFL), encajada en los pixeles, con separacion propia de cada letra e iconos dibujados- con un solo
juego en vez de siete y otro rotulo. La letra se dibuja en el mismo lienzo que el mundo y crece con el al ampliarse en la pantalla."""
import importlib.util
import io
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

AQUI = os.path.dirname(os.path.abspath(__file__))
_s = importlib.util.spec_from_file_location("interfaz_vi", os.path.join(AQUI, "../../gta-vi-single/herramientas/interfaz.py"))
vi = importlib.util.module_from_spec(_s)
vi.__file__ = os.path.join(AQUI, "../../gta-vi-single/herramientas/interfaz.py")
_s.loader.exec_module(vi)
vi.SETS = [((400, 240), (10, 13, 21))]


def title(raw):
    """GTA y, debajo, SAN JUAN DE LURIGANCHO / STORIES: verde y amarillo de la Linea 1 y de las combis. Dibujo propio."""
    W, H = 1240, 520
    big, mid, small = (ImageFont.truetype(io.BytesIO(raw), n) for n in (270, 92, 66))
    m = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(m)
    d.text((W / 2, 130), "GTA", font=big, fill=255, anchor="mm")
    grad = Image.new("RGB", (W, H))
    g = grad.load()
    stops = [(0, (255, 244, 190)), (.40, (255, 206, 84)), (.72, (242, 134, 60)), (1, (196, 70, 52))]
    for y in range(H):
        t = min(1, max(0, (y - 24) / 220))
        k = next(i for i in range(3) if t <= stops[i + 1][0])
        (a, ca), (b, cb) = stops[k], stops[k + 1]
        u = (t - a) / (b - a)
        c = tuple(int(ca[i] + (cb[i] - ca[i]) * u) for i in range(3))
        for x in range(W):
            g[x, y] = c
    o = Image.new("RGBA", (W, H), (0, 0, 0, 0))

    def capa(mask, paint, r):
        halo = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        halo.paste((14, 30, 26, 235), (0, 0), mask.filter(ImageFilter.MaxFilter(r)))
        o.alpha_composite(halo)
        lay = paint.convert("RGBA")
        lay.putalpha(mask)
        o.alpha_composite(lay)

    capa(m, grad, 13)
    t = Image.new("L", (W, H), 0)
    ImageDraw.Draw(t).text((W / 2, 318), "SAN JUAN DE LURIGANCHO", font=mid, fill=255, anchor="mm")
    capa(t, Image.new("RGB", (W, H), (240, 250, 240)), 11)
    t = Image.new("L", (W, H), 0)
    dt = ImageDraw.Draw(t)
    x = W / 2 - 250
    for ch in "STORIES":
        dt.text((x + 36, 420), ch, font=small, fill=255, anchor="mm")
        x += 76
    capa(t, Image.new("RGB", (W, H), (104, 214, 128)), 9)
    return o.crop(o.getbbox())


vi.title = title
_main_struct = vi.struct.pack_into


def main():
    # El indice conserva el tamano que espera el motor (siete fichas): las seis que sobran van a cero
    raws = {w: vi.ttf(w) for w in ("500", "700")}
    ic, T = vi.icons(), title(raws["700"])
    S1, S2 = Image.open(os.path.join(vi.ASSETS, "png/arranque_s.png")), Image.open(os.path.join(vi.ASSETS, "png/arranque_sunplay.png"))
    (w, h), sizes = vi.SETS[0]
    letra = vi.one(raws, sizes, h / 240, ic, T)
    at, pic = vi.pictures([(S1, 58), (S2, 19)], h / 240)
    logo = vi.struct.pack("<2I", *(8 + a for a in at)) + pic
    out = bytearray(vi.struct.pack("<4I", 0x4E494256, 1, len(letra), len(logo)) + b"\0" * 24 * 7)
    donde = []
    for b in (letra, logo):
        while len(out) % 512:
            out.append(0)
        donde += [len(out), len(b)]
        out += b
    vi.struct.pack_into("<2H4I4x", out, 16, w, h, *donde)
    open(sys.argv[1], "wb").write(out)
    print(f"interfaz.bin: {len(out) // 1024} KB; {len(vi.CHARS)} letras x 3 a 400 x 240, {len(ic)} iconos")
    if len(sys.argv) > 2:
        T.save(sys.argv[2])


if __name__ == "__main__":
    main()
