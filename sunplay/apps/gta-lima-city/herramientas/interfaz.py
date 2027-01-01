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
    """GTA y, debajo, LIMA CITY: oro del Cercado arriba, y abajo el naranja y el magenta de una puesta de sol en la Costa Verde. Dibujo propio."""
    W, H = 1240, 560
    big, mid = (ImageFont.truetype(io.BytesIO(raw), n) for n in (290, 196))

    def degradado(stops, y0, y1):
        grad = Image.new("RGB", (1, H))
        for y in range(H):
            t = min(1, max(0, (y - y0) / (y1 - y0)))
            k = next(i for i in range(len(stops) - 1) if t <= stops[i + 1][0])
            (a, ca), (b, cb) = stops[k], stops[k + 1]
            u = (t - a) / (b - a)
            grad.putpixel((0, y), tuple(int(ca[i] + (cb[i] - ca[i]) * u) for i in range(3)))
        return grad.resize((W, H))
    o = Image.new("RGBA", (W, H), (0, 0, 0, 0))

    def capa(mask, paint, r):
        halo = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        halo.paste((26, 14, 40, 240), (0, 0), mask.filter(ImageFilter.MaxFilter(r)))
        o.alpha_composite(halo)
        lay = paint.convert("RGBA")
        lay.putalpha(mask)
        o.alpha_composite(lay)

    m = Image.new("L", (W, H), 0)
    ImageDraw.Draw(m).text((W / 2, 140), "GTA", font=big, fill=255, anchor="mm")
    capa(m, degradado([(0, (255, 250, 226)), (.45, (255, 222, 132)), (1, (246, 164, 62))], 40, 240), 15)
    t = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(t)
    letras, hueco = "LIMA CITY", 14
    x = W / 2 - (sum(d.textlength(c, font=mid) for c in letras) + hueco * (len(letras) - 1)) / 2
    for c in letras:
        d.text((x, 386), c, font=mid, fill=255, anchor="lm")
        x += d.textlength(c, font=mid) + hueco
    capa(t, degradado([(0, (255, 214, 120)), (.42, (255, 138, 76)), (.75, (236, 72, 110)), (1, (168, 44, 130))], 312, 458), 15)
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
    # Detras de los logotipos, la portada a pantalla completa, en RGB565: se ve mientras carga. Su sitio va en el hueco libre del indice
    logo += b"\0" * (-len(logo) % 16)
    sitio = len(logo)
    q = Image.open(os.path.join(AQUI, "../arte/carga.png")).convert("RGB")
    assert q.size == (w, h)
    q = q.tobytes()
    logo += b"".join(vi.struct.pack("<H", (q[i] >> 3) << 11 | (q[i + 1] >> 2) << 5 | q[i + 2] >> 3) for i in range(0, len(q), 3))
    out = bytearray(vi.struct.pack("<4I", 0x4E494256, 1, len(letra), len(logo)) + b"\0" * 24 * 7)
    donde = []
    for b in (letra, logo):
        while len(out) % 512:
            out.append(0)
        donde += [len(out), len(b)]
        out += b
    vi.struct.pack_into("<2H5I", out, 16, w, h, *donde, sitio)
    open(sys.argv[1], "wb").write(out)
    print(f"interfaz.bin: {len(out) // 1024} KB; {len(vi.CHARS)} letras x 3 a 400 x 240, {len(ic)} iconos")
    if len(sys.argv) > 2:
        T.save(sys.argv[2])


if __name__ == "__main__":
    main()
