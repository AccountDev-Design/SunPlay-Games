#!/usr/bin/env python3
"""Fabrica ciudad.bin, la ciudad de Neon Requiem.   gen_ciudad.py SALIDA/ciudad.bin [mapa.png]

red.py traza calles y relieve; aqui salen manzanas, parcelas, edificios, suelo, mobiliario y rutas. Todo
con una semilla fija. El formato esta en src/city.h y la revision, en herramientas/auditar.cpp."""
import math
import struct
import sys
import zlib
import numpy as np
import shapely
from PIL import Image, ImageDraw
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import dijkstra
from shapely import LineString, MultiPolygon, Point, Polygon, STRtree, box
from shapely.affinity import rotate
from shapely.ops import substring
import red
from red import AVENUE, COAST, CORPORATE, CRYSTAL, FOOT, HIGHWAY, INDUSTRIAL, MOUNTAIN, NEO, RED, RIVER, RIVER_W, RURAL, S, STREET, TUNNEL

rng = np.random.default_rng(20261224)
G_WILD, G_ROCK, G_ROAD, G_CROSS, G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE, G_WATER, G_BUILDING, G_RURAL = range(12)
M_STREET, M_AVENUE, M_ASPHALT, M_CROSSWALK, M_SIDEWALK, M_PLAZA, M_PARK, M_YARD, M_CONCRETE, M_RURAL, M_CURB, M_QUAY, M_PARAPET = range(13)
STYLES = "Setback Twin Ziggurat Octagon Fins Cross Arcology Slab Corner Capsule Tenement Row House Villa Court Classic Mall Shops Hotel Hospital Civic Warehouse Factory Tanks Garage Campus DataCenter Observatory Kiosk".split()
KIND = "Torre Torres Pirámide Torre Torre Torre Arcología Bloque Edificio Cápsulas Bloque Casas Casa Villa Mansión Residencia Galerías Tienda Hotel Hospital Centro Almacén Fábrica Depósitos Garaje Campus Datos Observatorio Kiosco".split()
ST = {n: i for i, n in enumerate(STYLES)}
R_NONE, R_STORE, R_ARMORY, R_GARAGE, R_WAREHOUSE, R_LOBBY, R_CLINIC, R_BAR = range(8)
PROPS = "Lamp Signal HoloAd Billboard Vending Bench Bin Planter Tree Shelter Barrier Container Dumpster Antenna Pipes Crates Bollard Palm Rock Pine Fountain Dish Drum Sign".split()
PK = {n: i for i, n in enumerate(PROPS)}
PARK_SPOT, DOOR, CRATE, POI, TERMINAL = range(5)
CURB = .16


def snap(g):
    return shapely.set_precision(g, 1 / 32)


def polys(g, least=1.0):
    return [p for p in getattr(g, "geoms", [g]) if p.geom_type == "Polygon" and p.area > least]


# ---- 1. Red de calles ------------------------------------------------------------------------------------
net = red.Net(rng)
nodes, edges = net.build()
N = len(nodes)
arms = [[] for _ in range(N)]
for i, e in enumerate(edges):
    arms[e[0]].append((i, 0)), arms[e[1]].append((i, 1))


def away(e, end):  # el tramo, visto desde ese extremo
    l = edges[e][2]
    return l if end == 0 else LineString(list(l.coords)[::-1])


def offset(l, s, o):  # punto a `s` metros, desplazado `o` a la izquierda de la marcha
    a, b = l.interpolate(max(0, s - .4)), l.interpolate(min(l.length, s + .4))
    p, L = l.interpolate(s), max(1e-6, math.hypot(b.x - a.x, b.y - a.y))
    return p.x + (b.y - a.y) / L * o, p.y - (b.x - a.x) / L * o


trim = [[0.0, 0.0] for _ in edges]
hulls, node_r = [], [6.0] * N
for n in range(N):
    A = [(e, end, away(e, end), edges[e][3]) for e, end in arms[n]]
    corners = []
    for e, end, l, h in A:
        most, t = l.length * .43, 2.5
        while t < most:
            seg = LineString([offset(l, t, h + 1.6), offset(l, t, -h - 1.6)])
            if all(f == e and q == end or seg.distance(m) > k + .6 for f, q, m, k in A):
                break
            t += 1
        t = min(t, most)
        trim[e][end] = t
        node_r[n] = max(node_r[n], t)
        corners += [offset(l, t, h), offset(l, t, -h)]
    if len(A) > 1:
        hulls.append(snap(shapely.convex_hull(shapely.MultiPoint(corners + [nodes[n]]))))


def strip(l, s0, s1, o0, o1):
    """Tira de calzada entre dos distancias y dos desplazamientos: pares de puntos izquierda/derecha."""
    c = [s0] + [s for s in (l.project(Point(p)) for p in l.coords[1:-1]) if s0 + 1.5 < s < s1 - 1.5] + [s1]
    return [(s, offset(l, s, o0), offset(l, s, o1)) for s in c]


strips = []  # (material, pares, repeticion a lo largo, tramo)
for i, (a, b, l, h, cls, name) in enumerate(edges):
    if cls == TUNNEL:
        continue
    s0, s1 = trim[i][0], l.length - trim[i][1]
    if s1 - s0 < 1:
        continue
    zebra = cls in (STREET, AVENUE) and s1 - s0 > 24
    z0 = zebra and len(arms[a]) > 2 and rng.random() < (.9 if h > 6 else .55)
    z1 = zebra and len(arms[b]) > 2 and rng.random() < (.9 if h > 6 else .55)
    if z0:
        strips.append((M_CROSSWALK, strip(l, s0, s0 + 3.4, h, -h), 3.4, i)); s0 += 3.4
    if z1:
        strips.append((M_CROSSWALK, strip(l, s1 - 3.4, s1, h, -h), 3.4, i)); s1 -= 3.4
    if h > 12:  # avenida del viaducto: dos calzadas y mediana bajo el tablero
        strips += [(M_STREET, strip(l, s0, s1, h, 7.8), 8, i), (M_ASPHALT, strip(l, s0, s1, 7.8, -7.8), 16, i), (M_STREET, strip(l, s0, s1, -7.8, -h), 8, i)]
    else:
        strips.append((M_RURAL if cls == RURAL else M_AVENUE if h > 6 else M_STREET, strip(l, s0, s1, h, -h), 16 if h > 6 else 10, i))


def strip_poly(p):
    return snap(shapely.make_valid(Polygon([q[1] for q in p] + [q[2] for q in p][::-1])))


road = snap(shapely.union_all([strip_poly(p) for _, p, _, _ in strips] + hulls))

# ---- 2. Tierra, agua y manzanas ------------------------------------------------------------------------------
xs = np.linspace(0, S, 129)
foot_z, coast_z = np.interp(xs, *FOOT.coords.xy), np.interp(xs, *COAST.coords.xy)
quay = 74 + 26 * np.sin(xs / 140) + 14 * np.sin(xs / 57 + 2)
shore = [(x, z + q) for x, z, q in zip(xs, coast_z, quay)]
city_area = Polygon([(x, z - 11.5) for x, z in zip(xs, foot_z)] + shore[::-1])
piers = [rotate(box(x - w, np.interp(x, xs, coast_z + quay) - 6, x + w, np.interp(x, xs, coast_z + quay) + d), a, origin=(x, np.interp(x, xs, coast_z + quay))) for x, w, d, a in ((210, 11, 120, 9), (430, 14, 90, -6), (690, 9, 130, 14), (930, 12, 110, -11), (1430, 13, 95, 5), (1590, 16, 110, -9), (1790, 11, 140, 12))]
river = RIVER.buffer(RIVER_W, cap_style="flat").intersection(box(0, 470, S, S))
land = snap(shapely.union_all([city_area] + piers).difference(river).buffer(-.5, join_style="mitre").buffer(.5, join_style="mitre").simplify(.4))
loop = Polygon(list(FOOT.coords) + list(red.EAST.coords) + list(COAST.coords)[::-1] + list(red.WEST.coords)[::-1]).buffer(0)
blocks = polys(snap(land.difference(road)), 14)
docks = Polygon([(x, z) for x, z in zip(xs, coast_z)] + [(S, S), (0, S)])
blocks = [p for b in blocks for p in ([b] if loop.contains(b.representative_point()) else polys(snap(b.intersection(docks)), 14) + polys(snap(b.difference(docks)), 14))]

# ---- 3. Parcelas y edificios ------------------------------------------------------------------------------------
buildings, props, spots, texts, poi = [], [], [], bytearray(b"\0"), []


def text(t):
    k = t.encode() + b"\0"
    at = texts.find(b"\0" + k)
    if at >= 0:
        return at + 1
    texts.extend(k)
    return len(texts) - len(k)


def word():
    return str(rng.choice(net.NAMES))


def skyline(x, z):  # donde crecen las torres: dos centros, varios focos menores y nada junto a las villas
    f = lambda cx, cz, h, r: h * math.exp(-((x - cx) ** 2 + (z - cz) ** 2) / (2 * r * r))
    return min(1.15, f(850, 1000, 1, 175) + f(1690, 1090, .8, 150) + f(1010, 1230, .5, 120) + f(1520, 1000, .45, 110) + f(560, 1050, .3, 110) + f(520, 700, .2, 90) + f(1130, 1000, .3, 90) + f(760, 1560, .16, 90))


def pick(**w):
    k = list(w)
    p = np.maximum([float(w[i]) for i in k], 0)
    return str(rng.choice(k, p=p / p.sum()))


def rect(cx, cz, ux, uz, w, d):
    vx, vz = -uz, ux
    return Polygon([(cx + ux * w / 2 * a + vx * d / 2 * b, cz + uz * w / 2 * a + vz * d / 2 * b) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])


def fit(lot, inner, gap, setback, wmax, dmax, wmin, dmin):
    """El mayor rectangulo que cabe en la parcela, paralelo a una de sus aristas de calle."""
    P = lot.buffer(-gap, join_style="mitre")
    P = max(polys(P, 10), key=lambda p: p.area, default=None)
    if P is None:
        return None
    ring, out = inner.exterior, []
    c = list(lot.exterior.coords)
    for a, b in zip(c, c[1:]):
        L = math.dist(a, b)
        if L > 7 and ring.distance(Point((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)) < .6:
            out.append((L, a, b))
    for g in getattr(shapely.line_merge(lot.exterior.intersection(ring.buffer(.4))), "geoms", [lot.exterior.intersection(ring.buffer(.4))]):  # fachada curva: su cuerda
        if g.geom_type == "LineString" and g.length > 7:
            a, b = g.coords[0], g.coords[-1]
            if math.dist(a, b) > .55 * g.length:
                out.append((math.dist(a, b) * .97, a, b))
    out.sort(reverse=True)
    prep, best = shapely.prepared.prep(P), None
    for L, a, b in out[:3]:
        ux, uz = (b[0] - a[0]) / L, (b[1] - a[1]) / L
        nx, nz = -uz, ux
        if not lot.contains(Point((a[0] + b[0]) / 2 + nx * 1.5, (a[1] + b[1]) / 2 + nz * 1.5)):
            nx, nz = -nx, -nz
        q = np.array(P.exterior.coords)
        su, sn = (q[:, 0] - a[0]) * ux + (q[:, 1] - a[1]) * uz, (q[:, 0] - a[0]) * nx + (q[:, 1] - a[1]) * nz
        W, D, lo, near = np.ptp(su), np.ptp(sn), su.min(), max(0, sn.min()) + setback
        for kw in (1, .9, .8, .7, .6, .5, .4):
            w = min(wmax, W * kw)
            for kd in (1, .88, .76, .64, .52, .4):
                d = min(dmax, (D - setback) * kd)
                if w < wmin or d < dmin or (best and w * d <= best[0]):
                    continue
                for t, o in ((.5, 0), (.3, 0), (.7, 0), (.1, 0), (.9, 0), (.5, 2.5), (.3, 2.5), (.7, 2.5), (.5, 6), (.2, 6), (.8, 6)):
                    cu, cn = lo + w / 2 + (W - w) * t, near + d / 2 + o
                    cx, cz = a[0] + ux * cu + nx * cn, a[1] + uz * cu + nz * cn
                    if prep.contains(rect(cx, cz, ux, uz, w, d)):
                        best = (w * d, cx, cz, w, d, -nx, -nz, ux, uz)
                        break
    return best


def add_building(x, z, w, d, fx, fz, style, floors, district, room=0, name=None, y=None):
    w, d = math.floor(w * 2) / 2, math.floor(d * 2) / 2
    buildings.append({"x": x, "z": z, "w": w, "d": d, "c": fz, "s": fx, "style": ST[style], "floors": int(np.clip(floors, 1, 80)), "district": district, "room": room, "y": y, "seed": int(rng.integers(1, 2 ** 32)),
                      "name": text(name or f"{KIND[ST[style]]} {word()}"), "poly": rect(x, z, fz, -fx, w, d)})
    return buildings[-1]


def lots(poly, target, out, depth=0):
    if poly.area < target * rng.uniform(1.1, 2.0) or depth > 7:
        out.append(poly)
        return
    r = np.array(poly.minimum_rotated_rectangle.exterior.coords)[:4]
    u, v = r[1] - r[0], r[2] - r[1]
    if np.hypot(*u) < np.hypot(*v):
        u, v = v, u
    a = math.atan2(v[1], v[0]) + math.radians(rng.normal(0, 7))
    o = r.mean(0) + u * rng.uniform(-.17, .17)
    l = LineString([o - 600 * np.array([math.cos(a), math.sin(a)]), o + 600 * np.array([math.cos(a), math.sin(a)])])
    for p in polys(red.cut_poly(poly, l), 20):
        lots(p, target, out, depth + 1)


ground = []       # (material, poligono)
surface = []      # (superficie, poligono), en orden de pintado
parks = lotpark = 0
keep_alive = []  # que ningun id() se recicle
prop = lambda x, z, k, yaw=0.0, scale=1.0, var=0: props.append((x, z, PK[k], yaw, scale, var))
for blk in blocks:
    c = blk.representative_point()
    d = net.district(c.x, c.y)
    outer = not loop.contains(c)
    if outer:
        if blk.intersection(city_area).area < 1 or c.y < np.interp(c.x, xs, foot_z) + 2:
            ground.append((M_SIDEWALK, blk)), surface.append((G_SIDEWALK, blk))
            continue
        if c.y > np.interp(c.x, xs, coast_z) - 4:  # muelle
            ground.append((M_CONCRETE, blk)), surface.append((G_CONCRETE, blk))
            P = shapely.prepared.prep(blk.buffer(-3))
            for _ in range(int(blk.area / 420)):
                x, z = rng.uniform(blk.bounds[0], blk.bounds[2]), rng.uniform(blk.bounds[1], blk.bounds[3])
                if P.contains(Point(x, z)) and all(math.hypot(x - q[0], z - q[1]) > 6 for q in props[-80:]):
                    base = float(rng.choice([0, .4, -.5, 1.57]))
                    prop(x, z, *(("Container", base + rng.normal(0, .06), 1, int(rng.integers(4))) if rng.random() < .6 else (str(rng.choice(["Crates", "Drum", "Pipes", "Barrier"])), rng.uniform(0, 6), 1, int(rng.integers(4)))))
            continue
        ground.append((M_PARK, blk)), surface.append((G_PARK, blk))
        for _ in range(int(blk.area / 160)):
            x, z = rng.uniform(blk.bounds[0], blk.bounds[2]), rng.uniform(blk.bounds[1], blk.bounds[3])
            if blk.contains(Point(x, z)):
                prop(x, z, "Pine" if rng.random() < .5 else "Tree", rng.uniform(0, 6), rng.uniform(.7, 1.3), int(rng.integers(3)))
        continue
    if blk.distance(RIVER) < RIVER_W + 1.5 and blk.area / blk.length < 9:  # paseo fluvial
        ground.append((M_PLAZA, blk)), surface.append((G_PLAZA, blk))
        r = blk.exterior
        for s in np.arange(6, r.length, 17):
            q = r.interpolate(s)
            if road.distance(q) < .3:
                p = shapely.ops.nearest_points(blk.buffer(-2.2), q)[0] if not blk.buffer(-2.2).is_empty else None
                if p is not None and rng.random() < .8:
                    prop(p.x, p.y, str(rng.choice(["Palm", "Planter", "Bench", "Lamp", "Tree"])), math.atan2(q.x - p.x, q.y - p.y), 1, int(rng.integers(3)))
        continue
    side = {NEO: 4.4, CORPORATE: 4.4, RED: 3.0, CRYSTAL: 3.0, INDUSTRIAL: 3.0}.get(d, 3.4) * rng.uniform(.92, 1.15)
    inner = max(polys(blk.buffer(-side, join_style="mitre", mitre_limit=2), 60), key=lambda p: p.area, default=None)
    if inner is None:
        ground.append((M_SIDEWALK, blk)), surface.append((G_SIDEWALK, blk))
        continue
    inner = snap(inner.simplify(.25))
    if inner.geom_type != "Polygon":
        inner = max(polys(inner), key=lambda p: p.area)
    ring = blk.difference(inner)
    base = {NEO: (M_PLAZA, G_PLAZA), CORPORATE: (M_PLAZA, G_PLAZA), RED: (M_YARD, G_YARD), CRYSTAL: (M_PARK, G_PARK)}.get(d, (M_CONCRETE, G_CONCRETE))
    f = rng.random()
    small = inner.area < 700
    if f < .06 or (small and f < .5):
        base = (M_PARK, G_PARK)
    elif f < .10 and d not in (CRYSTAL, NEO):
        base = (M_CONCRETE, G_CONCRETE)
    ground += [(M_SIDEWALK, g) for g in polys(ring, .05)] + [(base[0], inner)]
    surface += [(G_SIDEWALK, blk), (base[1], inner)]
    if f < .06 or (small and f < .5):  # parque
        parks += 1
        q = inner.representative_point() if small else inner.centroid
        if inner.buffer(-5).contains(q):
            prop(q.x, q.y, "Fountain")
            for k in range(4):
                a = k * math.pi / 2 + .8
                prop(q.x + math.sin(a) * 6.5, q.y + math.cos(a) * 6.5, "Bench", a + math.pi)
            spots.append([q.x + 4.4, 0, q.y, 0, POI, text("Parque " + word())])
        P = shapely.prepared.prep(inner.buffer(-2))
        for _ in range(int(inner.area / 70)):
            x, z = rng.uniform(inner.bounds[0], inner.bounds[2]), rng.uniform(inner.bounds[1], inner.bounds[3])
            if P.contains(Point(x, z)) and math.hypot(x - q.x, z - q.y) > 8:
                prop(x, z, "Tree" if rng.random() < .7 else "Palm", rng.uniform(0, 6), rng.uniform(.75, 1.35), int(rng.integers(3)))
        continue
    if f < .10 and d not in (CRYSTAL, NEO):  # aparcamiento en superficie
        lotpark += 1
        r = np.array(inner.minimum_rotated_rectangle.exterior.coords)[:3]
        u, v = (r[1] - r[0]), (r[2] - r[1])
        lu, lv = np.hypot(*u), np.hypot(*v)
        P = shapely.prepared.prep(inner.buffer(-3))
        yaw = math.atan2(v[0], v[1])
        for a in np.arange(3, lu - 2, 3.1):
            for b in np.arange(4, lv - 3, 12.5):
                x, z = r[0] + u / lu * a + v / lv * b
                if P.contains(Point(x, z)) and rng.random() < .32:
                    spots.append([x, 0, z, yaw + (math.pi if rng.random() < .5 else 0), PARK_SPOT, 0])
        continue
    target = {NEO: 1050, CORPORATE: 1900, RED: 430, CRYSTAL: 1250, INDUSTRIAL: 1900}.get(d, 900)
    parcels = []
    lots(inner, target, parcels)
    again = {}
    while parcels:
        lot = parcels.pop()
        front = lot.exterior.intersection(inner.exterior.buffer(.5)).length
        h = skyline(lot.centroid.x, lot.centroid.y)
        q, k = rng.random(), rng.random()
        if front < 5.5:
            continue
        gap, setback, wm, dm = {NEO: (rng.uniform(.4, 2.6), rng.choice([0, 0, 1.5, 4]), 46, 46), CORPORATE: (rng.uniform(1.5, 5), rng.choice([0, 3, 7]), 62, 56), RED: (rng.choice([0, 0, .4, 1.2, 2]), rng.choice([0, 0, 0, 1.5]), 30, 26),
                                CRYSTAL: (rng.uniform(2.5, 6), rng.uniform(3, 9), rng.uniform(15, 27), rng.uniform(12, 20)), INDUSTRIAL: (rng.uniform(1, 4), rng.choice([0, 2, 5]), 62, 60)}[d]
        r = fit(lot, inner, gap, setback, wm * rng.uniform(.8, 1), dm * rng.uniform(.75, 1), 6, 6)
        if r is None:
            continue
        _, x, z, w, dp, fx, fz, ux, uz = r
        s = min(w, dp)
        if d in (NEO, CORPORATE) and h > .5 and s > 17 and max(w, dp) / s > 1.9:  # ni las torres salen planas
            continue_w = s * 1.8
            w, dp = min(w, continue_w), min(dp, continue_w)
        room, fl = 0, 4
        if d == NEO:
            if s < 13:
                st = pick(Shops=2.4, Corner=1.6, Hotel=.8, Tenement=1)
            else:
                st = pick(Setback=3, Twin=1.5 if w > 24 else 0, Ziggurat=.9, Octagon=2, Fins=2, Cross=1.4, Hotel=1.3, Mall=.8 if s > 22 else 0, Garage=.7 if s > 19 else 0, Civic=.5 if s > 20 else 0, Slab=1.2 * (1 - h))
            fl = {"Shops": 1 + rng.integers(3), "Mall": 3 + rng.integers(3), "Garage": 3 + rng.integers(4), "Civic": 5, "Corner": 5 + rng.integers(9), "Tenement": 5 + rng.integers(7), "Hotel": 9 + 18 * h * k}.get(st, 9 + 52 * h * (.35 + .65 * q) + 8 * k)
        elif d == CORPORATE:
            st = pick(DataCenter=1, Kiosk=.4, Hotel=.7) if s < 14 else pick(Arcology=1.8 * h + .2 if s > 24 else 0, Campus=1.8 if s > 20 else .2, DataCenter=1.3, Fins=1.6 * h + .3, Octagon=1.3 * h + .2, Hospital=.4 if s > 24 else 0, Hotel=.7, Garage=.6 if s > 19 else 0, Setback=.7 * h)
            fl = {"Arcology": 18 + 22 * h, "Campus": 3 + rng.integers(6), "DataCenter": 2 + rng.integers(4), "Hospital": 7 + rng.integers(4), "Garage": 3 + rng.integers(3), "Kiosk": 1, "Hotel": 8 + 12 * k}.get(st, 7 + 34 * h * (.5 + .5 * q))
        elif d == RED:
            st = pick(Shops=2, Row=1.5) if s < 9 else pick(Tenement=3, Shops=1.6 if s < 16 else 0, Corner=1.6, Row=1.4 if s < 15 else 0, Capsule=.8, Slab=1.5 if s > 13 else 0, Garage=.5 if s > 19 else 0, Hotel=.4, Hospital=.25 if s > 24 else 0)
            fl = {"Shops": 1 + rng.integers(3), "Row": 2 + rng.integers(2), "Garage": 3, "Slab": 6 + rng.integers(12), "Hospital": 6, "Hotel": 6 + rng.integers(7)}.get(st, 2 + 9 * q * q + 14 * h)
        elif d == CRYSTAL:
            st = "House" if s < 11 else pick(Villa=3, Court=1.4 if w > 16 else 0, Classic=1.5, House=.7)
            fl = 1 if st == "Kiosk" else 2 + (k > .72)
        else:
            st = pick(Tanks=1, Row=1, DataCenter=.5) if s < 13 else pick(Warehouse=3, Factory=2.1 if w > 18 else .2, Tanks=1, DataCenter=.6, Garage=.5 if s > 19 else 0)
            fl = {"Factory": 2 + rng.integers(4), "Tanks": 2 + rng.integers(3), "Row": 2, "DataCenter": 2 + rng.integers(2)}.get(st, 1 + (k > .3) + (k > .85))
        cap = {"Shops": 24, "Row": 24, "House": 15, "Kiosk": 10, "Corner": 26, "Tenement": 26, "Capsule": 22, "Garage": 38, "Hotel": 30, "Slab": 42}.get(st, 99)
        w, dp = min(w, cap), min(dp, cap)
        if setback or dp < r[4]:  # se arrima a la calle
            x += fx * (r[4] - dp) / 2
            z += fz * (r[4] - dp) / 2
        if st == "Shops" and w > 11 and dp > 10:
            room = R_ARMORY if k < .2 else R_STORE if k < .5 else R_CLINIC if k < .63 else R_BAR if k < .86 else 0
        if st == "Warehouse" and w > 18 and dp > 18 and k < .6:
            room, fl = R_WAREHOUSE, 2
        if st == "Garage":
            room = R_GARAGE
        if st == "Tenement" and w > 14 and dp > 13 and k < .3:
            room = R_LOBBY
        nb = add_building(x, z, w, dp, fx, fz, st, fl, d, room)
        turn = again.get(id(lot), 0)
        if d != CRYSTAL and turn < 3:
            for g in polys(lot.difference(nb["poly"].buffer(max(1.2, gap), join_style="mitre")), 110):
                again[id(g)] = turn + 1
                parcels.append(g)
                keep_alive.append(g)

# Montana: observatorio y miradores
for (mx, mz), nm, st, w, dp, a, o in ((net.M3, "Observatorio Cresta Negra", "Observatory", 30, 28, 2.6, 34), (net.M1, "Mirador de Obsidiana", "Kiosk", 13, 9, 3.3, 21), (net.M2, "Mirador del Cuervo", "Kiosk", 13, 9, 5.5, 17)):
    add_building(mx + math.sin(a) * o, mz + math.cos(a) * o, w, dp, -math.sin(a), -math.cos(a), st, 2 if st == "Observatory" else 1, MOUNTAIN, 0, nm, "mirador")

# ---- 4. Superficies de 2 m ------------------------------------------------------------------------------------------
cell = np.full((1024, 1024), G_WATER, np.uint8)


def paint(p, v, only=None):  # las celdas cuyo centro cae dentro
    for g in polys(p, 0):
        i0, j0, i1, j1 = (int(np.clip(t // 2 + o, 0, 1024)) for t, o in zip(g.bounds, (0, 0, 1, 1)))
        if i1 <= i0 or j1 <= j0:
            continue
        x, z = np.meshgrid(np.arange(i0, i1) * 2 + 1.0, np.arange(j0, j1) * 2 + 1.0)
        m = shapely.contains_xy(g, x, z)
        w = cell[j0:j1, i0:i1]
        w[m if only is None else m & (w == only)] = v


paint(city_area, G_ROAD)
for v, p in surface:
    paint(p, v)
paint(river, G_WATER)
for b in buildings:
    if b["district"] != MOUNTAIN:
        paint(b["poly"], G_BUILDING)
for m, p, _, i in strips:
    paint(strip_poly(p), G_CROSS if m == M_CROSSWALK else G_RURAL if m == M_RURAL else G_ROAD)
for h in hulls:
    if h.centroid.y > np.interp(h.centroid.x, xs, foot_z) - 30:
        paint(h, G_ROAD)
paint(road.buffer(1.5).intersection(river.buffer(3)), G_ROAD, G_WATER)  # los puentes, un poco mas anchos: a 2 m por celda el borde quedaria dentro del carril

# ---- 5. Relieve: carreteras de montana, explanadas de miradores y solares llanos ----------------------------------------
H, foot = red.relief()
yM = {net.M1: 76.0, net.M2: 88.0, net.M3: 96.0, net.T1: 84.0, net.T2: 84.0}


def node_y(n):
    for p, y in yM.items():
        if math.dist(p, nodes[n]) < 7:
            return y
    return float(red.sample(H, *nodes[n]))


rural = []
for i, (a, b, l, h, cls, _) in enumerate(edges):
    if cls == RURAL:
        c = np.array(l.coords)
        s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c, axis=0).T))])
        t = np.clip((s - 24) / (s[-1] - 40), 0, 1)
        rural.append((c, node_y(a) + (node_y(b) - node_y(a)) * (.65 * t + .35 * red.smooth(0, 1, t))))
near, ry = np.full(H.shape, 1e9), np.zeros(H.shape)
for c, y in rural:
    for p, q, y0, y1 in zip(c, c[1:], y, y[1:]):
        dx, dz = q - p
        t = np.clip(((red.GX - p[0]) * dx + (red.GZ - p[1]) * dz) / max(1e-6, dx * dx + dz * dz), 0, 1)
        e = np.hypot(p[0] + dx * t - red.GX, p[1] + dz * t - red.GZ)
        m = e < near
        near[m], ry[m] = e[m], (y0 + (y1 - y0) * t)[m]
wild = red.GZ < foot - 9
over = red.smooth(844, 856, red.GX) * red.smooth(844, 856, 1840 - red.GX)
dz = np.abs(red.GZ - 176)
hill = np.where((dz < 60) & (over > .01), 84 + (13 + 22 * red.smooth(0, 60, 60 - dz)) * over, -99)
H = np.where(wild, np.maximum(H, hill), H)
nr = np.where((over > .01) & (dz < 30), 1e9, near)
H = np.where(wild & (nr < 38), ry + (H - ry) * red.smooth(11.5, 38, nr), H)
for p in (net.M1, net.M2, net.M3):
    e = np.hypot(red.GX - p[0], red.GZ - p[1]) - (44 if p == net.M3 else 28)
    H = np.where(e < 26, yM[p] + (H - yM[p]) * red.smooth(2, 26, e), H)
H = np.where(wild & (nr < 11.5), ry, H)
# Un interior necesita suelo llano, y a ras de su acera
for b in buildings:
    if b["room"]:
        r = math.hypot(b["w"], b["d"]) / 2
        i0, i1, j0, j1 = int((b["x"] - r) // 8), int((b["x"] + r) // 8) + 2, int((b["z"] - r) // 8), int((b["z"] + r) // 8) + 2
        fr = np.array([b["x"] + b["s"] * b["d"] / 2, b["z"] + b["c"] * b["d"] / 2])
        lx = b["c"] * (red.GX[j0:j1, i0:i1] - b["x"]) - b["s"] * (red.GZ[j0:j1, i0:i1] - b["z"])
        lz = b["s"] * (red.GX[j0:j1, i0:i1] - b["x"]) + b["c"] * (red.GZ[j0:j1, i0:i1] - b["z"])
        m = (np.abs(lx) < b["w"] / 2 + 8.2) & (np.abs(lz) < b["d"] / 2 + 8.2)
        b["pad"] = (slice(j0, j1), slice(i0, i1), m)
owner = np.full(H.shape, -1)
group = list(range(len(buildings)))


def root(i):
    while group[i] != i:
        i = group[i]
    return i


for i, b in enumerate(buildings):  # dos solares que comparten vertices quedan a la misma altura
    if b["room"]:
        js, is_, m = b["pad"]
        for o in set(owner[js, is_][m]) - {-1}:
            group[root(o)] = root(i)
        owner[js, is_] = np.where(m, i, owner[js, is_])
rt = np.array([root(i) for i in range(len(buildings))])
own = np.where(owner >= 0, rt[owner], -1)
for g in set(own[own >= 0]):
    m = own == g
    if np.ptp(H[m]) > 4.5:  # demasiado desnivel para allanarlo: esos locales se quedan sin interior
        for i in np.nonzero(rt == g)[0]:
            buildings[i]["room"] = 0
        continue
    lvl = H[m].mean()
    H[m] = lvl
    e = red.gaussian_filter(m.astype(float), 1.3)  # la transicion a la calle, repartida
    k = np.clip(e * 2.2, 0, 1) * (GZ_CITY := (red.GZ > foot + 4))
    H = np.where(m, lvl, H + (lvl - H) * k * .5)
HQ = np.round(H * 64).astype(int)
low = wild & (near < 15) | ((np.abs(red.GZ - foot) < 24) & wild)  # el relieve se dibuja algo hundido bajo las carreteras
HQ = (HQ & ~1) | low
HQ = np.clip(HQ, -2000, 32000).astype(np.int16)
H = HQ / 64.0
gy = lambda x, z: red.sample(H, x, z)
# Montana: que se pisa y que es pared
cx, cz = np.meshgrid(np.arange(1024) * 2 + 1.0, np.arange(1024) * 2 + 1.0)
mount = cz < np.interp(cx, xs, foot_z) - 11.5
g1 = np.hypot(gy(cx - 2, cz) - gy(cx + 2, cz), gy(cx, cz - 2) - gy(cx, cz + 2)) / 4
cell[mount] = np.where(g1[mount] > .95, G_ROCK, G_WILD)
for p in (net.M1, net.M2, net.M3):
    cell[mount & (np.hypot(cx - p[0], cz - p[1]) < (40 if p == net.M3 else 24))] = G_CONCRETE
for m, p, _, i in strips:
    if m == M_RURAL:
        paint(strip_poly(p).buffer(.6), G_RURAL)
cell[(np.abs(cz - 176) < 9) & (cx > 846) & (cx < 994)] = G_ROCK  # encima del tunel no se pasea
cell[mount & (cx < 26) | mount & (cx > 2022) | (cz < 26)] = G_ROCK
for b in buildings:
    if b["y"] == "mirador":
        b["y"] = float(gy(b["x"], b["z"]))
        paint(b["poly"], G_BUILDING)
at = lambda x, z: int(cell[min(1023, max(0, int(z) >> 1)), min(1023, max(0, int(x) >> 1))])
for b in buildings:
    if b["y"] is None:
        u, v = np.meshgrid(np.linspace(-.5, .5, 9) * b["w"], np.linspace(-.5, .5, 9) * b["d"])
        y = gy(b["x"] + b["c"] * u + b["s"] * v, b["z"] - b["s"] * u + b["c"] * v)
        if b["room"] and np.ptp(y) > .25:
            b["room"] = 0
        b["y"] = float(y.min() if b["room"] else y[-1].max())  # la planta baja, a la altura de su acera; el monte tapa lo que sobre

# ---- 6. Viaducto y tunel ----------------------------------------------------------------------------------------------------
decks = [(840, 176, 1000, 176, 84.0, 84.0, 5.0, 1, 0)]
gv = net.gran
s0, s1, ramp = 60.0, gv.length - 60, 150.0
ss = np.linspace(s0, s1, int((s1 - s0) / 21) + 1)
P = np.array([[gv.interpolate(s).x, gv.interpolate(s).y] for s in ss])
base = red.gaussian_filter(gy(P[:, 0], P[:, 1]), 5, mode="nearest")
real = gy(P[:, 0], P[:, 1])
k = red.smooth(0, 1, np.minimum(np.clip((ss - s0) / ramp, 0, 1), np.clip((s1 - ss) / ramp, 0, 1)))
dy = np.where(k < 1, real + (base + 9.5 - real) * k, base + 9.5)
dy[0], dy[-1] = real[0], real[-1]
own_l = shapely.union_all([l for _, _, l, h, cls, nm in edges if nm == "Gran Vía Requiem"])
under = [(l, h) for _, _, l, h, cls, nm in edges if nm != "Gran Vía Requiem"]
for i in range(len(ss) - 1):
    pil = dy[i] - real[i] > 5 and own_l.distance(Point(P[i])) < 3.5 and all(l.distance(Point(P[i])) > h + 2.4 for l, h in under) and at(*P[i]) != G_WATER
    decks.append((*P[i], *P[i + 1], dy[i], dy[i + 1], 6.6, 0, int(pil)))
ends = [min(range(N), key=lambda n: math.dist(nodes[n], gv.coords[e])) for e in (0, -1)]
hw = [(nodes[ends[0]][0], float(gy(*nodes[ends[0]])), nodes[ends[0]][1])] + [(p[0], y, p[1]) for p, y in zip(P, dy)] + [(nodes[ends[1]][0], float(gy(*nodes[ends[1]])), nodes[ends[1]][1])]

# ---- 7. Malla del suelo ------------------------------------------------------------------------------------------------------
tris = []  # (material, muro, 3 x [x, z, u, v, alto])
SC = {M_ASPHALT: 10, M_SIDEWALK: 4, M_PLAZA: 7, M_PARK: 9, M_YARD: 8, M_CONCRETE: 9}


def flat(m, poly):
    sc = SC[m]
    for p in polys(snap(poly), .02):
        for t in shapely.constrained_delaunay_triangles(p).geoms:
            tris.append((m, 0, [(x, z, x / sc, z / sc, 0) for x, z in list(t.exterior.coords)[:3]]))


for m, p in ground:
    flat(m, p)
for p in polys(snap(land.difference(road)), .02):  # huecos diminutos entre piezas de calzada
    if p.area <= 14:
        flat(M_ASPHALT, p)
for h in hulls:
    if h.centroid.y > np.interp(h.centroid.x, xs, foot_z) - 30:
        flat(M_ASPHALT, h)
    else:
        for t in shapely.constrained_delaunay_triangles(h).geoms:
            tris.append((M_ASPHALT, 0, [(x, z, x / 10, z / 10, 0) for x, z in list(t.exterior.coords)[:3]]))
rnd = lambda p: (round(p[0] * 32) / 32, round(p[1] * 32) / 32)
for m, pairs, rep, i in strips:
    w = 1 if m != M_CROSSWALK else math.dist(pairs[0][1], pairs[0][2]) / 4
    s00 = pairs[0][0]
    for (sa, la, ra), (sb, lb, rb) in zip(pairs, pairs[1:]):
        va, vb = (sa - (s00 if m == M_CROSSWALK else 0)) / rep, (sb - (s00 if m == M_CROSSWALK else 0)) / rep
        la, ra, lb, rb = map(rnd, (la, ra, lb, rb))
        q = [(*la, 0, va, 0), (*ra, w, va, 0), (*rb, w, vb, 0), (*lb, 0, vb, 0)]
        tris += [(m, 0, [q[0], q[1], q[2]]), (m, 0, [q[0], q[2], q[3]])]


def wall(m, line, toward):
    """Muro a lo largo de una linea; `toward(p)` dice hacia que lado mira."""
    c = [rnd(p) for p in line.coords]
    s = 0
    for a, b in zip(c, c[1:]):
        L = math.dist(a, b)
        if L < .06:
            continue
        n = ((b[1] - a[1]) / L, -(b[0] - a[0]) / L)
        if not toward(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2), n):
            a, b = b, a
        q = [(*a, s / 4, 1, 0), (*a, s / 4, 0, 1), (*b, (s + L) / 4, 1, 0), (*b, (s + L) / 4, 0, 1)]
        tris.extend([(m, 1, [q[0], q[2], q[3]]), (m, 1, [q[0], q[3], q[1]])])
        s += L


lines_of = lambda g: [l for l in getattr(g, "geoms", [g]) if l.geom_type == "LineString" and l.length > .1]
road_p = shapely.prepared.prep(road.buffer(.2))
land_all = shapely.union_all([land, road])
land_p = shapely.prepared.prep(land_all)
rb = road.buffer(.12)
for blk in blocks:
    for r in [blk.exterior] + list(blk.interiors):
        for l in lines_of(shapely.line_merge(r.intersection(rb)) if r.intersects(rb) else LineString()):
            wall(M_CURB, l, lambda p, n: road_p.contains(Point(p[0] + n[0] * .5, p[1] + n[1] * .5)))
        for l in lines_of(shapely.line_merge(r.difference(rb))):
            zm = l.centroid
            if zm.y > np.interp(zm.x, xs, foot_z) - 4:
                wall(M_QUAY, l, lambda p, n: not land_p.contains(Point(p[0] + n[0] * .4, p[1] + n[1] * .4)))
for l in lines_of(road.boundary.intersection(river.buffer(.5))):  # barandas de los puentes, por las dos caras
    wall(M_PARAPET, l, lambda p, n: road_p.contains(Point(p[0] + n[0] * .5, p[1] + n[1] * .5)))
    wall(M_QUAY, l, lambda p, n: not road_p.contains(Point(p[0] + n[0] * .5, p[1] + n[1] * .5)))
mat = np.array([t[0] for t in tris])
wal = np.array([t[1] for t in tris])
T = np.array([t[2] for t in tris], float)  # n x 3 x 5
for it in range(7):  # parte las aristas donde el relieve se separa del triangulo; el criterio solo mira la arista: sin grietas
    A, B = T[:, [0, 1, 2]], T[:, [1, 2, 0]]
    L = np.hypot(A[..., 0] - B[..., 0], A[..., 1] - B[..., 1])
    ya, yb = gy(A[..., 0], A[..., 1]), gy(B[..., 0], B[..., 1])
    err = np.max([np.abs(gy(A[..., 0] * (1 - k) + B[..., 0] * k, A[..., 1] * (1 - k) + B[..., 1] * k) - ya * (1 - k) - yb * k) for k in (.25, .5, .75)], axis=0)
    split = ((err > .11) & (L > 6)) | (L > 34)
    if not split.any():
        break
    M = (A + B) / 2
    M[..., :2] = np.round(M[..., :2] * 32) / 32
    keep = ~split.any(1)
    nt, nm, nw = [T[keep]], [mat[keep]], [wal[keep]]
    for i in np.nonzero(~keep)[0]:
        s = split[i]
        v, m = T[i], M[i]
        k = int(s.sum())
        if k == 3:
            o = [[v[0], m[0], m[2]], [m[0], v[1], m[1]], [m[2], m[1], v[2]], [m[0], m[1], m[2]]]
        elif k == 1:
            e = int(np.argmax(s))
            a, b, c = v[e], v[(e + 1) % 3], v[(e + 2) % 3]
            o = [[a, m[e], c], [m[e], b, c]]
        else:
            e = int(np.argmin(s))  # arista entera: a-b
            a, b, c, mbc, mca = v[e], v[(e + 1) % 3], v[(e + 2) % 3], m[(e + 1) % 3], m[(e + 2) % 3]
            o = [[a, b, mbc], [a, mbc, mca], [mca, mbc, c]]
        nt.append(np.array(o)), nm.append(np.full(len(o), mat[i])), nw.append(np.full(len(o), wal[i]))
    T, mat, wal = np.concatenate(nt), np.concatenate(nm), np.concatenate(nw)
print('triangulos por material', np.bincount(mat, minlength=13))
# Sentido: visto desde arriba (o desde fuera, en los muros, que ya vienen orientados)
cr = (T[:, 1, 0] - T[:, 0, 0]) * (T[:, 2, 1] - T[:, 0, 1]) - (T[:, 2, 0] - T[:, 0, 0]) * (T[:, 1, 1] - T[:, 0, 1])
fl = (wal == 0) & (cr > 0)
T[fl] = T[fl][:, [0, 2, 1]]
T = T[(wal == 1) | (np.abs(cr) > 1e-4)]
mat, wal = mat[(wal == 1) | (np.abs(cr) > 1e-4)], wal[(wal == 1) | (np.abs(cr) > 1e-4)]
mid = T[:, :, :2].mean(1)
sec = np.clip(mid[:, 1] // 128, 0, 15).astype(int) * 16 + np.clip(mid[:, 0] // 128, 0, 15).astype(int)
VB, IB, PB, partof = bytearray(), bytearray(), bytearray(), [0]


def compact(idx, most=40., least=24):  # trozos de unos 40 m: lo que queda fuera de la vista o tapado se descarta sin tocar sus vertices
    lo, hi = T[idx, :, :2].min((0, 1)), T[idx, :, :2].max((0, 1))
    if len(idx) < least or (hi - lo).max() < most:
        return [idx]
    k = int((hi - lo)[1] > (hi - lo)[0])
    o = idx[np.argsort(mid[idx, k], kind="stable")]
    h = len(o) // 2
    return compact(o[:h], most, least) + compact(o[h:], most, least)


nparts = nverts = 0
for s in range(256):
    for m in range(13):
        idx = np.nonzero((sec == s) & (mat == m))[0]
        if not len(idx):
            continue
        group, gidx = {}, []

        def flush():
            global nparts, nverts
            if not gidx:
                return
            v = np.array(list(group))
            u0 = np.floor((v[:, 2].min() + v[:, 2].max()) / 2), np.floor((v[:, 3].min() + v[:, 3].max()) / 2)
            uv = np.clip(np.round((v[:, 2:4] - u0) * 1024), -32767, 32767).astype(int)
            PB.extend(struct.pack("<IIHHBBH", nverts, len(IB), len(v), len(gidx) // 3, m, int(m >= M_CURB), 0))
            for a, b in zip(v, uv):
                VB.extend(struct.pack("<HHhh", min(65535, max(0, round(a[0] * 32))), min(65535, max(0, round(a[1] * 32))), b[0], b[1]))
            IB.extend(bytes(gidx))
            nverts += len(v)
            nparts += 1
            group.clear(), gidx.clear()
        for piece in compact(idx):
          for t in piece:
              if m >= M_CURB:  # vertices por parejas abajo/arriba: se guardan los dos de cada punto
                  keys = []
                  for x, z, u, vv, top in T[t]:
                      base = (x, z, round(u, 4), 1.0, 0.0)
                      keys.append((base, int(top)))
                  if len(group) + 6 > 200:
                      flush()
                  for base, top in keys:
                      if base not in group:
                          n = len(group)
                          group[base] = n
                          group[(base[0], base[1], base[2], 0.0, 1.0)] = n + 1
                      gidx.append(group[base] + top)
              else:
                  if len(group) + 3 > 200:
                      flush()
                  for x, z, u, vv, _ in T[t]:
                      kk = (x, z, round(u, 4), round(vv, 4), 0.0)
                      gidx.append(group.setdefault(kk, len(group)))
          flush()
    partof.append(nparts)

# ---- 8. Mobiliario y sitios -----------------------------------------------------------------------------------------------------
reach = np.isin(cell, (G_ROAD, G_CROSS))  # celdas a las que se llega andando desde la calle
walk = ~np.isin(cell, (G_BUILDING, G_WATER, G_ROCK))
from scipy.ndimage import label  # noqa: E402
lab, _ = label(walk)
main_l = np.bincount(lab[reach]).argmax()
used = set()


def free(x, z, r=2.4):
    k = (int(x / r), int(z / r))
    if k in used:
        return False
    used.add(k)
    return True


for x, z, *_ in props:
    free(x, z)
for i, (a, b, l, h, cls, name) in enumerate(edges):
    if cls == TUNNEL:
        continue
    ra, rb = trim[i][0] + 5, trim[i][1] + 5
    step = 36.0 if cls == RURAL else 15.0
    for k, s in enumerate(np.arange(ra, l.length - rb, step)):
        for sd in (1, -1):
            x, z = offset(l, s, sd * (h + .95))
            ix, iz = offset(l, s, 0)
            yaw = math.atan2(ix - x, iz - z)
            if cls == RURAL:
                if (sd > 0) == (k % 2 == 0):
                    prop(x, z, "Lamp", yaw)
                continue
            if at(x, z) == G_SIDEWALK or at(x, z) == G_PLAZA:
                if free(x, z):
                    dd, f = net.district(x, z), rng.random()
                    if (k + (sd > 0)) % 2 == 0:
                        prop(x, z, "Lamp", yaw, 1, dd % 4)
                    elif h > 6 and f < .17 and dd != INDUSTRIAL:
                        prop(x, z, "HoloAd" if f < .1 else "Billboard", yaw, 1, int(rng.integers(8)))
                    elif f < .27:
                        prop(x, z, "Bench", yaw)
                    elif f < .38 and dd != CRYSTAL:
                        prop(x, z, "Vending", yaw, 1, int(rng.integers(4)))
                    elif f < .50:
                        prop(x, z, "Bin", yaw)
                    elif f < .68:
                        prop(x, z, "Palm" if dd == CRYSTAL else "Bollard" if dd == INDUSTRIAL else "Planter", yaw, 1, int(rng.integers(3)))
                    elif f < .73 and h > 6:
                        prop(x, z, "Shelter", yaw)
                    elif f < .79:
                        prop(x, z, "Sign", yaw, 1, int(rng.integers(4)))
                if 4 < h < 6 and rng.random() < .27:
                    px, pz = offset(l, s + 5, sd * (h - 1.02))
                    qx, qz = offset(l, min(l.length, s + 6), sd * (h - 1.02))
                    if at(px, pz) == G_ROAD:
                        spots.append([px, 0, pz, math.atan2(qx - px, qz - pz) + (0 if sd < 0 else math.pi), PARK_SPOT, 0])
signals = [len(arms[n]) > 2 and sum(edges[e][3] > 6 for e, _ in arms[n]) >= 3 for n in range(N)]
for n in range(N):
    if signals[n]:
        for e, end in arms[n]:
            l, h = away(e, end), edges[e][3]
            x, z = offset(l, min(l.length * .4, trim[e][end] + .5), -(h + .8))
            c = l.interpolate(trim[e][end] + 12)
            if at(x, z) == G_SIDEWALK:
                prop(x, z, "Signal", math.atan2(c.x - x, c.y - z))
for bi, b in enumerate(buildings):
    f, r = np.array([b["s"], b["c"]]), np.array([b["c"], -b["s"]])
    c, w, d = np.array([b["x"], b["z"]]), b["w"], b["d"]
    door = c + f * (d / 2 + 1.5)
    ok = lab[int(door[1]) >> 1, int(door[0]) >> 1] == main_l
    if b["room"] and not ok:
        b["room"] = 0
    if b["room"]:
        y = b["y"] + CURB
        spots.append([*door[:1], y, door[1], math.atan2(-f[0], -f[1]), DOOR, bi])
        b["crates"] = 3 if b["room"] == R_WAREHOUSE else 1 if b["room"] == R_GARAGE else 2
        if b["room"] == R_GARAGE:
            for k in range(3):
                p = c + r * w * ((k + .5) / 3 - .5)
                spots.append([p[0], y, p[1], math.atan2(f[0], f[1]), PARK_SPOT, 1])
        if b["room"] in (R_LOBBY, R_WAREHOUSE) and rng.random() < .7:
            p = c - f * (d / 2 - 2.0) + r * (w * .24 if b["room"] == R_WAREHOUSE else 0)
            spots.append([p[0], y, p[1], math.atan2(f[0], f[1]), TERMINAL, bi])
    for k in range(3):
        if rng.random() < (.7 if b["district"] == CRYSTAL else .4):
            continue
        s, u = int(rng.integers(1, 4)), rng.uniform(-.35, .35)
        n, t, D, W = (-f, r, d, w) if s == 2 else (r, f, w, d) if s == 1 else (-r, f, w, d)
        p = c + n * (D / 2 + 1.2) + t * W * u
        g = at(*p)
        if g not in (G_PLAZA, G_YARD, G_CONCRETE, G_PARK) or not free(*p) or at(*(p + n)) == G_BUILDING:
            continue
        yaw = math.atan2(n[0], n[1])
        if g == G_PARK:
            prop(*(p + n * 1.5), "Palm" if rng.random() < .5 else "Tree", yaw, rng.uniform(.7, 1.1), int(rng.integers(3)))
        elif b["district"] == INDUSTRIAL:
            prop(*(p + n * .7), str(rng.choice(["Container", "Pipes", "Drum", "Crates"])), yaw + math.pi / 2, 1, int(rng.integers(4)))
        else:
            prop(*p, str(rng.choice(["Dumpster", "Crates", "Pipes", "Drum", "Dumpster"])), yaw, 1, int(rng.integers(4)))
        e = p + t * 2.2
        if rng.random() < .13 and at(*e) == g and lab[int(e[1]) >> 1, int(e[0]) >> 1] == main_l:
            spots.append([e[0], float(gy(*e)) + CURB, e[1], yaw, CRATE, 0])
for k in range(1100):
    x, z = rng.uniform(40, 2008), rng.uniform(36, 520)
    if at(x, z) == G_WILD and red.sample(near, x, z) > 10:
        prop(x, z, "Pine" if rng.random() < .76 else "Rock" if rng.random() < .85 else "Dish", rng.uniform(0, 6), rng.uniform(.7, 1.4), int(rng.integers(3)))
for p, nm in ((net.M1, "Mirador de Obsidiana"), (net.M2, "Mirador del Cuervo"), (net.M3, "Observatorio Cresta Negra")):
    spots.append([p[0] + 9, yM[p], p[1] + 12, 0, POI, text(nm)])
for s in spots:
    if s[4] in (PARK_SPOT, POI) and s[1] == 0:
        s[1] = float(gy(s[0], s[2])) + (CURB if at(s[0], s[2]) in range(G_SIDEWALK, G_CONCRETE + 1) else 0)

# ---- 9. Rutas -------------------------------------------------------------------------------------------------------------------------
pts, eout, narm, nout = [], [], [], []
dense = lambda l: list(shapely.segmentize(l, 13).coords)  # la cota se guarda por puntos: que sigan el relieve
alle = [(a, b, [(x, float(gy(x, z)), z) for x, z in dense(l)], h, cls, n) for a, b, l, h, cls, n in edges]
for i, (a, b, c, h, cls, n) in enumerate(alle):
    if cls == TUNNEL:
        alle[i] = (a, b, [(x, 84.0, z) for x, _, z in c], h, cls, n)
alle.append((ends[0], ends[1], hw, 6.2, HIGHWAY, "Autopista Requiem"))
arms[ends[0]].append((len(edges), 0)), arms[ends[1]].append((len(edges), 1))
wgt = {}
for i, (a, b, c, h, cls, n) in enumerate(alle):
    s, first = 0.0, len(pts)
    for j, p in enumerate(c):
        if j:
            s += math.hypot(p[0] - c[j - 1][0], p[2] - c[j - 1][2])
        pts.append((*p, s))
    eout.append((a, b, first, len(c), s, h, 2 if h > 6 else 1, cls, text(n)))
    k = s * {HIGHWAY: .55, RURAL: 1.15}.get(cls, .85 if h > 6 else 1)
    for u, v in ((a, b), (b, a)):
        if (u, v) not in wgt or wgt[(u, v)][0] > k:
            wgt[(u, v)] = (k, i)
m = csr_matrix(([w for w, _ in wgt.values()], list(zip(*wgt))), shape=(N, N))
dist, pred = dijkstra(m, return_predecessors=True)  # pred[to][v]: siguiente cruce desde v hacia `to` (grafo simetrico)
nxt = np.full((N, N), 255, np.uint8)
for v in range(N):
    slot = {(eout[e][1] if end == 0 else eout[e][0], e): j for j, (e, end) in enumerate(arms[v])}
    for to in range(N):
        if to != v and pred[to][v] >= 0:
            nxt[v, to] = slot[(pred[to][v], wgt[(v, pred[to][v])][1])]
assert np.isfinite(dist).all(), "hay cruces sin conectar"
for n in range(N):
    y = 84.0 if any(math.dist(p, nodes[n]) < 7 for p in (net.T1, net.T2)) else float(gy(*nodes[n]))
    nout.append((nodes[n][0], y, nodes[n][1], len(narm), len(arms[n]), int(signals[n]), node_r[n]))
    narm += [(e, end) for e, end in arms[n]]

# ---- 10. Escritura --------------------------------------------------------------------------------------------------------------------------
props = [p for p in props if at(p[0], p[1]) not in (G_ROAD, G_CROSS, G_WATER, G_BUILDING, G_RURAL)]
so = lambda p: int(p[1]) // 128 * 16 + int(p[0]) // 128
props.sort(key=so)
propof = np.searchsorted([so(p) for p in props], np.arange(257))
dmap = bytes(net.district(x * 32 + 16, z * 32 + 16) for z in range(64) for x in range(64))
ps = [bytes((cell[:, 0::2] | cell[:, 1::2] << 4).astype(np.uint8).tobytes()), HQ.tobytes(),
      b"".join(struct.pack("<5f6BHI", b["x"], b["z"], b["y"], b["c"], b["s"], int(b["w"] * 2), int(b["d"] * 2), b["floors"], b["style"], b["district"], b["room"], b["name"], b["seed"]) for b in buildings),
      bytes(VB), bytes(IB), bytes(PB), np.array(partof, np.uint32).tobytes(),
      b"".join(struct.pack("<3fHBBf", *n) for n in nout), b"".join(struct.pack("<HBB", e, end, 0) for e, end in narm), b"".join(struct.pack("<HHHHffBBH", *e) for e in eout), np.array(pts, np.float32).tobytes(), nxt.tobytes(),
      b"".join(struct.pack("<7fBBH", *d, 0) for d in decks), b"".join(struct.pack("<HHBBBB", round(x * 32), round(z * 32), k, round(y / 2 / math.pi * 256) % 256, round(s * 64), v) for x, z, k, y, s, v in props), propof.astype(np.uint32).tobytes(),
      b"".join(struct.pack("<4fHH", *s) for s in spots), dmap, bytes(texts)]
size = [1, 2, 32, 8, 1, 16, 4, 20, 4, 20, 16, 1, 32, 8, 4, 20, 1, 1]
out, table = bytearray(16 + 8 * len(ps)), b""
for p, z in zip(ps, size):
    out += b"\0" * (-len(out) % 8)
    assert len(p) % z == 0
    table += struct.pack("<II", len(out), len(p) // z)
    out += p
out[16:16 + len(table)] = table
out[:16] = struct.pack("<IIII", 0x3143524E, 4, len(out), zlib.crc32(out[16 + len(table):]))
open(sys.argv[1], "wb").write(out)

# ---- 11. Que tan organica es ---------------------------------------------------------------------------------------------------------------------
B, W = [], []
for a, b, l, h, cls, _ in edges:
    c = np.array(l.coords)
    if cls in (STREET, AVENUE):
        B += [math.degrees(math.atan2(*(q2 - q1))) for q1, q2 in zip(c, c[1:])]
        W += [math.dist(q1, q2) for q1, q2 in zip(c, c[1:])]
bend = [l.length / max(1, math.dist(l.coords[0], l.coords[-1])) for _, _, l, _, cls, _ in edges if cls in (STREET, AVENUE)]
ar = np.array([p.area for p in blocks if loop.contains(p.representative_point()) and p.area > 400])
yaw = np.degrees(np.arctan2([b["s"] for b in buildings], [b["c"] for b in buildings]))
print(f"{len(out) / 1024:.0f} KB; {N} cruces, {len(eout)} tramos, {sum(e[4] for e in eout) / 1000:.1f} km; {len(blocks)} manzanas, {len(buildings)} edificios, {parks} parques, {lotpark} aparcamientos; {len(props)} objetos, {len(spots)} sitios; suelo: {len(T)} triangulos, {nverts} vertices, {nparts} grupos")
print(f"organica: orden del callejero {red.entropy(B, W):.3f} (cuadricula = 1), orden de los edificios {red.entropy(yaw, np.ones(len(yaw))):.3f}; {100 * np.mean(np.array(bend) > 1.004):.0f} % de tramos curvos; manzanas de {np.percentile(ar, 5):.0f} a {np.percentile(ar, 95):.0f} m2 (variacion {ar.std() / ar.mean():.2f}); desnivel urbano {np.ptp([n[1] for n in nout if n[2] > 480]):.0f} m")
if len(sys.argv) > 2:
    pal = np.array([[30, 46, 34], [70, 66, 74], [70, 72, 88], [130, 130, 150], [104, 102, 122], [84, 80, 104], [36, 92, 62], [80, 66, 62], [98, 96, 100], [16, 44, 96], [200, 80, 180], [96, 88, 70]], float)
    im = pal[cell]
    yy = gy(cx, cz)
    sh = np.clip(1 + (gy(cx - 2, cz - 2) - gy(cx + 2, cz + 2)) * .16, .45, 1.6)
    img = Image.fromarray(np.clip(im * sh[..., None], 0, 255).astype(np.uint8))
    d3 = ImageDraw.Draw(img)
    for b in buildings:
        v = min(255, 70 + b["floors"] * 5)
        col = {NEO: (v, 60, v), CRYSTAL: (240, 220, 170), RED: (v + 30, 80, 70), INDUSTRIAL: (150, 140, 90), CORPORATE: (60, v, v + 20)}.get(b["district"], (220, 220, 220))
        d3.polygon([(x / 2, z / 2) for x, z in b["poly"].exterior.coords], fill=tuple(min(255, int(t)) for t in col))
    for dk in decks:
        d3.line((dk[0] / 2, dk[1] / 2, dk[2] / 2, dk[3] / 2), fill=(255, 190, 90), width=4)
    img.save(sys.argv[2])
