#!/usr/bin/env python3
"""Portada e icono: imagenes del propio juego y su rotulo.

    LIMPIO=1 build/sim_sjl/prueba_escenas RAIZ CARPETA 12      deja CARPETA/e12_0.ppm: el cerro, al caer la tarde
    python3 arte/portada.py CARPETA"""
import io
import pathlib
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

D = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(D.parent / "herramientas"))
import interfaz  # noqa: E402


def shade(im, top, bottom):
    """Oscurece arriba y abajo para que el rotulo se lea."""
    a = np.asarray(im).astype(float)
    y = np.linspace(0, 1, a.shape[0])[:, None, None]
    return Image.fromarray((a * (1 - top * np.clip(1 - y / .45, 0, 1) - bottom * np.clip((y - .55) / .45, 0, 1))).clip(0, 255).astype("uint8"))


F = pathlib.Path(sys.argv[1])
letra = interfaz.vi.ttf("700")
shot = Image.open(F / "e12_0.ppm")                                   # 400 x 240
big = shot.resize((640, 384), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1.4, 60, 2))
cover = shade(big.crop((0, 0, 640, 360)), .30, .35).convert("RGBA")
t = interfaz.title(letra).convert("RGBA")
w = 420
t = t.resize((w, round(t.height * w / t.width)), Image.LANCZOS)
cover.alpha_composite(t, ((640 - w) // 2, 10))
cover.convert("RGB").save(D / "cover.png", optimize=True)

i = shade(Image.open(F / "e12_0.ppm").crop((150, 20, 370, 240)).resize((512, 512), Image.LANCZOS), .2, .75).convert("RGBA")
m = Image.new("L", (512, 512), 0)
d = ImageDraw.Draw(m)
d.text((256, 330), "SJL", font=ImageFont.truetype(io.BytesIO(letra), 250), fill=255, anchor="mm")
halo = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
halo.paste((14, 30, 26, 235), (0, 0), m.filter(ImageFilter.MaxFilter(21)))
i.alpha_composite(halo)
y = np.clip((np.arange(512) - 240) / 180, 0, 1)[:, None]
grad = np.zeros((512, 512, 4), "uint8")
grad[..., :3] = ((1 - y) * np.array([255, 224, 120]) + y * np.array([232, 104, 60]))[:, None, :]
g = Image.fromarray(grad)
g.putalpha(m)
i.alpha_composite(g)
m2 = Image.new("L", (512, 512), 0)
d = ImageDraw.Draw(m2)
f = ImageFont.truetype(io.BytesIO(letra), 74)
for k, ch in enumerate("STORIES"):
    d.text((256 + (k - 3) * 64, 464), ch, font=f, fill=255, anchor="mm")
halo = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
halo.paste((14, 30, 26, 235), (0, 0), m2.filter(ImageFilter.MaxFilter(13)))
i.alpha_composite(halo)
v = Image.new("RGBA", (512, 512), (104, 214, 128, 255))
v.putalpha(m2)
i.alpha_composite(v)
i.convert("RGB").resize((128, 128), Image.LANCZOS).filter(ImageFilter.UnsharpMask(.8, 60, 2)).save(D / "icon.png", optimize=True)
