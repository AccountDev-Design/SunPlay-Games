#!/usr/bin/env python3
"""Compone la portada y el icono con capturas del propio juego (320 x 180, RGB565 del simulador).

    portada.py TITULO.565 ESCENA.565     TITULO: su launcher; ESCENA: un plano de la introduccion

Es arte propio del proyecto, hecho con su motor y su rotulo; no es material oficial de terceros."""
import pathlib
import sys
import numpy as np
from PIL import Image, ImageFilter

O = pathlib.Path(__file__).resolve().parent


def load(f):
    a = np.fromfile(f, "<u2").reshape(180, 320).astype(np.uint32)
    return Image.fromarray(np.dstack([(a >> 11) * 255 // 31, (a >> 5 & 63) * 255 // 63, (a & 31) * 255 // 31]).astype("uint8"))


title, scene = load(sys.argv[1]), load(sys.argv[2])
t = np.asarray(title)[4:74].astype(int)
mask = Image.fromarray(((t.max(-1) > 150) * 255).astype("uint8"))
W, H = 640, 360
bg = scene.crop((20, 18, 276, 162)).resize((W, H), Image.LANCZOS).filter(ImageFilter.UnsharpMask(2, 120, 2))  # quita las franjas de cine
a = np.asarray(bg).astype(float)
y = np.linspace(0, 1, H)[:, None, None]
a = a * (1 - .5 * np.clip(1 - y / .55, 0, 1)) * (1 - .35 * np.clip((y - .75) / .25, 0, 1))
cover = Image.fromarray(a.astype("uint8"))
big, m = Image.fromarray(t.astype("uint8")).resize((W, 140), Image.NEAREST), mask.resize((W, 140), Image.NEAREST)
glow = Image.new("L", (W, H))
glow.paste(m, (0, 26))
cover.paste((255, 90, 150), (0, 0), glow.filter(ImageFilter.GaussianBlur(14)).point(lambda v: v * .55))
for d in (4, 3, 2, 1):
    cover.paste((28, 10, 44), (d, 26 + d), m)
cover.paste(big, (0, 26), m)
cover.save(O / "cover.png")
icon = scene.crop((170, 30, 290, 150)).resize((128, 128), Image.LANCZOS)
b = np.where(np.asarray(m))  # "P4", la parte baja del rotulo
p = m.crop((270, 70, 372, 140))
icon.paste((20, 8, 34), (16, 44), p), icon.paste(big.crop((270, 70, 372, 140)), (13, 41), p)
icon.save(O / "icon.png")
print("portada e icono escritos")
