#!/usr/bin/env python3
"""Convierte volcados RGB565 (320x180) a PNG. Uso: shot.py salida.png [-s escala] [-c columnas] f1.565 f2.565 ..."""
import sys
import numpy as np
from PIL import Image, ImageDraw
a = sys.argv[1:]; out = a.pop(0); scale = 2; cols = 1; W, H = 320, 180
while a and a[0] in ("-s", "-c"):
    k = a.pop(0); v = int(a.pop(0)); scale, cols = (v, cols) if k == "-s" else (scale, v)
ims = []
for p in a:
    d = np.fromfile(p, "<u2").reshape(H, W); r = ((d >> 11) << 3).astype("u1"); g = (((d >> 5) & 63) << 2).astype("u1"); b = ((d & 31) << 3).astype("u1")
    im = Image.fromarray(np.dstack([r | r >> 5, g | g >> 6, b | b >> 5])).resize((W * scale, H * scale), Image.NEAREST); ims.append((p, im))
rows = (len(ims) + cols - 1) // cols; S = Image.new("RGB", (cols * W * scale, rows * H * scale))
for i, (p, im) in enumerate(ims):
    if len(ims) > 1: ImageDraw.Draw(im).text((4, 4), p.split("/")[-1][:-4], fill=(255, 255, 0))
    S.paste(im, (i % cols * W * scale, i // cols * H * scale))
S.save(out)
