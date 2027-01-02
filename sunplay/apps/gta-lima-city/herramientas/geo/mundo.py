#!/usr/bin/env python3
"""Cuarta parte: junta los territorios vestidos y escribe mundo.bin.   mundo.py SALIDA/mundo.bin VESTIDA.pkl... [--base viejo.bin] [--mapa plano.png] [--solo i,j,i2,j2]

  [raiz, siempre en memoria][hojas: el indice de cada 1,9 x 1,9 km][paginas de sector cercanas][paginas lejanas]

Un territorio ya publicado no se rehace: con --base, sus paginas salen tal cual de aquel archivo, byte a byte, salvo las de los sectores que toca el territorio
nuevo o por los que pasa la prolongacion de la Linea 1. Las paginas lejanas si se hacen todas: son un resumen de las otras, y el de antes tapaba calles (relieve_lejano). En esas se anade lo nuevo detras de lo que habia: los numeros de cruce y de tramo del vecino no cambian, porque otras paginas los nombran.
El formato, en include/gp4/world_format.h."""
import argparse
import collections
import heapq
import math
import multiprocessing as mp
import pathlib
import pickle
import struct
import time
import zlib

import numpy as np
import shapely
import shapely.errors
import shapely.ops
import shapely.prepared
from PIL import Image
from shapely import LineString, Point, Polygon, STRtree, box

import correr
import linea1
import linea1_sur
import locales
import lugares
import puentes
from territorios import DISTRITOS, TERRITORIOS
from comun import CELL, CORRE, D, E0, GX, GZ, N0, SECTOR, SUB, W, Relief

AP = argparse.ArgumentParser()
AP.add_argument("salida")
AP.add_argument("vestidas", nargs="+")
AP.add_argument("--base")
AP.add_argument("--mapa")
AP.add_argument("--solo")
AP = AP.parse_args()
T0 = time.time()
say = lambda *a: print(f"[{time.time() - T0:5.1f}]", *a, flush=True)
V = [correr.carga(a) for a in AP.vestidas]
HOJA = 4                                           # sectores por lado de una hoja del indice
HGX, HGZ = -(-GX // HOJA), -(-GZ // HOJA)
LADO = HOJA * SECTOR
UNIDAD = 1 if max(W, D) < 65535 else 2             # metros por unidad en las posiciones de la raiz (kUnidad, en world_format.h)
TOPE_PAGINA = 199280                               # bytes: lo que media la mayor de San Juan de Lurigancho 1.1.0
G_WILD, G_ROCK, G_ROAD, G_CROSS, G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE, G_WATER, G_BUILDING, G_RURAL, G_SAND, G_FOREST, G_LIMIT, G_PITCH = range(16)
M_STREET, M_AVENUE, M_ASPHALT, M_CROSSWALK, M_SIDEWALK, M_PLAZA, M_PARK, M_YARD, M_CONCRETE, M_RURAL, M_CURB, M_QUAY, M_PARAPET, M_PITCH, M_ONEWAY, M_STEPS = range(16)
RAISED = (G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE, G_PITCH)
PLANAR = (M_ASPHALT, M_SIDEWALK, M_PLAZA, M_PARK, M_YARD, M_CONCRETE, M_PITCH)
SC = {M_ASPHALT: 10, M_SIDEWALK: 4, M_PLAZA: 7, M_PARK: 9, M_YARD: 8, M_CONCRETE: 9, M_PITCH: 24, M_RURAL: 8}
STYLES = "Tower Twin Octagon Fins Cross Slab Corner Deco Motel Walkup Row House Bungalow Villa Court Mall Shops Hotel Hospital Civic Warehouse Factory Tanks Garage Office Church Hangar Terminal Control Stilt Gas Lookout Kiosk Boatyard Casa Precaria Colegio Estacion Mercado Muro Templo Casona Republicano Catedral Palacio Acho Galeria Monumento".split()
ST = {n: i for i, n in enumerate(STYLES)}
ALTO_PISO = np.array([dict(Casona=4.3, Republicano=3.9, Catedral=4.4, Palacio=5.2, Acho=3.6, Galeria=3.3, Monumento=1.0).get(n, 2.75) for n in STYLES])   # de cada planta en las masas lejanas; los del centro, como floorHeight
PROPS = "Lamp Lamp2 Palm0 Palm1 Tree Tree2 Pine Bush Bench Bin Hydrant Signal Stop BusStop Pole Fence Container Tank Crane Umbrella Fountain Rock Table Sign Chimney Boat Kiosk Barrier Pool Swing Hedge Lighthouse Billboard Cone".split()
PK = {n: i for i, n in enumerate(PROPS)}
Z_CENTRO, Z_FINAN, Z_RESID, Z_LADERA, Z_PLAYA, Z_INDUS, Z_BOSQUE, Z_CERRO, Z_AGUA, Z_PARQUE = range(10)
CURB = .16
CLS = {0: 0, 1: 0, 2: 0, 3: 1, 4: 1, 5: 1, 6: 2}   # clase de datos -> WC_AVENUE, WC_STREET, WC_RURAL
SPEED = {0: 22.0, 1: 15.5, 2: 14.0, 3: 12.0, 4: 9.0, 5: 7.0, 6: 8.0}


def snap(g):
    """A la rejilla de 1/32 m. Alguna figura se cruza consigo misma al redondear: se arregla antes."""
    for f in (lambda q: q, shapely.make_valid, lambda q: shapely.make_valid(q.buffer(0)), lambda q: q.buffer(.02).buffer(-.02)):
        try:
            return shapely.set_precision(f(g), 1 / 32)
        except shapely.errors.GEOSException:
            pass
    raise ValueError("figura imposible")


pieces = lambda g, least=.05: [p for p in getattr(g, "geoms", [g]) if p.geom_type == "Polygon" and p.area > least]
secof = lambda x, z: int(min(GZ - 1, max(0, z // SECTOR))) * GX + int(min(GX - 1, max(0, x // SECTOR)))

# ---- 1. Un solo mundo: primero los territorios mas antiguos, y lo nuevo detras ----------------------------------------------------------------
P = shapely.union_all([v["P"] for v in V])
shapely.prepare(P)
NUEVO = V[-1]                                      # el que se estrena; los demas ya estan publicados en --base
VIEJO = [v for v in V[:-1]] if AP.base else []
zanja = NUEVO["P"].buffer(26)
shapely.prepare(zanja)
RAS = None                                         # la Linea 1 a ras de suelo: ahi no se estaciona ni se planta nada
SALAS = None                                       # lo que ocupan en planta las salas y escaleras de las estaciones nuevas: dentro no crece un arbol
if NUEVO["territorio"] == "sur":
    q_ = []
    for p_ in NUEVO["obra"]:
        s_ = NUEVO["stations"][int(p_[0])]
        if s_["n"] >= 13 and (p_[1] in (4, 6, 7, 8, 9, 10, 18, 2, 3) or (p_[1] == 1 and p_[7] < -4)):   # muros, vidrios, rejas, torniquetes, boleterias, ascensores, fachadas y escaleras
            c_ = [(s_["x"] + a_ * -s_["ux"] - b_ * -s_["uz"], s_["z"] + a_ * -s_["uz"] + b_ * -s_["ux"]) for a_, b_ in ((p_[3], p_[5]), (p_[4], p_[5]), (p_[4], p_[6]), (p_[3], p_[6]))]
            q_.append((int(p_[0]), Polygon(c_).buffer(.3)))
    SALAS = shapely.union_all([shapely.union_all([g_ for k_, g_ in q_ if k_ == n_]).buffer(3.5).buffer(-3.2) for n_ in sorted({k_ for k_, _ in q_})])
    shapely.prepare(SALAS)
if NUEVO.get("tipo_via") is not None:
    RAS = shapely.union_all([shapely.ops.substring(NUEVO["axis"], NUEVO["rail"][0][j], NUEVO["rail"][0][j + 1]) for j in np.nonzero(NUEVO["tipo_via"])[0]])
    shapely.prepare(RAS)
DURO = shapely.union_all([g for v in V for n, g in v["distritos"].items() if n in ("Lima", "Rímac", "La Victoria", "San Luis", "San Borja", "Surquillo", "Santiago de Surco")]) if NUEVO["territorio"] in ("centro", "sur") else None   # suelo urbano de cemento
if DURO is not None:
    shapely.prepare(DURO)
caja = lambda k: box(k % GX * SECTOR, k // GX * SECTOR, (k % GX + 1) * SECTOR, (k // GX + 1) * SECTOR)
COPIA = {}                                         # sector de ahora -> donde estan sus dos paginas en el archivo viejo: (desde, bytes, crc, cota)
VIA = [v for v in V if v["axis"] is not None][-1]   # la Linea 1: la trae entera el ultimo territorio que la alarga
H = NUEVO["H"].copy()
assert H.shape == (GZ * 52 + 1, GX * 52 + 1)
COTA_VIEJA = {}
if VIEJO:
    BASE = pathlib.Path(AP.base).read_bytes()
    Hb = struct.unpack_from("<16I", BASE, 0)
    assert Hb[0] == 0x314D494C and Hb[1] in (3, 4, 5) and Hb[10] == N0, "--base tiene que ser un mundo.bin de GTA Lima City con la misma esquina norte"
    BX, BZ, BD = Hb[11], Hb[12], (Hb[9] - E0) // SECTOR    # su reja, y a cuantos sectores de esta empieza
    assert Hb[9] - E0 == BD * SECTOR and BD >= 0 and BD % 8 == 0
    Pv = shapely.union_all([v["P"] for v in VIEJO])
    shapely.prepare(Pv)
    nueva_via = shapely.ops.substring(VIA["axis"], VIA["metro"]["corte_sur"] - 24, VIA["axis"].length).buffer(48) if "corte_sur" in VIA["metro"] else Polygon()
    shapely.prepare(nueva_via)
    o0 = struct.unpack_from("<I", BASE, 64)[0]
    for h in range(-(-BX // HOJA) * -(-BZ // HOJA)):
        o = struct.unpack_from("<I", BASE, o0 + 12 * h)[0]
        t0 = struct.unpack_from("<I", BASE, o)[0]
        for q in range(HOJA * HOJA):
            i, j = h % -(-BX // HOJA) * HOJA + q % HOJA, h // -(-BX // HOJA) * HOJA + q // HOJA
            if i >= BX or j >= BZ:
                continue
            k = j * GX + i + BD
            if not Pv.intersects(caja(k)) or zanja.intersects(caja(k)) or nueva_via.intersects(caja(k)):
                continue
            n_o, n_n, n_c, _, _, x = struct.unpack_from("<6I", BASE, o + t0 + 24 * q)
            if not n_n:
                continue
            COPIA[k] = (n_o, n_n, n_c)
            COTA_VIEJA[k] = struct.unpack("<h", struct.pack("<H", x >> 16))[0]
            hh = np.frombuffer(BASE, np.int16, 53 * 53, n_o + struct.unpack_from("<I", BASE, n_o + 8)[0]).reshape(53, 53)
            a, b = k // GX * 52, k % GX * 52       # el relieve publicado, tal como lo lee la consola: los bordes casan vertice a vertice
            H[a:a + 53, b:b + 53] = COTA_VIEJA[k] + hh / 32
G = Relief(H)
nodes, edges, trim, hulls, node_r, signal, arms, nalto, ALTO = [], [], [], [], [], [], [], [], {}
kerb, dirt, ezone, vel, TER_E = [], [], [], [], []
cols, cy, kerbed = collections.defaultdict(list), [], []
land, LETREROS, pois, places, LUG, terrenos = [], [], [], [], [], []
infra, foot, water, trees, tren, HOODS, pasarelas = collections.defaultdict(list), [], [], [], [], [], []
CZ, CX = GZ * 4, GX * 4
zone, hood = NUEVO["zone"].copy(), np.zeros((CZ, CX), int)
cxx, czz = np.meshgrid((np.arange(CX) + .5) * SUB, (np.arange(CZ) + .5) * SUB)
solapa = []                                        # por territorio, donde empieza lo suyo
MUERTO, COSIDO = set(), set()                      # cruces de la costura: los que sobran, y los del vecino que ocupan su sitio
for t, v in enumerate(V):
    n0, e0, c0, p0 = len(nodes), len(edges), len(cy), len(pois)
    solapa.append((n0, e0, c0))
    cambia = {n: solapa[a][0] + m for n, (a, m) in v["costura"].items()}
    de = lambda n: cambia.get(n, n + n0)
    for n in range(len(v["nodes"])):
        nodes.append(tuple(v["nodes"][n])), hulls.append(v["hulls"][n]), node_r.append(float(v["node_r"][n])), signal.append(bool(v["signal"][n]))
        nalto.append(float(v["nalto"][n]) if v.get("nalto") is not None and len(v["nalto"]) else float("nan"))
        arms.append([(i + e0, end) for i, end in v["arms"][n]] if n not in cambia else [])
        if n in cambia:
            MUERTO.add(n + n0), COSIDO.add(cambia[n])
            arms[cambia[n]] = arms[cambia[n]] + [(i + e0, end) for i, end in v["arms"][n]]
    for i, e in enumerate(v["edges"]):
        edges.append({**e, "a": de(e["a"]), "b": de(e["b"])})
        trim.append(list(v["trim"][i]))
        TER_E.append(t)
    for i, q in (v.get("alto") or {}).items():
        ALTO[i + e0] = q
    for a, b in ((kerb, "kerb"), (dirt, "dirt"), (ezone, "ezone"), (vel, "vel"), (cy, "cy"), (kerbed, "kerbed"), (land, "land"), (terrenos, "terrenos"), (LETREROS, "letreros"), (foot, "foot"), (trees, "trees"), (tren, "tren")):
        a.extend(v.get(b, []))
    # Las quebradas de Lima llevan agua unos dias al ano: fuera de San Juan de Lurigancho (que se queda como esta) son cauces secos
    water += [(("quebrada" if k_ == "stream" and v["territorio"] != "sjl" else k_), g, n) for k_, g, n in v["water"]]
    for k_, l in v["infra"].items():
        infra[k_] += l
    for k_, a in v["cols"].items():
        cols[k_].append(a)
    pasarelas += [q for q in v.get("puentes", []) if q[3]]
    ni = len(v["cols"]["x"])
    for p in v["pois"]:
        pois.append({**p, "i2": p["i2"] + c0 if p["i2"] >= 0 else p["i2"]})
    places += v["places"]
    for p, i in zip(v["lug"], v["lugar_en"]):
        LUG.append((p, i))
    h0 = len(HOODS) + 1
    HOODS += [(n, x, z, t) for n, x, z in v["hoods"]]
    a, b = v["hood"].shape
    suyo = shapely.contains_xy(v["P"], cxx[:a, :b], czz[:a, :b])
    hh = v["hood"].astype(int)
    hood[:a, :b] = np.where(suyo | (hood[:a, :b] == 0), np.where(hh > 0, hh + h0 - 1, hood[:a, :b] * ~suyo), hood[:a, :b])
    if t < len(V) - 1:
        zone[:a, :b] = np.where(suyo, v["zone"], zone[:a, :b])
for n in COSIDO:                                   # en la costura las dos calzadas llegan hasta el mismo punto
    for i, end in arms[n]:
        trim[i][end] = 0.0
cols = {k_: np.concatenate(a) for k_, a in cols.items()}
# Lo que los territorios de antes tenian donde ahora pasa la via: fuera. Solo en paginas que se rehacen
SOBRA = np.zeros(len(cy), bool)
if VIEJO and "corte_sur" in VIA["metro"]:
    n_v = solapa[-1][2]
    sub = {k_: np.array(cols[k_][:n_v], float) for k_ in ("x", "z", "fx", "fz", "w", "d")}
    f_, quien = linea1.invaden(VIA["metro"], VIA["stations"], sub, VIA["metro"]["corte_sur"])
    en_copia = np.array([secof(a, b) in COPIA for a, b in zip(sub["x"], sub["z"])])
    say("construcciones de antes en el sitio de la via nueva:", quien, "; en paginas que se copian:", int((f_ & en_copia).sum()))
    SOBRA[:n_v] = f_ & ~en_copia
    for k_ in ("w", "d"):
        cols[k_][:n_v] = np.where(en_copia, cols[k_][:n_v], sub[k_])
cy, kerbed = np.array(cy), np.array(kerbed, bool)
nodes, node_r, signal, trim, nalto = np.array(nodes), np.array(node_r), np.array(signal), np.array(trim), np.array(nalto)
kerb, dirt, ezone, vel = np.array(kerb), np.array(dirt), np.array(ezone), np.array(vel)
E, N, M = len(edges), len(nodes), len(cy)
axis, stations, C = VIA["axis"], VIA["stations"], VIA
patio_ = [g for v in V for g in v["patio_g"]]
line = np.array([e["l"] for e in edges])
length = shapely.length(line)
hw, sw, K = np.array([e["hw"] for e in edges]), np.array([e["sw"] for e in edges]), np.array([e["k"] for e in edges])
zone_at = lambda x, z: int(zone[min(CZ - 1, max(0, int(z / SUB))), min(CX - 1, max(0, int(x / SUB)))])
say("territorios", [v["territorio"] for v in V], ":", round(P.area / 1e6, 1), "km2,", N, "cruces,", E, "tramos,", M, "edificios; costura de", len(MUERTO), "calles; paginas que se copian tal cual:", len(COPIA))
owner_n = np.array([secof(*p) for p in nodes])
owner_e = np.array([owner_n[e["a"]] for e in edges])
by_n, by_e = [[] for _ in range(GX * GZ)], [[] for _ in range(GX * GZ)]
idx_n, idx_e = np.zeros(N, int), np.zeros(E, int)
for n in range(N):
    if n in MUERTO:
        continue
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


# Calles que no van pegadas al suelo: por donde vuelan, y por donde lo pisan
VUELA, PISA = {}, {}
for i, (s, y, m) in ALTO.items():
    c = shapely.get_coordinates(shapely.line_interpolate_point(line[i], s))
    aire = m | (y - G(c[:, 0], c[:, 1]) > .3)
    for d, q in ((VUELA, aire), (PISA, ~aire)):
        r, k = [], 0
        while k < len(s):
            if not q[k]:
                k += 1
                continue
            j = k
            while j + 1 < len(s) and q[j + 1]:
                j += 1
            r.append((float(s[max(0, k - 1)] if d is VUELA else s[k]), float(s[min(len(s) - 1, j + 1)] if d is VUELA else s[j])))
            k = j + 1
        d[i] = r
altura_de = lambda i, s: np.interp(s, ALTO[i][0], ALTO[i][1])
en_alto = np.zeros(N, bool)
for n in np.nonzero(~np.isnan(nalto))[0]:
    en_alto[n] = nalto[n] - float(G(*nodes[n])) > .3 or any(i in VUELA and any(a <= (0 if not end else length[i]) <= b for a, b in VUELA[i]) for i, end in arms[n])


def edge_strips(i):
    l, h = line[i], hw[i]
    s0, s1 = trim[i][0], l.length - trim[i][1]
    out = []
    if s1 - s0 < .4:
        return out
    m = M_RURAL if dirt[i] else M_STREET if K[i] >= 3 else M_ONEWAY if edges[i]["one"] else M_AVENUE
    if i in VUELA:                                  # en lo que vuela, la calzada es el tablero
        for a, b in PISA[i]:
            a, b = max(a, s0), min(b, s1)
            if b - a > .8:
                out.append((m, strip(l, a, b, h, -h), 16 if m in (M_AVENUE, M_ONEWAY) else 10))
        return out
    a, b = edges[i]["a"], edges[i]["b"]
    zebra = lambda n: len(arms[n]) > 2 and (signal[n] or K[i] <= 2) and h > 2.6
    if kerb[i] and s1 - s0 > 20:
        if zebra(a):
            out.append((M_CROSSWALK, strip(l, s0, s0 + 3.2, h, -h), 3.2)); s0 += 3.2
        if zebra(b):
            out.append((M_CROSSWALK, strip(l, s1 - 3.2, s1, h, -h), 3.2)); s1 -= 3.2
    out.append((m, strip(l, s0, s1, h, -h), 16 if m in (M_AVENUE, M_ONEWAY) else 10))
    return out


stairs = [(l, k, n) for l, k, n, _ in foot if k in ("steps", "pedestrian", "footway", "path") and l.length > 4]
st_tree, st_w = STRtree([l for l, *_ in stairs]), {"steps": 1.2, "pedestrian": 1.8, "footway": .9, "path": .7}
e_tree, n_tree = STRtree(line), STRtree(shapely.points(nodes))
LK = {"park": (M_PARK, G_PARK), "pitch": (M_PITCH, G_PITCH), "school": (M_CONCRETE, G_CONCRETE), "plaza": (M_PLAZA, G_PLAZA), "cemetery": (M_PARK, G_PARK), "medical": (M_CONCRETE, G_CONCRETE), "retail": (M_CONCRETE, G_CONCRETE)}
land.sort(key=lambda q: {"school": 0, "medical": 0, "retail": 0, "cemetery": 1, "park": 2, "plaza": 3, "pitch": 4}[q[0]])
l_tree = STRtree([g for _, g, _ in land])
chacras = [g for v in V if v["territorio"] != "sjl" for k, g, _ in v["terrenos"] if k == "farm" and g.area > 600]
f_tree = STRtree(chacras)
river = shapely.union_all([g if "Polygon" in g.geom_type else g.buffer(5) for k, g, _ in water if k in ("river", "stream", "pond") or (k == "canal" and g.length > 300)]).intersection(box(0, 0, W, D))
# Manzanas enteras del casco antiguo: lo que encierran sus calles, si es llano y no pasa de hectarea y media, es suelo urbano hasta la vereda
RELLENO = []
if DURO is not None:
    for g in shapely.polygonize([line[i] for i in range(len(edges)) if DURO.intersects(line[i])]).geoms:
        if 30 < g.area < 15000 and DURO.contains(g.representative_point()) and not river.buffer(16).intersects(g):
            c_ = np.array(g.exterior.coords)
            hh = G(c_[:, 0], c_[:, 1])
            if float(np.max(hh) - np.min(hh)) < 1.5 + .05 * g.length / 2:
                RELLENO.append(g)
    say("manzanas del casco con el suelo entero:", len(RELLENO))
rell_t = shapely.STRtree(RELLENO)
shapely.prepare(river)
quebrada = [g for k, g, _ in water if k == "quebrada" and g.geom_type == "LineString"]
q_tree = STRtree(quebrada)
tren_ = shapely.line_merge(shapely.union_all(tren)) if tren else LineString()
TREN = [l for l in getattr(tren_, "geoms", [tren_]) if l.length > 30]
t_tree = STRtree(TREN) if TREN else None

# ---- 2. Casas ----------------------------------------------------------------------------------------------------------------------------
cs = np.array([secof(a, b) for a, b in zip(cols["x"], cols["z"])])
ex = (np.abs(cols["fz"]) * cols["w"] + np.abs(cols["fx"]) * cols["d"]) / 2
ez = (np.abs(cols["fx"]) * cols["w"] + np.abs(cols["fz"]) * cols["d"]) / 2
F_, R_ = np.column_stack([cols["fx"], cols["fz"]]), np.column_stack([cols["fz"], -cols["fx"]])
c_, a_, b_ = np.column_stack([cols["x"], cols["z"]]), R_ * cols["w"][:, None] / 2, F_ * cols["d"][:, None] / 2
rects = shapely.polygons(np.stack([c_ - a_ - b_, c_ + a_ - b_, c_ + a_ + b_, c_ - a_ + b_], axis=1))
rects[SOBRA], cs[SOBRA] = Polygon(), GX * GZ
r_tree = STRtree(rects)
POI_I = {p["i2"] for p in pois if p["i2"] >= 0}
RO = collections.defaultdict(list)
for q in LETREROS:
    RO[secof(q[0], q[1])].append(q)
say("edificios", M, collections.Counter(STYLES[i] for i in cols["st"]).most_common(20), "locales", len(pois), "lugares", len(places))

# ---- 3. Nombres -----------------------------------------------------------------------------------------------------------------------------
# El numero de una calle es para siempre, como el de un cruce: las del primer territorio, por orden alfabetico, y detras las que trae cada uno
streets, street_i = [""], {"": 0}
for t, v in enumerate(V):
    for n in sorted({e["name"] for e in v["edges"]} - set(street_i)):
        street_i[n] = len(streets)
        streets.append(n)
assert len(streets) < 65536
say("nombres de calle", len(streets) - 1, "barrios", len(HOODS))
texts = locales.Texts()



# ---- 4. Una pagina cercana ----------------------------------------------------------------------------------------------------------------
def base_y(k):
    i, j = k % GX * 52, k // GX * 52
    return int(math.floor(H[j:j + 53, i:i + 53].min() / 8) * 8)


BASEY = [COTA_VIEJA[k] if k in COTA_VIEJA else base_y(k) for k in range(GX * GZ)]


def sin_peto(a, b, otro, medio):
    """Lado de un tramo de tablero en el que otro va pegado: alli no hay peto. 64 izquierda, 128 derecha, segun vi::Deck."""
    m = Point((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
    z = otro.distance(m)
    if z > linea1.ANCHO + linea1.ANCHO1 + .1:
        return 0
    if z < medio:
        return 64 | 128
    q, L = otro.interpolate(otro.project(m)), max(1e-6, math.dist(a, b))
    d = ((b[0] - a[0]) / L, (b[1] - a[1]) / L)
    return 64 if (q.x - m.x) * d[1] - (q.y - m.y) * d[0] > 0 else 128


bajo_techo = lambda s: any(abs(s - q["s"]) < q["largo"] / 2 + 1 for q in stations)   # en la estacion el hilo cuelga de la cubierta: sin postes
en_anden = lambda s: 64 | 128 if any(abs(s - q["s"] - q["anden"]) < q["landen"] / 2 - 2 for q in stations) else 0


def split_relief(T, mat, wal, tol, corta=7):
    """Parte las aristas donde el relieve se separa del triangulo; el criterio solo mira la arista: sin grietas."""
    for _ in range(6):
        A, Bq = T[:, [0, 1, 2]], T[:, [1, 2, 0]]
        L = np.hypot(A[..., 0] - Bq[..., 0], A[..., 1] - Bq[..., 1])
        ya, yb = G(A[..., 0], A[..., 1]), G(Bq[..., 0], Bq[..., 1])
        err = np.max([np.abs(G(A[..., 0] * (1 - k) + Bq[..., 0] * k, A[..., 1] * (1 - k) + Bq[..., 1] * k) - ya * (1 - k) - yb * k) for k in (.25, .5, .75)], axis=0)
        split = ((err > tol) & (L > corta)) | (L > 42)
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


def junta(l):
    try:
        return shapely.union_all(l)
    except shapely.errors.GEOSException:
        return shapely.union_all([q.buffer(0) for q in l], grid_size=1 / 32)


inter = lambda a, b: _firme(shapely.intersection, a, b)
minus = lambda a, b: _firme(shapely.difference, a, b)


def junto(i, s, lado, otras):
    """Al costado de un tablero va otro pegado (una rampa que se incorpora, la otra calzada): por ahi no hay peto."""
    a = Point(offset(line[i], s, lado * (hw[i] + .5)))
    y = float(altura_de(i, s))
    fuera = Point(offset(line[i], s, lado * (hw[i] + 1.6)))
    if -.25 < y - float(G(a.x, a.y)) < .5 and -.6 < y - float(G(fuera.x, fuera.y)) < .5:
        return True                                  # el suelo de al lado esta a la misma altura: un peto solo estorbaria
    for j in otras:
        if j != i and line[j].distance(a) < hw[j] + .6:
            if abs(float(altura_de(j, line[j].project(a))) - y) < 1.2:
                return True
    return False


def tableros(k, inS):
    """Los puentes de carretera, sus rampas y las pasarelas de peatones, y la via del tren de carga, en tramos rectos."""
    S = caja(k)
    db = bytearray()
    cerca_ = sorted(i for i in e_tree.query(S.buffer(30), predicate="intersects") if i in VUELA)
    for i in cerca_:
        s_, y_, m_ = ALTO[i]
        for a, b in VUELA[i]:
            n = max(1, math.ceil((b - a) / 11))
            q = np.unique(np.concatenate([np.linspace(a, b, n + 1)] + [[line[i].project(Point(c))] for c in line[i].coords[1:-1] if a + 2 < line[i].project(Point(c)) < b - 2]))
            for j, (u, v) in enumerate(zip(q, q[1:])):
                c, d = line[i].interpolate(u), line[i].interpolate(v)
                mid = (u + v) / 2
                p = line[i].interpolate(mid)
                if v - u < .05 or not inS(p.x, p.y):
                    continue
                aire = bool(np.interp(mid, s_, m_.astype(float)) > .5)
                alto_ = float(altura_de(i, mid)) - float(G(p.x, p.y))
                # ni en la pista de abajo, vaya a ras o sobre otro tablero; las que pasan por encima no estorban
                pil = aire and j % 2 == 1 and alto_ > 3 and all(line[t].distance(p) > hw[t] + 1.4 for t in e_tree.query(p.buffer(12)) if t != i and not (t in VUELA and any(x0 <= line[t].project(p) <= x1 for x0, x1 in VUELA[t]) and float(altura_de(t, line[t].project(p))) > float(altura_de(i, mid)) - 1.5)) and not (t_tree and len(t_tree.query(p, predicate="dwithin", distance=4)))
                f = int(pil) | 5 << 1 | (64 if junto(i, mid, 1, cerca_) else 0) | (128 if junto(i, mid, -1, cerca_) else 0)
                db += struct.pack("<7fBBH", c.x, c.y, d.x, d.y, float(altura_de(i, u)), float(altura_de(i, v)), hw[i] + .35, puentes.CARRETERA if aire else puentes.RAMPA, f, M_RURAL if dirt[i] else M_STREET if K[i] >= 3 else M_ONEWAY if edges[i]["one"] else M_AVENUE)
    for c in PASARELA.get(k, []):
        db += struct.pack("<7fBBH", *c)
    for l in ([TREN[i] for i in t_tree.query(S, predicate="intersects")] if t_tree else []):
        q = np.linspace(0, l.length, max(2, math.ceil(l.length / 22) + 1))
        for u, v in zip(q, q[1:]):
            c, d, p = l.interpolate(u), l.interpolate(v), l.interpolate((u + v) / 2)
            if not inS(p.x, p.y) or any(line[t].distance(LineString([c, d])) < hw[t] + .3 for t in e_tree.query(LineString([c, d]).buffer(9))):
                continue                             # en el paso a nivel los rieles van embutidos en la pista
            db += struct.pack("<7fBBH", c.x, c.y, d.x, d.y, float(G(c.x, c.y)) + .14, float(G(d.x, d.y)) + .14, 1.7, linea1.TERRAPLEN, 0, 0x8000)
    return db


def page(k, grueso=1.0):
    X0, Z0, Y0 = k % GX * SECTOR, k // GX * SECTOR, BASEY[k]
    S = box(X0, Z0, X0 + SECTOR, Z0 + SECTOR)
    big = S.buffer(26, join_style="mitre")
    i_, j_ = k % GX, k // GX                       # el azar de un sector de San Juan de Lurigancho es el de siempre, mida lo que mida la reja
    i_ -= CORRE
    rng = np.random.default_rng(1000 + j_ * 33 + i_ if 0 <= i_ < 33 and j_ < 44 else 100000 + j_ * 1000 + i_ if i_ >= 0 else 300000 + j_ * 1000 - i_)
    es = sorted(e_tree.query(big, predicate="intersects"))
    ns = [n for n in n_tree.query(big, predicate="intersects")]
    hs = sorted(r_tree.query(big, predicate="intersects"))
    strips = {i: edge_strips(i) for i in es}
    polys_kerb = [strip_poly(p) for i in es if kerb[i] for _, p, _ in strips[i]]
    polys_flat = [strip_poly(p) for i in es if not kerb[i] for _, p, _ in strips[i]]
    hull = {n: snap(hulls[n]) for n in ns if hulls[n] is not None and hulls[n].geom_type == "Polygon" and not en_alto[n]}
    khull = [h for n, h in hull.items() if any(kerb[i] for i, _ in arms[n])]
    road = snap(junta(polys_kerb + polys_flat + list(hull.values())))
    ground, cells = [], []
    lk = [land[i] for i in sorted(l_tree.query(big, predicate="intersects"))]
    # Manzanas: lo que hay entre las calles con vereda, hasta donde llegan sus casas y sus parques
    blocks = []
    if polys_kerb or lk:
        body = [shapely.buffer(p, 3.2, join_style="mitre", quad_segs=1) for p in (rects[i] for i in hs if kerbed[i] or cols["st"][i] == ST["Estacion"])]
        side = [LineString(line[i]).buffer(hw[i] + max(1.0, sw[i]), cap_style="flat", quad_segs=2) for i in es if kerb[i] and i not in VUELA] + [h.buffer(2.2, quad_segs=2) for h in khull]
        area_ = junta(body + side + [snap(g) for kk, g, _ in lk]).buffer(4, join_style="mitre", quad_segs=1).buffer(-4, join_style="mitre", quad_segs=1)
        if DURO is not None and DURO.intersects(S):
            # Dentro del casco la manzana es continua: entre dos casas no queda campo. Se cierran los huecos de hasta 26 m, menos en las laderas y junto al rio
            hueco = minus(inter(area_.buffer(13, join_style="mitre", quad_segs=1).buffer(-13.2, join_style="mitre", quad_segs=1), inter(DURO, big)), area_)
            hueco = minus(hueco, river.buffer(16)) if river.intersects(big) else hueco
            llano = []
            for g in pieces(hueco, 6):
                c_ = np.array(g.exterior.coords)
                hh = G(c_[:, 0], c_[:, 1])
                if float(np.max(hh) - np.min(hh)) < 1.2 + .07 * g.length / 2 and not any(line[i].distance(g) < hw[i] + .2 for i in es if not kerb[i]):
                    llano.append(g)
            llano += [RELLENO[i] for i in rell_t.query(big, predicate="intersects")]
            area_ = junta([area_] + [g.buffer(.3, join_style="mitre", quad_segs=1) for g in llano])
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
        # En el Cercado, el Rimac y La Victoria lo que queda entre la casa y la vereda es piso de cemento; donde la calle es de tierra, tierra
        patio = (M_CONCRETE, G_CONCRETE) if DURO is not None and DURO.contains(blk.centroid) and not any(dirt[i] and line[i].distance(blk) < hw[i] + 3 for i in es) else (M_YARD, G_YARD)
        cells.append((patio[1], rest))
        for kk, g, _ in reversed(lk):
            if rest.is_empty:
                break
            q = snap(inter(rest, g))
            if q.is_empty or q.area < 6:
                continue
            ground += [(LK[kk][0], t) for t in pieces(q, .5)]
            cells.append((LK[kk][1], q))
            rest = snap(minus(rest, q))
        ground += [(patio[0], t) for t in pieces(rest, .5)]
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
    for i in q_tree.query(big, predicate="intersects"):
        paint(inter(quebrada[i], big).buffer(4.5), G_SAND, G_WILD)
    for i in f_tree.query(big, predicate="intersects"):
        paint(inter(chacras[i], big), G_FOREST, G_WILD)    # tierra de cultivo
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
    for i in es:                                   # bajo una rampa no hay nada: la cierran sus muros
        if i in VUELA:
            s_, y_, m_ = ALTO[i]
            c = shapely.get_coordinates(shapely.line_interpolate_point(line[i], s_))
            for a, b in VUELA[i]:
                q = [j for j in range(len(s_)) if a <= s_[j] <= b and not m_[j]]
                for j, l in zip(q, q[1:]):
                    if l == j + 1:
                        paint(LineString([c[j], c[l]]).buffer(hw[i], cap_style="flat"), G_ROAD)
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
                quads(M_STEPS if kk == "steps" else M_CONCRETE if kk == "pedestrian" or (DURO is not None and DURO.intersects(q)) else M_RURAL, [(s, offset(q, s, h), offset(q, s, -h)) for s in sorted(set(list(np.linspace(0, q.length, n + 1)) + [q.project(Point(c)) for c in q.coords[1:-1]]))], 2.4)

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
        T, mat, wal = split_relief(T, mat, wal, (.20 if steep else .13) * grueso, 7 * grueso)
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
        nb += struct.pack("<hhhBBBBH", PX(nodes[n][0], X0), PX(nodes[n][1], Z0), PY(float(nalto[n]) if en_alto[n] else float(G(*nodes[n]))), int(min(255, round(node_r[n] * 8))), kindn, len(arms[n]), 0, len(ab))
        ab += [rel(k, owner_e[e]) << 12 | idx_e[e] << 1 | end for e, end in arms[n]]
    npt = 0
    # Sitio en la consola para 768 puntos de calle por sector (WorldData::kPt): donde hay mas, las rectas llevan menos puntos y las curvas algo menos de finura
    for fino_, paso_ in ((.3, 24), (.4, 34), (.55, 50), (.8, 70), (1.2, 120), (1.8, 200)):
        puntos_ = {e: shapely.get_coordinates(shapely.segmentize(line[e].simplify(fino_), paso_ if e not in VUELA else 9)) for e in by_e[k]}
        if sum(min(40, len(c)) for c in puntos_.values()) <= 768:
            break
    for e in by_e[k]:
        q, l = edges[e], line[e]
        c = puntos_[e]
        s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c, axis=0).T))])
        if len(c) > 40:
            c, s = c[:40], s[:40]
        elif s[-1] > 0:
            s = s * (l.length / s[-1])               # la linea simplificada mide algo menos: sin esto, la ultima punta de un puente caia al suelo
        y = G(c[:, 0], c[:, 1]) if e not in VUELA else np.where([any(a - .05 <= q_ <= b + .05 for a, b in VUELA[e]) for q_ in s], altura_de(e, s), G(c[:, 0], c[:, 1]))
        lanes = 2 if K[e] <= 2 and hw[e] > (2.9 if q["one"] else 5.4) else 1
        b = q["b"]
        bs = owner_n[b]
        c_ = CLS[K[e]] if lanes > 1 or K[e] > 2 else 1
        if dirt[e] and not kerb[e]:
            c_ = 2
        eb += struct.pack("<BBHBBBBBBBBHHBBBB", idx_n[q["a"]], c_, rel(k, bs) << 12 | idx_n[b], int(q["one"] != 0), lanes, int(ezone[e]) if ezone[e] != Z_AGUA else Z_RESID, int(round(hw[e] * 16)), int(round((sw[e] if K[e] <= 4 else 0) * 16)), int(kerb[e] and e not in VUELA), int(min(255, round(trim[e][0] * 8))), int(min(255, round(trim[e][1] * 8))), street_i[q["name"]], npt, len(c), int(round(vel[e] * 8)), int(dirt[e]), 0)
        for p, yy in zip(c, y):
            pb += struct.pack("<hhh", PX(p[0], X0), PX(p[1], Z0), PY(float(yy)))
        npt += len(c)
    # ---- mobiliario y aparcamiento
    at = lambda a, b: int(cell[min(207, max(0, int((b - Z0) / CELL))), min(207, max(0, int((a - X0) / CELL)))])
    props, spots, taken = [], [], set()

    def prop(a, b, kk, yaw=0.0, sc=1.0, var=0, r=2.0, force=False):
        if not inS(a, b):
            return False
        if RAS is not None and RAS.dwithin(Point(a, b), 4.7):
            return False
        if SALAS is not None and SALAS.contains(Point(a, b)):
            return False
        key = (int(a / r), int(b / r))
        if not force and (key in taken or at(a, b) in (G_ROAD, G_CROSS, G_BUILDING, G_WATER, G_LIMIT, G_RURAL)):
            return False
        taken.add(key)
        props.append((a, b, PK[kk], yaw, sc, var))
        return True
    LAMP = lambda dx, dz: math.atan2(dz, -dx)
    for i in es:
        if K[i] > 4 or i in VUELA:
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
                        if inS(a, b) and not (RAS is not None and RAS.dwithin(Point(a, b), 5.4)):
                            spots.append((a, b, math.atan2(c - a, d - b) + (0 if sd < 0 else math.pi)))
    for n in ns:
        if signal[n] and not en_alto[n]:
            for e, end in arms[n]:
                if K[e] > 4 or (edges[e]["one"] and end == 0):
                    continue
                l = line[e] if not end else LineString(list(line[e].coords)[::-1])
                t = min(l.length * .4, trim[e][end] + 4)
                a, b = offset(l, t, hw[e] + .7)
                q, q0 = l.interpolate(t + 6), l.interpolate(t)
                prop(a, b, "Signal", math.atan2(q.x - q0.x, q.y - q0.y), force=True)
    for g, _ in infra["bus_stop"]:
        if inS(g.x, g.y):
            i = int(e_tree.query_nearest(g)[0])
            s = line[i].project(g)
            sd = 1 if ((g.x - line[i].interpolate(s).x) * (offset(line[i], s, 1)[0] - line[i].interpolate(s).x) + (g.y - line[i].interpolate(s).y) * (offset(line[i], s, 1)[1] - line[i].interpolate(s).y)) > 0 else -1
            a, b = offset(line[i], s, sd * (hw[i] + 1.5))
            ix, iz = offset(line[i], s, 0)
            prop(a, b, "BusStop", math.atan2(ix - a, iz - b), r=6, force=at(a, b) in (G_SIDEWALK, G_PLAZA, G_YARD, G_PARK, G_CONCRETE))
    for a, b in trees:
        prop(a, b, "Tree" if (a * 7 + b) % 2 < 1 else "Tree2", (a + b) % 6, .8 + ((a - CORRE * SECTOR) * 3 % 5) * .08)
    for g, _ in infra["bench"]:
        prop(g.x, g.y, "Bench", (g.x * 3 + g.y) % 6)
    for g, _ in infra["power_tower"]:
        prop(g.x, g.y, "Lighthouse", 0, 1, force=True)
    for g, _ in infra["water_tower"]:
        prop(g.x, g.y, "Tank", 0, 1.6, force=True)
    for kk, g, _ in lk:
        q = inter(g, S)
        if q.is_empty or kk not in ("park", "cemetery", "plaza") or _ == "estacion":
            continue
        pp = shapely.prepared.prep(q.buffer(-1.6))
        mon_ = [(cols["x"][i], cols["z"][i]) for i in hs if cols["st"][i] == ST["Monumento"]]      # a los monumentos se les ve
        for _ in range(int(min(q.area / 95, 90))):
            a, b = rng.uniform(q.bounds[0], q.bounds[2]), rng.uniform(q.bounds[1], q.bounds[3])
            if pp.contains(Point(a, b)) and at(a, b) in (G_PARK, G_PLAZA) and all(math.hypot(a - c, b - d) > 15 for c, d in mon_):
                prop(a, b, str(rng.choice(["Tree", "Tree2", "Palm0", "Bush", "Bench", "Lamp2", "Hedge"], p=[.33, .2, .1, .18, .07, .05, .07])), rng.uniform(0, 6), rng.uniform(.7, 1.15), r=3.2)
        c = g.representative_point()
        if kk == "park" and g.area > 1600 and inS(c.x, c.y) and at(c.x, c.y) == G_PARK:
            prop(c.x, c.y, "Fountain" if g.area > 5000 else "Swing", 0, r=5)
    if len(props) > 384:                          # lo que cabe en la consola por sector (WorldData::kP): sobran matas y arboles, no senales ni postes
        blando = [q for q, p in enumerate(props) if p[2] in (PK["Bush"], PK["Hedge"], PK["Tree"], PK["Tree2"], PK["Palm0"], PK["Bench"], PK["Bin"], PK["Umbrella"])]
        fuera_ = set(blando[:: max(1, len(blando) // (len(props) - 384))][:len(props) - 384])
        props = [p for q, p in enumerate(props) if q not in fuera_][:384]
    props.sort(key=lambda p: sub_of(p[0], p[1])), spots.sort(key=lambda p: sub_of(p[0], p[1]))
    lift = lambda a, b: CURB if at(a, b) in RAISED else 0
    prb = b"".join(struct.pack("<hhhBBBB", int(round((a - X0) * 64)), int(round((b - Z0) * 64)), int(np.clip(round((float(G(a, b)) + lift(a, b) - Y0) * 64), -32700, 32700)), kk, int(round(yy / 2 / math.pi * 256)) % 256, int(round(s * 64)), v) for a, b, kk, yy, s, v in props)
    spb = b"".join(struct.pack("<hhhH", int(round((a - X0) * 64)), int(round((b - Z0) * 64)), int(np.clip(round((float(G(a, b)) - Y0) * 64), -32700, 32700)), int(round(yy / 2 / math.pi * 65536)) & 65535) for a, b, yy in spots)
    per = lambda L: np.searchsorted([sub_of(p[0], p[1]) for p in L], np.arange(17)).astype(np.uint16).tobytes()
    # ---- viaducto: el eje, con su pilar donde cabe (flags: 1 pilar, <<1 en que decimo del tramo; 32 catenaria), el ramal y las vias del patio
    db = bytearray()
    ss, yy = C["rail"]
    if axis.dwithin(S, 30):
        for j in range(len(ss) - 1):
            a, b = axis.interpolate(ss[j]), axis.interpolate(ss[j + 1])
            if inS((a.x + b.x) / 2, (a.y + b.y) / 2):
                f = C["pilar"][j]
                mayor = any(m["s"][0] - 2 < (ss[j] + ss[j + 1]) / 2 < m["s"][3] + 2 for m in C.get("mayores") or [])   # los dos puentes en voladizo: tablero de 8,6 m
                ras = C.get("tipo_via") is not None and C["tipo_via"][j]
                db += struct.pack("<7fBBH", a.x, a.y, b.x, b.y, yy[j], yy[j + 1], 4.3 if mayor else linea1_sur.ANCHO_RAS if ras else linea1.ANCHO, linea1.CAJON if mayor else linea1.TERRAPLEN if ras else linea1.VIADUCTO, (1 | int(round(f * 10)) << 1 if f >= 0 else 0) | (32 if j % 2 == 0 and not bajo_techo(ss[j]) else 0) | en_anden((ss[j] + ss[j + 1]) / 2) | sin_peto((a.x, a.y), (b.x, b.y), C["metro"]["ramal"], 1.0), j)
    for n_, (pts, sv, sube) in enumerate(C["patio"]):
        for j in range(len(pts) - 1):
            a, b = pts[j], pts[j + 1]
            if inS((a[0] + b[0]) / 2, (a[1] + b[1]) / 2):
                alto = a[2] - float(G(a[0], a[1]))
                una = sube and max(alto, b[2] - float(G(b[0], b[1]))) > 1.7
                pil = una and j % 2 == 0 and alto > 2.4 and all(l.distance(Point(a[:2])) > hw[i] + 1.1 for i, l in ((i, line[i]) for i in e_tree.query(Point(a[:2]).buffer(9))))
                db += struct.pack("<7fBBH", a[0], a[1], b[0], b[1], a[2], b[2], linea1.ANCHO1 if una else 2.1, linea1.UNA if una else linea1.TERRAPLEN, int(pil) | (32 if j % 4 == 0 and n_ % 2 == 0 else 0) | (sin_peto(a, b, axis, linea1.ANCHO - .5) if una else 0), 0x8000 | n_ << 8 | j)
    db += tableros(k, inS)
    # ---- letreros
    rb_, rt_, rto = bytearray(), bytearray(), {}
    for a, b, y, yw, w, h, kl, sg, t in sorted(RO.get(k, []), key=lambda q: (sub_of(q[0], q[1]), q[8])):
        if t not in rto:
            rto[t] = len(rt_)
            rt_ += t.encode() + b"\0"
        rb_ += struct.pack("<hhhHBBBBHH", int(np.clip(round((a - X0) * 64), -32000, 32000)), int(np.clip(round((b - Z0) * 64), -32000, 32000)), int(np.clip(round((y - Y0) * 64), -32700, 32700)), int(round(yw / 2 / math.pi * 65536)) & 65535, int(np.clip(round(w * 16), 4, 255)), int(np.clip(round(h * 64), 4, 255)), kl, sg, rto[t], 0)
    assert len(rt_) < 65536
    hc = np.round((H[k // GX * 52:k // GX * 52 + 53, k % GX * 52:k % GX * 52 + 53] - Y0) * 32)
    hc = np.clip(hc, -32700, 32700).astype(np.int16)
    body = [((cell[:, 0::2] | cell[:, 1::2] << 4).astype(np.uint8).tobytes(), 1), (hc.tobytes(), 2), (bytes(VB + UB), 4), (bytes(PB), 16), (np.array(partof, np.uint32).tobytes(), 4), (struct.pack("<I", len(UB) // 4) + bytes(IB), 1),
            (bytes(nb), 12), (np.array(ab, np.uint16).tobytes(), 2), (bytes(eb), 20), (bytes(pb), 6), (prb, 10), (per(props), 2), (spb, 8), (per(spots), 2), (bytes(casas), 16), (casaof.tobytes(), 2), (binl.tobytes(), 2), (binof.tobytes(), 2), (bytes(db), 32), (bytes(rb_), 16), (bytes(rt_), 1)]
    blob, tb = bytearray(8 * len(body)), b""
    for q, u in body:
        blob += b"\0" * (-len(blob) % 8)
        assert len(q) % u == 0, (u, len(q))
        tb += struct.pack("<II", len(blob), len(q) // u)
        blob += q
    blob[:len(tb)] = tb
    blob += b"\0" * (-len(blob) % 16)
    assert npt <= 768 and len(props) <= 384 and len(db) // 32 <= 256 and len(own) + len(echo) <= 4096, (k, len(db) // 32, len(own) + len(echo))
    return k, bytes(blob), {i: q for i, q in index_of.items() if i in POI_I and cs[i] == k}, dict(nodos=len(by_n[k]), tramos=len(by_e[k]), puntos=npt, objetos=len(props), plazas=len(spots), casas=len(own), ecos=len(echo), letreros=len(rb_) // 16, vias=len(db) // 32, tri=len(tris), suelo=len(VB) + len(UB) + len(IB) + len(PB), pagina=len(blob)), cell[::4, ::4].copy()


# ---- 5. Una pagina lejana: relieve cada 39 m, que hay y las masas de casas -----------------------------------------------------------------
FARM = LEJOS = None


def page_(k):
    try:
        # Diez paginas viven a la vez en la PSRAM y todas reservan lo de la mayor: la que se pasa, sigue el relieve con algo menos de finura
        for g in (1.0, 1.5, 2.2, 3.2, 4.5):
            r = page(k, g)
            if len(r[1]) <= TOPE_PAGINA:
                break
        r[3]["rehechas"] = int(g > 1)
        return r
    except Exception as e:
        raise RuntimeError(f"sector {k % GX},{k // GX}: {type(e).__name__} {e}") from e


def far_page(k):
    X0, Z0 = k % GX * SECTOR, k // GX * SECTOR
    S = box(X0, Z0, X0 + SECTOR, Z0 + SECTOR)
    h = np.round(LEJOS[k // GX * 12:k // GX * 12 + 13, k % GX * 12:k % GX * 12 + 13] * 8).astype(np.int16)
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
            hh = np.average(cols["fl"][i] * ALTO_PISO[cols["st"][i]], weights=cols["w"][i] * cols["d"][i]) + .5
            if (cols["st"][i] == ST["Warehouse"]).any():
                hh = max(hh, 6)
            y = float(np.median(cy[i]))
            look = int(np.bincount(np.where(cols["st"][i] == ST["Precaria"], 3, np.where(cols["st"][i] >= ST["Casona"], 1, cols["look"][i] & 3)), minlength=4).argmax())
            out += struct.pack("<HHhHBBBB", int(np.clip((c[0] - X0) * 64, 0, 65535)), int(np.clip((c[1] - Z0) * 64, 0, 65535)), int(round(y * 8)), int(round(math.atan2(-a[1], a[0]) / 2 / math.pi * 65536)) & 65535, int(np.clip(la * 2, 2, 255)), int(np.clip(lb * 2, 2, 255)), int(np.clip(hh * 4, 4, 255)), look | int(cols["seed"][i[0]] & 63) << 2)
    farm = FARM[k // GX * 12:k // GX * 12 + 12, k % GX * 12:k % GX * 12 + 12]
    return k, h.tobytes() + farm.tobytes() + bytes(out) + vias_lejanas(k, S), len(out) // 12


def vias_lejanas(k, S):
    """Avenidas y colectoras, a su cota: de lejos el suelo va por cuadros de 39 m y una avenida no lo llena, asi que desaparecia a 205 m del jugador. struct PVia."""
    X0, Z0, out = k % GX * SECTOR, k // GX * SECTOR, bytearray()
    for i in sorted(e_tree.query(S, predicate="intersects")):
        if K[i] > 3 or edges[i]["link"]:
            continue
        c = shapely.get_coordinates(shapely.segmentize(line[i].simplify(2.0), 78))
        s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c, axis=0).T))])
        y = altura_de(i, s) if i in VUELA else G(c[:, 0], c[:, 1])
        for a, b, ya, yb in zip(c, c[1:], y, y[1:]):
            m = (a + b) / 2
            if not (X0 <= m[0] < X0 + SECTOR and Z0 <= m[1] < Z0 + SECTOR):
                continue
            q = [int(np.clip(round((v - o) * 64), -8000, 32767)) for v, o in ((a[0], X0), (a[1], Z0), (b[0], X0), (b[1], Z0))]
            out += struct.pack("<4h2hBB", *q, int(round(float(ya) * 8)), int(round(float(yb) * 8)), int(min(255, round(hw[i] * 8))), 2 if dirt[i] else 1 if K[i] >= 3 else 0)
    return bytes(out)


def relieve_lejano():
    """Las alturas cada 39 m con las que se dibuja lo que esta a mas de 205 m. Tomar la del terreno en cada punto no vale: entre dos puntos va una recta, y donde el valle se
    hunde, al pie de los cerros y en las quebradas, la recta pasaba por encima de las calles y las casas: un cerro delante de la avenida. Aqui la malla queda por debajo de cada
    pista y de cada casa, bajando lo justo los vertices que hace falta; donde no hay ciudad, el cerro es el que era."""
    ny_, nx_ = GZ * 12 + 1, GX * 12 + 1
    gx, gz = np.meshgrid(np.arange(nx_) * 39.0, np.arange(ny_) * 39.0)
    F = G(gx, gz).astype(float)
    F0 = F.copy()
    pts = [shapely.get_coordinates(shapely.line_interpolate_point(line, np.minimum(t * 8.0, length))) for t in range(int(length.max() // 8) + 2)]
    m = np.concatenate([t * 8.0 <= length + 8 for t in range(len(pts))])
    lado = []                                      # el eje y las dos orillas de cada calle
    for o in (-1, 1):
        for t in range(0, len(pts), 2):
            s_ = np.minimum(t * 8.0, length)
            a, b = (shapely.get_coordinates(shapely.line_interpolate_point(line, np.clip(s_ + d, 0, length))) for d in (-.5, .5))
            d = (b - a) / np.maximum(np.hypot(*(b - a).T), 1e-6)[:, None]
            lado.append(((a + b) / 2 + np.column_stack([-d[:, 1], d[:, 0]]) * (hw * o)[:, None])[t * 8.0 <= length + 8])
    p = np.vstack([np.vstack(pts)[m]] + lado + [np.column_stack([cols["x"], cols["z"]])[~SOBRA]])
    p = p[(p[:, 0] > 0) & (p[:, 1] > 0) & (p[:, 0] < W - 1) & (p[:, 1] < D - 1)]
    y = G(p[:, 0], p[:, 1]) + .25                  # la consola la dibuja medio metro mas abajo
    u, v = p[:, 0] / 39, p[:, 1] / 39
    i, j = np.minimum(u.astype(int), nx_ - 2), np.minimum(v.astype(int), ny_ - 2)
    a, c = u - i, v - j
    alto = a + c <= 1
    # los tres vertices del triangulo en que cae cada punto, y su peso: los mismos dos triangulos que dibuja la consola
    idx = np.where(alto[:, None], np.column_stack([j * nx_ + i, j * nx_ + i + 1, (j + 1) * nx_ + i]), np.column_stack([(j + 1) * nx_ + i + 1, (j + 1) * nx_ + i, j * nx_ + i + 1]))
    w = np.where(alto[:, None], np.column_stack([1 - a - c, a, c]), np.column_stack([a + c - 1, 1 - a, 1 - c]))
    w2 = (w * w).sum(1)
    f = F.ravel()
    for vuelta in range(400):
        over = (f[idx] * w).sum(1) - y
        k = over > .02
        if not k.any():
            break
        baja = np.zeros(len(f))
        np.maximum.at(baja, idx[k].ravel(), ((over[k] / w2[k])[:, None] * w[k]).ravel())
        f -= baja * .9
    F = f.reshape(F.shape)
    q = F0 - F
    say("relieve lejano: por debajo de", len(p), "puntos de calle y casas en", vuelta, "vueltas; vertices bajados", int((q > .05).sum()), "de", q.size, "; mediana", round(float(np.median(q[q > .05])), 1), "m, el que mas", round(float(q.max()), 1))
    return F


def haz_pasarelas():
    """Pasarelas de peatones: el tablero, donde lo pone el dato; las escaleras, estimadas, hacia el lado en que haya sitio libre."""
    out, n, sin = collections.defaultdict(list), 0, 0
    for l, k_, lv, _ in pasarelas:
        if k_ == "steps" or l.length < 9 or l.length > 130:
            continue
        cruza = [i for i in e_tree.query(l, predicate="intersects") if i not in VUELA and K[i] <= 5]
        if not cruza and not (t_tree and len(t_tree.query(l, predicate="intersects"))) and not river.intersects(l):
            continue
        c = shapely.get_coordinates(l.simplify(.6))
        arriba = max([float(G(*q)) for q in c] + [float(G(*shapely.get_coordinates(l.interpolate(t, normalized=True))[0])) for t in np.linspace(0, 1, 9)]) + 5.5
        if C.get("tipo_via") is not None and l.intersects(axis):
            s_ = axis.project(shapely.intersection(l, axis).centroid)
            if any(q.get("tipo") and abs(s_ - q["s"]) < q["largo"] / 2 + 45 for q in stations):
                continue                             # es el puente de una estacion de superficie: lo trae su obra
            y_ = float(np.interp(s_, *C["rail"]))
            arriba = max(arriba, y_ + 6.5) if y_ < arriba + 1 else arriba
        tramos, bien = [], True
        for p, q in ((c[0], c[1]), (c[-1], c[-2])):
            d = (p - q) / max(1e-6, np.hypot(*(p - q)))
            baja = arriba - float(G(*p))
            for largo in (baja / .6, baja / .8):
                libre = None
                for v in ((d[1], -d[0]), (-d[1], d[0]), tuple(d)):
                    f = p + np.array(v) * largo
                    z = LineString([p, f]).buffer(1.0, cap_style="flat")
                    if not len(r_tree.query(z, predicate="intersects")) and not any(line[i].distance(z) < hw[i] for i in e_tree.query(z.buffer(8))):
                        libre = f
                        break
                if libre is not None:
                    break
            if libre is None:
                bien = False
                break
            n_ = max(1, math.ceil(largo / 10))
            for j in range(n_):
                a, b = p + (libre - p) * j / n_, p + (libre - p) * (j + 1) / n_
                ya, yb = arriba + (float(G(*libre)) - arriba) * j / n_, arriba + (float(G(*libre)) - arriba) * (j + 1) / n_
                tramos.append((a[0], a[1], b[0], b[1], ya, yb, 1.1, puentes.PASARELA, 0, 1))
        if not bien:
            sin += 1
            continue
        for a, b in zip(c, c[1:]):
            m = max(1, math.ceil(math.dist(a, b) / 14))
            for j in range(m):
                u, v = a + (b - a) * j / m, a + (b - a) * (j + 1) / m
                if math.dist(u, v) < .1:
                    continue
                fin = 2 if (a is c[0] or np.array_equal(a, c[0])) and j == 0 else 0
                tramos.append((u[0], u[1], v[0], v[1], arriba, arriba, 1.1, puentes.PASARELA, 1 if fin else 1 | 10 << 1 if np.array_equal(b, c[-1]) and j == m - 1 else 0, 0))
        for t in tramos:
            out[secof((t[0] + t[2]) / 2, (t[1] + t[3]) / 2)].append(t)
        n += 1
    say("pasarelas de peatones:", n, "; sin sitio para sus escaleras, sin construir:", sin)
    return out


def red_principal():
    """Las calles que se ven y se recorren aunque su hoja no este cargada: avenidas y colectoras, y lo que haga falta para que no quede ninguna zona suelta. Los
    cruces intermedios desaparecen, salvo los dos que hay a cada lado de la raya entre dos hojas: por ahi se pasa de la red fina a esta."""
    hoja_n = np.array([secof(*p) for p in nodes])
    hoja_n = hoja_n // GX // HOJA * HGX + hoja_n % GX // HOJA
    sel = K <= 3
    A = np.array([e["a"] for e in edges])
    Bn = np.array([e["b"] for e in edges])

    def grupos(m):
        par = list(range(N))

        def raiz(a):
            while par[a] != a:
                par[a] = par[par[a]]
                a = par[a]
            return a
        for i in np.nonzero(m)[0]:
            par[raiz(A[i])] = raiz(Bn[i])
        return np.array([raiz(a) for a in range(N)])
    # Ramales: desde la mayor pieza, el camino mas corto a cada pieza suelta y a cada hoja con calles sin ninguna principal
    g = grupos(sel)
    km = collections.Counter()
    for i in np.nonzero(sel)[0]:
        km[g[A[i]]] += length[i]
    mayor = km.most_common(1)[0][0]
    d, de = np.full(N, np.inf), np.full(N, -1)
    cola = []
    for n in range(N):
        if g[n] == mayor:
            d[n] = 0
            cola.append((0.0, n))
    while cola:
        u, n = heapq.heappop(cola)
        if u > d[n]:
            continue
        for i, end in arms[n]:
            o = Bn[i] if not end else A[i]
            if u + length[i] * (1 if K[i] <= 5 else 2) < d[o]:
                d[o], de[o] = u + length[i] * (1 if K[i] <= 5 else 2), i
                heapq.heappush(cola, (d[o], o))
    metas = []
    for c, l in km.items():
        if c != mayor and l > 150:
            metas.append(min((n for i in np.nonzero(sel)[0] if g[A[i]] == c for n in (A[i], Bn[i])), key=lambda n: d[n]))
    con = set(hoja_n[np.unique(np.concatenate([A[sel], Bn[sel]]))])
    por = collections.defaultdict(list)
    for n in range(N):
        if n not in MUERTO and np.isfinite(d[n]):
            por[hoja_n[n]].append(n)
    for h, l in por.items():
        if h not in con and len(l) > 12:
            metas.append(min(l, key=lambda n: abs(d[n] - np.median(d[l]))))
    ramal = 0
    for n in metas:
        while np.isfinite(d[n]) and de[n] >= 0 and not sel[de[n]]:
            i = de[n]
            sel[i] = True
            ramal += 1
            n = A[i] if Bn[i] == n else Bn[i]
    # Cruces que quedan
    toca = collections.defaultdict(list)
    for i in np.nonzero(sel)[0]:
        toca[A[i]].append(i), toca[Bn[i]].append(i)
    clave = lambda i: (edges[i]["name"], int(K[i] <= 2), int(K[i] == 3), int(edges[i]["one"] != 0))
    fijo = set()
    for n, l in toca.items():
        if len(l) != 2 or clave(l[0]) != clave(l[1]):
            fijo.add(n)
        elif edges[l[0]]["one"] and (Bn[l[0]] == n) == (Bn[l[1]] == n):
            fijo.add(n)
    for i in np.nonzero(sel)[0]:
        if hoja_n[A[i]] != hoja_n[Bn[i]]:
            fijo.update((A[i], Bn[i]))
    visto, cadenas = set(), []

    def sigue(n0, i):
        l, n = [], n0
        while True:
            visto.add(i)
            l.append((i, A[i] == n))
            n = Bn[i] if A[i] == n else A[i]
            if n in fijo:
                return n0, n, l
            i = next(q for q in toca[n] if q != i)
    for n in sorted(fijo):
        for i in toca[n]:
            if i not in visto:
                cadenas.append(sigue(n, i))
    for i in np.nonzero(sel)[0]:                   # vueltas cerradas sin ningun cruce
        if i not in visto:
            fijo.add(A[i])
            cadenas.append(sigue(A[i], i))
    orden = sorted(fijo)
    mi = {n: q for q, n in enumerate(orden)}
    say("red principal:", len(orden), "cruces,", len(cadenas), "tramos,", round(sum(length[i] for *_, l in cadenas for i, _ in l) / 1000), "km;", ramal, "calles menores para llegar a zonas sueltas")
    return orden, mi, cadenas, hoja_n


def main():
    global FARM, PASARELA, LEJOS
    solo = None
    if AP.solo:
        a = list(map(int, AP.solo.split(",")))
        solo = {j * GX + i for i in range(a[0], a[2]) for j in range(a[1], a[3])}
    PASARELA = haz_pasarelas()
    near, lejos, info, index_of = {}, {}, [], {}
    FARM = np.full((GZ * 12, GX * 12), G_WILD, np.uint8)
    small = np.full((GZ * 52, GX * 52), G_LIMIT, np.uint8)
    # ---- lo publicado, tal cual
    if COPIA:
        for k, (o, n, crc) in COPIA.items():
            assert zlib.crc32(BASE[o:o + n]) == crc
            q = bytearray(BASE[o:o + n])               # todo cuenta desde la esquina del sector, menos los tableros: esos llevan la posicion entera, y la esquina de la reja se ha movido
            od, nd = struct.unpack_from("<II", q, 8 * 18)
            if nd and BD:
                f_ = np.frombuffer(q, np.float32, nd * 8, od).reshape(nd, 8)
                f_[:, 0] += BD * SECTOR
                f_[:, 2] += BD * SECTOR
            near[k] = bytes(q)
            q = np.frombuffer(near[k], np.uint8, 208 * 104, struct.unpack_from("<I", near[k])[0]).reshape(208, 104)
            small[k // GX * 52:k // GX * 52 + 52, k % GX * 52:k % GX * 52 + 52] = np.stack([q & 15, q >> 4], axis=2).reshape(208, 208)[::4, ::4]
        po, pn = struct.unpack_from("<II", BASE, 64 + 8 * 1)
        for p, q in zip(pois, range(pn)):          # los locales de las paginas copiadas conservan su numero de casa
            s = struct.unpack_from("<i", BASE, po + 32 * q + 8)[0]
            if s >= 0 and p["i2"] >= 0:
                k = (s >> 12) // BX * GX + (s >> 12) % BX + BD
                if k in COPIA:
                    index_of[p["i2"]] = k * 4096 + (s & 4095)
    cruza = {secof(*nodes[n]) for n in range(len(nodes)) if n not in MUERTO and arms[n]}     # una calle de la raya puede acabar en un sector donde el distrito ya no llega
    todo = [k for k in range(GX * GZ) if k not in COPIA and (P.intersects(caja(k)) or k in cruza) and (solo is None or k in solo)]
    cost = np.bincount(cs, minlength=GX * GZ)
    todo.sort(key=lambda k: -cost[k])
    say("paginas: se copian", len(COPIA), "y se hacen", len(todo))
    with mp.Pool(4) as pool:
        for n, (k, blob, idx, st, c4) in enumerate(pool.imap_unordered(page_, todo, chunksize=1)):
            near[k] = blob
            info.append((k, st))
            index_of.update({i: k * 4096 + q for i, q in idx.items()})
            small[k // GX * 52:k // GX * 52 + 52, k % GX * 52:k % GX * 52 + 52] = c4
            if n % 200 == 0:
                say("paginas", n, "de", len(todo))
    for j in range(GZ * 12):                       # clase dominante cada 39 m (13/3 celdas de la muestra)
        q = small[j * 52 // 12:(j + 1) * 52 // 12]
        for i in range(GX * 12):
            FARM[j, i] = np.bincount(q[:, i * 52 // 12:(i + 1) * 52 // 12].ravel(), minlength=16).argmax()
    gxx, gzz = np.meshgrid((np.arange(GX * 12) + .5) * 39, (np.arange(GZ * 12) + .5) * 39)
    FARM[(FARM == G_BUILDING)] = G_YARD
    FARM[shapely.contains_xy(river, gxx, gzz)] = G_WATER
    LEJOS = relieve_lejano()
    with mp.Pool(4) as pool:
        lejos.update({k: (b, n) for k, b, n in pool.imap_unordered(far_page, range(GX * GZ), chunksize=16)})
    for key in info[0][1]:
        v = np.array([s[key] for _, s in info])
        say(f"  {key:8} suma {v.sum():9} mayor {v.max():7} mediana de los llenos {int(np.median(v[v > 0])) if (v > 0).any() else 0}")
    say("  masas lejanas", sum(n for _, n in lejos.values()), "mayor", max(n for _, n in lejos.values()))

    # ---- indice por hojas -------------------------------------------------------------------------------------------------------------------
    orden, mi, cadenas, hoja_n = red_principal()
    de_hoja = [[] for _ in range(HGX * HGZ)]
    for n in range(N):
        if n not in MUERTO:
            de_hoja[hoja_n[n]].append(n)
    num = np.zeros(N, int)
    for l in de_hoja:
        for q, n in enumerate(l):
            num[n] = q
    say("cruces en una hoja, como mucho:", max(map(len, de_hoja)))
    assert max(map(len, de_hoja)) < 4096
    tramos_h = [[] for _ in range(HGX * HGZ)]
    for i, e in enumerate(edges):
        for h in {hoja_n[e["a"]], hoja_n[e["b"]]}:
            tramos_h[h].append(i)
    curva = curvas()
    DIST_ID = {d[0]: q + 1 for q, d in enumerate(DISTRITOS)}
    dist = np.zeros((CZ, CX), np.uint8)
    limites = {}
    for v in V:
        for n_, g in v["distritos"].items():
            dist[shapely.contains_xy(g, cxx, czz)] = DIST_ID[n_]
            limites[n_] = g
    # Barrios: cada uno, en el centro de sus trozos
    cuenta = np.bincount(hood.ravel(), minlength=len(HOODS) + 1)
    hx, hz_ = np.bincount(hood.ravel(), cxx.ravel(), len(HOODS) + 1) / np.maximum(cuenta, 1), np.bincount(hood.ravel(), czz.ravel(), len(HOODS) + 1) / np.maximum(cuenta, 1)
    ORDEN = {"super": 0, "mercado": 1, "salud": 2, "institucion": 3, "colegio": 4, "templo": 5}
    lug_h, nl = collections.defaultdict(list), collections.Counter()
    hoja_de = lambda x, z: int(min(HGZ - 1, max(0, z // LADO))) * HGX + int(min(HGX - 1, max(0, x // LADO)))
    for p, i in LUG:
        if p["clase"] not in ORDEN or (i < 0 and "poly" not in p) or p["conf"] < (.75 if p["clase"] in ("salud", "colegio", "templo") else .6):
            continue
        nl[p["clase"]] += 1
        lug_h[hoja_de(p["x"], p["z"])].append((p["x"], p["z"], p["rot"], lugares.CL[p["clase"]]))
    say("lugares en el mapa", dict(nl))
    CP = {"park": 1, "cemetery": 1, "pitch": 2, "plaza": 3, "school": 4, "farm": 7}
    pol_h = collections.defaultdict(list)
    for k, g, n in terrenos:
        if k in CP and not (k == "park" and g.area > 400000):
            for q in pieces(g, 180):
                c = q.centroid
                pol_h[hoja_de(c.x, c.y)].append((CP[k], q, 1.0))
    for g in patio_:
        for q in pieces(g):
            pol_h[hoja_de(q.centroid.x, q.centroid.y)].append((6, q, 1.0))
    rio_ = river.intersection(P.buffer(200))
    plano48 = distrito(small, 48)
    HOJAS = {}
    for h in range(HGX * HGZ):
        hi, hj = h % HGX, h // HGX
        ox, oz = (hi + .5) * LADO, (hj + .5) * LADO
        T_, strs = {}, bytearray(b"\0")

        def txt(t):
            if t == "":
                return 0
            if t not in T_:
                T_[t] = len(strs)
                strs.extend(t.encode() + b"\0")
            return T_[t]
        R16 = lambda v, o: int(np.clip(round((v - o) * 16), -32767, 32767))
        reales = de_hoja[h]
        ghost, gi = bytearray(), {}
        nb = bytearray(b"".join(struct.pack("<hh", R16(nodes[n][0], ox), R16(nodes[n][1], oz)) for n in reales))

        def nodo(n):
            if hoja_n[n] == h:
                return int(num[n])
            if n not in gi:                         # al otro lado de la raya: se apunta que hoja y que numero tiene alli
                o = int(hoja_n[n])
                cod = (o // HGX - hj + 1) * 3 + o % HGX - hi + 1
                assert 0 <= cod < 9 and abs(o % HGX - hi) <= 1
                gi[n] = len(reales) + len(gi)
                ghost.extend(struct.pack("<H", cod << 12 | int(num[n])))
                nb.extend(struct.pack("<hh", R16(nodes[n][0], ox), R16(nodes[n][1], oz)))
            return gi[n]
        es = tramos_h[h]
        noms = sorted({street_i[edges[i]["name"]] for i in es})
        if not noms or noms[0] != 0:
            noms = [0] + noms
        nom_i = {g: q for q, g in enumerate(noms)}
        eb, cb, inc = bytearray(), bytearray(), [[] for _ in reales]
        for q, i in enumerate(es):
            e = edges[i]
            a, b = nodo(e["a"]), nodo(e["b"])
            eb += struct.pack("<HHHHBB", a, b, int(min(65535, round(length[i] * 8))), nom_i[street_i[e["name"]]], int(e["one"] != 0) | int(K[i] <= 2) << 1 | int(K[i] == 3) << 2 | min(31, int(round(hw[i] * 2))) << 3, int(round(vel[i] * 8)))
            if i in curva:
                cb += struct.pack("<Hbbbb", q, *curva[i])
            for o in {a, b}:
                if o < len(reales):
                    inc[o].append(q)
        assert len(es) < 65536 and len(reales) + len(gi) < 65536
        first = np.concatenate([[0], np.cumsum([len(l) for l in inc])]).astype(np.uint16)
        adj = np.array([q for l in inc for q in l], np.uint16)
        mm = b"".join(struct.pack("<HH", int(num[n]), mi[n]) for n in reales if n in mi)
        sec = bytearray(24 * HOJA * HOJA)          # se rellena al colocar las paginas
        sl = np.s_[hj * 16:hj * 16 + 16, hi * 16:hi * 16 + 16]
        zb = np.zeros((16, 16), np.uint8)
        q = zone[sl]
        zb[:q.shape[0], :q.shape[1]] = q
        db = np.zeros((16, 16), np.uint8)
        q = dist[sl]
        db[:q.shape[0], :q.shape[1]] = q
        hl = np.zeros((16, 16), int)
        q = hood[sl]
        hl[:q.shape[0], :q.shape[1]] = q
        lista = [0] + sorted(set(hl.ravel().tolist()) - {0})
        bi = {b: q for q, b in enumerate(lista)}
        bar = np.array(lista, np.uint16).tobytes()
        hb = np.vectorize(bi.get, otypes=[np.uint8])(hl)
        lb = b"".join(struct.pack("<hhHBB", R16(x, ox), R16(z, oz), txt(t), k, 0) for x, z, t, k in lug_h.get(h, []))
        polis, puntos = bytearray(), bytearray()
        lista_p = pol_h.get(h, []) + [(5, q, 2.0) for q in pieces(rio_.intersection(box(hi * LADO, hj * LADO, (hi + 1) * LADO, (hj + 1) * LADO)), 200)]
        for k, q, tol in lista_p:
            c = shapely.get_coordinates(q.exterior.simplify(tol))[:-1]
            if len(c) < 3 or len(c) > 1200:
                continue
            c = np.clip(np.round((c - (ox, oz)) * 16), -32767, 32767).astype(np.int16)
            polis += struct.pack("<IHH", len(puntos) // 4, len(c), k)
            puntos += c.tobytes()
        stb = b"".join(struct.pack("<HH", g, txt(streets[g])) for g in noms)
        # Los rotulos del suelo ocupan sus 39 x 39 puntos de 48 m, dos por byte
        mp_ = np.zeros((39, 40), np.uint8)
        q = plano48[hj * 39:hj * 39 + 39, hi * 39:hi * 39 + 40]
        mp_[:q.shape[0], :q.shape[1]] = q
        mb = (mp_[:, 0::2] | mp_[:, 1::2] << 4).astype(np.uint8).tobytes()
        strs += b"\0" * (-len(strs) % 4)
        assert len(strs) < 65536
        partes = [(bytes(sec), 24), (zb.tobytes(), 1), (hb.tobytes(), 1), (db.tobytes(), 1), (mb, 1), (bytes(nb), 4), (bytes(ghost), 2), (first.tobytes(), 2), (adj.tobytes(), 2), (bytes(eb), 10), (bytes(cb), 6), (mm, 4), (lb, 8), (bytes(polis), 8), (bytes(puntos), 4), (stb, 4), (bar, 2), (bytes(strs), 1)]
        blob, tab = bytearray(8 * len(partes)), b""
        for q, u in partes:
            blob += b"\0" * (-len(blob) % 8)
            assert len(q) % u == 0
            tab += struct.pack("<II", len(blob), len(q) // u)
            blob += q
        blob[:len(tab)] = tab
        blob += b"\0" * (-len(blob) % 16)
        HOJAS[h] = (blob, struct.unpack_from("<I", tab)[0], len(reales), len(es))
    tam = np.array([len(b) for b, *_ in HOJAS.values()])
    say(f"hojas: {len(HOJAS)}; {tam.sum() / 1024:.0f} KB en total, mayor {tam.max() / 1024:.0f} KB, mediana de las que tienen calles {np.median([len(b) for b, _, n, _ in HOJAS.values() if n > 20]) / 1024:.0f} KB")

    # ---- raiz -------------------------------------------------------------------------------------------------------------------------------
    ofs = lambda t: texts.add(t)
    KINDS = locales.KINDS
    poib = b"".join(struct.pack("<IIii4f", ofs(p["name"]), ofs(p["kind"]), index_of.get(p["i2"], -1), KINDS.index(p["kind"]), *p["door"], p["yaw"]) for p in pois)
    missing = [p["name"] for p in pois if p["i2"] not in index_of and p["kind"] != "penal"]
    if missing:
        say("SIN EDIFICIO:", missing)
        assert solo is not None
    boca = {}                                      # el sitio de una estacion es su entrada en la calle
    for p in C.get("obra") or []:
        if p[1] == 13:                             # estaciones.ENTRADA
            q = stations[p[0]]
            n_ = (-q["ux"], -q["uz"])
            a, b = q["x"] + p[3] * n_[0] - p[5] * n_[1], q["z"] + p[3] * n_[1] + p[5] * n_[0]
            i = min(e_tree.query(Point(a, b).buffer(30)), key=lambda i: line[i].distance(Point(a, b)) - hw[i], default=None)
            if i is not None:                        # a 1,6 m de la pista: en el mismo borde, quien llega corta el carril
                c = line[i].interpolate(line[i].project(Point(a, b)))
                d = math.hypot(a - c.x, b - c.y)
                if .1 < d < hw[i] + 1.6:
                    a, b = c.x + (a - c.x) / d * (hw[i] + 1.6), c.y + (b - c.y) / d * (hw[i] + 1.6)
            boca.setdefault("Estación " + q["name"], (a, b))
    visto = set()
    for q, (n, a, b) in enumerate(places):
        if n in boca:
            places[q] = (n, float(boca[n][0]), float(boca[n][1]))
    # Lo nuevo que queda tras un muro o una reja: el destino, en la vereda de la calle mas cercana, que es donde deja el GPS
    i_ = np.nonzero(cols["st"] == ST["Muro"])[0]
    r_ = np.column_stack([cols["fz"][i_], -cols["fx"][i_]]) * cols["w"][i_, None] / 2
    o_ = np.column_stack([cols["x"][i_], cols["z"][i_]])
    muros_ = shapely.STRtree(shapely.linestrings(np.stack([o_ - r_, o_ + r_], 1)))
    nt_ = [n for n in range(len(nodes)) if n not in MUERTO and arms[n]]
    nt_, na_ = np.array(nt_), shapely.STRtree(shapely.points(np.array(nodes)[nt_]))
    movidos = []
    for q in range(len(places) - len(NUEVO["places"]), len(places)):
        n, a, b = places[q]
        if n in boca or not len(muros_.query(LineString([nodes[nt_[int(na_.nearest(Point(a, b)))]], (a, b)]), predicate="crosses")):
            continue
        i = int(e_tree.query_nearest(Point(a, b))[0])
        c = line[i].interpolate(line[i].project(Point(a, b)))
        d = max(math.hypot(a - c.x, b - c.y), .1)
        places[q] = (n, c.x + (a - c.x) / d * (hw[i] + 1.2), c.y + (b - c.y) / d * (hw[i] + 1.2))
        movidos.append(n)
    say("destinos llevados a la vereda:", len(movidos), movidos[:9])
    sitios = [q for q in places if not (q[0] in boca and (q[0] in visto or visto.add(q[0])))]
    plb = b"".join(struct.pack("<Ifff", ofs(n), a, float(G(a, b)), b) for n, a, b in sitios)
    railb = b"".join(struct.pack("<ffff", *axis.interpolate(s).coords[0], y, s) for s, y in zip(*C["rail"]))
    stb = b"".join(struct.pack("<I12fBBH", ofs("Estación " + q["name"]), q["x"], q["y"], q["z"], q["s"], q["largo"], q["anden"], q["landen"], q["der"][0], q["der"][1], q["izq"][0], q["izq"][1], q.get("corre", 0.0), q.get("estilo", 0), q.get("tipo", 0), 0) for q in stations)
    # La obra de cada estacion, en 1/256 m desde su centro y desde el carril; y los dos puentes en voladizo: metro del eje de sus cuatro apoyos y canto en los pilares, en el centro y en las puntas
    Q8 = lambda v: int(np.clip(round(v * 256), -32767, 32767))
    # Cada obra va aparte, fuera de la raiz: la consola solo tiene las tres que le quedan mas cerca (WObra)
    corre_ = {q["n"]: q.get("corre", 0.0) for q in stations}
    OBRAS = [b"".join(struct.pack("<6h4B", *(Q8(v) for v in (p[3] - corre_[n], p[4] - corre_[n], *p[5:9])), p[0], p[1], p[2], 0) for p in C.get("obra") or [] if p[0] == n) for n in range(len(stations))]
    radio_ = [max((math.hypot(max(abs(p[3]), abs(p[4])), max(abs(p[5]), abs(p[6]))) for p in C["obra"] if p[0] == n), default=0) for n in range(len(stations))]
    boca_ = [[(p[3], p[5]) for p in C["obra"] if p[0] == n and p[1] == 13][:4] for n in range(len(stations))]
    say("obra de las estaciones: piezas", [len(b) // 16 for b in OBRAS], "radios", [round(r) for r in radio_])
    pieb = b"\0" * 52 * len(stations)                # se rellena al colocarlas
    mayb = b"".join(struct.pack("<I7f", ofs(m["nombre"]), *m["s"], *m["canto"]) for m in C.get("mayores") or [])
    # Vias en las que descansan trenes: las seis del patio de Bayovar y las mas largas del de Villa El Salvador, estas con la mitad de puntos
    sur_ = sorted((q for q in C["patio"][6:] if q[1][-1] > 190 and axis.distance(Point(q[0][len(q[0]) // 2][:2])) > 24), key=lambda q: -q[1][-1])[:4]
    viab = b"".join(struct.pack("<ffff", p[0], p[1], p[2], s) for pts, sv, _ in list(C["patio"][:6]) + [(q[0][::2], q[1][::2] - q[1][0], 0) for q in sur_] for p, s in zip(pts, sv))
    disb, polis, puntos = b"", b"", b""
    for q, d in enumerate(DISTRITOS):
        g = limites.get(d[0])
        c = g.representative_point() if g is not None else None
        disb += struct.pack("<IHHHBB", ofs(d[1]), int(c.x / UNIDAD) if c else 0, int(c.y / UNIDAD) if c else 0, int(round(g.area / 1e4)) if c else 0, d[4], int(c is not None))
        for t in pieces(g) if g is not None else []:
            z = np.clip(np.round(shapely.get_coordinates(t.exterior.simplify(8.0))[:-1] / UNIDAD), 0, 65535).astype(np.uint16)
            polis += struct.pack("<IHH", len(puntos) // 4, len(z), q + 1)
            puntos += z.tobytes()
    for t in pieces(shapely.union_all(pieces(river.intersection(P.buffer(200)), 3000)).buffer(6).simplify(14), 9000):   # el Rimac, visto de lejos
        z = np.clip(np.round(shapely.get_coordinates(t.exterior)[:-1] / UNIDAD), 0, 65535).astype(np.uint16)
        polis += struct.pack("<IHH", len(puntos) // 4, len(z), 255)
        puntos += z.tobytes()
    barb = struct.pack("<IHHHBB", 0, 0, 0, 0, 0, 0) + b"".join(struct.pack("<IHHHBB", ofs(n), int(hx[b + 1] / UNIDAD), int(hz_[b + 1] / UNIDAD), int(min(65535, cuenta[b + 1])), int(dist[min(CZ - 1, int(hz_[b + 1] / SUB)), min(CX - 1, int(hx[b + 1] / SUB))]), 0) for b, (n, *_) in enumerate(HOODS))
    m96 = distrito(small, 96)
    m96 = m96[:m96.shape[0] & ~1, :m96.shape[1] & ~1]
    # Por filas y en tandas: tres bits de color y cinco de largo. Casi todo el recuadro es mar y desierto
    tandas, filas_ = bytearray(), [0]
    for f_ in m96:
        k_ = np.concatenate([[0], np.nonzero(np.diff(f_))[0] + 1, [len(f_)]])
        for a, b in zip(k_, k_[1:]):
            for q in range(a, b, 32):
                tandas.append(int(f_[a]) << 5 | min(32, b - q) - 1)
        filas_.append(len(tandas))
    mapa = struct.pack("<HH", m96.shape[1], m96.shape[0]) + np.array(filas_, np.uint16).tobytes() + bytes(tandas)
    assert len(tandas) < 65536 and m96.max() < 8
    mnb = b"".join(struct.pack("<HHHH", int(round(nodes[n][0] / UNIDAD)), int(round(nodes[n][1] / UNIDAD)), int(hoja_n[n]), int(num[n])) for n in orden)
    meb, mpb, madj = bytearray(), bytearray(), [[] for _ in orden]
    for q, (a, b, l) in enumerate(cadenas):
        if edges[l[0][0]]["one"] and not l[0][1]:   # de sentido unico: siempre de a hacia b
            a, b, l = b, a, [(i, not s) for i, s in l[::-1]]
        c = np.vstack([shapely.get_coordinates(line[i])[::1 if s else -1] for i, s in l])
        c = shapely.get_coordinates(LineString(c).simplify(2.5))[1:-1]
        c = c[:: max(1, math.ceil(len(c) / 200))]
        # de dos en dos metros desde el punto anterior, y el primero desde el cruce `a`; donde el paso no cabe en un byte, puntos de mas en la misma recta (WMPaso)
        ant, sal = np.zeros(2, int), []
        for t in np.round((c - np.round(np.array(nodes[a]) / UNIDAD) * UNIDAD) / 2).astype(int):
            d = t - ant
            n_ = max(1, math.ceil(np.abs(d).max() / 127))
            f_ = [ant + np.round(d * k / n_).astype(int) for k in range(n_ + 1)]
            sal += [v - u for u, v in zip(f_, f_[1:])]
            ant = t
        c = np.array(sal, np.int8).reshape(-1, 2)
        assert len(c) < 256
        coste = sum(length[i] * 10 / max(4.0, float(vel[i])) + 12 for i, _ in l)
        e = edges[l[0][0]]
        i = l[0][0]
        largo_ = sum(length[i] for i, _ in l)
        media = largo_ * 10 / max(1, coste - 12 * len(l))   # m/s: con ella y el numero de cruces sale el coste (WMEdge::coste)
        meb += struct.pack("<5H4B", mi[a], mi[b], int(min(65535, round(largo_))), ofs(e["name"]), len(mpb) // 2, int(e["one"] != 0) | int(K[i] <= 2) << 1 | int(K[i] == 3) << 2 | min(31, int(round(hw[i] * 2))) << 3, len(c), min(255, len(l)), int(np.clip(round(media * 8), 1, 255)))
        mpb += c.tobytes()
        madj[mi[a]].append(q)
        if b != a:
            madj[mi[b]].append(q)
    assert len(orden) < 65535 and len(cadenas) < 65535
    mfirst = np.concatenate([[0], np.cumsum([len(l) for l in madj])]).astype(np.uint16).tobytes()
    madjb = np.array([q for l in madj for q in l], np.uint16).tobytes()
    HEAD = 64
    secs = [(b"\0" * 12 * HGX * HGZ, 12), (poib, 32), (plb, 16), (None, 1), (mapa, 1), (railb, 16), (stb, 56), (viab, 16), (disb, 12), (polis, 8), (puntos, 4), (mnb, 8), (bytes(meb), 14), (bytes(mpb), 2), (mfirst, 2), (madjb, 2), (barb, 12), (pieb, 52), (mayb, 32)]
    secs[3] = (texts.bytes(), 1)
    out, table = bytearray(HEAD + 8 * len(secs)), b""
    for p, u in secs:
        out += b"\0" * (-len(out) % 8)
        assert len(p) % u == 0, (u, len(p))
        table += struct.pack("<II", len(out), len(p) // u)
        out += p
    raiz = len(out) + (-len(out) % 4096)
    for n_, (p, u) in zip("HOJA POI PLACE STR MAP RAIL STATION VIA DISTRITO POLI PUNTO MNODE MEDGE MPT MFIRST MADJ BARRIO PIEZA MAYOR".split(), secs):
        say(f"  raiz {n_:9} {len(p):8} bytes")
    out += b"\0" * (raiz - len(out))
    out[HEAD:HEAD + len(table)] = table
    # Las paginas de una hoja, seguidas y por orden de cercania entre si: al andar se lee casi sin saltos
    o0, tab = struct.unpack("<I", table[:4])[0], b""
    for h in range(HGX * HGZ):
        for q in range(HOJA * HOJA):
            i, j = h % HGX * HOJA + q % HOJA, h // HGX * HOJA + q // HOJA
            if i >= GX or j >= GZ:
                continue
            k = j * GX + i
            a, rec = near.get(k), [0, 0, 0]
            if a:
                rec = [len(out), len(a), zlib.crc32(a)]
                out += a + b"\0" * (-len(a) % 512)
            f = lejos[k][0]
            rec += [len(out), len(f) | lejos[k][1] << 16, zlib.crc32(f) & 0xFFFF | (BASEY[k] & 0xFFFF) << 16]
            out += f + b"\0" * (-len(f) % 512)
            struct.pack_into("<6I", HOJAS[h][0], HOJAS[h][1] + 24 * q, *rec)
        b = bytes(HOJAS[h][0])
        tab += struct.pack("<III", len(out), len(b), zlib.crc32(b))
        out += b + b"\0" * (-len(b) % 512)
    out[o0:o0 + len(tab)] = tab
    o1 = struct.unpack_from("<I", table, 8 * 17)[0]
    for n, b in enumerate(OBRAS):
        e_ = (boca_[n] + [boca_[n][0]] * 4)[:4] if boca_[n] else [(0, 0)] * 4
        struct.pack_into("<3If8fHH", out, o1 + 52 * n, len(out), len(b), zlib.crc32(b), radio_[n], *(v for q in e_ for v in q), len(boca_[n]), 0)
        out += b + b"\0" * (-len(b) % 512)
    most = max(map(len, near.values()))
    out[:HEAD] = struct.pack("<16I", 0x314D494C, 5, raiz, 0, len(out), most, len(secs), max(len(f) for f, _ in lejos.values()), int(tam.max()), E0, N0, GX, GZ, max(n for *_, n, _ in HOJAS.values()), len(streets), max(map(len, OBRAS)))
    out[12:16] = struct.pack("<I", zlib.crc32(out[:raiz]))
    open(AP.salida, "wb").write(out)
    (pathlib.Path(AP.salida).parent / "rotulos.txt").write_text("\n".join(p["rotulo"] or " " for p in V[0]["pois"]) + "\n", encoding="utf8")
    say(f"{len(out) / 1e6:.1f} MB; raiz {raiz / 1024:.0f} KB, pagina mayor {most / 1024:.0f} KB, lejana mayor {max(len(f) for f, _ in lejos.values())} bytes; {len(near)} sectores")
    if AP.mapa:
        PAL = np.array([[150, 128, 100], [120, 104, 88], [70, 70, 76], [120, 120, 126], [176, 172, 164], [190, 180, 160], [96, 140, 74], [170, 156, 134], [160, 158, 152], [70, 110, 140], [196, 120, 90], [150, 124, 92], [180, 164, 132], [120, 150, 80], [60, 56, 52], [90, 130, 100]], np.uint8)
        Image.fromarray(PAL[small]).save(AP.mapa)


def curvas():
    """Los dos codos de cada tramo que se aparta mas de un metro de la recta, contados desde sus tercios, en 0,75 m."""
    out = {}

    def lejano(p, q, m):                             # el vertice que mas se aparta de la recta p-q
        d = (q - p) / max(np.hypot(*(q - p)), 1e-6)
        t = np.clip((m - p) @ d, 0, np.hypot(*(q - p)))
        return np.hypot(*(m - p - t[:, None] * d).T)
    for i, l in enumerate(line):
        a, b = nodes[edges[i]["a"]], nodes[edges[i]["b"]]
        c = shapely.get_coordinates(l)
        if len(c) < 3:
            continue
        z = lejano(a, b, c)
        if z.max() < 1.0:
            continue
        k = int(z.argmax())                          # los dos codos que mejor resumen la curva
        z1, z2 = lejano(a, c[k], c[:k + 1]), lejano(c[k], b, c[k:])
        j = int(z1.argmax()) if z1.max() > z2.max() else k + int(z2.argmax())
        q = [c[min(j, k)], c[max(j, k)]]
        out[i] = [int(np.clip(round(v / .75), -127, 127)) for w, t in zip(q, (1 / 3, 2 / 3)) for v in w - (a + (b - a) * t)]
    return out


def distrito(small, F):
    """Fondo del mapa a F metros por punto: relieve y mancha urbana. Las calles, el tren y los contornos los traza la consola con la red de verdad."""
    WM, HM = -(-W // F), -(-D // F)
    gx, gz = np.meshgrid((np.arange(WM) + .5) * F, (np.arange(HM) + .5) * F)
    ins = shapely.contains_xy(P, gx, gz)
    ciudad, campo = np.zeros((HM, WM)), np.zeros((HM, WM))   # lo que mas hay en cada cuadro, no lo que cae en su centro
    for a in range(5):
        for b in range(5):
            x_, z_ = np.clip(((gx + (a - 2) * F / 5) / 9).astype(int), 0, small.shape[1] - 1), np.clip(((gz + (b - 2) * F / 5) / 9).astype(int), 0, small.shape[0] - 1)
            c = small[z_, x_]
            ciudad += np.isin(c, (G_BUILDING, G_YARD, G_SIDEWALK, G_CONCRETE, G_ROAD, G_CROSS, G_PLAZA, G_PARK, G_PITCH))
            campo += np.isin(c, (G_WILD, G_ROCK, G_SAND, G_RURAL, G_LIMIT, G_FOREST)) * 1.2
    sh = G(gx - 48, gz - 48) - G(gx + 48, gz + 48)
    m = np.where(sh > 13, 3, np.where(sh < -13, 1, 2))
    m[ciudad > campo] = 4
    m[~ins] = 0
    return m.astype(np.uint8)


if __name__ == "__main__":
    main()
