#!/usr/bin/env python3
"""Primera parte del mapa: de los datos abiertos a una base limpia.   TERRITORIO=este base.py CARPETA_GEO base.pkl [ciudad_vecina.pkl ...]

  limite del distrito, relieve, red vial con cruces, anchos medidos entre fachadas, casas con su rectangulo, usos del suelo y lugares.

Las calles que salen hacia un territorio ya construido se cosen a el: el cabo nace en el mismo cruce en que murio alli, y el vecino no se toca.

Todo lo que no viene en los datos se marca como estimado (ver docs/25)."""
import collections
import json
import math
import pathlib
import pickle
import sys
import time

import numpy as np
import pyarrow.parquet as pq
import shapely
import shapely.ops
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import cKDTree
from shapely import LineString, STRtree

import correr
import linea1
from territorios import CLAVE, T as TERR
from comun import D, E0, GX, GZ, HC, N0, NHX, NHZ, SECTOR, W, Relief, smooth, xz

SRC = pathlib.Path(sys.argv[1])
rng = np.random.default_rng(20261231)
T0 = time.time()
say = lambda *a: print(f"[{time.time() - T0:5.1f}]", *a, flush=True)
to_xz = lambda g: shapely.transform(g, xz)


def table(n, cols):
    t = pq.read_table(SRC / f"{n}.parquet", columns=["geometry"] + cols)
    g = to_xz(shapely.from_wkb(t["geometry"].to_numpy(zero_copy_only=False)))
    return g, {c: t[c].to_pylist() for c in cols}


name = lambda n: n["primary"].strip() if n and n.get("primary") else ""

# ---- 1. Limite ----------------------------------------------------------------------------------------------
g, c = table("division_area", ["names", "subtype", "sources"])
DIST = {name(n): (g[i], c["sources"][i][0]) for i, n in enumerate(c["names"]) if name(n) in TERR["distritos"] and c["subtype"][i] == "locality"}
assert len(DIST) == len(TERR["distritos"]), set(TERR["distritos"]) - set(DIST)
P = next(iter(DIST.values()))[0] if len(DIST) == 1 else shapely.union_all([q for q, _ in DIST.values()])
assert P.geom_type == "Polygon", "el territorio tiene que ser de una pieza"
limit_src = next(iter(DIST.values()))[1]
VEC = [correr.carga(a) for a in sys.argv[3:]]       # territorios ya construidos con los que linda, llevados a esta esquina
shapely.prepare(P)
# Hasta donde se construyen sus calles. Muchas avenidas son la propia raya entre dos distritos: desde la etapa 2, lo nuevo se queda con todo lo que el vecino no hizo y
# con los 10 m de fuera, asi que una calle que va por el limite sale entera y el corte con el vecino cae en el mismo punto en que el la dejo
if CLAVE in ("sjl", "este"):
    inside, P_CALLES = P.buffer(-1), P
else:
    P_CALLES = P.buffer(10)
    inside = P_CALLES
    for V in VEC:
        inside = shapely.difference(inside, V["B"]["P"].buffer(-1))
    inside = shapely.union_all([q for q in getattr(inside, "geoms", [inside]) if q.geom_type == "Polygon" and q.intersects(P)])
shapely.prepare(inside)
say("limite", round(P.area / 1e6, 2), "km2", [round(v) for v in P.bounds], {n: round(q.area / 1e6, 2) for n, (q, _) in DIST.items()})
assert P.bounds[0] > 200 and P.bounds[1] > 200 and P.bounds[2] < W - 200 and P.bounds[3] < D - 200

# ---- 2. Relieve: Copernicus GLO-30 (modelo de superficie), suavizado para quitar tejados ----------------------------------------
from pyproj import Transformer
inv = Transformer.from_crs(32718, 4326, always_xy=True)
gx, gz = np.meshgrid(np.arange(NHX) * HC, np.arange(NHZ) * HC)
lon, lat = inv.transform(E0 + gx.ravel(), N0 - gz.ravel())
tiles = {(s, w): np.array(Image.open(SRC / f"Copernicus_DSM_COG_10_S{s}_00_{w}_00_DEM.tif"), float) for s in ("12", "13") for w in ("W077", "W078")}
big = np.block([[tiles["12", "W078"], tiles["12", "W077"]], [tiles["13", "W078"], tiles["13", "W077"]]])      # -78..-76 x -11..-13
r0, c0 = int((-11 - lat.max()) * 3600) - 8, int((lon.min() + 78) * 3600) - 8
crop = big[r0:int((-11 - lat.min()) * 3600) + 9, c0:int((lon.max() + 78) * 3600) + 9]
H = map_coordinates(crop, [((-11 - lat) * 3600 - .5) - r0, ((lon + 78) * 3600 - .5) - c0], order=3, mode="nearest").reshape(NHZ, NHX)
slope = np.hypot(*np.gradient(gaussian_filter(H, 6), HC))
soft, hard = gaussian_filter(H, 5), gaussian_filter(H, 1.6)
k = smooth(.10, .34, slope)                       # en llano se quitan los tejados; en el cerro se respeta la forma
H = soft * (1 - k) + hard * k
YMIN = float(np.floor(H[shapely.contains_xy(P, gx, gz)].min()))
say("relieve", H.shape, "dentro:", round(YMIN), "a", round(H[shapely.contains_xy(P, gx, gz)].max()), "m")

# ---- 3. Calles -------------------------------------------------------------------------------------------------
g, c = table("segment", ["id", "subtype", "class", "subclass", "names", "connectors", "road_surface", "access_restrictions", "level_rules", "road_flags", "sources"])
DRIVE = {"motorway": 0, "trunk": 0, "primary": 1, "secondary": 2, "tertiary": 3, "residential": 4, "unclassified": 4, "living_street": 4, "service": 5, "unknown": 4, "track": 6}
FOOT = {"steps", "footway", "path", "pedestrian"}
hit = shapely.intersects(P_CALLES, g)
drive, foot, rail, stats = [], [], [], collections.Counter()
puentes, tren = [], []                            # trozos elevados (linea, clase, nivel, a pie); vias de ferrocarril a ras de suelo


def one_way(rules):
    f = b = False
    for r in rules or []:
        w = r.get("when") or {}
        if r["access_type"] == "denied" and not w.get("mode") and not w.get("vehicle") and not w.get("during") and not r.get("between"):
            f |= w.get("heading") == "forward"
            b |= w.get("heading") == "backward"
    return 1 if b and not f else -1 if f and not b else 0


for i in np.nonzero(hit)[0]:
    k, st = c["class"][i], c["subtype"][i]
    nm, l = name(c["names"][i]), g[i]
    if l.length < 1:
        continue
    lv = max([r["value"] for r in c["level_rules"][i] or []] or [0])
    if st == "rail" and k == "standard_gauge":
        tren.append(l)
    if st == "road":
        for q in c["level_rules"][i] or []:
            if q["value"] > 0 and (k in DRIVE or k in FOOT):
                a_, b_ = q.get("between") or (0, 1)
                puentes.append((shapely.ops.substring(l, a_, b_, normalized=True), k, q["value"], k in FOOT))
    if st == "rail":
        rail.append((l, nm, lv, c["sources"][i][0]["record_id"] or ""))
        continue
    stats[k] += l.length
    paved = (c["road_surface"][i] or [{}])[0].get("value")
    if k in DRIVE and not (k == "service" and c["subclass"][i] in ("parking_aisle", "driveway")):
        drive.append(dict(l=l, k=DRIVE[k], cls=k, name=nm, one=one_way(c["access_restrictions"][i]), con=[(q["connector_id"], q["at"]) for q in c["connectors"][i] or []], lv=lv, paved=paved, link=c["subclass"][i] == "link", src=c["sources"][i][0]["record_id"], date=c["sources"][i][0]["update_time"]))
    elif k in FOOT and c["subclass"][i] not in ("sidewalk", "crosswalk"):
        foot.append((l, k, nm, lv))
say("vias en datos", len(drive), "de coche,", len(foot), "a pie,", len(rail), "de tren")

# Cruces: los conectores que comparten dos vias, los extremos y donde la via sale del distrito
used = collections.Counter(q for s in drive for q, _ in {(a, 0) for a, _ in s["con"]})
nodes, node_of = [], {}
# Costura: los cabos de las calles que el vecino corto en la frontera
cabos = []
cosidos_ya = {tuple(q) for V in VEC for q in (V.get("costura") or {}).values()} | {(v, n) for v, V in enumerate(VEC) for n in (V.get("costura") or {})}   # donde se juntan tres territorios
for v, V in enumerate(VEC):
    for n, a in enumerate(V["arms"]):
        if len(a) == 1 and (v, n) not in cosidos_ya and P.distance(shapely.Point(V["nodes"][n])) < 4:
            e = V["edges"][a[0][0]]
            cabos.append((float(V["nodes"][n][0]), float(V["nodes"][n][1]), v, n, (e["src"] or "").split("@")[0]))
ck = cKDTree([c_[:2] for c_ in cabos]) if cabos else None
cosido, sueltos = {}, []                          # cruce de aqui -> (vecino, cruce de alli)


def cabo(p, src):
    """El cruce del vecino en el que sigue una calle cortada en la frontera, o None."""
    if ck is None:
        return None
    src = (src or "").split("@")[0]
    c_ = sorted((math.dist(p, cabos[i][:2]) + (0 if cabos[i][4] == src else 9), i) for i in ck.query_ball_point(p, 14))
    return c_[0][1] if c_ and c_[0][0] < 14 else None


def node(p, key=None):
    if key is not None and key in node_of:
        return node_of[key]
    nodes.append((float(p[0]), float(p[1])))
    if key is not None:
        node_of[key] = len(nodes) - 1
    return len(nodes) - 1


raw = []
for s in drive:
    l = s["l"]
    cuts = sorted({(round(at, 9), q) for q, at in s["con"] if used[q] > 1 or at in (0.0, 1.0)})
    if not cuts or cuts[0][0] > 0:
        cuts.insert(0, (0.0, None))
    if cuts[-1][0] < 1:
        cuts.append((1.0, None))
    for (a, qa), (b, qb) in zip(cuts, cuts[1:]):
        if b - a < 1e-9:
            continue
        m = shapely.ops.substring(l, a, b, normalized=True)
        if m.length < .5 or not shapely.intersects(inside, m):
            continue
        ends = [qa, qb]
        if not shapely.contains(inside, m):         # se corta en el limite: alli acaba el mapa
            q = shapely.intersection(m, inside)
            if VEC:                                # en la frontera con otro territorio valen todos los trozos: la calle entra y sale
                trozos = [t for t in getattr(q, "geoms", [q]) if t.geom_type == "LineString" and t.length > 1.5]
            else:
                trozos = [max(getattr(q, "geoms", [q]), key=lambda t: t.length)]
            for q in trozos:
                fin = list(ends)
                c_ = list(q.coords)
                for e, at in ((0, m.coords[0]), (1, m.coords[-1])):
                    if math.dist(c_[-e], at) > .5:
                        fin[e] = None
                        k = cabo(c_[-e][:2], s["src"])
                        if k is not None:
                            fin[e] = ("cabo", k)
                            c_[-e] = cabos[k][:2]
                            cosido[node(c_[-e], fin[e])] = k
                if q.geom_type != "LineString" or (q.length < 6 and not any(type(f) is tuple for f in fin)):
                    continue
                raw.append([node(c_[0], fin[0]), node(c_[-1], fin[1]), c_, s])
            continue
        c_ = list(m.coords)
        raw.append([node(c_[0], ends[0]), node(c_[-1], ends[1]), c_, s])
say("tramos", len(raw), "cruces", len(nodes))
if VEC:
    say("calles del vecino cortadas en la frontera:", len(cabos), "; cosidas:", len(set(cosido.values())))


def simplify(raw):
    """Une los tramos seguidos de la misma calle y quita los cabos de menos de 7 m."""
    arms = collections.defaultdict(list)
    alive = [True] * len(raw)
    for i, (a, b, *_ ) in enumerate(raw):
        arms[a].append(i), arms[b].append(i)
    for i, (a, b, c_, s) in enumerate(raw):
        if a != b and LineString(c_).length < 7 and min(len(arms[a]), len(arms[b])) == 1 and a not in cosido and b not in cosido:
            alive[i] = False
            arms[a].remove(i), arms[b].remove(i)
    for n in list(arms):
        if len(arms[n]) != 2 or n in cosido:
            continue
        i, j = arms[n]
        if i == j:
            continue
        A, B = raw[i], raw[j]
        if A[3]["name"] != B[3]["name"] or A[3]["k"] != B[3]["k"] or bool(A[3]["one"]) != bool(B[3]["one"]) or A[3]["lv"] != B[3]["lv"]:
            continue
        if A[3]["one"] and (A[1] == n) != (B[0] == n) and A[3]["one"] == B[3]["one"]:
            continue
        if A[3]["one"] and (A[1] == n) == (B[0] == n) and A[3]["one"] != B[3]["one"]:
            continue
        ca = A[2] if A[1] == n else A[2][::-1]
        cb = B[2] if B[0] == n else B[2][::-1]
        a, b = A[0] if A[1] == n else A[1], B[1] if B[0] == n else B[0]
        if a == b or LineString(ca).length + LineString(cb).length > 330:
            continue
        s = dict(A[3])
        if A[1] != n:
            s["one"] = -s["one"]
        raw[i] = [a, b, ca + cb[1:], s]
        alive[j] = False
        arms[b][arms[b].index(j)] = i
        arms[n] = []
    return [r for r, v in zip(raw, alive) if v]


for _ in range(3):
    n = len(raw)
    raw = simplify(raw)
    if len(raw) == n:
        break
# Cruces casi pegados (menos de 5 m): uno solo
par = list(range(len(nodes)))


def root(a):
    while par[a] != a:
        par[a] = par[par[a]]
        a = par[a]
    return a


short = [r for r in raw if LineString(r[2]).length < 5 and r[0] != r[1] and r[0] not in cosido and r[1] not in cosido]
for a, b, *_ in short:
    par[root(a)] = root(b)
mid = collections.defaultdict(list)
for n in {n for r in short for n in r[:2]}:
    mid[root(n)].append(nodes[n])
for r_, ps in mid.items():
    nodes[r_] = tuple(np.mean(ps, 0))
out = []
for a, b, c_, s in raw:
    a2, b2 = root(a), root(b)
    L = LineString(c_).length
    if a2 == b2 and L < 24:
        continue
    c_ = [nodes[a2]] + [p[:2] for p in c_[1:-1] if math.dist(p[:2], nodes[a2]) > 2 and math.dist(p[:2], nodes[b2]) > 2] + [nodes[b2]]
    l = LineString(c_).simplify(.35)
    if l.length < (1 if a2 in cosido or b2 in cosido else 3):
        continue
    out.append((a2, b2, l, s))
# Tramos largos: en trozos de 230 m como mucho, para que nunca pasen del sector de al lado
edges = []
for a, b, l, s in out:
    n = max(1, math.ceil(l.length / 230))
    while n < 12 and max(shapely.hausdorff_distance(q, LineString([q.coords[0], q.coords[-1]])) for q in (shapely.ops.substring(l, k / n, (k + 1) / n, normalized=True) for k in range(n))) > (9 if CLAVE == "sjl" else 6.5):
        n += 1                                     # las curvas, en trozos casi rectos: el GPS va de cruce en cruce
    if a == b:
        n = max(n, 3)                              # una vuelta que empieza y acaba en el mismo cruce
    prev = a
    for k in range(n):
        q = shapely.ops.substring(l, k / n, (k + 1) / n, normalized=True)
        nxt = b if k == n - 1 else node(q.coords[-1])
        e = dict(s)
        e.update(a=prev, b=nxt, l=q)
        for x in ("con",):
            e.pop(x, None)
        edges.append(e)
        prev = nxt
seen = {}
for e in list(edges):                              # dos tramos iguales entre los mismos cruces: sobra uno
    k = (min(e["a"], e["b"]), max(e["a"], e["b"]), round(e["l"].length))
    if k in seen and shapely.hausdorff_distance(seen[k]["l"], e["l"]) < 3:
        edges.remove(e) if False else e.update(dead=1)
    else:
        seen[k] = e
edges = [e for e in edges if not e.get("dead")]
for e in edges:                                    # sentido unico: siempre de a hacia b
    if e["one"] < 0:
        e["a"], e["b"], e["l"], e["one"] = e["b"], e["a"], LineString(list(e["l"].coords)[::-1]), 1
ids = sorted({n for e in edges for n in (e["a"], e["b"])})
new = {n: i for i, n in enumerate(ids)}
nodes = np.array([nodes[n] for n in ids])
for e in edges:
    e["a"], e["b"] = new[e["a"]], new[e["b"]]
costura = {new[n]: cabos[k][2:4] for n, k in cosido.items() if n in new}
say("red limpia:", len(edges), "tramos,", len(nodes), "cruces,", round(sum(e["l"].length for e in edges) / 1000), "km")

# ---- 4. Edificios -----------------------------------------------------------------------------------------------------
g, c = table("building", ["height", "num_floors", "class", "names", "sources"])
cen = shapely.get_coordinates(shapely.centroid(g))
ok = shapely.contains_xy(P, cen[:, 0], cen[:, 1])
idx = np.nonzero(ok)[0]
g, cen = g[idx], cen[idx]
area = shapely.area(g)
rects = shapely.oriented_envelope(g)
RC = np.array([np.array(r.exterior.coords)[:4] if r.geom_type == "Polygon" else np.zeros((4, 2)) for r in rects])
u, v = RC[:, 1] - RC[:, 0], RC[:, 2] - RC[:, 1]
lu, lv = np.hypot(*u.T), np.hypot(*v.T)
fill = area / np.maximum(lu * lv, .01)
keep = (area > 5) & (np.minimum(lu, lv) > 1.6)
house = dict(x=RC[:, [0, 2], 0].mean(1), z=RC[:, [0, 2], 1].mean(1), w=lu, d=lv, ux=u[:, 0] / np.maximum(lu, .01), uz=u[:, 1] / np.maximum(lu, .01), area=area, fill=fill)
house = {k: q[keep] for k, q in house.items()}
idx = idx[keep]
house["height"] = np.array([c["height"][i] or 0 for i in idx], float)
house["floors"] = np.array([c["num_floors"][i] or 0 for i in idx], int)
house["cls"] = [c["class"][i] for i in idx]
house["name"] = [name(c["names"][i]) for i in idx]
house["src"] = [{"Google Open Buildings": "G", "Microsoft ML Buildings": "M", "OpenStreetMap": "O"}.get(c["sources"][i][0]["dataset"], "?") for i in idx]
house["poly"] = g[keep]
say("edificios", len(house["x"]), collections.Counter(house["src"]))

# ---- 5. Ancho de cada calle: lo que hay libre entre las fachadas de los dos lados (medido), con limites por clase ----------------------------
tree = STRtree(house["poly"])
BASE = {0: (9.0, 7.0, 11.0), 1: (6.6, 5.6, 8.4), 2: (5.2, 3.6, 6.8), 3: (4.4, 3.2, 5.6), 4: (3.2, 2.3, 4.6), 5: (2.7, 2.1, 3.4), 6: (2.5, 2.0, 3.0)}
pts, who = [], []
for i, e in enumerate(edges):
    L = e["l"].length
    n = max(1, int(L / 12))
    for s in (np.arange(n) + .5) * L / n:
        pts.append(e["l"].interpolate(s)), who.append(i)
pts, who = np.array(pts), np.array(who)
_, dist = tree.query_nearest(pts, max_distance=30, return_distance=True, all_matches=False)
q = tree.query_nearest(pts, max_distance=30, return_distance=False, all_matches=False)
near = np.full(len(pts), 30.0)
near[q[0]] = dist
free = collections.defaultdict(list)
for i, d_ in zip(who, near):
    free[i].append(d_)
for i, e in enumerate(edges):
    f = float(np.percentile(free[i], 35))          # media anchura libre
    b, lo, hi = BASE[e["k"]]
    if e["one"] and e["k"] <= 2:
        lo, hi, b = lo * .62, hi * .66, b * .62
    if e["link"]:
        lo, hi, b = 2.4, 3.4, 2.9
    walk = 0.0 if e["k"] >= 5 else min(2.6, max(.8, (f - lo) * .42))
    hw = float(np.clip(f - walk - .2, lo, hi)) if f < 28 else b
    e["hw"], e["free"] = round(hw * 16) / 16, f
    e["sw"] = 0.0 if e["k"] >= 5 else round(min(3.4, max(.75, f - hw - .1)) * 8) / 8   # en las laderas estrechas se camina pegado a las casas
nodes = np.array(nodes, float)
metro = linea1.sigue(rail, VEC[-1]["metro"], P, 150) if CLAVE == "sur" else linea1.sigue(rail, VEC[0]["metro"], P) if TERR["linea1"] == "sigue" else linea1.trazado(rail, P) if TERR["linea1"] else None
if CLAVE == "sur":
    import estaciones
    import estaciones_sur
    import linea1_sur
    crudas = estaciones.crudas([SRC], estaciones_sur.NOMBRES, 1)
if not metro:
    say("calzadas dobles que no cabian:", linea1.separa(edges, None)[0])
else:
    say("calzadas mas estrechas para dejar sitio a la berma y a los pilares:", linea1.separa(edges, metro["eje"]), "cruces apartados del viaducto:", linea1.aparta(edges, nodes, metro["eje"]))
    if CLAVE == "sur":
        say("calzadas que dejan sitio a los andenes de superficie:", linea1_sur.separa(edges, metro, crudas))
hw = np.array([e["hw"] for e in edges])
say("medias calzadas (m), percentiles 5 50 95:", np.percentile(hw, [5, 50, 95]).round(2), "sin acera:", sum(e["sw"] == 0 for e in edges))

# ---- 6. Suelo: parques, lozas, colegios, agua, arboles, senales --------------------------------------------------------------------
LU = {"park": "park", "grass": "park", "garden": "park", "village_green": "park", "recreation_ground": "park", "playground": "park", "pitch": "pitch", "school": "school", "kindergarten": "school", "college": "school", "university": "school",
      "industrial": "industrial", "works": "industrial", "railway": "industrial", "cemetery": "cemetery", "pedestrian": "plaza", "plaza": "plaza", "stadium": "pitch", "hospital": "medical", "clinic": "medical", "retail": "retail", "commercial": "retail", "farmland": "farm", "nature_reserve": "reserve", "plant_nursery": "farm"}
g, c = table("land_use", ["class", "names"])
hit = shapely.intersects(P, g)
land = [(LU[c["class"][i]], shapely.make_valid(g[i]), name(c["names"][i])) for i in np.nonzero(hit)[0] if c["class"][i] in LU and g[i].geom_type != "LineString"]
g, c = table("water", ["class", "names"])
water = [(c["class"][i], g[i], name(c["names"][i])) for i in np.nonzero(shapely.dwithin(P, g, 400))[0] if c["class"][i] in ("river", "canal", "pond", "stream")]
g, c = table("land", ["class", "names"])
hit = np.nonzero(shapely.dwithin(P, g, 2))[0]
trees = [(g[i].x, g[i].y) for i in hit if c["class"][i] == "tree"]
peaks = [(name(c["names"][i]), g[i].x, g[i].y) for i in hit if c["class"][i] == "peak"]
g, c = table("infrastructure", ["class", "names", "source_tags"])
infra = collections.defaultdict(list)
for i in np.nonzero(shapely.intersects(P, g))[0]:
    k = c["class"][i]
    if k in ("bus_stop", "traffic_signals", "power_tower", "bench", "crossing", "subway_station", "waste_basket", "fire_hydrant", "water_tower", "communication_tower", "wall", "platform", "viaduct", "bridge", "gate", "street_lamp"):
        infra[k].append((g[i], name(c["names"][i])))
    if k == "platform" and dict(c["source_tags"][i] or []).get("railway") == "platform":
        infra["anden"].append((g[i], name(c["names"][i])))
say("suelo", collections.Counter(k for k, *_ in land), "| infraestructura", {k: len(v) for k, v in infra.items()})

# ---- 7. Lugares y barrios ---------------------------------------------------------------------------------------------------------------
g, c = table("place", ["id", "names", "basic_category", "confidence", "operating_status", "taxonomy", "addresses", "sources"])
places = [dict(id=c["id"][i], addr=((c["addresses"][i] or [{}])[0].get("freeform") or ""), src=c["sources"][i][0]["dataset"], name=name(c["names"][i]), cat=c["basic_category"][i] or "", tax=(c["taxonomy"][i] or {}).get("primary") or "", conf=c["confidence"][i] or 0, x=g[i].x, z=g[i].y) for i in np.nonzero(shapely.intersects(P, g))[0] if c["operating_status"][i] in (None, "open")]
g, c = table("division", ["names", "subtype"])
hoods = [(name(c["names"][i]), c["subtype"][i], g[i].x, g[i].y) for i in np.nonzero(shapely.intersects(P, g))[0] if name(c["names"][i])]
say("lugares", len(places), "barrios", len(hoods))

if CLAVE != "sur":
    crudas = None
if TERR["linea1"] == "sigue" and CLAVE != "sur":                      # estaciones de la Linea 1, tambien las que caen en distritos ya hechos: cuerpos, andenes, y por donde se anda y se sube
    import estaciones
    crudas = estaciones.crudas([SRC, SRC.parent.parent / "sjl" / "geo"])
if crudas:
    say("estaciones de la Linea 1:", {n: (len(q["cuerpos"]), len(q["andenes"]), len(q["escaleras"])) for n, q in crudas.items()})
say("trozos elevados", len(puentes), "; ferrocarril a ras", round(sum(l.length for l in tren) / 1000, 1), "km")
pickle.dump(dict(crudas=crudas, puentes=puentes, tren=tren, territorio=CLAVE, distritos={n: q for n, (q, _) in DIST.items()}, costura=costura, P=P, limit=limit_src, H=H, YMIN=YMIN, nodes=nodes, edges=edges, foot=foot, rail=rail, metro=metro, house=house, land=land, water=water, trees=trees, peaks=peaks, infra=dict(infra), places=places, hoods=hoods, stats=dict(stats), origin=json.loads((SRC / "origen.json").read_text())), open(sys.argv[2], "wb"))
say("listo")
