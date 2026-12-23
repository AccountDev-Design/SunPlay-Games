#!/usr/bin/env python3
"""Convierte assets/ en lo que enlaza el sistema: os/ui/gen/ (imagenes RGB565 con tramado, iconos A8 y fuentes).

    python sunplay/tools/recursos.py            imagenes e iconos
    python sunplay/tools/recursos.py --fuentes  ademas, las fuentes (necesita Node: npm i lv_font_conv)

Lo generado va en el repositorio: para compilar el firmware no hace falta ejecutar esto.
Los iconos se dibujan con Chromium (playwright de Node); NODE_PATH debe poder encontrarlo."""
import json
import os
import pathlib
import subprocess
import sys
import tempfile
import numpy as np
from PIL import Image

R = pathlib.Path(__file__).resolve().parent.parent
A, G = R / "assets", R / "os" / "ui" / "gen"
SIZES = (18, 34)


def dither565(im, seed=7):
    """RGB565 con ruido: sin el, los degradados oscuros del fondo salen a franjas."""
    a = np.asarray(im.convert("RGB")).astype(np.float32)
    rng = np.random.default_rng(seed)
    noise = rng.random(a.shape[:2] + (1,)) + rng.random(a.shape[:2] + (1,)) - 1
    top = np.array([31, 63, 31], np.float32)
    q = np.clip(np.round(a / 255 * top + noise * .5), 0, top).astype(np.uint16)
    return (q[..., 0] << 11 | q[..., 1] << 5 | q[..., 2]).astype("<u2")


def icons():
    ic = json.loads((A / "iconos.json").read_text())
    with tempfile.TemporaryDirectory() as t:
        js = """const {chromium}=require('playwright');const ic=%s;(async()=>{const b=await chromium.launch();const p=await b.newPage();
for(const s of %s){await p.setViewportSize({width:s,height:s});for(const k in ic){await p.setContent(`<body style="margin:0;background:#000"><svg xmlns="http://www.w3.org/2000/svg" width="${s}" height="${s}" viewBox="0 0 24 24" fill="none" stroke="#fff" stroke-width="${s<24?1.9:1.45}" stroke-linecap="round" stroke-linejoin="round" style="display:block">${ic[k]}</svg>`);
await p.screenshot({path:`%s/${k}_${s}.png`});}}await b.close()})()""" % (json.dumps(ic), list(SIZES), t)
        subprocess.run(["node", "-e", js], check=True)
        return [(f"{k}_{s}", np.asarray(Image.open(f"{t}/{k}_{s}.png").convert("L"))) for s in SIZES for k in ic]


def main():
    G.mkdir(parents=True, exist_ok=True)
    blob, items = bytearray(), []

    def put(name, fmt, w, h, stride, data):
        blob.extend(b"\0" * (-len(blob) % 64))
        items.append((name, fmt, w, h, stride, len(blob), len(data)))
        blob.extend(data)

    for n in ("fondo_inicio", "fondo_menu"):
        im = Image.open(A / "png" / f"{n}.png")
        put(n, "RGB565", *im.size, im.width * 2, dither565(im).tobytes())
    for n in ("arranque_s", "arranque_sunplay", "arranque_games", "logo"):
        im = Image.open(A / "png" / f"{n}.png").convert("RGBA")
        a = np.asarray(im)
        put(n, "RGB565A8", *im.size, im.width * 2, dither565(im).tobytes() + a[..., 3].tobytes())
    y, x = np.mgrid[0:200, 0:300].astype(np.float32)  # resplandor del arranque
    r = np.clip(1 - np.hypot((x - 149.5) / 150, (y - 99.5) / 100), 0, 1)
    g = 255 * r * r * (3 - 2 * r) + np.random.default_rng(1).random(r.shape) - .5
    put("halo", "A8", 300, 200, 300, np.clip(g, 0, 255).astype(np.uint8).tobytes())
    for n, a in icons():
        put("ico_" + n, "A8", a.shape[1], a.shape[0], a.shape[1], a.tobytes())
    (G / "recursos.bin").write_bytes(blob)
    (G / "recursos.S").write_text("""/* Generado por tools/recursos.py */
.section .rodata.sp_recursos, "a"
.balign 64
.globl sp_recursos
sp_recursos:
.incbin "recursos.bin"
#if defined(__linux__) && defined(__ELF__)
.section .note.GNU-stack, "", %progbits
#endif
""")
    h = ["#pragma once", "// Generado por tools/recursos.py", '#include "lvgl.h"', "#ifdef __cplusplus", 'extern "C" {', "#endif"]
    c = ["// Generado por tools/recursos.py", '#include "recursos.h"']
    # los datos estan en recursos.bin; las direcciones se completan en sp_recursos_begin()
    for n, f, w, hh, st, ofs, size in items:
        h.append(f"extern lv_image_dsc_t img_{n};")
        c.append(f"lv_image_dsc_t img_{n} = {{.header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_{f}, .w = {w}, .h = {hh}, .stride = {st}}}, .data_size = {size}}};")
    h.append("void sp_recursos_begin(void);")
    c.append("extern const uint8_t sp_recursos[];")
    c.append("void sp_recursos_begin(void) {")
    c += [f"  img_{n}.data = sp_recursos + {ofs};" for n, _, _, _, _, ofs, _ in items]
    c.append("}")
    if "--fuentes" in sys.argv:
        fonts()
    for f in sorted(G.glob("font_*.c")):
        h.append(f"extern const lv_font_t {f.stem};")
    h += ["#ifdef __cplusplus", "}", "#endif"]
    (G / "recursos.h").write_text("\n".join(h) + "\n")
    (G / "recursos.c").write_text("\n".join(c) + "\n")
    print(f"{len(items)} imagenes, {len(blob) / 1e6:.2f} MB")


def fonts():
    conv = os.environ.get("LV_FONT_CONV", "lv_font_conv")
    rng = "0x20-0x7E,0xA0-0xFF,0x2013,0x2014,0x2018-0x201D,0x2022,0x2026"
    for w, s in ((500, 11), (500, 12), (500, 14), (600, 13), (600, 16), (600, 22), (700, 42)):
        o = G / f"font_{w}_{s}.c"
        subprocess.run([conv, "--font", str(A / "fonts" / f"figtree-latin-{w}-normal.woff"), "-r", rng, "--size", str(s), "--format", "lvgl", "--bpp", "4",
                        "--no-compress", "--lv-include", "lvgl.h", "-o", str(o)], check=True)


main()
