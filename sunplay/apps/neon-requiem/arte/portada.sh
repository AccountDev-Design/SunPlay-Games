#!/bin/bash
# Portada e icono: salen del propio juego.   arte/portada.sh DATOS   (antes: make -C sim)
set -e; D=$(realpath "$1"); cd "$(dirname "$0")"; T=$(mktemp -d); mkdir "$T/p"; B=$(realpath ../../../..)/build/neon
"$B/juego" "$D" "$T/p" carga tecla espacio corre .3 partida 0 1 0 0 0 800 ir 562.3 1051.45 262 mantiene apunta corre .8 suelta apunta limpia \
  camara 560 1.15 1050 78 11 56 corre .1 rotulo 10 14 foto "$T/portada.565" camara 560 1.3 1050 73 14 30 corre .1 foto "$T/icono.565" > /dev/null
python3 - "$T" <<'P'
import sys
import numpy as np
from PIL import Image
def load(n):
    a = np.fromfile(f"{sys.argv[1]}/{n}.565", "<u2").reshape(180, 320).astype(int)
    return Image.fromarray(np.dstack([(a >> 11) * 255 // 31, (a >> 5 & 63) * 255 // 63, (a & 31) * 255 // 31]).astype("uint8"))
load("portada").resize((640, 360), 0).save("cover.png", optimize=True)
i = load("icono").crop((96, 26, 224, 154))
p = np.asarray(i).astype(float)
y = np.linspace(1, .45, 128)[:, None, None]
p = p * y
N = ["1...1", "11..1", "1.1.1", "1..11", "1...1", "1...1", "1...1"]
R = ["1111.", "1...1", "1...1", "1111.", "1.1..", "1..1.", "1...1"]
def glyph(g, x, y0, c, s=11):
    for j, r in enumerate(g):
        for k, b in enumerate(r):
            if b == "1":
                for o, col in ((3, [c0 * .35 for c0 in c]), (0, c)):
                    p[y0 + j * s + o:y0 + j * s + s + o, x + k * s + o:x + k * s + s + o] = col
glyph(N, 6, 26, (70, 230, 250)); glyph(R, 66, 26, (255, 74, 184))
p[:3] = p[-3:] = (70, 230, 250); p[:, :3] = p[:, -3:] = (255, 74, 184)
Image.fromarray(p.clip(0, 255).astype("uint8")).save("icon.png", optimize=True)
P
rm -r "$T"
