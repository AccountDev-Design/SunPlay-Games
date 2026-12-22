"""Relieve natural del mundo (sin carreteras). x: oeste-este 0..2000, z: norte-sur 0..1000, metros."""
import numpy as np

W, H = 2000.0, 1000.0
SEA = 0.0  # cota del mar
LAKE = (330.0, 815.0, 78.0, 11.0)  # centro, radio y cota del lago
RIVER = np.array([(700, -40), (692, 110), (664, 250), (688, 380), (664, 490), (630, 640), (622, 760), (598, 905), (588, 1040)], float)


def _hash(ix, iz, s):
    h = (ix.astype(np.int64) * 374761393 + iz.astype(np.int64) * 668265263 + s * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def noise(x, z, cell, s=0):
    x, z = np.asarray(x, float) / cell, np.asarray(z, float) / cell
    ix, iz = np.floor(x), np.floor(z)
    fx, fz = x - ix, z - iz
    fx, fz = fx * fx * (3 - 2 * fx), fz * fz * (3 - 2 * fz)
    a = _hash(ix, iz, s) * (1 - fx) + _hash(ix + 1, iz, s) * fx
    b = _hash(ix, iz + 1, s) * (1 - fx) + _hash(ix + 1, iz + 1, s) * fx
    return a * (1 - fz) + b * fz


def sm(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def smooth_path(p, n=4):
    p = np.asarray(p, float)
    for _ in range(n):
        q = np.empty((2 * len(p), 2))
        q[0], q[-1] = p[0], p[-1]
        q[1:-1:2], q[2::2] = p[:-1] * .75 + p[1:] * .25, p[:-1] * .25 + p[1:] * .75
        p = q
    return p


_RIV = smooth_path(RIVER, 3)


def dist_path(x, z, path):
    """Distancia a una polilinea y parametro 0..1 del punto mas cercano."""
    x, z = np.asarray(x, float), np.asarray(z, float)
    best, par = np.full(x.shape, 1e9), np.zeros(x.shape)
    for i in range(len(path) - 1):
        a, b = path[i], path[i + 1]
        d = b - a
        t = np.clip(((x - a[0]) * d[0] + (z - a[1]) * d[1]) / (d @ d), 0, 1)
        q = np.hypot(x - a[0] - t * d[0], z - a[1] - t * d[1])
        m = q < best
        best, par = np.where(m, q, best), np.where(m, (i + t) / (len(path) - 1), par)
    return best, par


def river_level(par):
    return np.interp(par, [0, .12, .3, .5, .75, .92, 1], [24, 22, 14, 7, 3, 0, 0])


def shore(x):
    """z de la orilla del mar."""
    x = np.asarray(x, float)
    return 968 + 7 * np.sin(x * .006 + 1) + 5 * np.sin(x * .017)


def nat(x, z):
    x, z = np.asarray(x, float), np.asarray(z, float)
    # Llanura urbana: sube suave hacia el norte, con lomas en la zona residencial.
    y = 4 + 6 * sm(900, 480, z) + 20 * sm(470, 40, z) + (3.5 * (noise(x, z, 210, 3) - .5) * 2) * sm(600, 300, z)
    y = y + 6 * sm(1500, 1950, x) * sm(420, 100, z)
    # Oeste: macizo, meseta, cresta del tunel y valle
    wst = sm(705, 560, x)
    nature = 13 + 9 * (noise(x, z, 170, 5) - .4) + 4 * (noise(x, z, 60, 6) - .5)
    y = y * (1 - wst) + nature * wst
    r = np.hypot((x - 235) / 1.15, z - 235)
    mount = 128 * np.exp(-(r / 165.0) ** 2) + 26 * np.exp(-(((x - 120) / 150) ** 2 + ((z - 470) / 120) ** 2))
    mesa = 50 * sm(150, 95, np.hypot((x - 455) / 1.35, z - 100))
    ridge = 58 * np.exp(-(((x - 545) / 62) ** 2 + ((z - 285) / 80) ** 2))
    south = 24 * np.exp(-(((x - 60) / 90) ** 2 + ((z - 900) / 110) ** 2))
    rough = (noise(x, z, 70, 8) - .5) * 15 + (noise(x, z, 27, 9) - .5) * 6
    m = np.maximum(np.maximum(mount, mesa), ridge)
    y = y + (m + south + rough * sm(6, 40, m)) * wst
    # Quebrada del rio
    d, par = dist_path(x, z, _RIV)
    lv = river_level(par)
    bank = lv - 2.6 + 3.6 * sm(5, 15, d) + (y - lv - 1.0) * sm(14, 62 - 18 * sm(.4, .7, par), d)
    y = np.where(d < 62, np.minimum(y, bank), y)
    # Lago
    lx, lz, lr, ll = LAKE
    dl = np.hypot(x - lx, (z - lz) * 1.12) + 9 * (noise(x, z, 40, 11) - .5)
    y = np.where(dl < lr + 60, (ll + 1.2 - 5 * sm(lr + 6, lr - 24, dl)) * (1 - sm(lr + 4, lr + 60, dl)) + y * sm(lr + 4, lr + 60, dl), y)
    # Costa: playa y fondo marino
    s = shore(x)
    beach = 2.6 - 2.6 * sm(s - 34, s, z) - 5 * sm(s, s + 45, z)
    y = y * (1 - sm(925, 940, z)) + beach * sm(925, 940, z)
    # Borde norte y oeste: el relieve sube y cierra el mundo
    y = y + (26 * sm(24, -30, z) + 14 * sm(20, -20, x)) * sm(940, 900, z)
    return y


def water_level(x, z):
    """Cota del agua que cubre el punto, o -999 si no hay agua cerca."""
    x, z = np.asarray(x, float), np.asarray(z, float)
    d, par = dist_path(x, z, _RIV)
    out = np.where(d < 17, river_level(par), -999.0)
    lx, lz, lr, ll = LAKE
    out = np.where(np.hypot(x - lx, (z - lz) * 1.12) < lr + 14, ll, out)
    return np.where(z > shore(x) - 16, np.maximum(out, SEA), out)
