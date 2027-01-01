#!/usr/bin/env python3
"""Integridad de mundo.bin: lo que se ha publicado, leido como lo lee la consola.   verificar.py mundo.bin [--base viejo.bin] [--ciudad ciudad_sjl.pkl]

No mira el generador, sino su resultado. --base: el mundo.bin de San Juan de Lurigancho 1.1.0, para demostrar que no se ha tocado. --ciudad: compara las vias del
patio de Bayovar con OpenStreetMap. Sale con 1 si algo falla."""
import argparse
import collections
import math
import struct
import sys
import zlib

import numpy as np
import shapely
import shapely.ops
from shapely import LineString, Point, STRtree

from comun import GX, GZ, SECTOR
from territorios import DISTRITOS

AP = argparse.ArgumentParser()
AP.add_argument("mundo")
AP.add_argument("--base")
AP.add_argument("--ciudad")
AP = AP.parse_args()
b = open(AP.mundo, "rb").read()
H = struct.unpack_from("<16I", b, 0)
assert H[0] == 0x314D494C and H[1] == 3 and H[11] == GX and H[12] == GZ, "no es un mundo de GTA Lima City, o es de otra reja"
SEC = [struct.unpack_from("<II", b, 64 + 8 * i) for i in range(H[6])]
S_HOJA, S_POI, S_PLACE, S_STR, S_MAP, S_RAIL, S_STATION, S_VIA, S_DIST, S_POLI, S_PUNTO, S_MNODE, S_MEDGE, S_MPT, S_MFIRST, S_MADJ, S_BARRIO = range(17)
texto = lambda o: b[SEC[S_STR][0] + o:b.index(b"\0", SEC[S_STR][0] + o)].decode()
mal = 0


def dice(ok, que, dato=""):
    global mal
    mal += not ok
    print(f"  {'ok ' if ok else 'MAL'}  {que:<74} {dato}")


tabla = lambda s, fmt: [struct.unpack_from(fmt, b, SEC[s][0] + struct.calcsize(fmt) * i) for i in range(SEC[s][1])]
rail, est, via = np.array(tabla(S_RAIL, "<4f")), tabla(S_STATION, "<I11f"), np.array(tabla(S_VIA, "<4f"))
# ---- El indice, hoja a hoja
HGX, HGZ, LADO = -(-GX // 4), -(-GZ // 4), 4 * SECTOR
paginas, hojas, rotas = {}, {}, 0
for h, (o, n, crc) in enumerate(tabla(S_HOJA, "<III")):
    q = b[o:o + n]
    rotas += zlib.crc32(q) != crc
    t = [struct.unpack_from("<II", q, 8 * i) for i in range(18)]
    a = lambda i, f: np.frombuffer(q, f, t[i][1], t[i][0])
    st = q[t[17][0]:t[17][0] + t[17][1]]
    nom = [st[c:st.index(b"\0", c)].decode() for _, c in np.frombuffer(q, np.uint16, t[15][1] * 2, t[15][0]).reshape(-1, 2)]
    hojas[h] = dict(nodo=np.frombuffer(q, np.int16, t[5][1] * 2, t[5][0]).reshape(-1, 2) / 16 + ((h % HGX + .5) * LADO, (h // HGX + .5) * LADO), ghost=a(6, np.uint16),
                    edge=np.frombuffer(q, np.dtype([("a", "<u2"), ("b", "<u2"), ("len", "<u2"), ("name", "<u2"), ("flags", "u1"), ("speed", "u1")]), t[9][1], t[9][0]),
                    curva={r[0]: r[1:] for r in (struct.unpack_from("<Hbbbb", q, t[10][0] + 6 * i) for i in range(t[10][1]))}, main=np.frombuffer(q, np.uint16, t[11][1] * 2, t[11][0]).reshape(-1, 2), dist=a(3, np.uint8), nom=nom)
    for i in range(16):
        x, z = h % HGX * 4 + i % 4, h // HGX * 4 + i // 4
        if x < GX and z < GZ:
            paginas[z * GX + x] = struct.unpack_from("<6I", q, t[0][0] + 24 * i)
# Toda la red en una sola lista: cada cruce, una vez; los de la raya, con el numero que tienen al otro lado
base, n_ = {}, 0
for h, q in hojas.items():
    q["n"] = len(q["nodo"]) - len(q["ghost"])
    base[h] = n_
    n_ += q["n"]
gn = np.vstack([q["nodo"][:q["n"]] for q in hojas.values()])
ge, curva, perdidos = [], {}, 0
for h, q in hojas.items():
    def real(a):
        global perdidos
        if a < q["n"]:
            return base[h] + int(a)
        g = int(q["ghost"][a - q["n"]])
        o = h + (g >> 12) % 3 - 1 + ((g >> 12) // 3 - 1) * HGX
        if o not in hojas or (g & 4095) >= hojas[o]["n"] or np.abs(hojas[o]["nodo"][g & 4095] - q["nodo"][a]).max() > .1:
            perdidos += 1
            return None
        return base[o] + (g & 4095)
    for i, e in enumerate(q["edge"]):
        if e["a"] < q["n"]:
            z = real(e["b"])
            if z is None:
                continue
            if i in q["curva"]:
                curva[len(ge)] = q["curva"][i]
            ge.append((base[h] + int(e["a"]), z, int(e["len"]), q["nom"][e["name"]], int(e["flags"]), int(e["speed"])))
        else:
            real(e["a"])
casas, decks, letreros, nudos, tramos = [], [], [], [], []
malas = collections.Counter()
RELIEVE = np.full((GZ * 52 + 1, GX * 52 + 1), np.nan, np.float32)
num = {}                                           # por sector: cruces, tramos
for k, (o, n, crc, fo, fs, x) in paginas.items():
    if not n:
        continue
    malas["suma"] += zlib.crc32(b[o:o + n]) != crc
    by = struct.unpack("<h", struct.pack("<H", x >> 16))[0]
    t = [struct.unpack_from("<II", b, o + 8 * i) for i in range(21)]
    X, Z = k % GX * SECTOR, k // GX * SECTOR
    hh = by + np.frombuffer(b, np.int16, 53 * 53, o + t[1][0]).reshape(53, 53) / 32
    i, j = k % GX * 52, k // GX * 52
    viejo = RELIEVE[j:j + 53, i:i + 53]
    malas["grieta"] += int((np.abs(viejo - hh) > .04).sum())
    RELIEVE[j:j + 53, i:i + 53] = hh
    own = struct.unpack_from("<17H", b, o + t[15][0])[16]
    q = np.frombuffer(b, np.dtype([("x", "<i2"), ("z", "<i2"), ("y", "<i2"), ("yaw", "<u2"), ("w", "u1"), ("d", "u1"), ("f", "u1"), ("st", "u1"), ("look", "u1"), ("sign", "u1"), ("seed", "<u2")]), own, o + t[14][0])
    u = np.where(q["f"] & 128, 1.0, .25)
    casas.append(np.column_stack([X + q["x"] / 64, Z + q["z"] / 64, by + q["y"] / 64, q["yaw"] / 65536 * 2 * np.pi, q["w"] * u, q["d"] * u, q["f"] & 127, q["st"]]))
    decks += [struct.unpack_from("<7fBBH", b, o + t[18][0] + 32 * i) for i in range(t[18][1])]
    for i in range(t[19][1]):
        r = struct.unpack_from("<hhhHBBBBHH", b, o + t[19][0] + 16 * i)
        a = o + t[20][0] + r[8]
        letreros.append((X + r[0] / 64, Z + r[1] / 64, by + r[2] / 64, r[3] / 65536 * 2 * math.pi, r[4] / 16, r[5] / 64, r[6], r[7], b[a:b.index(b"\0", a)].decode()))
    nd = [struct.unpack_from("<hhhBBBBH", b, o + t[6][0] + 12 * i) for i in range(t[6][1])]
    nudos += [(X + r[0] / 32, Z + r[1] / 32, by + r[2] / 32) for r in nd]
    ed = [struct.unpack_from("<BBHBBBBBBBBHHBBBB", b, o + t[8][0] + 20 * i) for i in range(t[8][1])]
    num[k] = (nd, ed, np.frombuffer(b, np.uint16, t[7][1], o + t[7][0]))
    pts = np.frombuffer(b, np.int16, t[9][1] * 3, o + t[9][0]).reshape(-1, 3) / 32
    malas["puntos"] += len(pts) > 768
    malas["objetos"] += t[10][1] > 384
    for r in ed:
        c = pts[r[12]:r[12] + r[13]]
        tramos.append((LineString(np.column_stack([X + c[:, 0], Z + c[:, 1]])), r[6] / 16, r[1], by + c[:, 2]))
C = np.vstack(casas)


def suelos(x, z):
    """Cota del terreno, con los mismos triangulos que la consola; NaN donde no hay pagina."""
    u, v = np.asarray(x, float) / 9, np.asarray(z, float) / 9
    i, j = np.clip(u.astype(int), 0, RELIEVE.shape[1] - 2), np.clip(v.astype(int), 0, RELIEVE.shape[0] - 2)
    a, c = u - i, v - j
    return np.where(a + c <= 1, RELIEVE[j, i] + (RELIEVE[j, i + 1] - RELIEVE[j, i]) * a + (RELIEVE[j + 1, i] - RELIEVE[j, i]) * c, RELIEVE[j + 1, i + 1] + (RELIEVE[j + 1, i] - RELIEVE[j + 1, i + 1]) * (1 - a) + (RELIEVE[j, i + 1] - RELIEVE[j + 1, i + 1]) * (1 - c))


def suelo(x, z):
    y = float(suelos(x, z))
    return None if math.isnan(y) else y


F, o_ = np.column_stack([np.sin(C[:, 3]), np.cos(C[:, 3])]), C[:, :2]
R = np.column_stack([F[:, 1], -F[:, 0]])
r_, f_ = R * (C[:, 4] / 2)[:, None], F * (C[:, 5] / 2)[:, None]
P = shapely.polygons(np.stack([o_ + r_ + f_, o_ - r_ + f_, o_ - r_ - f_, o_ + r_ - f_], axis=1))
ESTACION, MURO = 37, 39
viv = (C[:, 7] != ESTACION) & (C[:, 7] != MURO)

print("Archivo")
dice(rotas == 0 and malas["suma"] == 0, "todas las sumas cuadran", f"{len(hojas)} hojas, {len(num)} paginas, {len(b) / 1e6:.0f} MB")
dice(max(q[1] for q in paginas.values()) <= 199280 and H[2] < 400 << 10, "lo que se carga cabe donde tiene que caber", f"pagina mayor {max(q[1] for q in paginas.values()) >> 10} KB, hoja mayor {H[8] >> 10} KB, raiz {H[2] >> 10} KB")
dice(malas["puntos"] == 0 and malas["objetos"] == 0, "ningun sector pasa de lo que admite el juego", "768 puntos de calle y 384 objetos")
dice(malas["grieta"] == 0, "el relieve casa entre paginas vecinas, vertice a vertice", "")
dice(perdidos == 0, "los cruces de la raya existen al otro lado, en su sitio", f"{sum(len(q['ghost']) for q in hojas.values())} entre hojas")
sueltas = 0
for k, (nd, ed, ar) in num.items():
    for v in [e[2] for e in ed]:
        o = k + (v >> 12) % 3 - 1 + ((v >> 12) // 3 - 1) * GX
        sueltas += o not in num or (v & 4095) >= len(num[o][0])
    for v in ar.tolist():
        o = k + (v >> 12) % 3 - 1 + ((v >> 12) // 3 - 1) * GX
        sueltas += o not in num or (v >> 1 & 255) >= len(num[o][1])
dice(sueltas == 0, "ninguna calle acaba en un cruce que no existe, tampoco entre paginas", "")
if AP.base:
    w = open(AP.base, "rb").read()
    o0, iguales, mixtas, falta = struct.unpack_from("<I", w, 32)[0], 0, 0, collections.Counter()
    for v in range(33 * 44):
        o, n = struct.unpack_from("<II", w, o0 + 24 * v)
        if not n:
            continue
        k = v // 33 * GX + v % 33
        p, m = paginas[k][:2]
        if w[o:o + n] == b[p:p + m]:
            iguales += 1
            continue
        mixtas += 1                                  # por aqui pasa la frontera: lo viejo tiene que seguir estando, con el mismo numero
        tv, tn = [struct.unpack_from("<II", w, o + 8 * i) for i in range(21)], [struct.unpack_from("<II", b, p + 8 * i) for i in range(21)]
        cv, cn = struct.unpack_from("<17H", w, o + tv[15][0])[16], struct.unpack_from("<17H", b, p + tn[15][0])[16]
        cota = lambda x: struct.unpack("<h", struct.pack("<H", x >> 16))[0]
        dy = cota(struct.unpack_from("<I", w, o0 + 24 * v + 20)[0]) - cota(paginas[k][5])   # la cota de referencia puede cambiar; la de verdad, no
        casa = lambda q, a, s: struct.pack("<hhi", *struct.unpack_from("<hh", q, a), struct.unpack_from("<h", q, a + 4)[0] + s) + q[a + 6:a + 16]
        nuevas = {casa(b, p + tn[14][0] + 16 * i, 0) for i in range(cn)}
        falta["casas"] += sum(casa(w, o + tv[14][0] + 16 * i, dy * 64) not in nuevas for i in range(cv))
        falta["cruces"] += sum(bool((np.abs(np.array(struct.unpack_from("<hhh", w, o + tv[6][0] + 12 * i)) + (0, 0, dy * 32) - struct.unpack_from("<hhh", b, p + tn[6][0] + 12 * i)) > (0, 0, 16)).any()) for i in range(tv[6][1]))   # en la raya misma, medio metro: el terreno del otro lado ya no es el mismo
        falta["tramos"] += sum(w[o + tv[8][0] + 20 * i:o + tv[8][0] + 20 * i + 10] != b[p + tn[8][0] + 20 * i:p + tn[8][0] + 20 * i + 10] for i in range(tv[8][1]))
        falta["total"] += cv
    dice(not falta["casas"] and not falta["cruces"] and not falta["tramos"] and iguales + mixtas == 724, "San Juan de Lurigancho, intacto", f"{iguales} paginas iguales byte a byte; en las {mixtas} de la frontera estan sus {falta['total']} casas, sus cruces y sus calles" + (f"; FALTAN {dict(falta)}" if falta["casas"] + falta["cruces"] + falta["tramos"] else ""))

if AP.base and falta["cruces"] + falta["tramos"]:
    print("      ", dict(falta))

print("Distritos")
dis = tabla(S_DIST, "<IHHHBB")
hechos = [(d, q) for d, q in zip(DISTRITOS, dis) if q[5]]
dice(len(dis) == 50, "los 50 distritos estan en el plan", f"{len(hechos)} construidos")
poli = tabla(S_POLI, "<IHH")
pu = np.array(tabla(S_PUNTO, "<HH"), float)
fig = {c: shapely.Polygon(pu[a:a + n]) for a, n, c in poli if c != 255}
for d, q in hechos:
    print(f"       {d[1]:<26} {fig[DISTRITOS.index(d) + 1].area / 1e6:7.2f} km2" + (f"   (INEI: {d[5]:.2f})" if d[5] else ""))
ids = [DISTRITOS.index(d) + 1 for d, _ in hechos]
sol = max((shapely.intersection(fig[i], fig[j]).area for i in ids for j in ids if i < j), default=0)
dice(sol < 60000, "los limites no se pisan", f"lo que mas, {sol / 1e4:.1f} ha (se dibujan con 8 m de tolerancia)")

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
dice(max(km.values()) / t > .97, "las calles de toda la ciudad forman una sola red", f"{max(km.values()):.0f} de {t:.0f} km; {len(km) - 1} trozos sueltos")
gordo = max(km, key=km.get)
for d, q in hechos:
    g = fig[DISTRITOS.index(d) + 1]
    shapely.prepare(g)
    m = np.nonzero(shapely.contains_xy(g, gn[:, 0], gn[:, 1]))[0]
    c = np.mean([raiz(int(i)) == gordo for i in m])
    dice(c > .93, f"  {d[1]}: unido a los demas", f"{c * 100:.1f} % de sus {len(m)} cruces")
# La red principal: unida, y cada cruce en el mismo sitio que en su hoja
mn, me = tabla(S_MNODE, "<HHHH"), tabla(S_MEDGE, "<HHHHIIHH")
d = max(float(np.abs(hojas[q[2]]["nodo"][q[3]] - q[:2]).max()) for q in mn)
pm = list(range(len(mn)))


def rm(a):
    while pm[a] != a:
        pm[a] = pm[pm[a]]
        a = pm[a]
    return a


for e in me:
    pm[rm(e[0])] = rm(e[1])
kp = collections.Counter()
for e in me:
    kp[rm(e[0])] += e[3] / 1000
dice(d < .7 and max(kp.values()) / sum(kp.values()) > .97, "la red principal coincide con la fina y es de una pieza", f"{len(mn)} cruces, {max(kp.values()):.0f} de {sum(kp.values()):.0f} km")
A = STRtree(shapely.points(np.array(nudos)[:, :2]))
_, d = A.query_nearest(shapely.points(gn), return_distance=True, all_matches=False)
dice(len(nudos) == len(gn) and d.max() < .6, "cada cruce del mapa 2D esta en el mundo 3D, en su sitio", f"{len(gn)} cruces, el que mas se aparta {d.max():.2f} m")
dice(len(tramos) == len(ge), "cada calle del mapa 2D esta en el mundo 3D", f"{len(ge)} tramos")
L = np.array([q[0] for q in tramos])
an = STRtree(L)
peor = []
for i, e in enumerate(ge[::11]):
    i *= 11
    p, q, c = gn[e[0]], gn[e[1]], curva.get(i)
    pts = [p, q] if not c else [p, p + (q - p) / 3 + np.array(c[:2]) * .75, p + (q - p) * 2 / 3 + np.array(c[2:]) * .75, q]
    m = LineString(pts)
    s = [j for j in an.query(m.buffer(1)) if L[j].hausdorff_distance(m) < 14]
    peor.append(min((L[j].hausdorff_distance(m) for j in s), default=99))
dice(np.percentile(peor, 99) < 4.5, "la linea del mapa sigue la calle, curvas incluidas", f"mediana {np.median(peor):.2f} m, 99 % por debajo de {np.percentile(peor, 99):.1f} m")
inter, V = 0, np.nonzero(viv)[0]
T = STRtree(P[V])
i, j = T.query(P[V], predicate="intersects")
m = i < j
i, j = V[i[m]], V[j[m]]
k = shapely.area(shapely.intersection(P[i], P[j])) / np.minimum(shapely.area(P[i]), shapely.area(P[j]))
dice((k > .8).sum() < 120, "sin construcciones duplicadas (una encima de otra)", f"{int((k > .8).sum())} parejas de {len(V)} edificios")
ejes = np.concatenate([shapely.get_coordinates(shapely.line_interpolate_point(l, np.arange(3, max(3.1, l.length - 3), 8.0))) for l, hw, c, _ in tramos])
h_, _ = STRtree(shapely.points(ejes)).query(P[V], predicate="contains")
dice(len(np.unique(h_)) == 0, "ninguna casa en medio de una calle", f"{len(np.unique(h_))}")
# Lo que ve el jugador: si por algun lado la base queda mas alta de lo que baja el zocalo (9 m), se ve aire debajo; si la fachada queda hundida, no hay puerta
Cv, Fv, Rv = C[viv], F[viv], R[viv]
ys = np.array([suelos(*(Cv[:, :2] + Fv * (Cv[:, 5] / 2 * a)[:, None] + Rv * (Cv[:, 4] / 2 * e)[:, None]).T) for a in (-1, 0, 1) for e in (-1, 0, 1)])
aire = float(np.nanmax(Cv[:, 2] - np.nanmin(ys, 0)))
hondo = int((np.nanmax(ys[-3:], 0) - Cv[:, 2] > 2.6).sum())
dice(aire < 9, "ninguna casa flota: el zocalo siempre llega al terreno", f"la que mas necesita {aire:.1f} m; llega a 9")
dice(hondo < .003 * len(Cv), "fachada algo enterrada: menos del 0,3 %, en laderas extremas", f"{hondo} de {len(Cv)}")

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
dice(len(tapados) <= 6, "a los destinos se llega sin topar con un muro", "salvo recintos con porton: " + ", ".join(tapados) if tapados else "")

print("Puentes y pasarelas")
pu_ = [q for q in decks if q[7] in (7, 8)]
pas = [q for q in decks if q[7] == 9]
fin_ = np.array([q[:2] + (q[4],) for q in pu_] + [q[2:4] + (q[5],) for q in pu_])
TT = STRtree(shapely.points(fin_[:, :2]))
corte = 0
for k, p in enumerate(fin_):                         # cada punta: otra punta a su altura, o el suelo
    j = [i for i in TT.query(Point(p[:2]), predicate="dwithin", distance=.3) if i != k and abs(fin_[i, 2] - p[2]) < .25]
    if not j and abs((suelo(*p[:2]) if suelo(*p[:2]) is not None else -99) - p[2]) > .6:
        corte += 1
        print("       punta suelta en", [round(float(v), 1) for v in p], "suelo", suelo(*p[:2]))
dice(corte <= 3, "ningun tablero acaba en el aire: o sigue, o apoya en el suelo", f"{len(pu_)} tramos de puente y rampa, {sum(math.dist(q[:2], q[2:4]) for q in pu_) / 1000:.1f} km; {corte} puntas sueltas")
pe = [abs(q[5] - q[4]) / max(.5, math.dist(q[:2], q[2:4])) for q in pu_]
dice(np.percentile(pe, 99) < .17, "rampas que un carro puede subir", f"99 % por debajo del {np.percentile(pe, 99) * 100:.0f} %; la mayor, {max(pe) * 100:.0f} %")
LT = STRtree([q[0] for q in tramos])
choca = 0
for q in pu_ + [q for q in pas if not q[9]]:
    l = LineString([q[:2], q[2:4]])
    for i in LT.query(l, predicate="crosses"):
        x = shapely.intersection(l, tramos[i][0])
        if x.geom_type != "Point":
            continue
        yo = q[4] + (q[5] - q[4]) * l.project(x) / l.length
        c = tramos[i][0]
        otro = float(np.interp(c.project(x), [c.project(Point(v)) for v in c.coords], tramos[i][3]))
        if .6 < abs(yo - otro) < 3.6:
            choca += 1
            print("       paso bajo en", round(x.x), round(x.y), f"{abs(yo - otro):.1f} m", "pasarela" if q[7] == 9 else "")
dice(choca <= 12, "por debajo se pasa: 3,6 m libres o mas", f"{choca} pasos mas bajos")
dice(len(pas) > 50, "pasarelas de peatones", f"{len(pas)} tramos, {sum(q[9] for q in pas)} de escalera")

print("Linea 1")
eje = LineString(rail[:, :2])
dice(len(est) == 8 and len({texto(q[0]) for q in est}) == 8, "ocho estaciones con su nombre", ", ".join(texto(q[0])[9:] for q in est))
dice(len({(round(q[5]), round(q[8], 1), round(q[9], 1), round(q[10], 1), round(q[11], 1)) for q in est}) == 8, "ninguna mide igual que otra", "largos " + " ".join(f"{q[5]:.0f}" for q in est))
nom = collections.Counter(q[8].replace("Estación ", "") for q in letreros if q[6] == 17)
dice(all(nom[texto(q[0])[9:]] >= 8 for q in est), "todas con su nombre a la vista, en andenes y fachadas", " ".join(f"{v}" for v in nom.values()))
main = sorted([q for q in decks if q[7] == 4], key=lambda q: q[9])
salto = max(math.dist(p[2:4], q[:2]) + abs(p[5] - q[4]) for p, q in zip(main, main[1:]) if q[9] == p[9] + 1)
falta = [p[9] for p, q in zip(main, main[1:]) if q[9] != p[9] + 1]
dice(salto < .05 and not falta, "el tablero no tiene cortes", f"{len(main)} tramos, {sum(math.dist(q[:2], q[2:4]) for q in main) / 1000:.2f} km")
pil = [q[9] * 24 + (q[8] >> 1 & 15) * 2.4 for q in main if q[8] & 1]
dice(np.diff(pil).max() < 42 and pil[0] < 30, "pilares en todo el recorrido, sin vanos imposibles", f"{len(pil)}; el vano mayor {np.diff(pil).max():.0f} m (antes, 864)")
p_ = [(q[0] + (q[2] - q[0]) * (q[8] >> 1 & 15) / 10, q[1] + (q[3] - q[1]) * (q[8] >> 1 & 15) / 10) for q in decks if q[8] & 1 and q[7] in (4, 5)]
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
if AP.ciudad:
    import pickle
    M = pickle.load(open(AP.ciudad, "rb"))["metro"]
    dd = max(shapely.hausdorff_distance(LineString(v[:, :2]), l) for v, l in zip(vias, [M["ramal"]] + M["patio"]))
    dice(dd < 1.5, "las vias del patio coinciden con OpenStreetMap", f"la que mas se aparta, {dd:.2f} m")

print("Letreros")
c = collections.Counter(q[6] for q in letreros)
dice(sum(v for k, v in c.items() if k < 16) > 18000, "establecimientos con su nombre en la fachada", f"{sum(v for k, v in c.items() if k < 16)}; placas de calle {c[16]}")
loc = np.array([q[:2] for q in letreros if q[6] < 16])
bt = STRtree(P)
_, d = bt.query_nearest(shapely.points(loc), return_distance=True, all_matches=False)
dice(np.percentile(d, 99.9) < 1.2, "ninguno flota: todos pegados a su edificio o a su muro", f"el que mas, a {d.max():.2f} m")
dice(any("IASD Los Ángeles" == q[8] for q in letreros) and any("Buen Pastor" in q[8] for q in letreros) and any("Trilce" in q[8] for q in letreros), "los ejemplos pedidos estan: IASD Los Angeles, Buen Pastor, Trilce")
print("Todo bien" if not mal else f"{mal} MAL")
sys.exit(mal > 0)
