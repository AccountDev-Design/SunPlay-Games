#!/usr/bin/env python3
"""Portada e icono de GTA LIMA CITY, a partir de la ilustracion de lima.py y del rotulo del juego.

    python3 arte/portada.py [GRANDE.png]      deja arte/cover.png (640 x 360), arte/carga.png (400 x 240, mientras carga) y arte/icon.png (128 x 128); GRANDE, la portada a 1920 x 1080

Necesita node con Playwright y Chromium, solo para pasar el dibujo vectorial a puntos."""
import io
import pathlib
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

D = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(D.parent / "herramientas"))
import interfaz  # noqa: E402

PINTA = """const {chromium}=require('playwright');(async()=>{const [,,svg,png,w,h]=process.argv;const b=await chromium.launch();const p=await b.newPage({viewport:{width:+w,height:+h}});
const s=require('fs').readFileSync(svg,'utf8').replace(/width="\\d+" height="\\d+"><defs>/,`width="${w}" height="${h}"><defs>`);await p.setContent(`<body style="margin:0">${s}</body>`);await p.screenshot({path:png});await b.close()})()"""


def lamina(w, h):
    with tempfile.TemporaryDirectory() as t:
        t = pathlib.Path(t)
        subprocess.run([sys.executable, D / "lima.py", t / "l.svg"], check=True)
        (t / "p.js").write_text(PINTA)
        subprocess.run(["node", t / "p.js", t / "l.svg", t / "l.png", str(w), str(h)], check=True)
        return Image.open(t / "l.png").convert("RGB")


letra = interfaz.vi.ttf("700")
big = lamina(1920, 1080)
t = interfaz.title(letra).convert("RGBA")


def compone(w, h, ancho, y):
    c = round(big.height * w / h)                    # mismo alto; si la pantalla es menos ancha, se recorta por los lados
    im = big.crop(((big.width - c) // 2, 0, (big.width + c) // 2, big.height)).resize((w, h), Image.LANCZOS).convert("RGBA")
    r = t.resize((ancho, round(t.height * ancho / t.width)), Image.LANCZOS)
    sombra = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sombra.paste((10, 6, 24, 190), ((w - ancho) // 2, y + round(h * .008)), r.getchannel("A"))
    im.alpha_composite(sombra.filter(ImageFilter.GaussianBlur(h * .012)))
    im.alpha_composite(r, ((w - ancho) // 2, y))
    return im.convert("RGB")


compone(400, 240, 190, 7).filter(ImageFilter.UnsharpMask(.6, 40, 2)).save(D / "carga.png", optimize=True)   # la de la pantalla de carga
compone(640, 360, 262, 8).filter(ImageFilter.UnsharpMask(.7, 50, 2)).save(D / "cover.png", optimize=True)
if len(sys.argv) > 1:
    compone(1920, 1080, 790, 26).save(sys.argv[1], optimize=True)

# Icono: las torres, la catedral y los cerros, con las siglas
i = big.crop((800, 300, 1580, 1080)).resize((512, 512), Image.LANCZOS)
a = np.asarray(i).astype(float)
y = np.linspace(0, 1, 512)[:, None, None]
i = Image.fromarray((a * (1 - .62 * np.clip((y - .48) / .4, 0, 1))).clip(0, 255).astype("uint8")).convert("RGBA")


def rotulo(texto, tam, y0, colores, r):
    m = Image.new("L", (512, 512), 0)
    ImageDraw.Draw(m).text((256, y0), texto, font=ImageFont.truetype(io.BytesIO(letra), tam), fill=255, anchor="mm")
    halo = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
    halo.paste((26, 14, 40, 240), (0, 0), m.filter(ImageFilter.MaxFilter(r)))
    i.alpha_composite(halo)
    k = np.clip((np.arange(512) - (y0 - tam * .36)) / (tam * .72), 0, 1)[:, None]
    g = np.zeros((512, 512, 4), "uint8")
    g[..., :3] = ((1 - k) * np.array(colores[0]) + k * np.array(colores[1]))[:, None, :]
    g = Image.fromarray(g)
    g.putalpha(m)
    i.alpha_composite(g)


rotulo("LIMA", 196, 318, ((255, 244, 200), (250, 170, 66)), 21)
rotulo("CITY", 118, 444, ((255, 150, 84), (214, 56, 120)), 17)
i.convert("RGB").resize((128, 128), Image.LANCZOS).filter(ImageFilter.UnsharpMask(.8, 60, 2)).save(D / "icon.png", optimize=True)
