"""Medidas y ejes comunes del mapa de GTA LIMA CITY.

Proyeccion UTM 18S (EPSG:32718), en metros. En el juego, x crece hacia el este y z hacia el sur, con el origen en la esquina noroeste de la reja. Cada territorio
(territorios.py) se genera en su reja de sectores de 468 m. Las que nacen mas al oeste van corridas un numero entero de sectores (correr.py). Escala 1:1."""
import numpy as np
from pyproj import Transformer

from territorios import T

SECTOR, SUB, HC, CELL = 468, 117, 9, 2.25        # sector, trozo, casilla de altura y celda de superficie
GX, GZ = T["reja"]                                # sectores
CORRE = T["corre"]                                # sectores que esta esquina queda al oeste de la primera
E0, N0 = 278520 - CORRE * SECTOR, 8688600          # esquina noroeste
W, D = GX * SECTOR, GZ * SECTOR
NHX, NHZ = W // HC + 1, D // HC + 1               # vertices de altura
_T = Transformer.from_crs(4326, 32718, always_xy=True)


def xz(c):
    """Longitud y latitud -> x, z del juego."""
    e, n = _T.transform(c[:, 0], c[:, 1])
    return np.column_stack([np.asarray(e) - E0, N0 - np.asarray(n)])


def smooth(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


class Relief:
    """Alturas en una reja regular, con interpolacion por los mismos triangulos que dibuja la consola."""

    def __init__(self, h, step=HC):
        self.h, self.s = h, step

    def __call__(self, x, z):
        h, s = self.h, self.s
        u, v = np.clip(np.asarray(x, float) / s, 0, h.shape[1] - 1.001), np.clip(np.asarray(z, float) / s, 0, h.shape[0] - 1.001)
        i, j = u.astype(int), v.astype(int)
        a, b = u - i, v - j
        p, q, r, t = h[j, i], h[j, i + 1], h[j + 1, i], h[j + 1, i + 1]
        return np.where(a + b <= 1, p + (q - p) * a + (r - p) * b, t + (r - t) * (1 - a) + (q - t) * (1 - b))
