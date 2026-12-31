#!/usr/bin/env python3
"""Integridad de mundo.bin: lo que se ha publicado, leido como lo lee la consola.   verificar.py mundo.bin [ciudad.pkl]

No mira el generador, sino su resultado. Con ciudad.pkl compara ademas con el trazado de OpenStreetMap. Sale con 1 si algo falla."""
import collections
import math
import struct
import sys

import numpy as np
import shapely
import shapely.ops
from shapely import LineString, Point, Polygon, STRtree

from comun import GX, GZ, SECTOR

b = open(sys.argv[1], "rb").read()
H = struct.unpack_from("<8I", b, 0)
SEC = [struct.unpack_from("<II", b, 32 + 8 * i) for i in range(H[6])]
S_PAGE, S_GNODE, S_GEDGE, S_POI, S_PLACE, S_STR, S_STREET, S_HOODN, S_ZONE, S_HOOD, S_MAP, S_RAIL, S_STATION, S_VIA, S_LUGAR, S_CURVA, S_POLI, S_PUNTO = range(18)
texto = lambda o: b[SEC[S_STR][0] + o:b.index(b"\0", SEC[S_STR][0] + o)].decode()
mal = 0


def dice(ok, que, dato=""):
    global mal
    mal += not ok
    print(f"  {'ok ' if ok else 'MAL'}  {que:<74} {dato}")


tabla = lambda s, fmt: [struct.unpack_from(fmt, b, SEC[s][0] + struct.calcsize(fmt) * i) for i in range(SEC[s][1])]
gn, ge = np.array(tabla(S_GNODE, "<HH"), float) / 2, tabla(S_GEDGE, "<HHHHBB")
rail, est, via = np.array(tabla(S_RAIL, "<4f")), tabla(S_STATION, "<I11f"), np.array(tabla(S_VIA, "<4f"))
casas, decks, letreros, nudos, tramos = [], [], [], [], []
altura = {}
for k in range(GX * GZ):
    o, n, _, fo, fs, x = struct.unpack_from("<6I", b, SEC[S_PAGE][0] + 24 * k)
    if not n:
        continue
    by = struct.unpack("<h", struct.pack("<H", x >> 16))[0]
    t = [struct.unpack_from("<II", b, o + 8 * i) for i in range(21)]
    X, Z = k % GX * SECTOR, k // GX * SECTOR
    altura[k] = by + np.frombuffer(b, np.int16, 53 * 53, o + t[1][0]).reshape(53, 53) / 32
    own = struct.unpack_from("<17H", b, o + t[15][0])[16]
    q = np.frombuffer(b, np.dtype([("x", "<i2"), ("z", "<i2"), ("y", "<i2"), ("yaw", "<u2"), ("w", "u1"), ("d", "u1"), ("f", "u1"), ("st", "u1"), ("look", "u1"), ("sign", "u1"), ("seed", "<u2")]), own, o + t[14][0])
    u = np.where(q["f"] & 128, 1.0, .25)
    casas.append(np.column_stack([X + q["x"] / 64, Z + q["z"] / 64, by + q["y"] / 64, q["yaw"] / 65536 * 2 * np.pi, q["w"] * u, q["d"] * u, q["f"] & 127, q["st"]]))
    decks += [struct.unpack_from("<7fBBH", b, o + t[18][0] + 32 * i) for i in range(t[18][1])]
    for i in range(t[19][1]):
        r = struct.unpack_from("<hhhHBBBBHH", b, o + t[19][0] + 16 * i)
        a = o + t[20][0] + r[8]
        letreros.append((X + r[0] / 64, Z + r[1] / 64, by + r[2] / 64, r[3] / 65536 * 2 * math.pi, r[4] / 16, r[5] / 64, r[6], r[7], b[a:b.index(b"\0", a)].decode()))
    for i in range(t[6][1]):
        r = struct.unpack_from("<hhhBBBBH", b, o + t[6][0] + 12 * i)
        nudos.append((X + r[0] / 32, Z + r[1] / 32))
    pts = np.frombuffer(b, np.int16, t[9][1] * 3, o + t[9][0]).reshape(-1, 3) / 32
    for i in range(t[8][1]):
        r = struct.unpack_from("<BBHBBBBBBBBHHBBBB", b, o + t[8][0] + 20 * i)
        c = pts[r[12]:r[12] + r[13]]
        tramos.append((LineString(np.column_stack([X + c[:, 0], Z + c[:, 1]])), r[6] / 16, r[1]))
C = np.vstack(casas)


def suelo(x, z):
    k = int(z // SECTOR) * GX + int(x // SECTOR)
    if k not in altura:
        return None
    u, v = (x % SECTOR) / 9, (z % SECTOR) / 9
    i, j, h = min(51, int(u)), min(51, int(v)), altura[k]
    a, c = u - i, v - j
    return h[j, i] + (h[j, i + 1] - h[j, i]) * a + (h[j + 1, i] - h[j, i]) * c if a + c <= 1 else h[j + 1, i + 1] + (h[j + 1, i] - h[j + 1, i + 1]) * (1 - a) + (h[j, i + 1] - h[j + 1, i + 1]) * (1 - c)


F, o_ = np.column_stack([np.sin(C[:, 3]), np.cos(C[:, 3])]), C[:, :2]
R = np.column_stack([F[:, 1], -F[:, 0]])
r_, f_ = R * (C[:, 4] / 2)[:, None], F * (C[:, 5] / 2)[:, None]
P = shapely.polygons(np.stack([o_ + r_ + f_, o_ - r_ + f_, o_ - r_ - f_, o_ + r_ - f_], axis=1))
ESTACION, MURO = 37, 39
viv = (C[:, 7] != ESTACION) & (C[:, 7] != MURO)

print("Mapa")
par = list(range(len(gn)))


def raiz(a):
    while par[a] != a:
        par[a] = par[par[a]]
        a = par[a]
    return a


for e in ge:
    par[raiz(e[0])] = raiz(e[1])
km = collections.Counter()
for e in ge:
    km[raiz(e[0])] += e[2] / 8000
t = sum(km.values())
dice(max(km.values()) / t > .97, "las calles forman una sola red", f"{max(km.values()):.0f} de {t:.0f} km; {len(km) - 1} trozos sueltos")
A = STRtree(shapely.points(np.array(nudos)))
_, d = A.query_nearest(shapely.points(gn), return_distance=True, all_matches=False)
dice(len(nudos) == len(gn) and d.max() < .6, "cada cruce del mapa 2D esta en el mundo 3D, en su sitio", f"{len(gn)} cruces, el que mas se aparta {d.max():.2f} m")
dice(len(tramos) == len(ge), "cada calle del mapa 2D esta en el mundo 3D", f"{len(ge)} tramos")
L = np.array([q[0] for q in tramos])
an = STRtree(L)
curva = {q[0]: q[1:] for q in tabla(S_CURVA, "<Hbbbb")}
peor = []
for i, e in enumerate(ge[::7]):
    i *= 7
    p, q, c = gn[e[0]], gn[e[1]], curva.get(i)
    pts = [p, q] if not c else [p, p + (q - p) / 3 + np.array(c[:2]) * .75, p + (q - p) * 2 / 3 + np.array(c[2:]) * .75, q]
    m = LineString(pts)
    s = [j for j in an.query(m.buffer(1)) if L[j].hausdorff_distance(m) < 14]
    peor.append(min((L[j].hausdorff_distance(m) for j in s), default=99))
dice(np.percentile(peor, 99) < 4, "la linea del mapa sigue la calle, curvas incluidas", f"mediana {np.median(peor):.2f} m, 99 % por debajo de {np.percentile(peor, 99):.1f} m")
inter, V = 0, np.nonzero(viv)[0]
T = STRtree(P[V])
i, j = T.query(P[V], predicate="intersects")
m = i < j
i, j = V[i[m]], V[j[m]]
k = shapely.area(shapely.intersection(P[i], P[j])) / np.minimum(shapely.area(P[i]), shapely.area(P[j]))
dice((k > .8).sum() < 60, "sin construcciones duplicadas (una encima de otra)", f"{int((k > .8).sum())} parejas de {len(V)} edificios")
ejes = np.concatenate([shapely.get_coordinates(shapely.line_interpolate_point(l, np.arange(3, max(3.1, l.length - 3), 8.0))) for l, hw, c in tramos])
h_, _ = STRtree(shapely.points(ejes)).query(P[V], predicate="contains")
dice(len(np.unique(h_)) == 0, "ninguna casa en medio de una calle", f"{len(np.unique(h_))}")
# Lo que ve el jugador: si por algun lado la base queda mas alta de lo que baja el zocalo (9 m), se ve aire debajo; si la fachada queda hundida, no hay puerta
aire = hondo = 0
W_, D_ = C[:, 4], C[:, 5]
for c, f, r in zip(C[viv][::3], F[viv][::3], R[viv][::3]):
    y = [suelo(*(c[:2] + f * c[5] / 2 * a + r * c[4] / 2 * e)) for a in (-1, 0, 1) for e in (-1, 0, 1)]
    y = [v for v in y if v is not None]
    if y:
        aire, hondo = max(aire, c[2] - min(y)), hondo + (max(y[-3:]) - c[2] > 2.6)
dice(aire < 9, "ninguna casa flota: el zocalo siempre llega al terreno", f"la que mas necesita {aire:.1f} m; llega a 9")
dice(hondo < .003 * len(C[viv][::3]), "fachada algo enterrada: menos del 0,3 %, en laderas extremas", f"{hondo} de {len(C[viv][::3])} miradas")

# Destinos con nombre: que entre el ultimo cruce del GPS y el sitio no haya un muro. La misma regla que game/gameplay/gps.cpp
A_, B_ = gn[[e[0] for e in ge]], gn[[e[1] for e in ge]]
grado = np.bincount([v for e in ge for v in e[:2]], minlength=len(gn))
mu = C[C[:, 7] == 39]
mr = np.column_stack([np.cos(mu[:, 3]), -np.sin(mu[:, 3])]) * mu[:, 4:5] / 2
muros = STRtree(shapely.linestrings(np.stack([mu[:, :2] - mr, mu[:, :2] + mr], 1)))
tapados = []
for n_, x_, z_ in [(texto(q[0]), q[1], q[3]) for q in tabla(S_PLACE, "<I3f")] + [(texto(q[0]), q[4], q[6]) for q in tabla(S_POI, "<IIii4f")]:
    q = np.array([x_, z_])
    d = np.hypot(*(gn - q).T)
    k = int(d.argmin())
    if grado[k] == 1:
        ab = B_ - A_
        t = np.clip(((q - A_) * ab).sum(1) / np.maximum((ab ** 2).sum(1), 1e-6), 0, 1)
        l_ = np.hypot(*(A_ + ab * t[:, None] - q).T)
        l_[[i for i, e in enumerate(ge) if k in e[:2]]] = 1e9
        i = int(l_.argmin())
        if l_[i] < d[k]:
            k = ge[i][0] if t[i] < .5 else ge[i][1]
    if len(muros.query(LineString([gn[k], q]), predicate="crosses")):
        tapados.append(n_)
dice(len(tapados) <= 2, "a los destinos se llega sin topar con un muro", "salvo recintos con porton: " + ", ".join(tapados) if tapados else "")

print("Linea 1")
eje = LineString(rail[:, :2])
dice(len(est) == 8 and len({texto(q[0]) for q in est}) == 8, "ocho estaciones con su nombre", ", ".join(texto(q[0])[9:] for q in est))
dice(len({(round(q[5]), round(q[8], 1), round(q[9], 1), round(q[10], 1), round(q[11], 1)) for q in est}) == 8, "ninguna mide igual que otra", "largos " + " ".join(f"{q[5]:.0f}" for q in est))
nom = collections.Counter(q[8].replace("Estación ", "") for q in letreros if q[6] == 17)
dice(all(nom[texto(q[0])[9:]] >= 8 for q in est), "todas con su nombre a la vista, en andenes y fachadas", " ".join(f"{v}" for v in nom.values()))
main = sorted([q for q in decks if not q[9] & 0x8000], key=lambda q: q[9])
salto = max(math.dist(p[2:4], q[:2]) + abs(p[5] - q[4]) for p, q in zip(main, main[1:]) if q[9] == p[9] + 1)
falta = [p[9] for p, q in zip(main, main[1:]) if q[9] != p[9] + 1]
dice(salto < .05 and not falta, "el tablero no tiene cortes", f"{len(main)} tramos, {sum(math.dist(q[:2], q[2:4]) for q in main) / 1000:.2f} km")
pil = [q[9] * 24 + (q[8] >> 1 & 15) * 2.4 for q in main if q[8] & 1]
dice(np.diff(pil).max() < 42 and pil[0] < 30, "pilares en todo el recorrido, sin vanos imposibles", f"{len(pil)}; el vano mayor {np.diff(pil).max():.0f} m (antes, 864)")
p_ = [(q[0] + (q[2] - q[0]) * (q[8] >> 1 & 15) / 10, q[1] + (q[3] - q[1]) * (q[8] >> 1 & 15) / 10) for q in decks if q[8] & 1]
n = sum(1 for a in p_ for i in an.query(Point(a).buffer(8)) if L[i].distance(Point(a)) < tramos[i][1] + .9 and tramos[i][2] != 2)
dice(n == 0, "ningun pilar en la calzada", f"{len(p_)} pilares")
gr = np.abs(np.diff(rail[:, 2]) / np.maximum(np.diff(rail[:, 3]), .1)).max()
dice(gr < .04, "pendiente de via posible para un metro", f"{gr * 100:.1f} % como mucho")
al = np.array([r[2] - (suelo(r[0], r[1]) or r[2] - 9) for r in rail])
dice(al[:60].min() > 5.5, "tras Bayovar el viaducto no se hunde", f"la via va de {al[:20].min():.1f} a {al[:20].max():.1f} m sobre el terreno")
s0 = min(q[4] - q[5] / 2 for q in est)
dice(s0 > 380, "la infraestructura sigue pasada la estacion", f"{s0:.0f} m de viaducto al norte de la cubierta de Bayovar")
cort = [0] + [i for i in range(1, len(via)) if via[i, 3] < via[i - 1, 3]] + [len(via)]
vias = [via[a:c] for a, c in zip(cort, cort[1:])]
dice(len(vias) == 6, "el patio de maniobras tiene sus seis vias", " ".join(f"{v[-1, 3]:.0f}" for v in vias) + " m")
ramal = LineString(vias[0][:, :2])
dice(eje.distance(Point(vias[0][0, :2])) < 3, "el ramal sale del viaducto", f"a {eje.distance(Point(vias[0][0, :2])):.1f} m del eje")
z = max(min(LineString(u[:, :2]).distance(Point(v[0, :2])) for u in vias if u is not v) for v in vias[1:])
dice(z < 1.6, "las otras cinco nacen del ramal o de la de al lado", f"a {z:.1f} m como mucho")
alt = max(abs(v[0, 2] - np.interp(ramal.project(Point(v[0, :2])), vias[0][:, 3], vias[0][:, 2])) for v in vias[1:])
dice(alt < .2, "y arrancan a su misma altura", f"{alt:.2f} m")
fl = [v[i, 2] - suelo(v[i, 0], v[i, 1]) for v in vias for i in range(len(v)) if v[i, 3] > (260 if v is vias[0] else 80)]
dice(min(fl) > 0 and max(fl) < 2, "dentro del patio van sobre el terreno", f"de {min(fl):.1f} a {max(fl):.1f} m")
corr = shapely.union_all([eje.buffer(4.6, cap_style="flat")] + [LineString(v[:, :2]).buffer(2.1, cap_style="flat") for v in vias])
z = V[shapely.intersects(P[V], corr)]
dice(len(z) == 0, "ninguna construccion en el corredor del tren ni en las vias del patio", f"{len(z)}")
e_ = shapely.union_all([shapely.ops.substring(eje, q[4] - q[5] / 2, q[4] + q[5] / 2).buffer(max(q[11], -q[9]), cap_style="flat") for q in est])
z = V[shapely.intersects(P[V], e_)]
dice(len(z) == 0, "ni dentro de las estaciones", f"{len(z)}")
if len(sys.argv) > 2:
    import pickle
    M = pickle.load(open(sys.argv[2], "rb"))["metro"]
    dd = max(shapely.hausdorff_distance(LineString(v[:, :2]), l) for v, l in zip(vias, [M["ramal"]] + M["patio"]))
    dice(dd < 1.5, "las vias del patio coinciden con OpenStreetMap", f"la que mas se aparta, {dd:.2f} m")

print("Letreros")
c = collections.Counter(q[6] for q in letreros)
dice(sum(v for k, v in c.items() if k < 16) > 6500, "establecimientos con su nombre en la fachada", f"{sum(v for k, v in c.items() if k < 16)}; placas de calle {c[16]}")
loc = np.array([q[:2] for q in letreros if q[6] < 16])
bt = STRtree(P)
_, d = bt.query_nearest(shapely.points(loc), return_distance=True, all_matches=False)
dice(d.max() < 1.2, "ninguno flota: todos pegados a su edificio o a su muro", f"el que mas, a {d.max():.2f} m")
dice(any("IASD Los Ángeles" == q[8] for q in letreros) and any("Buen Pastor" in q[8] for q in letreros) and any("Trilce" in q[8] for q in letreros), "los ejemplos pedidos estan: IASD Los Angeles, Buen Pastor, Trilce")
print("Todo bien" if not mal else f"{mal} MAL")
sys.exit(mal > 0)
