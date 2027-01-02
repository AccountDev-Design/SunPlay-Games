#!/usr/bin/env python3
"""Cuanto tapa el relieve simplificado: lo que sobresale de la pista y de las casas de verdad el terreno que se dibuja de lejos.   cerros.py mundo.bin [--antes]

La consola dibuja el suelo con tres finuras: a menos de 100 m, casillas de 9 m; hasta 205 m, de 18 m; y mas alla, la pagina lejana, de 39 m. Las calles y las casas
guardan su cota de verdad. Donde la malla gruesa pasa por encima de una pista, lo que se ve es un cerro delante de la avenida. Lee el archivo publicado, no el generador.

--antes: la malla de 18 m como la dibujaba la 2.0.0 (22 cm por debajo, sin mirar lo que hay dentro de la casilla). Sin ello, como ahora (src/fachadas.cpp, buildLand)."""
import struct
import sys

import numpy as np

SECTOR = 468


def leer(b):
    """Por sector con pagina: (i, j, cota, alturas 53x53, puntos de calle, casas propias, alturas lejanas 13x13, clases 12x12, n de masas)."""
    H = struct.unpack_from("<16I", b, 0)
    GX, GZ = H[11], H[12]
    SEC = [struct.unpack_from("<II", b, 64 + 8 * i) for i in range(H[6])]
    HGX = -(-GX // 4)
    for h in range(SEC[0][1]):
        o, n, _ = struct.unpack_from("<III", b, SEC[0][0] + 12 * h)
        t = struct.unpack_from("<II", b, o)
        for q in range(16):
            i, j = h % HGX * 4 + q % 4, h // HGX * 4 + q // 4
            if i >= GX or j >= GZ:
                continue
            no, nn, _, fo, fs, x = struct.unpack_from("<6I", b, o + t[0] + 24 * q)
            if not nn:
                continue
            by = struct.unpack("<h", struct.pack("<H", x >> 16))[0]
            p = [struct.unpack_from("<II", b, no + 8 * k) for k in range(21)]
            hh = by + np.frombuffer(b, np.int16, 53 * 53, no + p[1][0]).reshape(53, 53) / 32
            pt = np.frombuffer(b, np.int16, p[9][1] * 3, no + p[9][0]).reshape(-1, 3) / 32 + (0, 0, by)
            ed = [struct.unpack_from("<BBHBBBBBBBBHHBBBB", b, no + p[8][0] + 20 * k) for k in range(p[8][1])]
            own = struct.unpack_from("<17H", b, no + p[15][0])[16]
            ca = np.frombuffer(b, np.dtype([("x", "<i2"), ("z", "<i2"), ("y", "<i2"), ("r", "V10")]), own, no + p[14][0])
            q_ = np.frombuffer(b, np.uint8, 208 * 104, no + p[0][0]).reshape(208, 104)
            ce = np.stack([q_ & 15, q_ >> 4], axis=2).reshape(208, 208)
            f = np.frombuffer(b, np.int16, 169, fo).reshape(13, 13) / 8
            cl = np.frombuffer(b, np.uint8, 144, fo + 338).reshape(12, 12)
            yield i, j, by, hh, pt, ed, np.column_stack([ca["x"] / 64, ca["z"] / 64, by + ca["y"] / 64]), f, cl, fs >> 16, ce


def malla(h, paso, x, z, diag=True):
    """Altura de una malla regular de `paso` metros en (x, z), con la diagonal que usa la consola."""
    u, v = np.clip(x / paso, 0, h.shape[1] - 1.001), np.clip(z / paso, 0, h.shape[0] - 1.001)
    i, j = u.astype(int), v.astype(int)
    a, c = u - i, v - j
    p, q, r, t = h[j, i], h[j, i + 1], h[j + 1, i], h[j + 1, i + 1]
    return np.where(a + c <= 1, p + (q - p) * a + (r - p) * c, t + (r - t) * (1 - a) + (q - t) * (1 - c))


def medio(e, pt):
    """Los puntos de la calle, cada 6 m."""
    c = pt[e[12]:e[12] + e[13]]
    s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c[:, :2], axis=0).T))])
    t = np.arange(0, max(s[-1], .1), 6.0)
    return np.column_stack([np.interp(t, s, c[:, k]) for k in range(3)])


INI = np.array([I * 13 + a for I in range(4) for a in (0, 2, 4, 6, 8, 10, 12)])   # casillas de 18 m: cada trozo de 117 m tiene 13 de 9, de dos en dos y la ultima suelta
FIN = np.append(INI[1:], 52)
CALLE = np.isin(np.arange(16), (2, 3, 4, 6, 7, 8, 11))      # pista, cruce, vereda, parque, patio, cemento y trocha


def hundido(hh, ce, antes):
    """Lo que baja cada vertice de la malla de 18 m: lo que pide la mas honda de las casillas que lo tocan."""
    hun = np.zeros((28, 28))
    for n in range(28):
        for m in range(28):
            x0, x1, z0, z1 = INI[m], FIN[m], INI[n], FIN[n]
            if not CALLE[ce[z0 * 4:z1 * 4, x0 * 4:x1 * 4]].any():
                continue
            hun[n, m] = .22
            if not antes:
                a, c = np.meshgrid(np.linspace(0, 1, x1 - x0 + 1), np.linspace(0, 1, z1 - z0 + 1))
                p, q, r, t = hh[z0, x0], hh[z0, x1], hh[z1, x0], hh[z1, x1]
                hun[n, m] += 1.15 * max(0, float((np.where(a + c <= 1, p + (q - p) * a + (r - p) * c, t + (r - t) * (1 - a) + (q - t) * (1 - c)) - hh[z0:z1 + 1, x0:x1 + 1]).max()))
    if antes:
        return np.full((29, 29), .22)
    e = np.pad(hun, 1)
    return np.maximum(np.maximum(e[:-1, :-1], e[:-1, 1:]), np.maximum(e[1:, :-1], e[1:, 1:]))


def mide(b, antes=False, salto=1):
    L, N, K = [], [], []
    V = np.append(INI, 52)
    for n_, (i, j, by, hh, pt, ed, ca, f, cl, nm, ce) in enumerate(leer(b)):
        if ed:
            q = np.vstack([medio(e, pt) for e in ed])
            m = (q[:, 0] >= 0) & (q[:, 1] >= 0) & (q[:, 0] < SECTOR) & (q[:, 1] < SECTOR)
            q = q[m]
            suelo = malla(hh, 9, q[:, 0], q[:, 1])
            a_ras = np.abs(suelo - q[:, 2]) < .4         # lo que vuela sobre un puente no cuenta
            q, suelo = q[a_ras], suelo[a_ras]
            L.append(np.column_stack([malla(f, 39, q[:, 0], q[:, 1]) - .5 - suelo, q[:, 0] + i * SECTOR, q[:, 1] + j * SECTOR]))
            if n_ % salto == 0:
                g = hh[np.ix_(V, V)] - hundido(hh, ce, antes)
                x, z = q[:, 0] / 9, q[:, 1] / 9
                m_, n = np.searchsorted(V, x, "right") - 1, np.searchsorted(V, z, "right") - 1
                m_, n = np.clip(m_, 0, 27), np.clip(n, 0, 27)
                a, c = (x - V[m_]) / (V[m_ + 1] - V[m_]), (z - V[n]) / (V[n + 1] - V[n])
                p_, q_, r_, t_ = g[n, m_], g[n, m_ + 1], g[n + 1, m_], g[n + 1, m_ + 1]
                N.append(np.where(a + c <= 1, p_ + (q_ - p_) * a + (r_ - p_) * c, t_ + (r_ - t_) * (1 - a) + (q_ - t_) * (1 - c)) - suelo)
        if len(ca):
            m = (ca[:, 0] >= 0) & (ca[:, 1] >= 0) & (ca[:, 0] < SECTOR) & (ca[:, 1] < SECTOR)
            K.append(malla(f, 39, ca[m, 0], ca[m, 1]) - .5 - ca[m, 2])
    return np.vstack(L), np.concatenate(N), np.concatenate(K)


if __name__ == "__main__":
    L, N, K = mide(open(sys.argv[1], "rb").read(), "--antes" in sys.argv, 3)      # la malla de 18 m, en un sector de cada tres
    print(f"pista a mas de 205 m: {len(L)} puntos; el cerro simplificado la tapa (mas de 0,3 m) en {(L[:, 0] > .3).mean() * 100:.1f} %, mas de 2 m en {(L[:, 0] > 2).mean() * 100:.2f} %, peor {L[:, 0].max():.1f} m")
    print(f"pista entre 100 y 205 m: la tapa (mas de 0,05 m) en {(N > .05).mean() * 100:.1f} %, mas de 1 m en {(N > 1).mean() * 100:.2f} %, peor {N.max():.1f} m")
    print(f"casas lejanas: enterradas mas de 1 m, {(K > 1).mean() * 100:.1f} %; mas de una planta (2,7 m), {(K > 2.7).mean() * 100:.2f} %; peor {K.max():.1f} m, de {len(K)}")
    for d, x, z in L[np.argsort(-L[:, 0])[:400:40]]:
        print(f"   {d:5.1f} m en x {x:.0f} z {z:.0f}")
