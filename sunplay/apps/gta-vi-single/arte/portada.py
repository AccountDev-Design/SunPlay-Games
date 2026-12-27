#!/usr/bin/env python3
"""Portada e icono: una imagen del propio juego y el rotulo de su menu.

    LIMPIO=1 build/sim_vi/prueba_escenas RAIZ CARPETA 0      deja CARPETA/e00_6.ppm y e00_7.ppm
    python3 arte/portada.py CARPETA"""
import pathlib
import sys

import numpy as np
from PIL import Image, ImageFilter

D = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(D.parent / "herramientas"))
import interfaz  # noqa: E402


def shade(im, top, bottom):
    """Oscurece arriba y abajo para que el rotulo se lea."""
    a = np.asarray(im).astype(float)
    y = np.linspace(0, 1, a.shape[0])[:, None, None]
    return Image.fromarray((a * (1 - top * np.clip(1 - y / .45, 0, 1) - bottom * np.clip((y - .6) / .4, 0, 1))).clip(0, 255).astype("uint8"))


shot = Image.open(pathlib.Path(sys.argv[1]) / "e00_7.ppm")          # 474 x 284
k = 640 / shot.width
big = shot.resize((640, round(shot.height * k)), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1.2, 60, 2))
cover = shade(big.crop((0, 12, 640, 372)), .30, .55).convert("RGBA")
t = interfaz.title(interfaz.ttf("700")).convert("RGBA")
w = 430
t = t.resize((w, round(t.height * w / t.width)), Image.LANCZOS)
cover.alpha_composite(t, ((640 - w) // 2, 360 - t.height - 14))
cover.convert("RGB").save(D / "cover.png", optimize=True)

i = shade(shot.crop((52, 40, 236, 224)).resize((128, 128), Image.LANCZOS), 0, .6).convert("RGBA")
w = 122
t = t.resize((w, round(t.height * w / t.width)), Image.LANCZOS)
i.alpha_composite(t, (3, 126 - t.height))
i.convert("RGB").save(D / "icon.png", optimize=True)
