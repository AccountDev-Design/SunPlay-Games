#!/usr/bin/env python3
"""Tercera parte: escribe mundo.bin por sectores de 468 m.   mundo.py ciudad.pkl DATOS/mundo.bin [mapa.png] [--solo i,j,i2,j2]

  [cabecera][indice, siempre en memoria][paginas cercanas][paginas lejanas]

El indice lleva solo lo que hace falta en todo el distrito: tabla de sectores, red de rutas del GPS, locales, lugares, textos, zonas y
relieve grueso. Calles, casas, suelo y mobiliario van en la pagina de su sector y se leen al acercarse. El formato, en include/gp4/world_format.h."""
import collections
import math
import multiprocessing as mp
import pickle
import struct
import sys
import time
import zlib

import numpy as np
import shapely
import shapely.errors
import shapely.ops
import shapely.prepared
from PIL import Image, ImageDraw
from shapely import LineString, Point, Polygon, STRtree, box

import locales
from comun import CELL, D, GX, GZ, HC, NHX, NHZ, SECTOR, SUB, W, Relief, smooth

T0 = time.time()
say = lambda *a: print(f"[{time.time() - T0:5.1f}]", *a, flush=True)
C = pickle.load(open(sys.argv[1], "rb"))
B, H, nodes, ny, edges, prof, trim, hulls, node_r, signal, arms, zone, hood, casa, axis = (C[k] for k in "B H nodes ny edges prof trim hulls node_r signal arms zone hood casa axis".split())
P = B["P"]
shapely.prepare(P)
G = Relief(H)
G_WILD, G_ROCK, G_ROAD, G_CROSS, G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE, G_WATER, G_BUILDING, G_RURAL, G_SAND, G_FOREST, G_LIMIT, G_PITCH = range(16)
M_STREET, M_AVENUE, M_ASPHALT, M_CROSSWALK, M_SIDEWALK, M_PLAZA, M_PARK, M_YARD, M_CONCRETE, M_RURAL, M_CURB, M_QUAY, M_PARAPET, M_PITCH, M_ONEWAY, M_STEPS = range(16)
RAISED = (G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE, G_PITCH)
PLANAR = (M_ASPHALT, M_SIDEWALK, M_PLAZA, M_PARK, M_YARD, M_CONCRETE, M_PITCH)
SC = {M_ASPHALT: 10, M_SIDEWALK: 4, M_PLAZA: 7, M_PARK: 9, M_YARD: 8, M_CONCRETE: 9, M_PITCH: 24, M_RURAL: 8}
STYLES = "Tower Twin Octagon Fins Cross Slab Corner Deco Motel Walkup Row House Bungalow Villa Court Mall Shops Hotel Hospital Civic Warehouse Factory Tanks Garage Office Church Hangar Terminal Control Stilt Gas Lookout Kiosk Boatyard Casa Precaria Colegio Estacion Mercado".split()
ST = {n: i for i, n in enumerate(STYLES)}
PROPS = "Lamp Lamp2 Palm0 Palm1 Tree Tree2 Pine Bush Bench Bin Hydrant Signal Stop BusStop Pole Fence Container Tank Crane Umbrella Fountain Rock Table Sign Chimney Boat Kiosk Barrier Pool Swing Hedge Lighthouse Billboard Cone".split()
PK = {n: i for i, n in enumerate(PROPS)}
Z_CENTRO, Z_FINAN, Z_RESID, Z_LADERA, Z_PLAYA, Z_INDUS, Z_BOSQUE, Z_CERRO, Z_AGUA, Z_PARQUE = range(10)
CURB = .16
CLS = {0: 0, 1: 0, 2: 0, 3: 1, 4: 1, 5: 1, 6: 2}   # clase de datos -> WC_AVENUE, WC_STREET, WC_RURAL
SPEED = {0: 22.0, 1: 15.5, 2: 14.0, 3: 12.0, 4: 9.0, 5: 7.0, 6: 8.0}
snap = lambda g: shapely.set_precision(g, 1 / 32)
E, N = len(edges), len(nodes)
line = np.array([e["l"] for e in edges])
length = shapely.length(line)
hw, sw, K = np.array([e["hw"] for e in edges]), np.array([e["sw"] for e in edges]), np.array([e["k"] for e in edges])
vel = np.array([min(SPEED[k], 4.2 + 7.2 * max(0.0, float(h) - 2.2)) for k, h in zip(K, hw)])   # por un pasaje de 4,6 m se va despacio: el GPS y el trafico lo evitan si hay otra calle
CZ, CX = zone.shape
zone_at = lambda x, z: int(zone[min(CZ - 1, max(0, int(z / SUB))), min(CX - 1, max(0, int(x / SUB)))])
secof = lambda x, z: int(min(GZ - 1, max(0, z // SECTOR))) * GX + int(min(GX - 1, max(0, x // SECTOR)))
pieces = lambda g, least=.05: [p for p in getattr(g, "geoms", [g]) if p.geom_type == "Polygon" and p.area > least]

for k_ in ("bench", "bus_stop", "power_tower", "water_tower"):
    B["infra"][k_] = [(g.centroid, n) for g, n in B["infra"].get(k_, [])]

# ---- 1. Calles: acabado, vereda y duenos -------------------------------------------------------------------------------------
midp = shapely.get_coordinates(shapely.line_interpolate_point(line, .5, normalized=True))
grade = np.array([np.abs(np.gradient(y, s)).max() if len(s) > 1 else 0 for s, y in prof])
ezone = np.array([zone_at(*q) for q in midp])
kerb = (sw >= .85) & (K <= 4) & (ezone != Z_LADERA) & (ezone != Z_CERRO) & (grade < .17)     # con vereda levantada
r = np.random.default_rng(3).random(E)
paved = np.array([e["paved"] or "" for e in edges])
dirt = np.isin(paved, ["unpaved", "dirt", "gravel", "ground"]) | ((paved == "") & (K >= 4) & np.isin(ezone, (Z_LADERA, Z_CERRO)) & (r < .62)) | (K == 6)
owner_n = np.array([secof(*p) for p in nodes])
owner_e = np.array([owner_n[e["a"]] for e in edges])
by_n, by_e = [[] for _ in range(GX * GZ)], [[] for _ in range(GX * GZ)]
idx_n, idx_e = np.zeros(N, int), np.zeros(E, int)
for n in range(N):
    idx_n[n] = len(by_n[owner_n[n]])
    by_n[owner_n[n]].append(n)
for e in range(E):
    idx_e[e] = len(by_e[owner_e[e]])
    by_e[owner_e[e]].append(e)
say("por sector, como mucho:", max(map(len, by_n)), "cruces,", max(map(len, by_e)), "tramos")
assert max(map(len, by_e)) < 256 and max(map(len, by_n)) < 256


def rel(me, other):                                 # sector vecino visto desde `me`: 0..8, 4 es el mismo
    dx, dz = other % GX - me % GX, other // GX - me // GX
    assert abs(dx) <= 1 and abs(dz) <= 1, (me, other)
    return (dz + 1) * 3 + dx + 1


def offset(l, s, o):
    L = l.length
    a, b = l.interpolate(max(0, s - .4)), l.interpolate(min(L, s + .4))
    p, k = l.interpolate(s), max(1e-6, math.hypot(b.x - a.x, b.y - a.y))
    return p.x + (b.y - a.y) / k * o, p.y - (b.x - a.x) / k * o


def strip(l, s0, s1, o0, o1):
    c = [s0] + [s for s in (l.project(Point(p)) for p in l.coords[1:-1]) if s0 + 1 < s < s1 - 1] + [s1]
    return [(s, offset(l, s, o0), offset(l, s, o1)) for s in c]


def strip_poly(p):
    return snap(shapely.make_valid(Polygon([q[1] for q in p] + [q[2] for q in p][::-1])))


def edge_strips(i):
    l, h = line[i], hw[i]
    s0, s1 = trim[i][0], l.length - trim[i][1]
    out = []
    if s1 - s0 < .4:
        return out
    a, b = edges[i]["a"], edges[i]["b"]
    zebra = lambda n: len(arms[n]) > 2 and (signal[n] or K[i] <= 2) and h > 2.6
    if kerb[i] and s1 - s0 > 20:
        if zebra(a):
            out.append((M_CROSSWALK, strip(l, s0, s0 + 3.2, h, -h), 3.2)); s0 += 3.2
        if zebra(b):
            out.append((M_CROSSWALK, strip(l, s1 - 3.2, s1, h, -h), 3.2)); s1 -= 3.2
    m = M_RURAL if dirt[i] else M_STREET if K[i] >= 3 else M_ONEWAY if edges[i]["one"] else M_AVENUE
    out.append((m, strip(l, s0, s1, h, -h), 16 if m in (M_AVENUE, M_ONEWAY) else 10))
    return out


stairs = [(l, k, n) for l, k, n, _ in B["foot"] if k in ("steps", "pedestrian", "footway", "path") and l.length > 4]
st_tree, st_w = STRtree([l for l, *_ in stairs]), {"steps": 1.2, "pedestrian": 1.8, "footway": .9, "path": .7}
e_tree, n_tree = STRtree(line), STRtree(shapely.points(nodes))
LK = {"park": (M_PARK, G_PARK), "pitch": (M_PITCH, G_PITCH), "school": (M_CONCRETE, G_CONCRETE), "plaza": (M_PLAZA, G_PLAZA), "cemetery": (M_PARK, G_PARK), "medical": (M_CONCRETE, G_CONCRETE), "retail": (M_CONCRETE, G_CONCRETE)}
land = [(k, g, n) for k, g, n in B["land"] if k in LK and g.area > 25 and not (k == "park" and g.area > 400000)]
land.sort(key=lambda q: {"school": 0, "medical": 0, "retail": 0, "cemetery": 1, "park": 2, "plaza": 3, "pitch": 4}[q[0]])
l_tree = STRtree([g for _, g, _ in land])
river = shapely.union_all([g if "Polygon" in g.geom_type else g.buffer(5) for k, g, _ in B["water"] if k in ("river", "stream", "pond") or (k == "canal" and g.length > 300)]).intersection(box(0, 0, W, D))
shapely.prepare(river)

# ---- 2. Edificios: estilo, acabado y locales --------------------------------------------------------------------------------------
M = len(casa["x"])
x, z, w_, d_, fx, fz = (casa[k].copy() for k in ("x", "z", "w", "d", "fx", "fz"))
fl, cons, row, cedge = casa["floors"].astype(int), casa["cons"], casa["row"], casa["edge"]
rng = np.random.default_rng(77)
seed = rng.integers(1, 65536, M)
area = w_ * d_
hz = zone[np.clip((z / SUB).astype(int), 0, CZ - 1), np.clip((x / SUB).astype(int), 0, CX - 1)]
r1, r2 = rng.random(M), rng.random(M)
style = np.full(M, ST["Casa"])
light = (cons < .42) & (r1 < .55 - cons) & (fl == 1)
style[light] = ST["Precaria"]
# Acabado: 0 ladrillo visto, 1 tarrajeado y pintado, 2 fachada pintada y costados de ladrillo, 3 mayolica
fin = np.where(r2 < .10 + .42 * cons, 1, np.where(r2 < .30 + .62 * cons, 2, 0))
fin = np.where((cons > .75) & (r2 > .93), 3, fin)
ground_f = np.where(row & (K[cedge] <= 3) & (rng.random(M) < np.where(K[cedge] <= 2, .62, .30)), 2, np.where(row & (w_ > 5) & (rng.random(M) < .38), 1, np.where(rng.random(M) < .4, 3, 0)))
look = fin | ground_f << 3
cls = np.array([c or "" for c in casa["cls"]])
school = np.isin(cls, ["school", "kindergarten", "college", "university"])
for k, g, n in land:
    if k == "school":
        c = np.nonzero((np.abs(x - g.centroid.x) < 300) & (np.abs(z - g.centroid.y) < 300))[0]
        school[c[shapely.contains_xy(g, x[c], z[c])]] = True
style[school & (area > 40)] = ST["Colegio"]
fl[school] = np.clip(fl[school], 1, 3)
large = (area > 420) & ~school
indus = hz == Z_INDUS
style[large] = np.where(indus | (r1 < .55), ST["Warehouse"], np.where(r1 < .8, ST["Mall"], ST["Office"]))[large]
fl[large] = np.where(style == ST["Warehouse"], np.clip(fl, 1, 2), np.clip(fl, 2, 4))[large]
style[np.isin(cls, ["church", "chapel", "temple"]) & (area > 60)] = ST["Church"]
style[np.isin(cls, ["industrial", "warehouse"])] = ST["Warehouse"]
style[(cls == "hospital")] = ST["Hospital"]
fl[cls == "hospital"] = np.clip(fl, 3, 6)[cls == "hospital"]
ave = row & (K[cedge] <= 2) & (area > 70) & (np.minimum(w_, d_) > 6) & (style == ST["Casa"])
tall = ave & (rng.random(M) < .22)                  # en las avenidas, edificios de mas plantas con negocio abajo
style[tall] = np.where(r1 < .5, ST["Corner"], np.where(r1 < .75, ST["Shops"], ST["Walkup"]))[tall]
fl[tall] = np.clip(fl + 1, 2, 6)[tall]
markets = [p for p in B["places"] if p["conf"] > .55 and "mercado" in p["name"].lower() and not any(q in p["name"].lower() for q in ("negros", "libre", "super"))]
for p in markets:
    d = np.hypot(x - p["x"], z - p["z"])
    c = np.nonzero((d < 60) & (area > 180))[0]
    if len(c):
        i = c[np.argmin(d[c])]
        style[i], fl[i] = ST["Mercado"], 1
sign = np.zeros(M, int)
gone = np.zeros(M, bool)
rail_p = axis.buffer(6.5)
shapely.prepare(rail_p)
gone |= shapely.contains_xy(rail_p, x, z)           # nada debajo del eje del viaducto
# Estaciones: sus plantas se quitan y se pone la estacion entera sobre el eje
stations = []
for nm, s, sx, sz in C["stations"]:
    a, b = np.array(axis.interpolate(max(0, s - 20)).coords[0]), np.array(axis.interpolate(s + 20).coords[0])
    u = (b - a) / np.hypot(*(b - a))
    q = np.array(axis.interpolate(s).coords[0])
    y = float(np.interp(s, *C["rail"]))
    e0, e1 = np.array(axis.interpolate(max(0, s - 51)).coords[0]), np.array(axis.interpolate(s - 49).coords[0])   # pie de la escalera, como Tren::entrada
    d0 = (e1 - e0) / np.hypot(*(e1 - e0))
    pie = np.array(axis.interpolate(s - 50).coords[0]) + np.array([d0[1], -d0[0]]) * 6.3 - d0 * 3.0
    stations.append(dict(name=nm, x=q[0], z=q[1], ux=u[0], uz=u[1], y=y, s=s, ex=float(pie[0]), ez=float(pie[1])))
    gone |= (np.abs((x - q[0]) * u[0] + (z - q[1]) * u[1]) < 58) & (np.abs((x - q[0]) * u[1] - (z - q[1]) * u[0]) < 13)
add = collections.defaultdict(list)


def extra(px, pz, w, d, f, st, floors, lk=0, sg=0, y=None):
    for k, v in dict(x=px, z=pz, w=w, d=d, fx=f[0], fz=f[1], st=ST[st], fl=floors, look=lk, sign=sg, y=y).items():
        add[k].append(v)


for q in stations:
    extra(q["x"], q["z"], 100, 19, (q["uz"], -q["ux"]), "Estacion", 1, y=float(G(q["x"], q["z"])))
pois, places, texts = locales.elegir(dict(x=x, z=z, w=w_, d=d_, fx=fx, fz=fz, fl=fl, row=row, style=style, area=area, gone=gone, sign=sign, edge=cedge, look=look, seed=seed), ST, B["places"], stations, G, K, cons, hz)
suyos = {n for n, *_ in locales.PLACES}
andables = np.nonzero((K <= 4) & (sw >= .75))[0]
a_tree = STRtree(line[andables])


def vereda(nm, a, b):
    """Los sitios de la historia, en la vereda de la calle mas cercana: se puede llegar andando y en coche."""
    if nm not in suyos:
        return nm, a, b
    i = int(andables[int(a_tree.query_nearest(Point(a, b))[0])])
    l = line[i]
    s = float(np.clip(l.project(Point(a, b)), min(3, l.length / 2), max(l.length - 3, l.length / 2)))
    p, q, r = (np.array(l.interpolate(t).coords[0]) for t in (s, max(0, s - .5), min(l.length, s + .5)))
    d = (r - q) / max(1e-6, np.hypot(*(r - q)))
    lado = 1 if (a - p[0]) * d[1] - (b - p[1]) * d[0] > 0 else -1
    p = p + np.array([d[1], -d[0]]) * lado * (hw[i] + sw[i] * .5)
    return nm, float(p[0]), float(p[1])


places = [vereda(*q) for q in places]
keep = ~gone
POI_I = {p["i2"] for p in pois if p["i2"] >= 0}
cols = dict(x=x, z=z, w=w_, d=d_, fx=fx, fz=fz, st=style, fl=fl, look=look, sign=sign, seed=seed)
src_i = np.nonzero(keep)[0]
cols = {k: np.concatenate([v[keep], np.array(add[k]) if k in add else rng.integers(1, 65536, len(add["x"]))]) for k, v in cols.items()}
yset = np.concatenate([np.full(keep.sum(), np.nan), np.array([np.nan if v is None else v for v in add["y"]], float)])
M = len(cols["x"])
front = np.column_stack([cols["x"] + cols["fx"] * cols["d"] / 2, cols["z"] + cols["fz"] * cols["d"] / 2])
sidev = np.column_stack([cols["fz"], -cols["fx"]]) * (cols["w"] * .4)[:, None]
cy = np.max([G(front[:, 0] + sidev[:, 0] * k, front[:, 1] + sidev[:, 1] * k) for k in (-1, 0, 1)], axis=0)
cy = np.where(np.isnan(yset), cy, yset)
cs = np.array([secof(a, b) for a, b in zip(cols["x"], cols["z"])])
ex = (np.abs(cols["fz"]) * cols["w"] + np.abs(cols["fx"]) * cols["d"]) / 2
ez = (np.abs(cols["fx"]) * cols["w"] + np.abs(cols["fz"]) * cols["d"]) / 2
# Medianeras: un costado pegado a una casa igual de alta o mas no se ve nunca, y no se construye (bits 5, 6 y 7 de `look`)
F_ = np.column_stack([cols["fx"], cols["fz"]])
R_ = np.column_stack([cols["fz"], -cols["fx"]])
top = cy + np.where(cols["st"] == ST["Precaria"], 2.4, cols["fl"] * np.where(cols["st"] == ST["Casa"], 2.75, 3.2))
c_ = np.column_stack([cols["x"], cols["z"]])
hw_, hd_ = cols["w"][:, None] / 2, cols["d"][:, None] / 2
plana = np.isin(cols["st"], [ST[q] for q in ("Casa", "Precaria", "Walkup", "Corner", "Colegio", "Office", "Mall", "Warehouse")])
quads = shapely.polygons(np.stack([c_ + R_ * hw_ + F_ * hd_, c_ - R_ * hw_ + F_ * hd_, c_ - R_ * hw_ - F_ * hd_, c_ + R_ * hw_ - F_ * hd_], axis=1))
b_tree = STRtree(quads)
vivienda = np.nonzero(np.isin(cols["st"], [ST["Casa"], ST["Precaria"]]))[0]
tapado = 0
for bit, (n_, h_, t_, l_) in ((32, (R_, hw_, F_, hd_)), (64, (-F_, hd_, R_, hw_)), (128, (-R_, hw_, F_, hd_))):
    hid = np.ones(len(vivienda), bool)
    for q in (-.8, 0, .8):
        p_ = (c_ + n_ * (h_ + .7) + t_ * l_ * q)[vivienda]
        i, j = b_tree.query(shapely.points(p_), predicate="within")
        good = (j != vivienda[i]) & plana[j] & (top[j] >= top[vivienda[i]] - .1) & (cy[j] <= cy[vivienda[i]] + 1.2)
        ok = np.zeros(len(vivienda), bool)
        ok[i[good]] = True
        hid &= ok
    cols["look"][vivienda[hid]] |= bit
    tapado += int(hid.sum())
say("costados tapados por el vecino:", tapado, "de", 3 * len(vivienda))


def rect(i, grow=0.0):
    a, b = cols["w"][i] / 2 + grow, cols["d"][i] / 2 + grow
    f, r = np.array([cols["fx"][i], cols["fz"][i]]), np.array([cols["fz"][i], -cols["fx"][i]])
    c = np.array([cols["x"][i], cols["z"][i]])
    return [tuple(c + r * a * s + f * b * t) for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))]


rects = shapely.polygons([rect(i) for i in range(M)])
r_tree = STRtree(rects)
kerbed = np.zeros(M, bool)
near_e = np.concatenate([cedge[keep], np.zeros(M - keep.sum(), int)])
kerbed[:keep.sum()] = kerb[cedge[keep]]
say("edificios", M, collections.Counter(STYLES[i] for i in cols["st"]).most_common(12), "locales", len(pois), "lugares", len(places))

# ---- 3. Red de rutas del GPS: todo el distrito, cruce a cruce ---------------------------------------------------------------------
streets = [""] + sorted({e["name"] for e in edges} - {""})
street_i = {n: i for i, n in enumerate(streets)}
for n in streets:
    texts.add(n)
hoodn = [""] + [h[0] for h in B["hoods"]]
for n in hoodn:
    texts.add(n)

# ---- 4. Una pagina cercana ----------------------------------------------------------------------------------------------------------------
def base_y(k):
    i, j = k % GX * 52, k // GX * 52
    return int(math.floor(H[j:j + 53, i:i + 53].min() / 8) * 8)


BASEY = [base_y(k) for k in range(GX * GZ)]


def split_relief(T, mat, wal, tol):
    """Parte las aristas donde el relieve se separa del triangulo; el criterio solo mira la arista: sin grietas."""
    for _ in range(6):
        A, Bq = T[:, [0, 1, 2]], T[:, [1, 2, 0]]
        L = np.hypot(A[..., 0] - Bq[..., 0], A[..., 1] - Bq[..., 1])
        ya, yb = G(A[..., 0], A[..., 1]), G(Bq[..., 0], Bq[..., 1])
        err = np.max([np.abs(G(A[..., 0] * (1 - k) + Bq[..., 0] * k, A[..., 1] * (1 - k) + Bq[..., 1] * k) - ya * (1 - k) - yb * k) for k in (.25, .5, .75)], axis=0)
        split = ((err > tol) & (L > 7)) | (L > 42)
        if not split.any():
            break
        Mm = (A + Bq) / 2
        Mm[..., :2] = np.round(Mm[..., :2] * 32) / 32
        keep = ~split.any(1)
        nt, nm, nw = [T[keep]], [mat[keep]], [wal[keep]]
        for i in np.nonzero(~keep)[0]:
            s, v, m = split[i], T[i], Mm[i]
            k = int(s.sum())
            if k == 3:
                o = [[v[0], m[0], m[2]], [m[0], v[1], m[1]], [m[2], m[1], v[2]], [m[0], m[1], m[2]]]
            elif k == 1:
                e = int(np.argmax(s))
                a, b, c = v[e], v[(e + 1) % 3], v[(e + 2) % 3]
                o = [[a, m[e], c], [m[e], b, c]]
            else:
                e = int(np.argmin(s))
                a, b, c, mbc, mca = v[e], v[(e + 1) % 3], v[(e + 2) % 3], m[(e + 1) % 3], m[(e + 2) % 3]
                o = [[a, b, mbc], [a, mbc, mca], [mca, mbc, c]]
            nt.append(np.array(o)), nm.append(np.full(len(o), mat[i])), nw.append(np.full(len(o), wal[i]))
        T, mat, wal = np.concatenate(nt), np.concatenate(nm), np.concatenate(nw)
    return T, mat, wal


def compact(idx, mid, T, most=42., least=20):
    lo, hi = T[idx, :, :2].min((0, 1)), T[idx, :, :2].max((0, 1))
    if len(idx) < least or (hi - lo).max() < most:
        return [idx]
    k = int((hi - lo)[1] > (hi - lo)[0])
    o = idx[np.argsort(mid[idx, k], kind="stable")]
    h = len(o) // 2
    return compact(o[:h], mid, T, most, least) + compact(o[h:], mid, T, most, least)


lines_of = lambda g: [l for l in getattr(g, "geoms", [g]) if l.geom_type == "LineString" and l.length > .1]
merge = lambda g: shapely.line_merge(g) if g.geom_type == "MultiLineString" else g
rnd = lambda p: (round(p[0] * 32) / 32, round(p[1] * 32) / 32)


def _firme(op, a, b):
    """Interseccion o resta. Alguna manzana sale con un borde que se cruza consigo mismo al redondear: se arregla y se repite en la rejilla."""
    try:
        return op(a, b)
    except shapely.errors.GEOSException:
        pulcro = lambda g: shapely.make_valid(g) if g.geom_type not in ("Polygon", "MultiPolygon", "GeometryCollection") else shapely.union_all([q.buffer(0) for q in getattr(shapely.make_valid(g), "geoms", [shapely.make_valid(g)]) if "Polygon" in q.geom_type], grid_size=1 / 32)
        return op(pulcro(a), pulcro(b), grid_size=1 / 32)


inter = lambda a, b: _firme(shapely.intersection, a, b)
minus = lambda a, b: _firme(shapely.difference, a, b)


def page(k):
    X0, Z0, Y0 = k % GX * SECTOR, k // GX * SECTOR, BASEY[k]
    S = box(X0, Z0, X0 + SECTOR, Z0 + SECTOR)
    big = S.buffer(26, join_style="mitre")
    rng = np.random.default_rng(1000 + k)
    es = sorted(e_tree.query(big, predicate="intersects"))
    ns = [n for n in n_tree.query(big, predicate="intersects")]
    hs = sorted(r_tree.query(big, predicate="intersects"))
    strips = {i: edge_strips(i) for i in es}
    polys_kerb = [strip_poly(p) for i in es if kerb[i] for _, p, _ in strips[i]]
    polys_flat = [strip_poly(p) for i in es if not kerb[i] for _, p, _ in strips[i]]
    hull = {n: snap(hulls[n]) for n in ns if hulls[n] is not None and hulls[n].geom_type == "Polygon"}
    khull = [h for n, h in hull.items() if any(kerb[i] for i, _ in arms[n])]
    road = snap(shapely.union_all(polys_kerb + polys_flat + list(hull.values())))
    ground, cells = [], []
    lk = [land[i] for i in l_tree.query(big, predicate="intersects")]
    # Manzanas: lo que hay entre las calles con vereda, hasta donde llegan sus casas y sus parques
    blocks = []
    if polys_kerb or lk:
        body = [shapely.buffer(p, 3.2, join_style="mitre", quad_segs=1) for p in (rects[i] for i in hs if kerbed[i] or cols["st"][i] == ST["Estacion"])]
        side = [LineString(line[i]).buffer(hw[i] + max(1.0, sw[i]), cap_style="flat", quad_segs=2) for i in es if kerb[i]] + [h.buffer(2.2, quad_segs=2) for h in khull]
        area_ = shapely.union_all(body + side + [snap(g) for kk, g, _ in lk]).buffer(4, join_style="mitre", quad_segs=1).buffer(-4, join_style="mitre", quad_segs=1)
        area_ = inter(snap(area_.simplify(.6)), big)
        blocks = pieces(snap(inter(snap(minus(area_, road)), S)), 5)
    kr = shapely.union_all(polys_kerb + khull) if polys_kerb else Polygon()
    ring_all = snap(kr.buffer(2.4, join_style="mitre", quad_segs=1)) if polys_kerb else Polygon()
    for blk in blocks:
        thin = blk.area / max(blk.length, 1)
        med = thin < 4.2 and not any(rects[i].intersects(blk) for i in hs)
        ring = snap(inter(blk, ring_all)) if not med else Polygon()
        rest = snap(minus(blk, ring)) if not ring.is_empty else blk
        ground += [(M_SIDEWALK, g) for g in pieces(ring, .3)]
        cells.append((G_SIDEWALK, blk))
        if med:
            m = (M_PARK, G_PARK) if thin > 1.1 else (M_CONCRETE, G_CONCRETE)
            ground.append((m[0], blk)), cells.append((m[1], blk))
            continue
        cells.append((G_YARD, rest))
        for kk, g, _ in reversed(lk):
            if rest.is_empty:
                break
            q = snap(inter(rest, g))
            if q.is_empty or q.area < 6:
                continue
            ground += [(LK[kk][0], t) for t in pieces(q, .5)]
            cells.append((LK[kk][1], q))
            rest = snap(minus(rest, q))
        ground += [(M_YARD, t) for t in pieces(rest, .5)]
    # ---- superficies
    cell = np.full((208, 208), G_WILD, np.uint8)
    cxs, czs = X0 + (np.arange(208) + .5) * CELL, Z0 + (np.arange(208) + .5) * CELL
    XX, ZZ = np.meshgrid(cxs, czs)

    def paint(poly, v, only=None):
        if poly.is_empty:
            return
        a, b, c, d = poly.bounds
        i0, j0, i1, j1 = max(0, int((a - X0) / CELL) - 1), max(0, int((b - Z0) / CELL) - 1), min(208, int((c - X0) / CELL) + 2), min(208, int((d - Z0) / CELL) + 2)
        if i1 <= i0 or j1 <= j0:
            return
        m = shapely.contains_xy(poly, XX[j0:j1, i0:i1], ZZ[j0:j1, i0:i1])
        q = cell[j0:j1, i0:i1]
        if only is not None:
            m &= q == only
        q[m] = v
    if river.intersects(S):
        paint(inter(river, big).buffer(14), G_SAND)
        for g in pieces(inter(river, big)):
            paint(g, G_WATER)
    gr = np.hypot(G(XX - 2.25, ZZ) - G(XX + 2.25, ZZ), G(XX, ZZ - 2.25) - G(XX, ZZ + 2.25)) / 4.5
    cell[(cell == G_WILD) & (gr > .95)] = G_ROCK
    out = ~shapely.contains_xy(P, XX, ZZ)
    for v, g in cells:
        paint(g, v)
    foot = [(inter(stairs[i][0], big), st_w[stairs[i][1]], stairs[i][1]) for i in st_tree.query(big, predicate="intersects")]
    for l, h, kk in foot:
        if l.length > 1:
            paint(l.buffer(h + .7), G_CONCRETE if kk == "steps" else G_RURAL, G_WILD), paint(l.buffer(h + .7), G_CONCRETE, G_ROCK)
    for i in es:
        for m, p, _ in strips[i]:
            paint(strip_poly(p).buffer(.4), G_CROSS if m == M_CROSSWALK else G_RURAL if dirt[i] else G_ROAD)
    for n, h in hull.items():
        paint(h, G_ROAD)
    for i in hs:
        paint(rects[i], G_BUILDING)
    cell[out & (cell != G_ROAD) & (cell != G_CROSS)] = G_LIMIT
    # ---- malla del suelo
    tris = []

    def flat(m, poly):
        sc = SC[m]
        for p in pieces(snap(poly), .02):
            for t in shapely.constrained_delaunay_triangles(p).geoms:
                tris.append((m, 0, [(a, b, a / sc, b / sc, 0) for a, b in list(t.exterior.coords)[:3]]))
    for m, p in ground:
        flat(m, p)
    inS = lambda a, b: X0 <= a < X0 + SECTOR and Z0 <= b < Z0 + SECTOR
    for n, h in hull.items():
        if inS(h.centroid.x, h.centroid.y):
            flat(M_RURAL if all(dirt[i] for i, _ in arms[n]) else M_ASPHALT, h)

    def quads(m, pairs, rep, wide=1.0):
        s00 = pairs[0][0]
        for (sa, la, ra), (sb, lb, rb) in zip(pairs, pairs[1:]):
            if not inS((la[0] + ra[0] + lb[0] + rb[0]) / 4, (la[1] + ra[1] + lb[1] + rb[1]) / 4):
                continue
            va, vb = (sa - s00) / rep, (sb - s00) / rep
            la, ra, lb, rb = map(rnd, (la, ra, lb, rb))
            q = [(*la, 0, va, 0), (*ra, wide, va, 0), (*rb, wide, vb, 0), (*lb, 0, vb, 0)]
            tris.extend([(m, 0, [q[0], q[1], q[2]]), (m, 0, [q[0], q[2], q[3]])])
    for i in es:
        for m, p, rep in strips[i]:
            w = 1.0
            if m == M_CROSSWALK:
                w = math.dist(p[0][1], p[0][2]) / 4
            elif m == M_ONEWAY:
                w = max(1, round(hw[i] * 2 / 3.2)) / 2        # la textura lleva dos carriles
            # en trozos, para que cada uno caiga en su sector y siga las curvas
            if p[-1][0] - p[0][0] > 26:
                l, q = line[i], []
                for (s0, *_), (s1, *_) in zip(p, p[1:]):
                    q += list(np.linspace(s0, s1, max(1, int((s1 - s0) / 24)) + 1)[:-1])
                p = [(s, offset(l, s, hw[i]), offset(l, s, -hw[i])) for s in q + [p[-1][0]]]
            quads(m, p, rep, w)
    for l, h, kk in foot:
        for q in lines_of(l):
            q = q.simplify(.3)
            if q.length > 2:
                n = max(1, int(q.length / 12))
                quads(M_STEPS if kk == "steps" else M_CONCRETE if kk == "pedestrian" else M_RURAL, [(s, offset(q, s, h), offset(q, s, -h)) for s in sorted(set(list(np.linspace(0, q.length, n + 1)) + [q.project(Point(c)) for c in q.coords[1:-1]]))], 2.4)

    def wall(m, l, toward):
        c = [rnd(p) for p in l.coords]
        s = 0
        for a, b in zip(c, c[1:]):
            L = math.dist(a, b)
            if L < .06:
                continue
            n = ((b[1] - a[1]) / L, -(b[0] - a[0]) / L)
            if toward(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2), n):
                a, b = b, a
            q = [(*a, s / 4, 1, 0), (*a, s / 4, 0, 1), (*b, (s + L) / 4, 1, 0), (*b, (s + L) / 4, 0, 1)]
            tris.extend([(m, 1, [q[0], q[2], q[3]]), (m, 1, [q[0], q[3], q[1]])])
            s += L
    if blocks:
        rb, road_p = road.buffer(.12, quad_segs=1), shapely.prepared.prep(road.buffer(.2, quad_segs=1))
        whole = shapely.prepared.prep(shapely.union_all(blocks))
        edge_ = S.exterior.buffer(.05)
        for blk in blocks:
            for r in [blk.exterior] + list(blk.interiors):
                r = minus(r, edge_)
                for l in lines_of(merge(inter(r, rb))):
                    wall(M_CURB, l, lambda p, n: road_p.contains(Point(p[0] + n[0] * .5, p[1] + n[1] * .5)))
                for l in lines_of(merge(minus(r, rb))):
                    wall(M_QUAY, l, lambda p, n: not whole.contains(Point(p[0] + n[0] * .4, p[1] + n[1] * .4)))
    VB, UB, IB, PB, partof, nverts, np_ = bytearray(), bytearray(), bytearray(), bytearray(), [0], 0, 0
    if tris:
        mat, wal, T = np.array([t[0] for t in tris]), np.array([t[1] for t in tris]), np.array([t[2] for t in tris], float)
        steep = gr.mean() > .12
        T, mat, wal = split_relief(T, mat, wal, .20 if steep else .13)
        cr = (T[:, 1, 0] - T[:, 0, 0]) * (T[:, 2, 1] - T[:, 0, 1]) - (T[:, 2, 0] - T[:, 0, 0]) * (T[:, 1, 1] - T[:, 0, 1])
        f = (wal == 0) & (cr > 0)
        T[f] = T[f][:, [0, 2, 1]]
        ok = (wal == 1) | (np.abs(cr) > 1e-4)
        T, mat, wal = T[ok], mat[ok], wal[ok]
        mid = T[:, :, :2].mean(1)
        sub = np.clip((mid[:, 1] - Z0) // SUB, 0, 3).astype(int) * 4 + np.clip((mid[:, 0] - X0) // SUB, 0, 3).astype(int)
        for q in range(16):
            mine = np.nonzero(sub == q)[0]
            for m in np.unique(mat[mine]):
                group, gidx = {}, []
                wally = M_CURB <= m <= M_PARAPET

                def flush():
                    nonlocal nverts, np_
                    if not gidx:
                        return
                    v = np.array(list(group))
                    u0 = np.floor((v[:, 2].min() + v[:, 2].max()) / 2), np.floor((v[:, 3].min() + v[:, 3].max()) / 2)
                    uv = np.clip(np.round((v[:, 2:4] - u0) * 1024), -32767, 32767).astype(int)
                    plane = m in PLANAR            # la textura va pegada al plano: sus coordenadas las calcula la consola
                    PB.extend(struct.pack("<IIHHBBH", nverts, len(IB), len(v), len(gidx) // 3, m, int(wally), 0xFFFF if plane else len(UB) // 4))
                    VB.extend(np.clip(np.round((v[:, :2] - (X0, Z0)) * 64), -32000, 32000).astype(np.int16).tobytes())
                    if not plane:
                        UB.extend(uv.astype(np.int16).tobytes())
                    IB.extend(bytes(gidx))
                    nverts += len(v)
                    np_ += 1
                    group.clear(), gidx.clear()
                for piece in compact(mine[mat[mine] == m], mid, T):
                    for t in piece:
                        if len(group) + 6 > 200:
                            flush()
                        for a, b, u, vv, top in T[t]:
                            if wally:
                                b0 = (a, b, round(u, 4), 1.0, 0.0)
                                if b0 not in group:
                                    n = len(group)
                                    group[b0] = n
                                    group[(a, b, round(u, 4), 0.0, 1.0)] = n + 1
                                gidx.append(group[b0] + int(top))
                            else:
                                gidx.append(group.setdefault((a, b, round(u, 4), round(vv, 4), 0.0), len(group)))
                    flush()
            partof.append(np_)
    else:
        partof = [0] * 17
    # ---- casas: las propias por trozos; al final, copias de las que asoman desde el sector de al lado (solo para los choques)
    sub_of = lambda a, b: int(min(3, max(0, (b - Z0) // SUB))) * 4 + int(min(3, max(0, (a - X0) // SUB)))
    own = sorted([i for i in hs if cs[i] == k], key=lambda i: (sub_of(cols["x"][i], cols["z"][i]), int((cols["z"][i] - Z0) / 39) * 12 + int((cols["x"][i] - X0) / 39)))
    echo = [i for i in hs if cs[i] != k and cols["x"][i] + ex[i] > X0 and cols["x"][i] - ex[i] < X0 + SECTOR and cols["z"][i] + ez[i] > Z0 and cols["z"][i] - ez[i] < Z0 + SECTOR]
    casas = bytearray()
    index_of = {}
    for q, i in enumerate(own + echo):
        w, d, f = cols["w"][i], cols["d"][i], int(np.clip(cols["fl"][i], 1, 60))
        u = .25
        if max(w, d) > 63:
            u, f = 1.0, f | 128
        yaw = int(round(math.atan2(cols["fx"][i], cols["fz"][i]) / 2 / math.pi * 65536)) & 65535
        casas += struct.pack("<hhhHBBBBBBH", int(np.clip(round((cols["x"][i] - X0) * 64), -32000, 32000)), int(np.clip(round((cols["z"][i] - Z0) * 64), -32000, 32000)), int(np.clip(round((cy[i] - Y0) * 64), -32000, 32000)), yaw, int(np.clip(round(w / u), 4, 255)), int(np.clip(round(d / u), 4, 255)), f, int(cols["st"][i]), int(cols["look"][i]), int(cols["sign"][i]), int(cols["seed"][i]))
        index_of[i] = q
    casaof = np.searchsorted([sub_of(cols["x"][i], cols["z"][i]) for i in own], np.arange(17)).astype(np.uint16)
    casaof[16] = len(own)
    bins = [[] for _ in range(144)]
    for i, q in index_of.items():
        for b in range(max(0, int((cols["z"][i] - ez[i] - Z0) // 39)), min(11, int((cols["z"][i] + ez[i] - Z0) // 39)) + 1):
            for a in range(max(0, int((cols["x"][i] - ex[i] - X0) // 39)), min(11, int((cols["x"][i] + ex[i] - X0) // 39)) + 1):
                bins[b * 12 + a].append(q)
    binof = np.concatenate([[0], np.cumsum([len(b) for b in bins])]).astype(np.uint16)
    binl = np.array([q for b in bins for q in b], np.uint16)
    # ---- red
    PX = lambda v, o: int(np.clip(round((v - o) * 32), -32700, 32700))
    PY = lambda y: int(np.clip(round((y - Y0) * 32), -32700, 32700))
    nb, ab, eb, pb = bytearray(), [], bytearray(), bytearray()
    for n in by_n[k]:
        kindn = 0 if len(arms[n]) < 3 else 1 if signal[n] else 2
        nb += struct.pack("<hhhBBBBH", PX(nodes[n][0], X0), PX(nodes[n][1], Z0), PY(float(G(*nodes[n]))), int(min(255, round(node_r[n] * 8))), kindn, len(arms[n]), 0, len(ab))
        ab += [rel(k, owner_e[e]) << 12 | idx_e[e] << 1 | end for e, end in arms[n]]
    npt = 0
    for e in by_e[k]:
        q, l = edges[e], line[e]
        c = shapely.get_coordinates(shapely.segmentize(l.simplify(.3), 24))
        s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c, axis=0).T))])
        if len(c) > 40:
            c, s = c[:40], s[:40]
        y = G(c[:, 0], c[:, 1])
        lanes = 2 if K[e] <= 2 and hw[e] > (2.9 if q["one"] else 5.4) else 1
        b = q["b"]
        bs = owner_n[b]
        c_ = CLS[K[e]] if lanes > 1 or K[e] > 2 else 1
        if dirt[e] and not kerb[e]:
            c_ = 2
        eb += struct.pack("<BBHBBBBBBBBHHBBBB", idx_n[q["a"]], c_, rel(k, bs) << 12 | idx_n[b], int(q["one"] != 0), lanes, int(ezone[e]) if ezone[e] != Z_AGUA else Z_RESID, int(round(hw[e] * 16)), int(round((sw[e] if K[e] <= 4 else 0) * 16)), int(kerb[e]), int(min(255, round(trim[e][0] * 8))), int(min(255, round(trim[e][1] * 8))), street_i[q["name"]], npt, len(c), int(round(vel[e] * 8)), int(dirt[e]), 0)
        for p, yy in zip(c, y):
            pb += struct.pack("<hhh", PX(p[0], X0), PX(p[1], Z0), PY(float(yy)))
        npt += len(c)
    # ---- mobiliario y aparcamiento
    at = lambda a, b: int(cell[min(207, max(0, int((b - Z0) / CELL))), min(207, max(0, int((a - X0) / CELL)))])
    props, spots, taken = [], [], set()

    def prop(a, b, kk, yaw=0.0, sc=1.0, var=0, r=2.0, force=False):
        if not inS(a, b):
            return False
        key = (int(a / r), int(b / r))
        if not force and (key in taken or at(a, b) in (G_ROAD, G_CROSS, G_BUILDING, G_WATER, G_LIMIT, G_RURAL)):
            return False
        taken.add(key)
        props.append((a, b, PK[kk], yaw, sc, var))
        return True
    LAMP = lambda dx, dz: math.atan2(dz, -dx)
    for i in es:
        if K[i] > 4:
            continue
        l, h = line[i], hw[i]
        zz = ezone[i]
        for q, s in enumerate(np.arange(trim[i][0] + 6, l.length - trim[i][1] - 4, 15.0)):
            for sd in (1, -1):
                a, b = offset(l, s, sd * (h + .55))
                if not inS(a, b):
                    continue
                ix, iz = offset(l, s, 0)
                yaw, f = math.atan2(ix - a, iz - b), rng.random()
                if (q + (sd > 0)) % 2 == 0:
                    if (K[i] <= 3 or q % 4 < 2) and not axis.dwithin(Point(a, b), 9):
                        prop(a, b, "Lamp" if K[i] <= 3 else "Pole", LAMP(ix - a, iz - b))
                elif kerb[i] and sw[i] > 1.5:
                    if f < .10:
                        prop(a, b, "Tree" if f < .05 else "Tree2", rng.uniform(0, 6), rng.uniform(.6, .95))
                    elif f < .15 and K[i] <= 3:
                        prop(a, b, "Bin", yaw)
                    elif f < .21 and zz in (Z_CENTRO, Z_FINAN):
                        prop(a, b, "Kiosk", yaw)
                    elif f < .34 and zz in (Z_CENTRO, Z_FINAN):
                        prop(a, b, "Umbrella", yaw)
                    elif f < .36 and K[i] <= 2:
                        prop(a, b, "Billboard", yaw)
        if h >= 2.9 and K[i] >= 3 and not edges[i]["one"]:      # pegados a la acera
            for s in np.arange(trim[i][0] + 9, l.length - trim[i][1] - 9, 6.6):
                for sd in (1, -1):
                    if rng.random() < (.30 if zz != Z_LADERA else .12) and len(spots) < 250:
                        a, b = offset(l, s, sd * (h - (.95 if h > 3.6 else .55)))
                        c, d = offset(l, s + 1, sd * (h - (.95 if h > 3.6 else .55)))
                        if inS(a, b):
                            spots.append((a, b, math.atan2(c - a, d - b) + (0 if sd < 0 else math.pi)))
    for n in ns:
        if signal[n]:
            for e, end in arms[n]:
                if K[e] > 4 or (edges[e]["one"] and end == 0):
                    continue
                l = line[e] if not end else LineString(list(line[e].coords)[::-1])
                t = min(l.length * .4, trim[e][end] + 4)
                a, b = offset(l, t, hw[e] + .7)
                q, q0 = l.interpolate(t + 6), l.interpolate(t)
                prop(a, b, "Signal", math.atan2(q.x - q0.x, q.y - q0.y), force=True)
    for g, _ in B["infra"]["bus_stop"]:
        if inS(g.x, g.y):
            i = int(e_tree.query_nearest(g)[0])
            s = line[i].project(g)
            sd = 1 if ((g.x - line[i].interpolate(s).x) * (offset(line[i], s, 1)[0] - line[i].interpolate(s).x) + (g.y - line[i].interpolate(s).y) * (offset(line[i], s, 1)[1] - line[i].interpolate(s).y)) > 0 else -1
            a, b = offset(line[i], s, sd * (hw[i] + 1.5))
            ix, iz = offset(line[i], s, 0)
            prop(a, b, "BusStop", math.atan2(ix - a, iz - b), r=6, force=at(a, b) in (G_SIDEWALK, G_PLAZA, G_YARD, G_PARK, G_CONCRETE))
    for a, b in B["trees"]:
        prop(a, b, "Tree" if (a * 7 + b) % 2 < 1 else "Tree2", (a + b) % 6, .8 + (a * 3 % 5) * .08)
    for g, _ in B["infra"]["bench"]:
        prop(g.x, g.y, "Bench", (g.x * 3 + g.y) % 6)
    for g, _ in B["infra"]["power_tower"]:
        prop(g.x, g.y, "Lighthouse", 0, 1, force=True)
    for g, _ in B["infra"]["water_tower"]:
        prop(g.x, g.y, "Tank", 0, 1.6, force=True)
    for kk, g, _ in lk:
        q = inter(g, S)
        if q.is_empty or kk not in ("park", "cemetery", "plaza"):
            continue
        pp = shapely.prepared.prep(q.buffer(-1.6))
        for _ in range(int(min(q.area / 95, 90))):
            a, b = rng.uniform(q.bounds[0], q.bounds[2]), rng.uniform(q.bounds[1], q.bounds[3])
            if pp.contains(Point(a, b)) and at(a, b) in (G_PARK, G_PLAZA):
                prop(a, b, str(rng.choice(["Tree", "Tree2", "Palm0", "Bush", "Bench", "Lamp2", "Hedge"], p=[.33, .2, .1, .18, .07, .05, .07])), rng.uniform(0, 6), rng.uniform(.7, 1.15), r=3.2)
        c = g.representative_point()
        if kk == "park" and g.area > 1600 and inS(c.x, c.y) and at(c.x, c.y) == G_PARK:
            prop(c.x, c.y, "Fountain" if g.area > 5000 else "Swing", 0, r=5)
    props.sort(key=lambda p: sub_of(p[0], p[1])), spots.sort(key=lambda p: sub_of(p[0], p[1]))
    lift = lambda a, b: CURB if at(a, b) in RAISED else 0
    prb = b"".join(struct.pack("<hhhBBBB", int(round((a - X0) * 64)), int(round((b - Z0) * 64)), int(np.clip(round((float(G(a, b)) + lift(a, b) - Y0) * 64), -32700, 32700)), kk, int(round(yy / 2 / math.pi * 256)) % 256, int(round(s * 64)), v) for a, b, kk, yy, s, v in props)
    spb = b"".join(struct.pack("<hhhH", int(round((a - X0) * 64)), int(round((b - Z0) * 64)), int(np.clip(round((float(G(a, b)) - Y0) * 64), -32700, 32700)), int(round(yy / 2 / math.pi * 65536)) & 65535) for a, b, yy in spots)
    per = lambda L: np.searchsorted([sub_of(p[0], p[1]) for p in L], np.arange(17)).astype(np.uint16).tobytes()
    # ---- viaducto
    db = bytearray()
    ss, yy = C["rail"]
    if axis.dwithin(S, 30):
        for j in range(len(ss) - 1):
            a, b = axis.interpolate(ss[j]), axis.interpolate(ss[j + 1])
            if inS((a.x + b.x) / 2, (a.y + b.y) / 2):
                pil = yy[j] - float(G(a.x, a.y)) > 4 and all(l.distance(a) > hw[i] + 1.4 for i, l in ((i, line[i]) for i in e_tree.query(a.buffer(14))))
                db += struct.pack("<7fBBH", a.x, a.y, b.x, b.y, yy[j], yy[j + 1], 4.6, 4, int(pil), j)
    hc = np.round((H[k // GX * 52:k // GX * 52 + 53, k % GX * 52:k % GX * 52 + 53] - Y0) * 32)
    hc = np.clip(hc, -32700, 32700).astype(np.int16)
    body = [((cell[:, 0::2] | cell[:, 1::2] << 4).astype(np.uint8).tobytes(), 1), (hc.tobytes(), 2), (bytes(VB + UB), 4), (bytes(PB), 16), (np.array(partof, np.uint32).tobytes(), 4), (struct.pack("<I", len(UB) // 4) + bytes(IB), 1),
            (bytes(nb), 12), (np.array(ab, np.uint16).tobytes(), 2), (bytes(eb), 20), (bytes(pb), 6), (prb, 10), (per(props), 2), (spb, 8), (per(spots), 2), (bytes(casas), 16), (casaof.tobytes(), 2), (binl.tobytes(), 2), (binof.tobytes(), 2), (bytes(db), 32)]
    blob, tb = bytearray(8 * len(body)), b""
    for q, u in body:
        blob += b"\0" * (-len(blob) % 8)
        assert len(q) % u == 0, (u, len(q))
        tb += struct.pack("<II", len(blob), len(q) // u)
        blob += q
    blob[:len(tb)] = tb
    blob += b"\0" * (-len(blob) % 16)
    return k, bytes(blob), {i: q for i, q in index_of.items() if i in POI_I and cs[i] == k}, dict(nodos=len(by_n[k]), tramos=len(by_e[k]), puntos=npt, objetos=len(props), plazas=len(spots), casas=len(own), ecos=len(echo), tri=len(tris), suelo=len(VB) + len(UB) + len(IB) + len(PB), pagina=len(blob)), cell[::4, ::4].copy()


# ---- 5. Una pagina lejana: relieve cada 39 m, que hay y las masas de casas -----------------------------------------------------------------
FARM = None


def far_page(k):
    X0, Z0 = k % GX * SECTOR, k // GX * SECTOR
    S = box(X0, Z0, X0 + SECTOR, Z0 + SECTOR)
    gx, gz = np.meshgrid(X0 + np.arange(13) * 39.0, Z0 + np.arange(13) * 39.0)
    h = np.round(G(gx, gz) * 8).astype(np.int16)
    m = [i for i in r_tree.query(S, predicate="intersects") if cs[i] == k]
    out = bytearray()
    if m:
        m = np.array(m)
        u = shapely.union_all(shapely.buffer(rects[m], .9, join_style="mitre", quad_segs=1)).buffer(-.7, join_style="mitre", quad_segs=1).simplify(1.2)
        xs, zs = cols["x"][m], cols["z"][m]
        got = []

        def cover(p, depth=0):
            if p.area < 26:
                return
            q = shapely.oriented_envelope(p)
            c = np.array(q.exterior.coords)[:4]
            a, b = c[1] - c[0], c[2] - c[1]
            la, lb = np.hypot(*a), np.hypot(*b)
            if (p.area > .74 * la * lb and max(la, lb) < 62) or max(la, lb) < 15 or depth > 7:
                got.append((c.mean(0), a / max(la, 1e-6), la, lb, math.sqrt(min(1, p.area / max(la * lb, 1)))))
                return
            if la < lb:
                a, b = b, a
            mid, v = c.mean(0), b / np.hypot(*b) * 500
            for t in pieces(shapely.ops.split(p, LineString([mid - v, mid + v])), 8):
                cover(t, depth + 1)
        for p in pieces(u, 20):
            cover(p)
        for c, a, la, lb, f in got:
            la, lb = la * f, lb * f
            d = np.abs((xs - c[0]) * a[0] + (zs - c[1]) * a[1]) < la / 2 + 1
            d &= np.abs(-(xs - c[0]) * a[1] + (zs - c[1]) * a[0]) < lb / 2 + 1
            if not d.any():
                continue
            i = m[d]
            hh = np.average(cols["fl"][i], weights=cols["w"][i] * cols["d"][i]) * 2.75 + .5
            if (cols["st"][i] == ST["Warehouse"]).any():
                hh = max(hh, 6)
            y = float(np.median(cy[i]))
            look = int(np.bincount(np.where(cols["st"][i] == ST["Precaria"], 3, cols["look"][i] & 3), minlength=4).argmax())
            out += struct.pack("<HHhHBBBB", int(np.clip((c[0] - X0) * 64, 0, 65535)), int(np.clip((c[1] - Z0) * 64, 0, 65535)), int(round(y * 8)), int(round(math.atan2(-a[1], a[0]) / 2 / math.pi * 65536)) & 65535, int(np.clip(la * 2, 2, 255)), int(np.clip(lb * 2, 2, 255)), int(np.clip(hh * 4, 4, 255)), look | int(cols["seed"][i[0]] & 63) << 2)
    farm = FARM[k // GX * 12:k // GX * 12 + 12, k % GX * 12:k % GX * 12 + 12]
    return k, h.tobytes() + farm.tobytes() + bytes(out), len(out) // 12


def main():
    global FARM
    solo = None
    if "--solo" in sys.argv:
        a = list(map(int, sys.argv[sys.argv.index("--solo") + 1].split(",")))
        solo = {j * GX + i for i in range(a[0], a[2]) for j in range(a[1], a[3])}
    todo = [k for k in range(GX * GZ) if P.intersects(box(k % GX * SECTOR, k // GX * SECTOR, (k % GX + 1) * SECTOR, (k // GX + 1) * SECTOR)) and (solo is None or k in solo)]
    cost = np.bincount(cs, minlength=GX * GZ)
    todo.sort(key=lambda k: -cost[k])
    near, info, index_of = {}, [], {}
    FARM = np.full((GZ * 12, GX * 12), G_WILD, np.uint8)
    small = np.full((GZ * 52, GX * 52), G_LIMIT, np.uint8)
    with mp.Pool(4) as pool:
        for n, (k, blob, idx, st, c4) in enumerate(pool.imap_unordered(page, todo, chunksize=1)):
            near[k] = blob
            info.append((k, st))
            index_of.update({i: k * 4096 + q for i, q in idx.items()})
            small[k // GX * 52:k // GX * 52 + 52, k % GX * 52:k % GX * 52 + 52] = c4
            if n % 60 == 0:
                say("paginas", n, "de", len(todo))
    for j in range(GZ * 12):                       # clase dominante cada 39 m (13/3 celdas de la muestra)
        for i in range(GX * 12):
            q = small[j * 52 // 12:(j + 1) * 52 // 12, i * 52 // 12:(i + 1) * 52 // 12]
            FARM[j, i] = np.bincount(q.ravel(), minlength=16).argmax()
    gxx, gzz = np.meshgrid((np.arange(GX * 12) + .5) * 39, (np.arange(GZ * 12) + .5) * 39)
    FARM[(FARM == G_BUILDING)] = G_YARD
    FARM[shapely.contains_xy(river, gxx, gzz)] = G_WATER
    with mp.Pool(4) as pool:
        far = {k: (b, n) for k, b, n in pool.imap_unordered(far_page, range(GX * GZ), chunksize=8)}
    for key in info[0][1]:
        v = np.array([s[key] for _, s in info])
        say(f"  {key:8} suma {v.sum():9} mayor {v.max():7} mediana de los llenos {int(np.median(v[v > 0])) if (v > 0).any() else 0}")
    say("  masas lejanas", sum(n for _, n in far.values()), "mayor", max(n for _, n in far.values()))
    # ---- indice
    ofs = lambda t: texts.add(t)
    gn = np.round(nodes * 2).astype(np.uint16)
    ge = b"".join(struct.pack("<HHHHB B", e["a"], e["b"], int(min(65535, round(length[i] * 8))), street_i[e["name"]], int(e["one"] != 0) | int(K[i] <= 2) << 1 | int(K[i] == 3) << 2, int(round(vel[i] * 8))) for i, e in enumerate(edges))
    zb = (zone | 0).astype(np.uint8).tobytes()
    KINDS = locales.KINDS
    poib = b"".join(struct.pack("<IIii4f", ofs(p["name"]), ofs(p["kind"]), index_of.get(p["i2"], -1), KINDS.index(p["kind"]), *p["door"], p["yaw"]) for p in pois)
    missing = [p["name"] for p in pois if p["i2"] not in index_of and p["kind"] != "penal"]
    if missing and solo is None:
        say("SIN EDIFICIO:", missing)
    plb = b"".join(struct.pack("<Ifff", ofs(n), a, float(G(a, b)), b) for n, a, b in places)
    names = np.array([ofs(n) for n in streets], np.uint32).tobytes()
    hoodb = np.array([ofs(n) for n in hoodn], np.uint32).tobytes()
    # mapa del distrito: 24 m por punto, 4 bits
    mapa = distrito(small)
    railb = b"".join(struct.pack("<ffff", *axis.interpolate(s).coords[0], y, s) for s, y in zip(*C["rail"]))
    stb = b"".join(struct.pack("<Iffff", ofs("Estación " + q["name"]), q["x"], q["y"], q["z"], q["s"]) for q in stations)
    head = 32
    secs = [(b"\0" * 24 * GX * GZ, 24), (gn.tobytes(), 4), (ge, 10), (poib, 32), (plb, 16), (None, 1), (names, 4), (hoodb, 4), (zb, 1), (hood.tobytes(), 1), (mapa, 1), (railb, 16), (stb, 20)]
    secs[5] = (texts.bytes(), 1)
    out, table = bytearray(head + 8 * len(secs)), b""
    for p, u in secs:
        out += b"\0" * (-len(out) % 8)
        assert len(p) % u == 0, (u, len(p))
        table += struct.pack("<II", len(out), len(p) // u)
        out += p
    index = len(out) + (-len(out) % 4096)
    out += b"\0" * (index - len(out))
    tab = b""
    for k in range(GX * GZ):
        a = near.get(k)
        rec = [0, 0, 0]
        if a:
            rec = [len(out), len(a), zlib.crc32(a)]
            out += a + b"\0" * (-len(a) % 512)
        f = far[k][0]
        rec += [len(out), len(f) | far[k][1] << 16, zlib.crc32(f) & 0xFFFF | (BASEY[k] & 0xFFFF) << 16]
        out += f + b"\0" * (-len(f) % 512)
        tab += struct.pack("<6I", *rec)
    o0 = struct.unpack("<I", table[:4])[0]
    out[o0:o0 + len(tab)] = tab
    out[32:32 + len(table)] = table
    most = max(map(len, near.values()))
    out[:32] = struct.pack("<8I", 0x314C4A53, 1, index, 0, len(out), most, len(secs), max(len(f) for f, _ in far.values()))
    out[12:16] = struct.pack("<I", zlib.crc32(out[:index]))
    open(sys.argv[2], "wb").write(out)
    open(sys.argv[2].replace("mundo.bin", "rotulos.txt"), "w", encoding="utf8").write("\n".join(p["rotulo"] or " " for p in pois) + "\n")
    say(f"{len(out) / 1e6:.1f} MB; indice {index / 1024:.0f} KB, pagina mayor {most / 1024:.0f} KB, lejana mayor {max(len(f) for f, _ in far.values())} bytes; {len(near)} sectores")
    if len(sys.argv) > 3 and sys.argv[3].endswith(".png"):
        PAL = np.array([[150, 128, 100], [120, 104, 88], [70, 70, 76], [120, 120, 126], [176, 172, 164], [190, 180, 160], [96, 140, 74], [170, 156, 134], [160, 158, 152], [70, 110, 140], [196, 120, 90], [150, 124, 92], [180, 164, 132], [44, 92, 50], [60, 56, 52], [90, 130, 100]], np.uint8)
        Image.fromarray(PAL[small]).save(sys.argv[3])


def distrito(small):
    """Mapa entero a 24 m por punto, dos por byte. Colores: herramientas/geo/LEEME.md"""
    WM, HM = W // 24 + 1 & ~1, D // 24 + 1 & ~1
    gx, gz = np.meshgrid((np.arange(WM) + .5) * 24, (np.arange(HM) + .5) * 24)
    c = small[np.clip((gz / 9).astype(int), 0, small.shape[0] - 1), np.clip((gx / 9).astype(int), 0, small.shape[1] - 1)]
    ins = shapely.contains_xy(P, gx, gz)
    h = G(gx, gz)
    sh = G(gx - 24, gz - 24) - G(gx + 24, gz + 24)
    m = np.where(sh > 7, 3, np.where(sh < -7, 1, 2))
    m[np.isin(c, (G_BUILDING, G_YARD, G_SIDEWALK, G_CONCRETE))] = 4
    m[np.isin(c, (G_PARK, G_PITCH))] = 5
    m[~ins] = 0
    m[c == G_WATER] = 6
    im = Image.fromarray(m.astype(np.uint8), "L")
    d3 = ImageDraw.Draw(im)
    for lo, col, wd in ((4, 7, 1), (3, 8, 1), (2, 9, 1), (1, 10, 2), (0, 10, 2)):
        for i in np.nonzero(K == lo)[0]:
            if lo == 4 and length[i] < 45:
                continue
            d3.line([(a / 24, b / 24) for a, b in line[i].coords], fill=col, width=wd)
    d3.line([(a / 24, b / 24) for a, b in axis.coords], fill=11, width=2)
    d3.line([(a / 24, b / 24) for a, b in (max(getattr(P, "geoms", [P]), key=lambda g: g.area)).exterior.coords], fill=12, width=2)
    m = np.array(im)
    return struct.pack("<HH", WM, HM) + (m[:, 0::2] | m[:, 1::2] << 4).astype(np.uint8).tobytes()


if __name__ == "__main__":
    main()
