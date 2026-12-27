#!/bin/bash
# Portada e icono. La portada sale del propio juego; el icono se dibuja aqui.   arte/portada.sh DATOS   (antes: make -C sim)
set -e; D=$(realpath "$1"); cd "$(dirname "$0")"; T=$(mktemp -d); mkdir "$T/p"; B=$(realpath ../../../..)/build/lumbre
"$B/juego" "$D" "$T/p" carga episodio 3 1 corre 2 salta corre 2 limpia ir camino_vidal hora 3 da mira 326 1 corre 1 ente 0 4.6 mantiene concentra corre .5 quieto corre .3 foto "$T/portada.565" > /dev/null
python3 - "$T" <<'P'
import sys
import numpy as np
from PIL import Image, ImageFilter
a = np.fromfile(f"{sys.argv[1]}/portada.565", "<u2").reshape(180, 320).astype(int)
p = np.dstack([(a >> 11) / 31, (a >> 5 & 63) / 63, (a & 31) / 31]) ** .58          # algo mas clara: se ve pequena y de dia
p = np.repeat(np.repeat(p, 2, 0), 2, 1)
y, x = np.mgrid[0:360, 0:640]
p *= (1 - .55 * np.clip((y - 230) / 130, 0, 1))[..., None]
G = {"L": ["1....", "1....", "1....", "1....", "1....", "1....", "11111"], "U": ["1...1", "1...1", "1...1", "1...1", "1...1", "1...1", ".111."], "M": ["1...1", "11.11", "1.1.1", "1.1.1", "1...1", "1...1", "1...1"],
     "B": ["1111.", "1...1", "1...1", "1111.", "1...1", "1...1", "1111."], "R": ["1111.", "1...1", "1...1", "1111.", "1.1..", "1..1.", "1...1"], "E": ["11111", "1....", "1....", "1111.", "1....", "1....", "11111"]}
m = np.zeros((360, 640))
s = 9
for i, ch in enumerate("LUMBRE"):
    for j, r in enumerate(G[ch]):
        for k, b in enumerate(r):
            if b == "1":
                m[268 + j * s:268 + (j + 1) * s, 158 + i * 6 * s + k * s:158 + i * 6 * s + (k + 1) * s] = 1
halo = np.asarray(Image.fromarray((m * 255).astype("uint8")).filter(ImageFilter.GaussianBlur(14))) / 255.
p = p + halo[..., None] * np.array([1, .55, .18]) * .8
col = np.dstack([np.full_like(m, 1.), .90 - (y - 268) / 63 * .22, .62 - (y - 268) / 63 * .34])
p = np.where(m[..., None] > 0, col, p)
Image.fromarray((p.clip(0, 1) * 255).astype("uint8")).save("cover.png", optimize=True)
# Icono: una llama en la noche, y la sombra que no se acerca
N = 256
y, x = np.mgrid[0:N, 0:N] / N - .5
q = np.dstack([.05 + .05 * (y + .5), .07 + .06 * (y + .5), .14 + .10 * (.5 - y)])
d = np.hypot(x, (y - .10) * .92)
q += np.exp(-d * d * 14)[..., None] * np.array([1.0, .50, .14]) * .85
f = (y + .30) / .62                                                                  # 0 punta, 1 base
w = .205 * np.sqrt(np.clip(f, 0, 1)) * np.where(f > .72, np.sqrt(np.clip((1 - f) / .28, 0, 1)), 1)
cx = .035 * np.sin(f * 4.2) * (1 - f)
r = np.abs(x - cx) / np.maximum(w, 1e-4)
fl = np.clip((1 - r) * 5, 0, 1) * ((f > 0) & (f < 1))
core = np.clip((1 - r * 1.75) * 3, 0, 1) * np.clip((f - .34) * 4, 0, 1) * (f < .97)
flame = np.dstack([np.ones_like(f), .52 + .30 * f, .12 + .18 * f])
q = q * (1 - fl[..., None]) + flame * fl[..., None]
q = q * (1 - core[..., None]) + np.array([1, .95, .74]) * core[..., None]
base = (np.abs(x) < .20) & (y > .335) & (y < .385) | (np.abs(x) < .13) & (y >= .385) & (y < .45)
q[base] = np.array([.24, .15, .09])
q[(np.abs(x) < .20) & (y > .335) & (y < .347)] = np.array([.86, .56, .26])
Image.fromarray((q.clip(0, 1) * 255).astype("uint8")).resize((128, 128), Image.LANCZOS).save("icon.png", optimize=True)
P
echo "portada e icono hechos; temporales en $T"
