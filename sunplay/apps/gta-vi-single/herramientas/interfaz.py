#!/usr/bin/env python3
"""Letra, iconos y rotulos de la interfaz: interfaz.bin.  Uso: interfaz.py SALIDA.bin [MUESTRA.png]

Un juego completo por cada resolucion del juego: la interfaz se dibuja en la misma imagen que el mundo, asi que a 400x240 la letra tiene que estar
hecha para 400x240 y no ser la de 800x480 encogida. La consola solo tiene uno en memoria, el de la resolucion elegida, y lee otro al cambiar.

En las pequenas, cada letra se encaja en los pixeles: la linea de base, la altura de la x, la de las mayusculas y los rabos caen justo entre dos filas, y
el palo izquierdo empieza en una columna entera. Sin eso, a diez pixeles todo sale gris. Los iconos se dibujan a su tamano desde el trazo original.

Todo se guarda con transparencia de 4 bits. La letra es Figtree (SIL OFL, sunplay/assets/fonts), la de SunPlay OS; iconos y titulo son dibujos propios."""
import io
import math
import os
import struct
import sys

import numpy as np
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.join(HERE, "../../../assets")
# Resoluciones, en el orden de kScreenMode (game/render.h), y tamano en pixeles de las tres letras: texto, titulos de menu y grande. Abajo del todo van algo
# mayores de lo que les tocaria (9 en vez de 8): por debajo de cinco pixeles de altura de la x no se lee
SETS = [((320, 192), (9, 12, 18)), ((360, 216), (10, 12, 20)), ((400, 240), (10, 13, 21)), ((480, 288), (12, 15, 25)), ((600, 360), (14, 19, 32)), ((640, 384), (15, 20, 34)), ((800, 480), (19, 25, 42))]
WEIGHT = ("500", "700", "700")
CHARS = [chr(c) for c in range(32, 127)] + list("¡¿áéíóúüñÁÉÍÓÚÜÑ°·—…«»€©ºª×→←↑↓")


def ttf(weight):
    f = TTFont(os.path.join(ASSETS, f"fonts/figtree-latin-{weight}-normal.woff"))
    f.flavor = None
    o = io.BytesIO()
    f.save(o)
    return o.getvalue()


def pack4(im):
    w, h = im.size
    p = im.load()
    out = bytearray()
    for y in range(h):
        for x in range(0, w, 2):
            a = (p[x, y] + 8) // 17
            b = (p[x + 1, y] + 8) // 17 if x + 1 < w else 0
            out.append(a | b << 4)
    return bytes(out)


# ---- Iconos: rejilla de 24, trazo blanco -------------------------------------------------------------------
K = 16


class Pen:
    def __init__(self):
        self.im = Image.new("L", (24 * K, 24 * K), 0)
        self.d = ImageDraw.Draw(self.im)

    def s(self, v): return [tuple(q * K for q in p) for p in v]
    def line(self, *p, w=2, c=255):
        q = self.s(p)
        self.d.line(q, fill=c, width=int(w * K), joint="curve")
        for x, y in (q[0], q[-1]): self.d.ellipse([x - w * K / 2, y - w * K / 2, x + w * K / 2, y + w * K / 2], fill=c)
    def poly(self, *p, c=255): self.d.polygon(self.s(p), fill=c)
    def rect(self, x0, y0, x1, y1, r=1.5, c=255, w=0): self.d.rounded_rectangle([x0 * K, y0 * K, x1 * K, y1 * K], r * K, fill=c if not w else None, outline=c if w else None, width=int(w * K))
    def oval(self, x, y, r, c=255, w=0, ry=None):
        ry = ry or r
        self.d.ellipse([(x - r) * K, (y - ry) * K, (x + r) * K, (y + ry) * K], fill=c if not w else None, outline=c if w else None, width=int(w * K))
    def arc(self, x, y, r, a, b, w=2, c=255): self.d.arc([(x - r) * K, (y - r) * K, (x + r) * K, (y + r) * K], a, b, fill=c, width=int(w * K))


def icons():
    out = []

    def icon(f):
        p = Pen()
        f(p)
        out.append(p.im)
    icon(lambda p: (p.rect(6, 3, 18, 21, 1), p.rect(8, 5, 16, 19, .5, 0), p.poly((8, 5), (13.5, 7), (13.5, 21), (8, 19)), p.oval(12, 13, .9, 0)))                          # puerta
    icon(lambda p: (p.rect(3, 11, 21, 17, 2), p.poly((6, 11), (8, 6), (16, 6), (18, 11)), p.poly((8, 10.6), (9.2, 7.6), (14.8, 7.6), (16, 10.6), c=0), p.oval(7.5, 17, 2.4), p.oval(16.5, 17, 2.4), p.oval(7.5, 17, 1, 0), p.oval(16.5, 17, 1, 0)))   # coche
    icon(lambda p: (p.rect(3, 4, 21, 16, 4), p.poly((8, 15), (8, 21), (14, 15)), p.oval(8, 10, 1.2, 0), p.oval(12, 10, 1.2, 0), p.oval(16, 10, 1.2, 0)))                 # hablar
    icon(lambda p: (p.rect(7, 2, 17, 22, 2.4), p.rect(8.6, 5, 15.4, 17.5, .6, 0), p.oval(12, 19.7, 1, 0)))                                                               # telefono
    icon(lambda p: (p.poly((3, 6), (9, 3.5), (9, 18), (3, 20.5)), p.poly((10, 3.5), (15, 6), (15, 20.5), (10, 18)), p.poly((16, 6), (21, 3.5), (21, 18), (16, 20.5))))    # mapa
    icon(lambda p: (p.rect(4, 3, 13, 21, 1, w=2), p.line((10, 12), (20, 12)), p.line((16, 8), (20, 12), (16, 16))))                                                      # salir
    icon(lambda p: (p.rect(9, 10, 18, 20, 3), *[p.line((x, 12), (x, y), w=2.1) for x, y in ((10, 5), (12.7, 3.6), (15.3, 4.4), (17.4, 6.6))], p.line((9.6, 15), (5.6, 11.4), w=2.4)))  # mano
    icon(lambda p: (p.line((7, 3), (7, 14), (17, 14), w=2.4), p.line((7, 14), (7, 21), w=2), p.line((17, 14), (17, 21), w=2)))                                           # sentarse
    icon(lambda p: (p.line((3, 5), (3, 20), w=2.2), p.rect(3, 12, 21, 17, 1), p.line((21, 13), (21, 20), w=2.2), p.rect(5, 8, 10.5, 11.4, 1.4)))                          # cama
    icon(lambda p: (p.line((2, 4), (5.5, 4), (8, 15), (18.5, 15), w=2), p.poly((6, 6), (21, 6), (18.8, 13.4), (7.6, 13.4)), p.oval(9, 19, 1.9), p.oval(17, 19, 1.9)))      # comprar
    icon(lambda p: (p.rect(4, 3, 14, 21, 1.4), p.rect(6, 5, 12, 10, .4, 0), p.line((14, 12), (17, 12), (17, 18), (20, 18), (20, 9), (17, 6), w=1.8)))                     # combustible
    icon(lambda p: (p.line((5, 19), (14, 10), w=4), p.oval(16.5, 7.5, 5), p.poly((15.2, 8.8), (17.6, 2), (23, 6.4), c=0)))                                              # taller
    icon(lambda p: (p.rect(4, 3, 20, 18, 2.4), p.rect(6, 5.5, 18, 11.5, .6, 0), p.oval(8, 14.8, 1.2, 0), p.oval(16, 14.8, 1.2, 0), p.rect(5.5, 17, 8.5, 21, .6), p.rect(15.5, 17, 18.5, 21, .6)))   # autobus
    icon(lambda p: (p.line((4, 20), (4, 8), (15, 4), w=2.4), p.line((15, 4), (15, 11), w=1.6), p.arc(15, 13, 2.2, -90, 150, 1.8), p.rect(2, 18, 12, 21, .8)))             # grua
    icon(lambda p: (p.rect(5, 7, 19, 17, 3.4), *[p.line((x, 8), (x, 12), w=.9, c=0) for x in (8.6, 12, 15.4)], p.rect(7, 16, 16, 21, 1), p.line((6, 14.4), (12, 14.4), w=1.1, c=0)))   # punos
    icon(lambda p: (p.poly((3, 8), (12, 3.5), (21, 8), (21, 17), (12, 21.5), (3, 17)), p.line((3.4, 8.4), (12, 12.6), (20.6, 8.4), w=1.3, c=0), p.line((12, 12.6), (12, 21), w=1.3, c=0)))        # caja
    icon(lambda p: (p.oval(12, 7, 3), p.line((12, 11), (12, 20), w=4), p.line((11, 13), (5, 10), (5, 3), w=2), p.line((13, 13), (19, 10), (19, 3), w=2)))                 # rendirse
    icon(lambda p: (p.line((4, 8), (18, 8), w=2), p.line((14, 4), (18.5, 8), (14, 12), w=2), p.line((20, 16), (6, 16), w=2), p.line((10, 12), (5.5, 16), (10, 20), w=2)))  # cambiar
    icon(lambda p: (p.rect(2, 7, 22, 20, 2.4), p.rect(8, 4, 16, 9, 1.2), p.oval(12, 13.4, 4.4, 0), p.oval(12, 13.4, 2.6)))                                                 # foto
    icon(lambda p: p.poly(*[(12 + (10 if i % 2 == 0 else 4.2) * math.sin(i * math.pi / 5), 12.6 - (10 if i % 2 == 0 else 4.2) * math.cos(i * math.pi / 5)) for i in range(10)]))   # estrella
    icon(lambda p: p.line((4, 12.5), (10, 18), (20, 6), w=3))                                                                                                              # hecho
    icon(lambda p: (p.arc(12, 12.5, 7.6, -50, 250, 2.4), p.poly((13.5, 1.6), (21, 5.6), (14.4, 10.6))))                                                                   # repetir
    icon(lambda p: (p.line((5, 5), (19, 19), w=3), p.line((19, 5), (5, 19), w=3)))                                                                                          # dejar
    icon(lambda p: (p.oval(12, 12, 9, w=2.2), p.line((12, 6.6), (12, 12.4), (16, 14.6), w=2)))                                                                              # reloj
    icon(lambda p: (p.oval(8, 9, 4.7), p.oval(16, 9, 4.7), p.poly((3.9, 11.3), (20.1, 11.3), (12, 21))))                                                                    # salud
    icon(lambda p: (p.poly((12, 2), (20.5, 5), (20, 13), (12, 22), (4, 13), (3.5, 5)), p.poly(*[(12 + (4.6 if i % 2 == 0 else 2) * math.sin(i * math.pi / 5), 11 - (4.6 if i % 2 == 0 else 2) * math.cos(i * math.pi / 5)) for i in range(10)], c=0)))  # policia
    icon(lambda p: (p.rect(2, 4, 22, 17, 1.6), p.rect(4, 6, 20, 15, .6, 0), p.rect(8, 18.4, 16, 20.6, .8)))                                                                # tele
    icon(lambda p: (p.rect(6, 2, 18, 22, 1.8), p.line((6, 9), (18, 9), w=1.3, c=0), p.line((9, 5), (9, 7), w=1.3, c=0), p.line((9, 11.4), (9, 15), w=1.3, c=0)))            # nevera
    icon(lambda p: (p.poly((12, 2.5), (18.4, 13), (5.6, 13)), p.oval(12, 14.6, 6.4), p.arc(12, 14.6, 3.8, 20, 100, 1.5, 0)))                                                # lavarse
    icon(lambda p: (p.arc(12, 6, 2.6, -180, 60, 1.7), p.line((12, 8.6), (12, 10.6), w=1.7), p.line((12, 10.4), (3, 17.4), (21, 17.4), (12, 10.4), w=2)))                    # armario
    icon(lambda p: (p.rect(4, 8, 20, 21, 2.4), p.arc(12, 8.4, 4, 180, 360, 1.9), p.line((4, 13.6), (20, 13.6), w=1.3, c=0)))                                                # bolsa
    icon(lambda p: (p.rect(3, 4, 21, 20, 1), p.line((6, 8), (11, 8), w=1.3, c=0), p.line((6, 12), (18, 12), w=1.3, c=0), p.line((6, 16), (14, 16), w=1.3, c=0), p.oval(17, 7.8, 1.6, 0)))  # plan
    # Lugares del mapa
    icon(lambda p: (p.rect(5, 3, 14, 21, 1.4), p.rect(7, 5.4, 12, 10, .4, 0), p.line((14, 11), (17, 11), (17, 17.4), (20, 17.4), (20, 8), w=1.8)))                          # gasolinera
    icon(lambda p: (p.poly((12, 2.5), (22, 11.5), (2, 11.5)), p.rect(5, 11, 19, 21, .6), p.rect(10, 14.4, 14, 21, .3, 0)))                                                  # vivienda
    icon(lambda p: (p.line((2, 4), (5.5, 4), (8, 15), (18.5, 15), w=2), p.poly((6, 6), (21, 6), (18.8, 13.4), (7.6, 13.4)), p.oval(9, 19, 1.9), p.oval(17, 19, 1.9)))      # tienda
    icon(lambda p: p.poly((8, 3), (10, 5), (14, 5), (16, 3), (22, 7), (19.6, 12), (17, 10.6), (17, 21), (7, 21), (7, 10.6), (4.4, 12), (2, 7)))                             # ropa
    icon(lambda p: (p.rect(4, 7, 16, 18, 2.6), p.arc(16.4, 11.6, 3.6, -100, 100, 1.9), p.line((3.4, 20.6), (17, 20.6), w=1.7), p.line((8, 2.4), (8, 5), w=1.4), p.line((12, 2.4), (12, 5), w=1.4)))   # cafe
    icon(lambda p: (p.line((7, 3), (7, 21), w=2.2), *[p.line((x, 3), (x, 8.4), w=1.4) for x in (4.6, 9.4)], p.line((4.6, 9), (9.4, 9), w=1.8), p.poly((15, 3), (19.4, 6.4), (19.4, 13.4), (15, 13.4)), p.line((16.2, 12), (16.2, 21), w=2.2)))   # restaurante
    icon(lambda p: (p.line((5, 19), (14, 10), w=4), p.oval(16.5, 7.5, 5), p.poly((15.2, 8.8), (17.6, 2), (23, 6.4), c=0)))                                              # taller
    icon(lambda p: (p.rect(3, 11, 21, 17, 2), p.poly((6, 11), (8, 6), (16, 6), (18, 11)), p.oval(7.5, 17, 2.4), p.oval(16.5, 17, 2.4), p.oval(7.5, 17, 1, 0), p.oval(16.5, 17, 1, 0)))             # concesionario
    icon(lambda p: (p.rect(3, 3, 21, 21, 3), p.rect(10, 6, 14, 18, .4, 0), p.rect(6, 10, 18, 14, .4, 0)))                                                                   # hospital
    icon(lambda p: p.poly((12, 2), (20.5, 5), (20, 13), (12, 22), (4, 13), (3.5, 5)))                                                                                       # comisaria
    icon(lambda p: (p.poly((12, 2.4), (22, 8), (2, 8)), *[p.rect(x, 9.4, x + 2.8, 17.6, .3) for x in (4, 8.4, 12.8, 17.2)], p.rect(2.6, 18.8, 21.4, 21.4, .4)))            # banco
    icon(lambda p: (p.line((5, 12), (19, 12), w=2.4), *[p.rect(x, 6, x + 3, 18, 1) for x in (3.6, 17.4)], *[p.rect(x, 8.4, x + 2, 15.6, .8) for x in (1.2, 20.8)]))         # gimnasio
    icon(lambda p: (p.rect(3, 11, 21, 18, 2), p.poly((6, 11), (8, 7), (16, 7), (18, 11)), p.rect(9.4, 3.4, 14.6, 6.4, .6), p.oval(7.5, 18, 2), p.oval(16.5, 18, 2)))        # taxi
    icon(lambda p: (p.poly((3, 4), (21, 4), (12, 13.6)), p.line((12, 12), (12, 20), w=2), p.line((7.6, 20.4), (16.4, 20.4), w=2)))                                           # bar
    icon(lambda p: (p.line((3, 5), (3, 20), w=2.2), p.rect(3, 12, 21, 17, 1), p.line((21, 13), (21, 20), w=2.2), p.rect(5, 8, 10.5, 11.4, 1.4)))                          # motel
    icon(lambda p: (p.rect(5, 2.4, 19, 21.6, .8), *[p.rect(x, y, x + 2.4, y + 2.4, .2, 0) for x in (7.4, 14.2) for y in (5, 9.6, 14.2)]))                                   # oficina
    icon(lambda p: (p.line((12, 7), (12, 20), w=2.2), p.oval(12, 4.8, 2.4, w=1.7), p.line((8, 10), (16, 10), w=1.8), p.arc(12, 13, 7.6, 10, 170, 2.2)))                     # varadero
    icon(lambda p: (p.line((6, 3), (6, 21), w=2.2), p.poly((7, 3.4), (20, 7.6), (7, 12.6))))                                                                                 # objetivo
    icon(lambda p: (p.oval(12, 9.4, 6.8), p.poly((6, 12.8), (18, 12.8), (12, 22)), p.oval(12, 9.4, 2.7, 0)))                                                                  # marcador
    icon(lambda p: (p.oval(12, 12, 10, ry=6), p.oval(12, 12, 3.9, 0), p.oval(12, 12, 2)))                                                                                     # mirador
    icon(lambda p: (p.oval(12, 7.4, 4.4), p.rect(4, 13, 20, 24, 5)))                                                                                                         # Jason
    icon(lambda p: (p.oval(12, 7.4, 4.2), p.poly((15, 4), (20.4, 6.4), (18.4, 12.6), (15.4, 9)), p.poly((12, 11), (20, 23), (4, 23))))                                       # Lucia
    icon(lambda p: (p.rect(3, 3, 21, 21, 2), p.rect(7, 3, 16, 9.4, .4, 0), p.rect(12.4, 4.2, 14.6, 8, .3), p.rect(6.4, 13, 17.6, 21, .4, 0)))                               # guardar
    icon(lambda p: (p.line((12, 3), (12, 20), w=2), p.poly((12, 1), (15, 5.4), (9, 5.4)), p.line((12, 16), (6.6, 12), (6.6, 9), w=1.7), p.line((12, 14), (17.4, 10.6), (17.4, 7), w=1.7), p.oval(6.6, 8, 1.8), p.rect(15.8, 4, 19, 7.2, .2), p.oval(12, 20, 2.2)))   # usb
    icon(lambda p: (p.oval(12, 12, 9.4, w=2.2), p.oval(12, 12, 2.6), p.line((3.6, 11), (9.6, 12), w=1.9), p.line((20.4, 11), (14.4, 12), w=1.9), p.line((12, 14), (12, 20.6), w=1.9)))   # volante
    icon(lambda p: (p.poly((3, 9), (7, 9), (12.4, 4), (12.4, 20), (7, 15), (3, 15)), p.arc(12.6, 12, 4.6, -50, 50, 1.8), p.arc(12.6, 12, 8.4, -50, 50, 1.8)))               # sonido
    icon(lambda p: p.poly((12, 2.4), (18.6, 21), (12, 16.8), (5.4, 21)))                                                                                                      # flecha del jugador
    icon(lambda p: (p.rect(2, 7, 22, 12, 1), p.poly((5, 11), (11, 11), (8.6, 20), (3.4, 20)), p.line((11, 12), (13.6, 15.4), (16, 12), w=1.4), p.rect(4, 5, 8, 8, .6)))   # armeria
    return out


def rgba_piece(im, w, h):
    im = im.convert("RGBA").resize((w, h), Image.LANCZOS)
    rgb = bytearray()
    p = im.load()
    for y in range(h):
        for x in range(w):
            r, g, b, a = p[x, y]
            if a: r, g, b = min(255, r), min(255, g), min(255, b)
            rgb += struct.pack("<H", (r >> 3) << 11 | (g >> 2) << 5 | b >> 3)
    return struct.pack("<HH", w, h) + bytes(rgb) + pack4(im.getchannel("A"))


def title(raw):
    """Rotulo del juego: degradado de atardecer. Dibujo propio."""
    W, H = 1040, 460
    big, small = ImageFont.truetype(io.BytesIO(raw), 300), ImageFont.truetype(io.BytesIO(raw), 74)
    m = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(m)
    d.text((W / 2, 150), "GTA VI", font=big, fill=255, anchor="mm")
    grad = Image.new("RGB", (W, H))
    g = grad.load()
    stops = [(0, (255, 226, 150)), (.34, (255, 158, 104)), (.58, (244, 86, 128)), (1, (126, 60, 168))]
    for y in range(H):
        t = min(1, max(0, (y - 30) / 250))
        k = next(i for i in range(3) if t <= stops[i + 1][0])
        (a, ca), (b, cb) = stops[k], stops[k + 1]
        u = (t - a) / (b - a)
        c = tuple(int(ca[i] + (cb[i] - ca[i]) * u) for i in range(3))
        for x in range(W): g[x, y] = c
    face = grad
    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    out = m.filter(ImageFilter.MaxFilter(13))
    o = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    shadow.paste((22, 12, 40, 235), (0, 0), out)
    o.alpha_composite(shadow, (0, 0))
    lay = face.convert("RGBA")
    lay.putalpha(m)
    o.alpha_composite(lay)
    t = Image.new("L", (W, H), 0)
    ImageDraw.Draw(t).text((W / 2, 372), "THE SINGLE EDITION", font=small, fill=255, anchor="mm", features=None)
    halo = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    halo.paste((22, 12, 40, 225), (0, 0), t.filter(ImageFilter.MaxFilter(9)))
    o.alpha_composite(halo)
    lay = Image.new("RGBA", (W, H), (255, 236, 214, 255))
    lay.putalpha(t)
    o.alpha_composite(lay)
    return o.crop(o.getbbox())


# ---- Letra encajada en los pixeles ----
SS = 16                                        # cada pixel, de una letra dibujada 16 veces mayor


class Fitted:
    """Una letra a `px` pixeles con sus alturas llevadas a filas enteras."""

    def __init__(self, raw, px):
        self.px, self.big = px, ImageFont.truetype(io.BytesIO(raw), px * SS)
        top = lambda ch: -self.big.getbbox(ch, anchor="ls")[1] / SS
        xh, cap, asc, high, low = top("x"), top("H"), top("l"), top("\u00c1"), self.big.getbbox("p", anchor="ls")[3] / SS
        X = max(5, round(xh))
        C = max(X + 2, round(cap))
        A = max(C, round(asc))
        H = max(A + 1 if high > asc else A, C + 2, round(high))
        L = max(2, round(low))
        self.src, self.dst = [-low * 1.6, -low, 0, xh, cap, asc + .01, high, high * 1.4], [-L * 1.6, -L, 0, X, C, A + .01, H, H * 1.4]
        self.asc, self.desc = H, L

    def glyph(self, ch):
        """(imagen, x, y, avance en cuartos): x e y del recuadro respecto al origen de la letra"""
        b = self.big.getbbox(ch, anchor="ls")
        adv = self.big.getlength(ch) / SS
        if b[2] <= b[0] or b[3] <= b[1]: return None, 0, 0, adv
        im = Image.new("L", (b[2] - b[0], b[3] - b[1]), 0)
        ImageDraw.Draw(im).text((-b[0], -b[1]), ch, font=self.big, fill=255, anchor="ls")
        a = np.asarray(im, dtype=np.float64) / 255
        up = lambda y: np.interp(y, self.src, self.dst)          # altura en pixeles sueltos -> altura encajada
        back = lambda y: np.interp(y, self.dst, self.src)
        t, d = up(-b[1] / SS), up(-b[3] / SS)
        y1, y0 = int(math.ceil(t - .02)), int(math.floor(d + .02))
        w = max(1, int(math.ceil(a.shape[1] / SS - .12)))
        cum = np.vstack([np.zeros((1, a.shape[1])), np.cumsum(a, axis=0)])

        def at(y):                                               # tinta acumulada por columnas hasta esa altura
            q = min(max(-b[1] - y * SS, 0), a.shape[0])
            k = min(int(q), a.shape[0] - 1)
            return cum[k] + (cum[k + 1] - cum[k]) * (q - k)
        rows = []
        for r in range(y1, y0, -1):                              # cada fila, la media de lo que le toca
            hi, lo = back(r), back(r - 1)
            rows.append((at(lo) - at(hi)) / max(1e-6, (hi - lo) * SS))
        a = np.array(rows)
        a = np.pad(a, ((0, 0), (0, w * SS - a.shape[1] if w * SS > a.shape[1] else 0)))
        wide = a.shape[1] / w                                    # el palo izquierdo, al principio de un pixel
        a = np.array([a[:, int(round(i * wide)):int(round((i + 1) * wide))].mean(axis=1) for i in range(w)]).T
        while a.shape[1] > 1 and a[:, -1].max() < .24: a = a[:, :-1]   # una columna casi vacia solo separa de la siguiente
        a = np.clip(a * 1.12, 0, 1) ** .80                       # algo mas de cuerpo: sobre la imagen en movimiento la letra fina se pierde
        return Image.fromarray(np.round(a * 255).astype("uint8")), int(round(b[0] / SS)), -y1, adv


def letters(raw, px, fit):
    """Letra entera: (ascendente, alto de linea, [(codigo, w, h, x, y, avance, imagen)])"""
    out = []
    if fit:
        F = Fitted(raw, px)
        for ch in CHARS:
            im, x, y, adv = F.glyph(ch)
            if im is None:
                out.append((ord(ch), 0, 0, 0, 0, max(3, round(max(adv, px * .27))) * 4 if px < 17 else round(max(adv, px * .28) * 4), None))
                continue
            x = max(x, 0) if ch != "j" else x
            # En las pequenas, avances de pixeles enteros: con fracciones, unas letras se juntan y otras se separan. Y siempre un pixel libre detras
            q = max(round(adv), x + im.size[0] + (1 if ch.isalnum() else 0)) * 4 if px < 17 else max(round(adv * 4), (x + im.size[0]) * 4 + 2)
            out.append((ord(ch), *im.size, x, y, q, im))
        return F.asc, F.asc + F.desc + 1, out
    f = ImageFont.truetype(io.BytesIO(raw), px)
    asc, desc = f.getmetrics()
    for ch in CHARS:
        box = f.getbbox(ch, anchor="ls")
        gw, gh = max(0, box[2] - box[0]), max(0, box[3] - box[1])
        im = None
        if gw and gh:
            im = Image.new("L", (gw, gh), 0)
            ImageDraw.Draw(im).text((-box[0], -box[1]), ch, font=f, fill=255, anchor="ls")
            im = im.point(lambda v: min(255, int(255 * (v / 255) ** .88)))
        out.append((ord(ch), gw, gh, box[0], box[1], min(255, max(4, round(f.getlength(ch) * 4), round(px * .31 * 4) if ch == " " else 4)), im))
    return asc, asc + desc, out


def pictures(ims, s):
    blob, at = bytearray(), []
    for im, h in ims:
        hh = round(h * s)
        while len(blob) % 4: blob.append(0)
        at.append(len(blob))
        blob += rgba_piece(im, round(hh * im.width / im.height), hh)
    return at, bytes(blob)


def one(raws, sizes, s, ic, T):
    """Juego de una resolucion: cabecera, tablas y dibujos. Lo lee Art::open (game/ui/art.cpp)"""
    blob = bytearray()
    fonts = []
    for w, px in zip(WEIGHT, sizes):
        asc, h, gl = letters(raws[w], px, s < 2)
        g = []
        for c, gw, gh, x, y, adv, im in gl:
            g.append((c, gw, gh, x, y, min(255, adv), len(blob)))
            if im is not None: blob += pack4(im)
        fonts.append((asc, h, g))
    size = (round(15 * s), max(8, round(7.5 * s)))               # iconos: el normal y el de los mapas
    icon_ofs = []
    for z in size:
        for im in ic:
            icon_ofs.append(len(blob))
            blob += pack4(im.resize((z, z), Image.LANCZOS))
    while len(blob) % 4: blob.append(0)
    at, pic = pictures([(T, 82)], s)
    images = [len(blob) + a for a in at]
    blob += pic
    n = len(CHARS)
    head = struct.pack("<IHHHH3BB", 0x33495556, n, len(ic), len(images), len(fonts), size[0], size[1], 0, 0)
    table = b"".join(struct.pack("<BB2x", a, h) + b"".join(struct.pack("<HBBbbBxI", *q) for q in g) for a, h, g in fonts)
    table += struct.pack(f"<{len(icon_ofs)}I", *icon_ofs) + struct.pack(f"<{len(images)}I", *images)
    out = bytearray(head + table)
    while len(out) % 16 != 8: out += b"\0"
    return struct.pack("<II", len(out) + 8, len(out) + 8 + len(blob)) + bytes(out) + bytes(blob)


def main():
    raws = {w: ttf(w) for w in ("500", "700")}
    ic, T = icons(), title(raws["700"])
    S1 = Image.open(os.path.join(ASSETS, "png/arranque_s.png"))
    S2 = Image.open(os.path.join(ASSETS, "png/arranque_sunplay.png"))
    sets, logos = [], []
    for (w, h), sizes in SETS:
        sets.append(one(raws, sizes, h / 240, ic, T))
        at, pic = pictures([(S1, 58), (S2, 19)], h / 240)        # solo se ven al arrancar: van aparte y no ocupan sitio despues
        logos.append(struct.pack("<2I", *(8 + a for a in at)) + pic)
    out = bytearray(struct.pack("<4I", 0x4E494256, len(SETS), max(map(len, sets)), max(map(len, logos))) + b"\0" * 24 * len(SETS))
    for i, ((w, h), _) in enumerate(SETS):
        where = []
        for b in (sets[i], logos[i]):
            while len(out) % 512: out.append(0)
            where += [len(out), len(b)]
            out += b
        struct.pack_into("<2H4I4x", out, 16 + 24 * i, w, h, *where)
    open(sys.argv[1], "wb").write(out)
    print(f"interfaz.bin: {len(out) // 1024} KB, {len(SETS)} resoluciones, la mayor {max(map(len, sets)) // 1024} KB; {len(CHARS)} letras x 3, {len(ic)} iconos")
    if len(sys.argv) > 2:                                        # las letras de cada resolucion, ampliadas como las amplia la pantalla
        m = Image.new("RGB", (1200, 40 + 110 * len(SETS)), (40, 60, 90))
        y = 10
        for (w, h), sizes in SETS:
            line = Image.new("RGB", (w * 3 // 2, 60 * h // 240), (40, 60, 90))
            x0 = 0
            for f, px in enumerate(sizes[:2]):
                asc, _, gl = letters(raws[WEIGHT[f]], px, h < 480)
                t = {chr(q[0]): q for q in gl}
                x = 4 * 4
                for ch in "La bahía amanece. ¿Jason y Lucía? 1.234 $ Configuración":
                    _, gw, gh, gx, gy, adv, im = t[ch]
                    if im is not None: line.paste((255, 255, 255), ((x >> 2) + gx, f * 24 * h // 240 + 4 + asc + gy), im)
                    x += adv
            k = 480 // h if 480 % h == 0 else 480 / h
            m.paste(line.resize((round(line.width * k), round(line.height * k)), Image.NEAREST), (10, y))
            y += 110
        m.save(sys.argv[2])


if __name__ == "__main__":
    main()
