#!/usr/bin/env python3
"""Saca de las dos imagenes de referencia (assets/ref) los recursos graficos del sistema.

    python sunplay/tools/arte.py        escribe assets/png/*.png

Las referencias no se usan como pantallas: de aqui solo salen el fondo SIN interfaz (textos, menu y
tarjetas borrados), el simbolo, los rotulos y el logotipo. Todo lo demas lo dibuja la interfaz."""
import pathlib
import numpy as np
from PIL import Image, ImageFilter

A = pathlib.Path(__file__).resolve().parent.parent / "assets"
OUT = A / "png"
W, H = 800, 480


def load(n):
    return np.asarray(Image.open(A / "ref" / n).convert("RGB")).astype(np.float32)


def fill(img, rects):
    """Borra rectangulos y rellena con la superficie mas suave que encaja con sus bordes."""
    m = np.zeros(img.shape[:2], bool)
    for x0, y0, x1, y1 in rects:
        m[y0:y1, x0:x1] = True
    out = img.copy()
    guess = np.broadcast_to(img[~m].mean(0), img.shape).copy()
    for s in (16, 8, 4, 2):  # de lo grande a lo pequeno: converge en pocas vueltas
        h, w = img.shape[0] // s, img.shape[1] // s
        k = lambda a: np.stack([np.asarray(Image.fromarray(a[..., c]).resize((w, h), Image.BOX)) for c in range(3)], -1)
        mm = np.asarray(Image.fromarray(m.astype(np.float32)).resize((w, h), Image.BOX)) > 0
        known, g = k(img), k(guess)
        g[~mm] = known[~mm]
        for _ in range(900):
            p = np.pad(g, ((1, 1), (1, 1), (0, 0)), "edge")
            a = (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]) / 4
            g[mm] = a[mm]
        guess = np.stack([np.asarray(Image.fromarray(g[..., c]).resize((img.shape[1], img.shape[0]), Image.BICUBIC)) for c in range(3)], -1)
    soft = np.asarray(Image.fromarray(m.astype(np.float32)).resize((img.shape[1], img.shape[0])))
    out[soft > 0] = guess[soft > 0]
    return out


def save(a, name, size=None, box=None):
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    if size:
        im = im.resize(size, Image.LANCZOS, box=box)
    OUT.mkdir(parents=True, exist_ok=True)
    im.save(OUT / name)
    print(f"{name}: {im.size[0]}x{im.size[1]}")
    return im


def cut(a, box, width, floor=6):
    """Recorta un dibujo claro sobre negro y le pone transparencia (color sin premultiplicar)."""
    x0, y0, x1, y1 = box
    c = a[y0:y1, x0:x1]
    al = np.clip((c.max(-1) - floor) / (255 - floor) * 1.35, 0, 1)
    rgb = np.where(al[..., None] > 0, c / np.maximum(al[..., None], 1 / 255), 0)
    im = Image.fromarray(np.dstack([np.clip(rgb, 0, 255), al * 255]).astype(np.uint8), "RGBA")
    # se reduce premultiplicado para que el borde no se ensucie
    h = round(width * im.height / im.width)
    return im.convert("RGBa").resize((width, h), Image.LANCZOS).convert("RGBA")


def main():
    ref = load("launcher.png")
    clean = fill(ref, [(0, 14, 1672, 88), (0, 80, 400, 104), (400, 85, 600, 135), (90, 185, 600, 400), (40, 478, 345, 535), (1440, 480, 1640, 530),
                       (30, 536, 1672, 722), (30, 734, 1672, 905)])
    # Escala uniforme (el simbolo no se deforma): sobran 53 px de ancho, que se recortan a los lados.
    s = H / ref.shape[0]
    x0 = (ref.shape[1] - W / s) * .62
    hero = np.asarray(save(clean, "fondo_inicio.png", (W, H), (x0, 0, x0 + W / s, ref.shape[0]))).astype(np.float32)
    # Fondo de las demas pantallas: el mismo, desenfocado y apagado, para que el texto se lea.
    blur = np.asarray(Image.fromarray(hero.astype(np.uint8)).filter(ImageFilter.GaussianBlur(46))).astype(np.float32)
    save(blur * .55 + np.array([1, 3, 10]), "fondo_menu.png")
    b = load("arranque.png")
    OUT.mkdir(exist_ok=True)
    for name, box, w in (("arranque_s", (688, 260, 984, 488), 168), ("arranque_sunplay", (484, 516, 1192, 594), 400), ("arranque_games", (505, 612, 1172, 650), 377)):
        im = cut(b, box, w)
        im.save(OUT / f"{name}.png")
        print(f"{name}.png: {im.size[0]}x{im.size[1]}")
    im = cut(ref, (56, 36, 332, 92), 146, 24)
    im.save(OUT / "logo.png")
    print(f"logo.png: {im.size}")


if __name__ == "__main__":
    main()
