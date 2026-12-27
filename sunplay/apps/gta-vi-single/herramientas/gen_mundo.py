#!/usr/bin/env python3
"""Fabrica mundo.bin: los 14 km2 de GTA VI The Single Edition.   gen_mundo.py SALIDA/mundo.bin [mapa.png]

Orden: terreno, agua, calles, autopistas y puentes, parcelas, edificios, mobiliario, sitios y rutas. Todo sale de una
semilla fija. El archivo lleva un indice que la consola tiene siempre en memoria y 64 sectores sueltos (suelo, alturas y
superficies) que se leen al acercarse. El formato esta en src/mundo.h y la revision, en sim/auditar.cpp."""
import math
import struct
import sys
import zlib
import numpy as np
import shapely
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter, label
from shapely import LineString, Point, Polygon, box
from shapely.affinity import rotate
import catalogo
import red
from red import (AVENUE, BEACH, BRIDGE, CELL, DOWNTOWN, FINANCIAL, FOREST, HC, HIGHWAY, INDUSTRIAL, MOUNTAIN, NC, NH, PARKS, RAMP, RESIDENTIAL, RURAL, S, SECTOR, STREET, SUB, SUBURB, TUNNEL, WATERS)

rng = np.random.default_rng(20261227)
G_WILD, G_ROCK, G_ROAD, G_CROSS, G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE, G_WATER, G_BUILDING, G_RURAL, G_SAND, G_FOREST, G_MARSH, G_RUNWAY = range(16)
M_STREET, M_AVENUE, M_ASPHALT, M_CROSSWALK, M_SIDEWALK, M_PLAZA, M_PARK, M_YARD, M_CONCRETE, M_RURAL, M_CURB, M_QUAY, M_PARAPET, M_RUNWAY = range(14)
STYLES = "Tower Twin Octagon Fins Cross Slab Corner Deco Motel Walkup Row House Bungalow Villa Court Mall Shops Hotel Hospital Civic Warehouse Factory Tanks Garage Office Church Hangar Terminal Control Stilt Gas Lookout Kiosk Boatyard".split()
ST = {n: i for i, n in enumerate(STYLES)}
PROPS = "Lamp Lamp2 Palm0 Palm1 Tree Tree2 Pine Bush Bench Bin Hydrant Signal Stop BusStop Pole Fence Container Tank Crane Umbrella Fountain Rock Table Sign Chimney Boat Kiosk Barrier Pool Swing Hedge Lighthouse Billboard Cone".split()
PK = {n: i for i, n in enumerate(PROPS)}
CURB = .16
snap = lambda g: shapely.set_precision(g, 1 / 32)
SUBS = int(S / SUB)


def polys(g, least=1.0):
    return [p for p in getattr(g, "geoms", [g]) if p.geom_type == "Polygon" and p.area > least]


# ---- 1. Red de calles -------------------------------------------------------------------------------------
net = red.Net(np.random.default_rng(6))
net.extra = []
nodes, edges, HW = net.build()
BASE = len(edges)
arms = [[] for _ in nodes]
for i, e in enumerate(edges):
    arms[e[0]].append((i, 0)), arms[e[1]].append((i, 1))
H, dm, mtnmask = red.relief()
gy = lambda x, z: red.sample(H, x, z)


def away(e, end):
    l = edges[e][2]
    return l if end == 0 else LineString(list(l.coords)[::-1])


def offset(l, s, o):  # punto a `s` metros, desplazado `o` a la izquierda de la marcha
    a, b = l.interpolate(max(0, s - .4)), l.interpolate(min(l.length, s + .4))
    p, L = l.interpolate(s), max(1e-6, math.hypot(b.x - a.x, b.y - a.y))
    return p.x + (b.y - a.y) / L * o, p.y - (b.x - a.x) / L * o


# ---- 2. Autopistas, enlaces y rampas: un grafo aparte que se cose a las calles ----------------------------------
def nearest_node(p, tol=30):
    k = min(range(len(nodes)), key=lambda i: math.dist(nodes[i], p))
    assert math.dist(nodes[k], p) < tol, ("sin cruce cerca de", p, nodes[k])
    return k


air = {}            # cruce elevado -> (autopista, distancia)
profile = {}        # autopista -> (distancias, cotas)
for k, (name, l) in enumerate(HW):
    s = np.arange(0, l.length + 6, 6.0)
    s = np.minimum(s, l.length)
    P = np.array([l.interpolate(q).coords[0] for q in s])
    g = np.maximum(gaussian_filter(gy(P[:, 0], P[:, 1]), 9, mode="nearest"), 1.7)
    if k == 0:      # sube tras el cruce con la carretera del norte, pasa por encima del otro eje y baja al puerto
        up = red.smooth(20, 170, s) * (1 - red.smooth(l.length - 175, l.length - 18, s))
        c = l.project(Point(2145, 2690))
        e = 7.6 * up + 6.6 * red.smooth(c - 175, c - 45, s) * (1 - red.smooth(c + 45, c + 150, s))
    else:           # a ras de suelo por los pantanos; elevada desde el poligono industrial
        x = P[:, 0]
        e = 7.6 * red.smooth(700, 880, x) * (1 - red.smooth(3318, 3396, x)) + 3 * red.smooth(2900, 2990, x) * (1 - red.smooth(3110, 3190, x))
        e = np.where(x < 860, np.maximum(e, .14), e)
    y = gaussian_filter(g + e, 1.2, mode="nearest")
    y[0], y[-1] = gy(*P[0]) + .03, gy(*P[-1]) + .03
    y = np.minimum(y, np.minimum(y[0] + (.09 if k == 0 else .05) * s, y[-1] + .09 * (l.length - s)))     # sin rampas bruscas en los extremos
    profile[k] = (s, y)
hy = lambda k, s: float(np.interp(s, *profile[k]))
hw_nodes = {0: [], 1: []}


def hwnode(k, s):
    for q, n in hw_nodes[k]:
        if abs(q - s) < 34:
            return n
    p = HW[k][1].interpolate(s)
    nodes.append((p.x, p.y)), arms.append([])
    n = len(nodes) - 1
    hw_nodes[k].append((s, n))
    air[n] = (k, s)
    return n


for k, (name, l) in enumerate(HW):  # los extremos son cruces de la red normal
    hw_nodes[k] += [(0.0, nearest_node(l.coords[0])), (l.length, nearest_node(l.coords[-1]))]
one_way, deck_edges = set(), {}     # tramo -> (puntos con cota, media anchura, clase de tablero)


def add_edge(a, b, pts, half, cls, name, oneway=False):
    edges.append([a, b, LineString([(p[0], p[1]) for p in pts]), half, cls, name])
    i = len(edges) - 1
    arms[a].append((i, 0)), arms[b].append((i, 1))
    if oneway:
        one_way.add(i)
    return i


def frame(k, s):
    l = HW[k][1]
    a, b = np.array(l.interpolate(max(0, s - 3)).coords[0]), np.array(l.interpolate(min(l.length, s + 3)).coords[0])
    f = (b - a) / np.hypot(*(b - a))
    return np.array(l.interpolate(s).coords[0]), f, np.array([-f[1], f[0]])


ramps = []          # (tramo, linea, cotas)


def ramp(k, s0, d, target, s1=None, k1=None, d1=None, name=""):
    """Sale (o entra, si target es el origen) siempre por la derecha de la marcha `d` (+1 o -1)."""
    raise NotImplementedError


def ramp_line(pts, step=8):
    return red.curve(pts, step)


for hw, c, reach, side, p, f, right, up, down in net.ramps:
    k = 0 if hw is net.h1 else 1
    for d in (1, -1):
        R = right * d
        t = p + R * (side + 9)
        # cruce de la avenida mas cercano al lado de ese sentido
        cand = [i for i in range(len(nodes)) if i not in air and math.dist(nodes[i], t) < 75 and (np.array(nodes[i]) - p) @ R > 14 and abs((np.array(nodes[i]) - p) @ f) < 26 and len(arms[i]) >= 3 or i not in air and math.dist(nodes[i], t) < 14]
        assert cand, ("rombo sin cruce", p, d)
        n = min(cand, key=lambda i: math.dist(nodes[i], t))
        T = np.array(nodes[n])
        off = (T - p) @ R
        for leave in (True, False):
            # salida: antes del cruce segun la marcha; entrada: despues
            s = c - d * reach if leave else c + d * reach
            m = hwnode(k, s)
            sm = air[m][1]
            along = lambda q, o: np.array(HW[k][1].interpolate(sm + (1 if leave else -1) * d * q).coords[0]) + frame(k, sm)[2] * d * o
            L = abs(sm - c)
            pts = [nodes[m], along(13, 5.4), along(38, 8.4), along(min(72, L * .5), min(17, off * .7)), along(L - 34, off * .97), tuple(T)]
            y0, y1 = hy(k, sm + (1 if leave else -1) * d * 30), float(gy(*T)) + .03
            if not leave:
                pts = pts[::-1]
            l = LineString([tuple(q) for q in ramp_line(pts).coords])
            e = add_edge(m if leave else n, n if leave else m, list(l.coords), 3.4, RAMP, "Enlace " + HW[k][0].split()[-1], True)
            ramps.append((e, k, leave, y0, y1, sm, d))
# Enlace entre las dos autopistas: cuatro ramas de giro a la derecha
c1, c2 = net.h1.project(Point(2145, 2690)), net.h2.project(Point(2145, 2690))
for (ka, sa, da), (kb, sb, db) in (((0, c1 - 112, 1), (1, c2 - 128, -1)), ((1, c2 - 128, 1), (0, c1 + 112, 1)), ((0, c1 + 112, -1), (1, c2 + 128, 1)), ((1, c2 + 128, -1), (0, c1 - 112, -1))):
    a, b = hwnode(ka, sa), hwnode(kb, sb)
    sa, sb = air[a][1], air[b][1]
    pa = lambda q, o: np.array(HW[ka][1].interpolate(sa + da * q).coords[0]) + frame(ka, sa)[2] * da * o
    pb = lambda q, o: np.array(HW[kb][1].interpolate(sb - db * q).coords[0]) + frame(kb, sb)[2] * db * o
    X = np.array(HW[0][1].interpolate(c1).coords[0])
    mid = X + (frame(ka, sa)[2] * da + frame(kb, sb)[2] * db) * 38
    l = ramp_line([nodes[a], pa(13, 5.4), pa(36, 8.6), mid, pb(36, 8.6), pb(13, 5.4), nodes[b]])
    e = add_edge(a, b, list(l.coords), 3.4, RAMP, "Enlace del Sol", True)
    ramps.append((e, None, None, hy(ka, sa + da * 30), hy(kb, sb - db * 30), None, None))
for k, (name, l) in enumerate(HW):
    q = sorted(hw_nodes[k])
    for (s0, a), (s1, b) in zip(q, q[1:]):
        g = shapely.ops.substring(l, s0, s1)
        c = [nodes[a]] + [p for p in g.coords[1:-1] if min(math.dist(p, nodes[a]), math.dist(p, nodes[b])) > 5] + [nodes[b]]
        add_edge(a, b, c, 8.6, HIGHWAY, name)
N = len(nodes)

# ---- 3. Bocas de los cruces y calzadas -------------------------------------------------------------------------------
trim = [[0.0, 0.0] for _ in edges]
hulls, node_r = [], [6.0] * N
for n in range(N):
    if n in air:
        for e, end in arms[n]:
            trim[e][end] = 12.0 if edges[e][4] == RAMP else 4.0
        node_r[n] = 9.0
        continue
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
    c = [s0] + [s for s in (l.project(Point(p)) for p in l.coords[1:-1]) if s0 + 1.5 < s < s1 - 1.5] + [s1]
    return [(s, offset(l, s, o0), offset(l, s, o1)) for s in c]


strips = []         # (material, pares, repeticion, tramo)
for i, (a, b, l, h, cls, name) in enumerate(edges):
    if cls in (TUNNEL, HIGHWAY, RAMP, BRIDGE):
        continue
    s0, s1 = trim[i][0], l.length - trim[i][1]
    if s1 - s0 < 1:
        continue
    zebra = cls in (STREET, AVENUE) and s1 - s0 > 24
    z0, z1 = zebra and len(arms[a]) > 2, zebra and len(arms[b]) > 2
    if z0:
        strips.append((M_CROSSWALK, strip(l, s0, s0 + 3.4, h, -h), 3.4, i)); s0 += 3.4
    if z1:
        strips.append((M_CROSSWALK, strip(l, s1 - 3.4, s1, h, -h), 3.4, i)); s1 -= 3.4
    strips.append((M_RURAL if cls == RURAL else M_AVENUE if h > 6 else M_STREET, strip(l, s0, s1, h, -h), 16 if h > 6 else 10, i))


def strip_poly(p):
    return snap(shapely.make_valid(Polygon([q[1] for q in p] + [q[2] for q in p][::-1])))


road = snap(shapely.union_all([strip_poly(p) for _, p, _, _ in strips] + hulls))

# ---- 4. Tableros: autopistas, rampas y puentes ------------------------------------------------------------------------
chains = []         # (tipo, media, [(x, z, y)], tramo o None)
for k, (name, l) in enumerate(HW):
    a, b = nearest_node(l.coords[0]), nearest_node(l.coords[-1])
    ea = next(e for e, end in arms[a] if edges[e][4] == HIGHWAY)
    eb = next(e for e, end in arms[b] if edges[e][4] == HIGHWAY)
    s0, s1 = trim[ea][0] - .2, l.length - trim[eb][1] + .2
    s = np.linspace(s0, s1, int((s1 - s0) / 12) + 1)
    chains.append((0, 8.6, [(*l.interpolate(q).coords[0], hy(k, q)) for q in s], None))
edge_y = {}
for e, k, leave, y0, y1, sm, d in ramps:
    l = edges[e][2]
    a0 = trim[e][0] if edges[e][0] in air else trim[e][0] - .2
    a1 = l.length - (trim[e][1] if edges[e][1] in air else trim[e][1] - .2)
    s = np.linspace(a0, a1, max(3, int((a1 - a0) / 9)) + 1)
    c = [(*l.interpolate(q).coords[0],) for q in s]
    if k is None:
        t = np.clip((s - 34) / max(1, l.length - 68), 0, 1)
        y = y0 + (y1 - y0) * red.smooth(0, 1, t)
        for j, q in enumerate(c):  # pegado a cada autopista, su misma cota
            for h, (nm, hl) in enumerate(HW):
                if hl.distance(Point(q)) < 11.5 and (t[j] < .25 or t[j] > .75):
                    y[j] = hy(h, hl.project(Point(q)))
    else:
        t = np.clip((s - a0) / (a1 - a0), 0, 1)
        t = t if leave else 1 - t
        hl = HW[k][1]
        y = np.zeros(len(s))
        dist = np.array([hl.distance(Point(q)) for q in c])
        base = np.array([hy(k, hl.project(Point(q))) for q in c])
        ground = np.array([float(gy(*q)) + .03 for q in c])
        free_t = np.min(t[dist > 11.8]) if (dist > 11.8).any() else .4
        w = red.smooth(0, 1, np.clip((t - free_t) / max(.05, 1 - free_t), 0, 1)) * .55 + .45 * np.clip((t - free_t) / max(.05, 1 - free_t), 0, 1)
        y = base * (1 - w) + (y1 * w if True else 0)
        y = np.maximum(y, ground)
        y[-1 if leave else 0] = float(gy(*c[-1 if leave else 0])) + .03
    chains.append((2, 3.4, [(q[0], q[1], float(v)) for q, v in zip(c, y)], e))
    edge_y[e] = (s, np.array([v for v in y]))
for i, (a, b, l, h, cls, name) in enumerate(edges):
    if cls != BRIDGE:
        continue
    s0, s1 = trim[i][0] - .2, l.length - trim[i][1] + .2
    s = np.linspace(s0, s1, int((s1 - s0) / 12) + 1)
    c = [l.interpolate(q).coords[0] for q in s]
    ya, yb = float(gy(*c[0])) + .03, float(gy(*c[-1])) + .03
    t = (s - s0) / (s1 - s0)
    y = ya + (yb - ya) * t + (4.6 if h > 6 else 3.6) * np.sin(np.pi * t) ** 1.0 * red.smooth(0, .22, np.minimum(t, 1 - t) + .02)
    y[0], y[-1] = ya, yb
    chains.append((3, h + 1.5, [(q[0], q[1], float(v)) for q, v in zip(c, y)], i))
    edge_y[i] = (s, y)
elevated = snap(shapely.union_all([LineString([(p[0], p[1]) for p in c]).buffer(h + 2.5, cap_style="flat") for k, h, c, _ in chains if k != 3]))
for i, (a, b, l, h, cls, name) in enumerate(edges):     # los tramos de autopista toman la cota del eje
    if cls == HIGHWAY:
        k = next(j for j, (nm, _) in enumerate(HW) if nm == name)
        s = np.linspace(0, l.length, max(2, int(l.length / 12)) + 1)
        edge_y[i] = (s, np.array([hy(k, HW[k][1].project(l.interpolate(q))) for q in s]))

# ---- 5. Tierra y manzanas ------------------------------------------------------------------------------------------------
town = shapely.union_all([f for f in net.faces]).buffer(4)
FRONT = [("bahia", box(2860, 930, 3010, 3400)), ("lido", red.island), ("cayos", red.key_a.union(red.key_b)), ("costanera", box(1290, 3560, 2990, 3744))]
urban = snap(shapely.union_all([town, red.island, red.key_a, red.key_b, box(2850, 940, 3010, 3420).intersection(red.dry), box(1290, 3560, 2990, 3744).intersection(red.dry)]).intersection(red.dry).buffer(-.5, join_style="mitre").buffer(.5, join_style="mitre").simplify(.4))
sand_strip = Polygon([(3607, 1040), (3760, 1040), (3760, 2900), (3607, 2900), (3628, 2500), (3606, 2200), (3626, 1900), (3602, 1600), (3614, 1300)])
urban = snap(urban.difference(sand_strip))
bridge_area = shapely.union_all([LineString([(p[0], p[1]) for p in c]).buffer(h + 1, cap_style="flat") for k, h, c, _ in chains if k == 3])
blocks = polys(snap(urban.difference(road).difference(bridge_area)), 14)   # nadie construye en la bajada de un puente
apron = snap(box(470, 3352, 1208, 3560).difference(road.buffer(1)))      # plataforma del aeropuerto

buildings, props, spots, texts = [], [], [], bytearray(b"\0")
pois, places = [], []


def text(t):
    k = t.encode() + b"\0"
    at = texts.find(b"\0" + k)
    if at >= 0:
        return at + 1
    texts.extend(k)
    return len(texts) - len(k)


def skyline(x, z):
    f = lambda cx, cz, h, r: h * math.exp(-((x - cx) ** 2 + (z - cz) ** 2) / (2 * r * r))
    return min(1.12, f(2740, 1650, 1, 210) + f(2430, 2330, .75, 190) + f(2700, 2780, 1.05, 220) + f(2480, 1420, .4, 160) + f(2780, 3060, .7, 170) + f(3500, 1500, .42, 160) + f(3480, 2300, .4, 180) + f(2120, 1700, .22, 160) + f(1800, 2500, .12, 200))


def pick(**w):
    k = list(w)
    p = np.maximum([float(w[i]) for i in k], 0)
    return str(rng.choice(k, p=p / p.sum()))


def rect(cx, cz, ux, uz, w, d):
    vx, vz = -uz, ux
    return Polygon([(cx + ux * w / 2 * a + vx * d / 2 * b, cz + uz * w / 2 * a + vz * d / 2 * b) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])


def fit(lot, inner, gap, setback, wmax, dmax, wmin, dmin):
    """El mayor rectangulo que cabe en la parcela, paralelo a una de sus aristas de calle."""
    P = max(polys(lot.buffer(-gap, join_style="mitre"), 10), key=lambda p: p.area, default=None)
    if P is None:
        return None
    ring, out = inner.exterior, []
    c = list(lot.exterior.coords)
    for a, b in zip(c, c[1:]):
        L = math.dist(a, b)
        if L > 7 and ring.distance(Point((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)) < .6:
            out.append((L, a, b))
    touch = lot.exterior.intersection(ring.buffer(.4))
    for g in getattr(shapely.line_merge(touch) if touch.geom_type == "MultiLineString" else touch, "geoms", [touch]):
        if g.geom_type == "LineString" and g.length > 7 and math.dist(g.coords[0], g.coords[-1]) > .55 * g.length:
            out.append((math.dist(g.coords[0], g.coords[-1]) * .97, g.coords[0], g.coords[-1]))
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
        for kw in (1, .88, .76, .64, .52, .4):
            w = min(wmax, W * kw)
            for kd in (1, .85, .7, .55, .4):
                d = min(dmax, (D - setback) * kd)
                if w < wmin or d < dmin or (best and w * d <= best[0]):
                    continue
                for t, o in ((.5, 0), (.2, 0), (.8, 0), (.5, 3), (.2, 3), (.8, 3), (.5, 7)):
                    cu, cn = lo + w / 2 + (W - w) * t, near + d / 2 + o
                    cx, cz = a[0] + ux * cu + nx * cn, a[1] + uz * cu + nz * cn
                    if prep.contains(rect(cx, cz, ux, uz, w, d)):
                        best = (w * d, cx, cz, w, d, -nx, -nz, ux, uz)
                        break
    return best


def add_building(x, z, w, d, fx, fz, style, floors, zone, y=None):
    w, d = math.floor(w * 2) / 2, math.floor(d * 2) / 2
    buildings.append({"x": x, "z": z, "w": w, "d": d, "c": fz, "s": fx, "style": ST[style], "floors": int(np.clip(floors, 1, 80)), "zone": zone, "sign": 0, "y": y, "seed": int(rng.integers(1, 2 ** 32)), "poly": rect(x, z, fz, -fx, w, d)})
    return buildings[-1]


def lots(poly, target, out, depth=0):
    if poly.area < target * rng.uniform(1.1, 2.0) or depth > 7:
        out.append(poly)
        return
    r = np.array(poly.minimum_rotated_rectangle.exterior.coords)[:4]
    u, v = r[1] - r[0], r[2] - r[1]
    if np.hypot(*u) < np.hypot(*v):
        u, v = v, u
    a = math.atan2(v[1], v[0]) + math.radians(rng.normal(0, 3))
    o = r.mean(0) + u * rng.uniform(-.15, .15)
    l = LineString([o - 600 * np.array([math.cos(a), math.sin(a)]), o + 600 * np.array([math.cos(a), math.sin(a)])])
    for p in polys(red.cut_poly(poly, l), 20):
        lots(p, target, out, depth + 1)


ground, surface = [], []    # (material, poligono) y (superficie, poligono)
prop = lambda x, z, k, yaw=0.0, scale=1.0, var=0: props.append((x, z, PK[k], yaw, scale, var))
nparks = 0
LAMP = lambda dx, dz: math.atan2(dz, -dx)      # el brazo de la farola apunta a (dx, dz)
PARK_NAMES = ["Parque Aurora", "Parque de los Flamencos", "Jardín Tamarindo", "Parque Central", "Plaza Caracola", "Parque del Río", "Jardín Mangle", "Parque Nácar", "Plaza del Timón", "Parque Majagua", "Jardín de la Brisa", "Parque Alcatraz", "Plaza Goleta", "Parque Ensenada", "Jardín Jazmín", "Plaza Coral",
              "Parque Laurel", "Plaza Marlín", "Parque Tucán", "Jardín Yagruma"]


def make_park(inner, big):
    global nparks
    q = inner.representative_point() if inner.area < 900 else inner.centroid
    nm = PARK_NAMES[nparks % len(PARK_NAMES)] if nparks < len(PARK_NAMES) else None
    nparks += 1
    if nm and inner.area > 500:
        places.append((nm, q.x, q.y))
    if inner.buffer(-6).contains(q):
        prop(q.x, q.y, "Fountain")
        for k in range(4):
            a = k * math.pi / 2 + .8
            prop(q.x + math.sin(a) * 6.5, q.y + math.cos(a) * 6.5, "Bench", a + math.pi)
            prop(q.x + math.sin(a + .7) * 9, q.y + math.cos(a + .7) * 9, "Lamp2", 0)
    P = shapely.prepared.prep(inner.buffer(-2.2))
    for _ in range(int(min(inner.area / 85, 420))):
        x, z = rng.uniform(inner.bounds[0], inner.bounds[2]), rng.uniform(inner.bounds[1], inner.bounds[3])
        if P.contains(Point(x, z)) and math.hypot(x - q.x, z - q.y) > 9:
            prop(x, z, str(rng.choice(["Tree", "Tree2", "Palm0", "Palm1", "Bush", "Hedge"], p=[.28, .22, .2, .1, .14, .06])), rng.uniform(0, 6), rng.uniform(.8, 1.3))
    for _ in range(int(min(inner.area / 1500, 14))):
        x, z = rng.uniform(inner.bounds[0], inner.bounds[2]), rng.uniform(inner.bounds[1], inner.bounds[3])
        if P.contains(Point(x, z)) and math.hypot(x - q.x, z - q.y) > 12:
            prop(x, z, str(rng.choice(["Bench", "Table", "Swing", "Lamp2"])), rng.uniform(0, 6))


merge0 = lambda g: shapely.line_merge(g) if g.geom_type == "MultiLineString" else g
SPECIAL = []        # parcelas elegidas a mano: (x, z, estilo, ancho, fondo, plantas)
shore_zone = shapely.prepared.prep(red.dry.buffer(-7))
for blk in blocks:
    c = blk.representative_point()
    d = red.zone(c.x, c.y, False)
    if d in (WATERS, FOREST, MOUNTAIN, PARKS):
        d = RESIDENTIAL if c.x < 2000 else DOWNTOWN
    thin = blk.area / blk.length
    leaf_big = blk.area > 24000 and d != INDUSTRIAL
    if thin < 4.2 or (blk.distance(red.river) < 1.5 and thin < 9):     # paseos junto al agua
        ground.append((M_PLAZA, blk)), surface.append((G_PLAZA, blk))
        r = blk.exterior
        for s in np.arange(6, r.length, 15):
            q = r.interpolate(s)
            if road.distance(q) < .3:
                e = blk.buffer(-2.4)
                p = shapely.ops.nearest_points(e, q)[0] if not e.is_empty else None
                if p is not None and p.distance(q) < 6:
                    k = str(rng.choice(["Palm0", "Palm1", "Bench", "Lamp2", "Palm0", "Bush"]))
                    prop(p.x, p.y, k, math.atan2(q.x - p.x, q.y - p.y) + (math.pi if k == "Bench" else 0))
        continue
    side = {DOWNTOWN: 3.9, FINANCIAL: 4.0, BEACH: 3.6, INDUSTRIAL: 2.8}.get(d, 2.9)
    inner = max(polys(blk.buffer(-side, join_style="mitre", mitre_limit=2), 60), key=lambda p: p.area, default=None)
    if inner is None:
        ground.append((M_SIDEWALK, blk)), surface.append((G_SIDEWALK, blk))
        continue
    inner = snap(inner.simplify(.25))
    if inner.geom_type != "Polygon":
        inner = max(polys(inner), key=lambda p: p.area)
    ring = blk.difference(inner)
    base = {DOWNTOWN: (M_PLAZA, G_PLAZA), FINANCIAL: (M_PLAZA, G_PLAZA), BEACH: (M_PLAZA, G_PLAZA), RESIDENTIAL: (M_YARD, G_YARD), SUBURB: (M_PARK, G_PARK)}.get(d, (M_CONCRETE, G_CONCRETE))
    f = rng.random()
    hub = blk.contains(Point(2145, 2690)) or blk.intersection(net.park).area > 3000
    big_park = hub or leaf_big
    water_front = leaf_big and (d in (BEACH, SUBURB)) and blk.distance(red.dry.boundary) < 3
    if big_park or f < .05 or inner.area < 420:
        base = (M_PARK, G_PARK)
    ground += [(M_SIDEWALK, g) for g in polys(ring, .05)] + [(base[0], inner)]
    surface += [(G_SIDEWALK, blk), (base[1], inner)]
    if big_park or f < .05 or inner.area < 420:
        if water_front:       # villas y hoteles con el jardin al agua
            P, r = shapely.prepared.prep(blk.buffer(-3.4)), road.boundary.intersection(blk.boundary.buffer(.3))
            for l in getattr(merge0(r), "geoms", [merge0(r)]):
                s = 16.0
                while l.geom_type == "LineString" and s < l.length - 12:
                    a, b = np.array(l.interpolate(s - 3).coords[0]), np.array(l.interpolate(s + 3).coords[0])
                    u = (b - a) / max(1e-6, np.hypot(*(b - a)))
                    n = np.array([-u[1], u[0]])
                    if not blk.contains(Point(*((a + b) / 2 + n * 4))):
                        n = -n
                    w, dp = rng.uniform(13, 21), rng.uniform(11, 17)
                    st = str(rng.choice(["Villa", "House", "Bungalow", "Court"] if d == SUBURB else ["Villa", "Deco", "Walkup", "Hotel", "Court"], p=[.45, .25, .25, .05] if d == SUBURB else [.34, .3, .16, .1, .1]))
                    q = (a + b) / 2 + n * (dp / 2 + rng.uniform(6, 9))
                    if rng.random() < .8 and P.contains(rect(q[0], q[1], u[0], u[1], w, dp)) and elevated.distance(Point(q)) > 16 and all(abs(o["x"] - q[0]) + abs(o["z"] - q[1]) > 60 or not o["poly"].buffer(2.5).intersects(rect(q[0], q[1], u[0], u[1], w, dp)) for o in buildings[-260:]):
                        add_building(q[0], q[1], w, dp, -n[0], -n[1], st, {"Hotel": 7 + rng.integers(9), "Deco": 2 + rng.integers(3), "Walkup": 3, "Bungalow": 1}.get(st, 2), d)
                    s += w + rng.uniform(4, 13)
            for _ in range(int(blk.area / 260)):
                x, z = rng.uniform(blk.bounds[0], blk.bounds[2]), rng.uniform(blk.bounds[1], blk.bounds[3])
                if P.contains(Point(x, z)) and all(abs(o["x"] - x) > 16 or abs(o["z"] - z) > 16 for o in buildings[-260:]):
                    prop(x, z, str(rng.choice(["Palm0", "Palm1", "Bush", "Tree"], p=[.5, .2, .2, .1])), rng.uniform(0, 6), rng.uniform(.8, 1.25))
            continue
        make_park(inner.difference(elevated) if hub and polys(inner.difference(elevated)) else inner, big_park) if not hub else None
        if hub:
            for _ in range(160):
                x, z = rng.uniform(inner.bounds[0], inner.bounds[2]), rng.uniform(inner.bounds[1], inner.bounds[3])
                if inner.buffer(-3).contains(Point(x, z)) and elevated.distance(Point(x, z)) > 5:
                    prop(x, z, str(rng.choice(["Palm0", "Palm1", "Bush", "Tree"])), rng.uniform(0, 6), rng.uniform(.8, 1.3))
        continue
    if f < .09 and d not in (SUBURB,) and inner.area < 9000:            # aparcamiento en superficie
        r = np.array(inner.minimum_rotated_rectangle.exterior.coords)[:3]
        u, v = (r[1] - r[0]), (r[2] - r[1])
        lu, lv = np.hypot(*u), np.hypot(*v)
        P = shapely.prepared.prep(inner.buffer(-3))
        yaw = math.atan2(v[0], v[1])
        ground[-1] = (M_CONCRETE, inner)
        for a in np.arange(3, lu - 2, 3.1):
            for b in np.arange(4, lv - 3, 12.5):
                x, z = r[0] + u / lu * a + v / lv * b
                if P.contains(Point(x, z)) and rng.random() < .55 and elevated.distance(Point(x, z)) > 2:
                    spots.append([x, z, yaw + (math.pi if rng.random() < .5 else 0)])
        continue
    build = polys(inner.difference(elevated.buffer(2)), 120) if inner.intersects(elevated) else [inner]
    target = {DOWNTOWN: 980, FINANCIAL: 1400, RESIDENTIAL: 520, SUBURB: 900, BEACH: 760, INDUSTRIAL: 3600}[d]
    parcels = []
    for q in build:
        lots(q, target, parcels)
    again = {}
    while parcels:
        lot = parcels.pop()
        if lot.exterior.intersection(inner.exterior.buffer(.5)).length < 5.5:
            continue
        h, q, k = skyline(lot.centroid.x, lot.centroid.y), rng.random(), rng.random()
        gap, setback, wm, dm = {DOWNTOWN: (rng.uniform(.4, 2.2), rng.choice([0, 0, 1.5, 4]), 46, 46), FINANCIAL: (rng.uniform(1, 4), rng.choice([0, 2, 5]), 52, 50), RESIDENTIAL: (rng.choice([.4, 1.2, 2]), rng.choice([0, 1.5, 3, 4.5]), 28, 24),
                                SUBURB: (rng.uniform(2.5, 5), rng.uniform(4, 9), rng.uniform(13, 22), rng.uniform(10, 16)), BEACH: (rng.uniform(.3, 1.6), rng.choice([0, 1.5, 3]), 38, 34), INDUSTRIAL: (rng.uniform(2, 5), rng.choice([2, 6]), 74, 62)}[d]
        r = fit(lot, inner, gap, setback, wm * rng.uniform(.8, 1), dm * rng.uniform(.75, 1), 6, 6)
        if r is None:
            continue
        _, x, z, w, dp, fx, fz, ux, uz = r
        s = min(w, dp)
        if d in (DOWNTOWN, FINANCIAL, BEACH) and h > .4 and s > 17 and max(w, dp) / s > 1.9:
            w, dp = min(w, s * 1.8), min(dp, s * 1.8)
        if d == DOWNTOWN:
            st = pick(Shops=2.2, Corner=1.8, Walkup=1.2, Hotel=.8) if s < 13 else pick(Tower=2.4 * h + .5, Twin=1.1 * h if w > 24 else 0, Octagon=1.2 * h, Fins=1.4 * h, Cross=.9 * h, Office=1.6, Hotel=1.2, Slab=1.6, Mall=.7 if s > 22 else 0, Garage=.8 if s > 19 else 0, Civic=.4 if s > 20 else 0, Church=.12, Corner=1.0 * (1 - h))
            fl = {"Shops": 1 + rng.integers(3), "Mall": 2 + rng.integers(3), "Garage": 3 + rng.integers(4), "Civic": 4, "Corner": 3 + rng.integers(7), "Walkup": 2 + rng.integers(4), "Hotel": 7 + 16 * h * k, "Office": 3 + rng.integers(8), "Slab": 7 + 16 * h, "Church": 2}.get(st, 8 + 46 * h * (.35 + .65 * q) + 7 * k)
        elif d == FINANCIAL:
            st = pick(Office=2, Shops=1, Corner=1) if s < 14 else pick(Tower=3, Twin=1.4 if w > 24 else 0, Octagon=1.8, Fins=2, Cross=1, Office=1.4, Hotel=.6, Garage=.5 if s > 19 else 0, Civic=.3)
            fl = {"Office": 3 + rng.integers(9), "Shops": 2, "Corner": 4 + rng.integers(5), "Hotel": 10 + 14 * k, "Garage": 4 + rng.integers(4), "Civic": 4}.get(st, 11 + 50 * h * (.4 + .6 * q))
        elif d == RESIDENTIAL:
            st = pick(House=2.4, Row=1.5, Bungalow=2, Shops=.7) if s < 9.5 else pick(Walkup=3, Corner=1.1, Shops=.9 if s < 16 else 0, Row=1.2, House=1.6, Court=.8 if w > 16 else 0, Slab=.35 + .8 * h if s > 13 else 0, Church=.1, Motel=.25 if w > 18 else 0, Garage=.08, Mall=.12 if s > 20 else 0)
            fl = {"Shops": 1 + rng.integers(2), "Row": 2, "House": 1 + (k > .45), "Bungalow": 1, "Walkup": 2 + rng.integers(3), "Corner": 3 + rng.integers(3), "Court": 2 + rng.integers(2), "Slab": 5 + rng.integers(7), "Church": 2, "Motel": 2, "Garage": 3, "Mall": 2}[st]
        elif d == SUBURB:
            st = pick(House=3, Bungalow=3.2, Villa=1.5) if w < 17 else pick(Villa=2.4, House=1.6, Bungalow=1.4, Court=.5, Shops=.3)
            fl = {"Bungalow": 1, "Shops": 1}.get(st, 1 + (k > .4))
        elif d == BEACH:
            near_sea = x > 3440
            st = pick(Deco=4, Shops=1, Walkup=1) if s < 13 else pick(Deco=3.2, Hotel=1.7 if near_sea else .8, Slab=1.6 * h + .3, Motel=.7 if w > 18 else 0, Walkup=.9, Garage=.3 if s > 19 else 0, Shops=.6, Court=.5, Tower=.7 * h)
            fl = {"Deco": 2 + rng.integers(4), "Shops": 1 + rng.integers(2), "Walkup": 2 + rng.integers(3), "Hotel": 7 + 14 * k, "Slab": 9 + 14 * k, "Motel": 2, "Garage": 3 + rng.integers(2), "Court": 2 + rng.integers(2)}.get(st, 12 + 16 * k)
        else:
            st = pick(Warehouse=2, Shops=.6) if s < 14 else pick(Warehouse=4, Factory=1.5, Tanks=.9, Garage=.2, Office=.5)
            fl = {"Warehouse": 2 + (k > .6), "Factory": 3, "Tanks": 3 + rng.integers(2), "Garage": 3, "Office": 2 + rng.integers(3), "Shops": 1}[st]
        b = add_building(x, z, w, dp, fx, fz, st, fl, d)
        b["lot"] = lot
        rest = lot.difference(b["poly"].buffer(3.0 if d in (SUBURB, INDUSTRIAL) else 1.6, join_style="mitre"))   # lo que sobra de la parcela
        n = again.get(id(lot), 0)
        if n < 2 and d not in (SUBURB,):
            for g in polys(rest.buffer(-2.5, join_style="mitre").buffer(2.5, join_style="mitre"), 130):
                again[id(g)] = n + 1
                KEEP = globals().setdefault("KEEP", [])
                KEEP.append(g)
                parcels.append(g)
print(len(blocks), "manzanas", len(buildings), "edificios")

# ---- 6. Edificios puestos a mano ------------------------------------------------------------------------------------------
def clear_for(p, grow=2.0):
    q = p.buffer(grow)
    for i in range(len(buildings) - 1, -1, -1):
        if buildings[i]["poly"].intersects(q):
            buildings.pop(i)
    props[:] = [a for a in props if not q.contains(Point(a[0], a[1]))]
    spots[:] = [a for a in spots if not q.contains(Point(a[0], a[1]))]


def place(x, z, w, d, yaw, style, floors, zone=None):
    p = rect(x, z, math.cos(yaw), -math.sin(yaw), w, d)
    clear_for(p)
    return add_building(x, z, w, d, math.sin(yaw), math.cos(yaw), style, floors, red.zone(x, z) if zone is None else zone)


place(620, 3420, 120, 34, 0, "Terminal", 3, INDUSTRIAL), place(740, 3424, 9, 9, 0, "Control", 9, INDUSTRIAL)
for i in range(4):
    place(890 + i * 74, 3420, 58, 44, 0, "Hangar", 3, INDUSTRIAL)
JASON = place(3236, 3588, 13, 10, math.pi, "Stilt", 2, SUBURB)               # la casa del cayo: puerta al norte, muelle al sur
YARD = place(3166, 3578, 20, 14, math.pi, "Boatyard", 2, SUBURB)
place(1010 + 44, 720 - 4, 9, 9, -1.4, "Lookout", 2, MOUNTAIN), place(900, 330 - 30, 14, 12, 0, "Lookout", 3, MOUNTAIN)


def face_road(x, z):  # giro para mirar a la calle mas cercana
    e = min((l for _, _, l, h, cls, _ in edges[:BASE] if cls in (AVENUE, STREET)), key=lambda l: l.distance(Point(x, z)))
    q = e.interpolate(e.project(Point(x, z)))
    return math.atan2(q.x - x, q.y - z)


GAS = [(1320, 2330), (2050, 1420), (2560, 1180), (2230, 2960), (1720, 3400), (3340, 2160), (3210, 890), (1180, 3230)]
gas_b = []
for x, z in GAS:   # la manzana mas cercana: se aparta lo que haya
    best = min((b for b in buildings if b["style"] not in (ST["Terminal"], ST["Hangar"], ST["Stilt"], ST["Tower"], ST["Twin"], ST["Octagon"], ST["Fins"]) and min(b["w"], b["d"]) > 11), key=lambda b: math.hypot(b["x"] - x, b["z"] - z) + (0 if b["d"] > 13 and b["w"] > 14 else 60))
    best["style"], best["floors"] = ST["Gas"], 1
    best["w"], best["d"] = min(best["w"], 22), min(best["d"], 20)
    best["poly"] = rect(best["x"], best["z"], best["c"], -best["s"], best["w"], best["d"])
    gas_b.append(best)
SHOPS = [("Depto de Lucía", "depto", 1755, 2320, ("Walkup", "Corner")), ("Súper Marea", "market", 1420, 2200, ("Shops", "Mall", "Corner")), ("Súper Marea Centro", "market", 2420, 1650, ("Shops", "Corner")), ("Bodega Lido", "market", 3300, 1900, ("Shops", "Deco")), ("Bodega Arrecife", "market", 3330, 700, ("Shops", "House", "Bungalow", "Villa")),
         ("Boutique Nácar", "clothes", 3500, 1650, ("Deco", "Shops")), ("Almacenes Coral", "clothes", 2500, 1850, ("Mall", "Shops", "Corner")), ("Café Colibrí", "cafe", 2700, 2300, ("Shops", "Corner", "Walkup")), ("Cafetería La Brújula", "cafe", 1500, 1900, ("Shops", "Corner")), ("Café Espuma", "cafe", 3540, 2100, ("Deco", "Shops")),
         ("Restaurante El Timón", "food", 2830, 2620, ("Shops", "Corner", "Office", "Walkup")), ("Fonda Tamarindo", "food", 1800, 2700, ("Shops", "Corner", "Row")), ("Mariscos Farallón", "food", 3280, 2500, ("Deco", "Shops")), ("Taller Sotavento", "garage", 1130, 3060, ("Warehouse",)), ("Taller Ancla", "garage", 2500, 3480, ("Warehouse", "Factory")),
         ("Autos Pelícano", "dealer", 1950, 1400, ("Mall", "Office", "Shops", "Walkup")), ("Hospital Santa Aurora", "hospital", 2350, 2050, ("Slab", "Office", "Civic", "Corner")), ("Clínica del Lido", "hospital", 3300, 2250, ("Walkup", "Deco", "Corner")), ("Hospital del Oeste", "hospital", 1560, 2620, ("Walkup", "Corner", "Slab")),
         ("Comisaría Central", "police", 2350, 1560, ("Civic", "Office", "Corner", "Slab")), ("Comisaría del Lido", "police", 3330, 1500, ("Deco", "Walkup")), ("Comisaría Oeste", "police", 1700, 1950, ("Walkup", "Corner")), ("Banco del Litoral", "bank", 2700, 2950, ("Office", "Civic", "Tower", "Corner")), ("Banco Ámbar", "bank", 2700, 1450, ("Office", "Corner", "Tower", "Hotel")),
         ("Gimnasio Ancla", "gym", 1900, 1700, ("Shops", "Walkup", "Corner")), ("Bar La Sirena", "bar", 3350, 1250, ("Deco", "Shops")), ("Club Marea Alta", "bar", 2560, 2380, ("Shops", "Corner", "Office")), ("Taxis Colibrí", "taxi", 2060, 2450, ("Garage", "Shops", "Corner")), ("Motel Flamenco", "motel", 1330, 3150, ("Motel", "Walkup", "Row", "House", "Villa")),
         ("Imprenta Farallón", "oficina", 2080, 3280, ("Shops", "Walkup", "Warehouse", "Corner", "Row")), ("Casa de empeño Ámbar", "market", 1480, 2560, ("Shops", "Corner", "Row"))]
used = {id(JASON), id(YARD)} | {id(b) for b in gas_b}
doors_of = []
for name, kind, x, z, ok in SHOPS:
    ids = {ST[o] for o in ok}
    b = min((b for b in buildings if id(b) not in used and b["style"] in ids and min(b["w"], b["d"]) > 7), key=lambda b: math.hypot(b["x"] - x, b["z"] - z))
    used.add(id(b))
    if kind == "hospital" and "Hospital" in name:
        b["style"] = ST["Hospital"]; b["floors"] = max(5, min(b["floors"], 9))
    pois.append([name, kind, b])
pois.insert(0, ["Casa del cayo", "casa", JASON])
pois.append(["Varadero Sur", "varadero", YARD])
for i, b in enumerate(gas_b):
    pois.append([f"Gasolinera {['Bosque', 'Esmeralda', 'Flamenco', 'Ceiba', 'Costanera', 'Lido', 'Arrecife', 'Industrial'][i]}", "gas", b])
# La armeria va la ultima: los demas locales conservan su sitio y su numero. En la avenida Poniente, cerca de la interestatal.
ARMS = min((b for b in buildings if id(b) not in used and b["style"] in (ST["Shops"], ST["Corner"], ST["Walkup"], ST["Row"]) and min(b["w"], b["d"]) > 7), key=lambda b: math.hypot(b["x"] - 2010, b["z"] - 2790))
used.add(id(ARMS))
pois.append(["Armería Ceiba", "armeria", ARMS])
for i, p in enumerate(pois):
    p[2]["sign"] = i + 1
places += [("Aeropuerto Bahía", 700, 3320), ("Mirador Centella", 1010, 720), ("Mirador del Viento", 1400, 520), ("Mirador del Halcón", 900, 330), ("Laguna del Monte", 470, 1960), ("Laguna Escondida", 1560, 1335), ("Playa del Lido", 3612, 1900), ("Muelle del Cayo", 3230, 3602), ("Humedal del Sur", 330, 3130),
           ("Interestatal del Sol", 2145, 2690), ("Paseo de la Bahía", 2905, 2300), ("Puerto Industrial", 2700, 3520), ("Faro del Cayo", 3660, 3560), ("Bosque Alto", 2700, 330)]

# ---- 7. Superficies --------------------------------------------------------------------------------------------------------------
cell = np.full((NC, NC), G_FOREST, np.uint8)


def paint(poly, v, only=None):
    im = Image.new("1", (NC, NC))
    d3 = ImageDraw.Draw(im)
    for p in polys(poly, .3):
        d3.polygon([((x / CELL) - .5, (z / CELL) - .5) for x, z in p.exterior.coords], fill=1)
        for i in p.interiors:
            d3.polygon([((x / CELL) - .5, (z / CELL) - .5) for x, z in i.coords], fill=0)
    m = np.array(im)
    if only is not None:
        m &= cell == only
    cell[m] = v


def paint_box(p, v, only=None):  # igual, en un recorte: para piezas pequenas
    x0, z0, x1, z1 = p.bounds
    i0, j0, i1, j1 = max(0, int(x0 / CELL) - 1), max(0, int(z0 / CELL) - 1), min(NC, int(x1 / CELL) + 2), min(NC, int(z1 / CELL) + 2)
    if i1 <= i0 or j1 <= j0:
        return
    xx, zz = np.meshgrid((np.arange(i0, i1) + .5) * CELL, (np.arange(j0, j1) + .5) * CELL)
    m = shapely.contains_xy(p, xx, zz)
    v0 = cell[j0:j1, i0:i1]
    if only is not None:
        m &= v0 == only
    v0[m] = v


paint(red.mountain, G_WILD)
cx, cz = np.meshgrid((np.arange(NC) + .5) * CELL, (np.arange(NC) + .5) * CELL)
marsh = shapely.contains_xy(red.wetland, cx, cz)
cell[marsh & (cell == G_FOREST)] = G_MARSH
for g, p in surface:
    paint_box(p, g)
paint(apron, G_CONCRETE)
paint(box(red.RUNWAY[0], red.RUNWAY[2] - red.RUNWAY[3], red.RUNWAY[1], red.RUNWAY[2] + red.RUNWAY[3]), G_RUNWAY)
airfield = box(436, 3560, 1232, 3744)
cell[shapely.contains_xy(airfield, cx, cz) & (cell == G_FOREST)] = G_PARK
paint(sand_strip.intersection(red.dry.buffer(60)), G_SAND)
for b in buildings:
    paint_box(b["poly"], G_BUILDING)

# ---- 8. Relieve definitivo: carreteras, tableros a ras de suelo, explanadas y solares ----------------------------------------------------
yM = {net.M1: 132.0, net.M2: 118.0, net.M3: 126.0, net.T1: 122.0, net.T2: 122.0}
rural_e = [i for i in range(BASE) if edges[i][4] == RURAL]
adj, ny = {}, {}
for i in rural_e:
    a, b, l = edges[i][:3]
    adj.setdefault(a, []).append((b, l.length)), adj.setdefault(b, []).append((a, l.length))
for n in adj:
    hit = [y for p, y in yM.items() if math.dist(p, nodes[n]) < 12]
    ny[n] = hit[0] if hit else float(gy(*nodes[n]))
fixed = {n for n in adj if any(math.dist(p, nodes[n]) < 12 for p in yM) or any(edges[e][4] not in (RURAL,) for e, _ in arms[n])}
for _ in range(400):  # cotas de los cruces de monte: pendientes que se puedan subir
    for n in adj:
        if n not in fixed:
            w = sum(1 / L for _, L in adj[n])
            ny[n] = .6 * ny[n] + .4 * (sum(ny[m] / L for m, L in adj[n]) / w * .8 + .2 * float(gy(*nodes[n])))
GRADE = .14                                                     # pendiente maxima de las carreteras de monte
for _ in range(3000):
    worst = 0
    for i in rural_e:
        a, b, l = edges[i][:3]
        d = ny[b] - ny[a]
        over_ = abs(d) - GRADE * .97 * l.length
        if over_ > .05:
            worst = max(worst, over_)
            fa, fb = a not in fixed, b not in fixed
            if fa or fb:
                k = math.copysign(over_, d) * (.5 if fa and fb else 1)
                if fa: ny[a] += k
                if fb: ny[b] -= k
    if not worst:
        break


def climb(y, s, ya, yb):
    """El perfil mas parecido a `y` que sale de ya, llega a yb y no pasa de la pendiente maxima."""
    G = max(GRADE, abs(yb - ya) / s[-1] * 1.02)
    y = np.clip(y, np.maximum(ya - G * s, yb - G * (s[-1] - s)), np.minimum(ya + G * s, yb + G * (s[-1] - s)))
    D = G * np.abs(s[:, None] - s[None, :])
    return ((y[None, :] + D).min(1) + (y[None, :] - D).max(1)) / 2, G


steep = []
lines3 = []                                                     # (puntos, cotas, media anchura llana, hundido)
for i in rural_e:
    a, b, l = edges[i][:3]
    c = np.array(shapely.segmentize(l, 9).coords)
    s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c, axis=0).T))])
    t = s / s[-1]
    lin = ny[a] + (ny[b] - ny[a]) * t
    g = gaussian_filter(gy(c[:, 0], c[:, 1]), 5, mode="nearest")
    prof, G = climb(lin + (g - lin) * .8, s, ny[a], ny[b])
    steep.append((G, edges[i][5], l.length))
    lines3.append((c, prof, 6.4, 1))
print("carreteras de monte: pendiente maxima %.0f %% (%s)" % (max(steep)[0] * 100, max(steep)[1]))
for kd, h, c, e in chains:
    q = np.array(c)
    if kd == 0:
        g = gy(q[:, 0], q[:, 1])
        low = q[:, 2] - g < 1.1
        for j in range(len(q) - 1):
            if low[j] and low[j + 1]:
                lines3.append((q[j:j + 2, :2], q[j:j + 2, 2] - .34, h + 1.2, 0))
near, ry, flatw = np.full(H.shape, 1e9), np.zeros(H.shape), np.full(H.shape, 6.4)
sunk = np.zeros(H.shape, bool)
for c, y, w, sk in lines3:
    x0, z0, x1, z1 = c[:, 0].min() - 70, c[:, 1].min() - 70, c[:, 0].max() + 70, c[:, 1].max() + 70
    i0, i1, j0, j1 = max(0, int(x0 / HC)), min(NH, int(x1 / HC) + 2), max(0, int(z0 / HC)), min(NH, int(z1 / HC) + 2)
    X, Z = red.GX[j0:j1, i0:i1], red.GZ[j0:j1, i0:i1]
    for p, q, y0, y1 in zip(c, c[1:], y, y[1:]):
        dx, dz = q - p
        t = np.clip(((X - p[0]) * dx + (Z - p[1]) * dz) / max(1e-6, dx * dx + dz * dz), 0, 1)
        e = np.hypot(p[0] + dx * t - X, p[1] + dz * t - Z) - (w - 6.4)
        m = e < near[j0:j1, i0:i1]
        near[j0:j1, i0:i1][m], ry[j0:j1, i0:i1][m] = e[m], (y0 + (y1 - y0) * t)[m]
        sunk[j0:j1, i0:i1][m & (e < 16)] = bool(sk)
over = red.smooth(1184, 1200, red.GX) * red.smooth(1184, 1200, 2512 - red.GX)     # monte encima del tunel
dz_ = np.abs(red.GZ - 590)
hill = np.where((dz_ < 80) & (over > .01), 122 + (13 + 26 * red.smooth(0, 60, 60 - dz_)) * over, -99)
wildmask = mtnmask | (red.dist_in(red.mask(red.dry)) > 0) & ~red.mask(shapely.union_all([town, red.island, red.key_a, red.key_b]))
H = np.where(mtnmask, np.maximum(H, hill), H)
nr = np.where((over > .01) & (dz_ < 30), 1e9, near)
H = np.where(wildmask & (nr < 46), ry + (H - ry) * red.smooth(12, 46, nr), H)
for p in (net.M1, net.M2, net.M3):
    e = np.hypot(red.GX - p[0], red.GZ - p[1]) - 30
    H = np.where(e < 30, yM[p] + (H - yM[p]) * red.smooth(2, 30, e), H)
H = np.where(wildmask & (nr < 12), ry, H)
air_flat = red.mask(box(440, 3330, 1232, 3744))
H = np.where(air_flat, 3.0, H)
H = np.where(red.mask(box(420, 3310, 1250, 3760)) & ~air_flat, 3.0 * .6 + H * .4, H)
# Las calles de la ciudad cruzan el rio y bordean el agua sobre un terraplen: siempre en seco
town_road = shapely.union_all([strip_poly(p) for m, p, _, _ in strips if m != M_RURAL] + hulls)
H = np.where(red.mask(town_road.buffer(HC * 1.45)), np.maximum(H, 1.6), H)
HQ = np.round(H * 64).astype(int)
HQ = np.clip((HQ & ~1) | (sunk & (near < 17) & wildmask & ~red.mask(town_road.buffer(HC * 1.45))), -2000, 32000).astype(np.int16)
H = HQ / 64.0
gy = lambda x, z: red.sample(H, x, z)
# Que se pisa y que es pared
g1 = np.hypot(gy(cx - 2.25, cz) - gy(cx + 2.25, cz), gy(cx, cz - 2.25) - gy(cx, cz + 2.25)) / 4.5
wildcells = np.isin(cell, (G_WILD, G_FOREST, G_MARSH, G_SAND))
cell[(cell == G_WILD) & (g1 > .92)] = G_ROCK
trees = red.noise(cx, cz, 1 / 120, 77) + .35 * red.noise(cx, cz, 1 / 35, 78)
mh = gy(cx, cz)
cell[(cell == G_WILD) & (mh < 84) & (trees > .52) & (g1 < .6)] = G_FOREST         # la falda, arbolada
cell[(cell == G_FOREST) & (trees < .30)] = G_WILD                             # claros
for p in (net.M1, net.M2, net.M3):
    cell[(np.hypot(cx - p[0], cz - p[1]) < 25) & np.isin(cell, (G_WILD, G_ROCK, G_FOREST))] = G_CONCRETE
drycell = shapely.contains_xy(red.dry, cx, cz)
cell[~drycell & np.isin(cell, (G_WILD, G_FOREST, G_MARSH, G_ROCK, G_PARK))] = G_WATER
cell[(mh < -1.0) & np.isin(cell, (G_SAND, G_FOREST, G_WILD, G_MARSH, G_ROCK))] = G_WATER
for m, p, _, i in strips:
    paint_box(strip_poly(p).buffer(.8 if m == M_RURAL else 0), G_CROSS if m == M_CROSSWALK else G_RURAL if m == M_RURAL else G_ROAD)
for h in hulls:
    paint_box(h, G_RURAL if red.mountain.contains(h.centroid) else G_ROAD)
paint_box(road.buffer(1.5).intersection(red.river.buffer(3)), G_ROAD, G_WATER)
for kd, h, c, e in chains:                                    # autopista a ras de suelo: sin arboles encima
    q = np.array(c)
    if kd == 0:
        for a, b in zip(q, q[1:]):
            if a[2] - gy(a[0], a[1]) < 1.3:
                paint_box(LineString([a[:2], b[:2]]).buffer(h + .4, cap_style="flat"), G_RURAL)
                paint_box(LineString([a[:2], b[:2]]).buffer(h + 9, cap_style="flat"), G_WILD, G_FOREST)
    if True:
        for a, b in zip(q, q[1:]):
            if a[2] - gy(a[0], a[1]) < 8.5:                     # bajo un tablero bajo no crece nada
                for k_ in (G_FOREST, G_WILD, G_MARSH, G_PARK):
                    paint_box(LineString([a[:2], b[:2]]).buffer(h + 2.4, cap_style="flat"), G_CONCRETE, k_)
cell[(np.abs(cz - 590) < 10) & (cx > 1187) & (cx < 1325)] = G_ROCK
cell[(cx < 22) | (cz < 22)] = np.where(cell[(cx < 22) | (cz < 22)] == G_WATER, G_WATER, G_ROCK)
at = lambda x, z: int(cell[min(NC - 1, max(0, int(z / CELL))), min(NC - 1, max(0, int(x / CELL)))])
raised = (G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE)
for b in buildings:
    u, v = np.meshgrid(np.linspace(-.5, .5, 7) * b["w"], np.linspace(-.5, .5, 7) * b["d"])
    y = gy(b["x"] + b["c"] * u + b["s"] * v, b["z"] - b["s"] * u + b["c"] * v)
    b["y"] = float(y[-1].max())       # la planta baja, a la altura de su acera

# ---- 9. Malla del suelo -------------------------------------------------------------------------------------------------------------
tris = []           # (material, muro, 3 x [x, z, u, v, alto])
SC = {M_ASPHALT: 10, M_SIDEWALK: 4, M_PLAZA: 7, M_PARK: 9, M_YARD: 8, M_CONCRETE: 9}


def flat(m, poly):
    sc = SC[m]
    for p in polys(snap(poly), .02):
        for t in shapely.constrained_delaunay_triangles(p).geoms:
            tris.append((m, 0, [(x, z, x / sc, z / sc, 0) for x, z in list(t.exterior.coords)[:3]]))


for m, p in ground:
    flat(m, p)
for p in polys(snap(urban.difference(road)), .02):
    if p.area <= 14:
        flat(M_ASPHALT, p)
flat(M_CONCRETE, apron)
x0, x1, zc, hr = red.RUNWAY
for a in np.arange(x0, x1, 38):
    b = min(x1, a + 38)
    q = [(a, zc - hr, 0, (a - x0) / 60, 0), (a, zc + hr, 1, (a - x0) / 60, 0), (b, zc + hr, 1, (b - x0) / 60, 0), (b, zc - hr, 0, (b - x0) / 60, 0)]
    tris += [(M_RUNWAY, 0, [q[0], q[1], q[2]]), (M_RUNWAY, 0, [q[0], q[2], q[3]])]
for h in hulls:
    flat(M_ASPHALT, h)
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
    c = [rnd(p) for p in line.coords]
    s = 0
    for a, b in zip(c, c[1:]):
        L = math.dist(a, b)
        if L < .06:
            continue
        n = ((b[1] - a[1]) / L, -(b[0] - a[0]) / L)
        if toward(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2), n):     # las caras se ven con a a la izquierda: n apunta al otro lado
            a, b = b, a
        q = [(*a, s / 4, 1, 0), (*a, s / 4, 0, 1), (*b, (s + L) / 4, 1, 0), (*b, (s + L) / 4, 0, 1)]
        tris.extend([(m, 1, [q[0], q[2], q[3]]), (m, 1, [q[0], q[3], q[1]])])
        s += L


lines_of = lambda g: [l for l in getattr(g, "geoms", [g]) if l.geom_type == "LineString" and l.length > .1]
merge = lambda g: shapely.line_merge(g) if g.geom_type == "MultiLineString" else g
road_p, land_p, rb = shapely.prepared.prep(road.buffer(.2)), shapely.prepared.prep(shapely.union_all([urban, road])), road.buffer(.12)
sandp = shapely.prepared.prep(sand_strip.buffer(1))
for blk in blocks:
    for r in [blk.exterior] + list(blk.interiors):
        for l in lines_of(merge(r.intersection(rb))):
            wall(M_CURB, l, lambda p, n: road_p.contains(Point(p[0] + n[0] * .5, p[1] + n[1] * .5)))
        for l in lines_of(merge(r.difference(rb))):
            q = l.interpolate(.5, normalized=True)
            wall(M_CURB if sandp.contains(q) or red.dry.buffer(-12).contains(q) else M_QUAY, l, lambda p, n: not land_p.contains(Point(p[0] + n[0] * .4, p[1] + n[1] * .4)))
for l in lines_of(road.boundary.intersection(red.river.buffer(.5))):
    wall(M_PARAPET, l, lambda p, n: road_p.contains(Point(p[0] + n[0] * .5, p[1] + n[1] * .5)))
    wall(M_QUAY, l, lambda p, n: not road_p.contains(Point(p[0] + n[0] * .5, p[1] + n[1] * .5)))
mat, wal, T = np.array([t[0] for t in tris]), np.array([t[1] for t in tris]), np.array([t[2] for t in tris], float)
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
        s, v, m = split[i], T[i], M[i]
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
cr = (T[:, 1, 0] - T[:, 0, 0]) * (T[:, 2, 1] - T[:, 0, 1]) - (T[:, 2, 0] - T[:, 0, 0]) * (T[:, 1, 1] - T[:, 0, 1])
fl = (wal == 0) & (cr > 0)
T[fl] = T[fl][:, [0, 2, 1]]
ok = (wal == 1) | (np.abs(cr) > 1e-4)
T, mat, wal = T[ok], mat[ok], wal[ok]
mid = T[:, :, :2].mean(1)
sub = np.clip(mid[:, 1] // SUB, 0, SUBS - 1).astype(int) * SUBS + np.clip(mid[:, 0] // SUB, 0, SUBS - 1).astype(int)
order = np.argsort(sub, kind="stable")
first = np.searchsorted(sub[order], np.arange(SUBS * SUBS + 1))
print(len(T), "triangulos de suelo")


def compact(idx, most=40., least=24):
    lo, hi = T[idx, :, :2].min((0, 1)), T[idx, :, :2].max((0, 1))
    if len(idx) < least or (hi - lo).max() < most:
        return [idx]
    k = int((hi - lo)[1] > (hi - lo)[0])
    o = idx[np.argsort(mid[idx, k], kind="stable")]
    h = len(o) // 2
    return compact(o[:h], most, least) + compact(o[h:], most, least)


def sector_ground(si, sj):
    """Vertices, indices y grupos de un sector; coordenadas desde su esquina, en 1/64 m."""
    VB, IB, PB, partof, nverts = bytearray(), bytearray(), bytearray(), [0], 0
    X0, Z0 = si * SECTOR, sj * SECTOR
    np_ = 0
    for tj in range(4):
        for ti in range(4):
            q = (sj * 4 + tj) * SUBS + si * 4 + ti
            mine = order[first[q]:first[q + 1]]
            for m in np.unique(mat[mine]):
                group, gidx = {}, []

                def flush():
                    nonlocal nverts, np_
                    if not gidx:
                        return
                    v = np.array(list(group))
                    u0 = np.floor((v[:, 2].min() + v[:, 2].max()) / 2), np.floor((v[:, 3].min() + v[:, 3].max()) / 2)
                    uv = np.clip(np.round((v[:, 2:4] - u0) * 1024), -32767, 32767).astype(int)
                    PB.extend(struct.pack("<IIHHBBH", nverts, len(IB), len(v), len(gidx) // 3, m, int(M_CURB <= m <= M_PARAPET), 0))
                    for a, b in zip(v, uv):
                        VB.extend(struct.pack("<hhhh", int(np.clip(round((a[0] - X0) * 64), -32000, 32000)), int(np.clip(round((a[1] - Z0) * 64), -32000, 32000)), b[0], b[1]))
                    IB.extend(bytes(gidx))
                    nverts += len(v)
                    np_ += 1
                    group.clear(), gidx.clear()
                for piece in compact(mine[mat[mine] == m]):
                    for t in piece:
                        if M_CURB <= m <= M_PARAPET:
                            if len(group) + 6 > 200:
                                flush()
                            for x, z, u, vv, top in T[t]:
                                b0 = (x, z, round(u, 4), 1.0, 0.0)
                                if b0 not in group:
                                    n = len(group)
                                    group[b0] = n
                                    group[(x, z, round(u, 4), 0.0, 1.0)] = n + 1
                                gidx.append(group[b0] + int(top))
                        else:
                            if len(group) + 3 > 200:
                                flush()
                            for x, z, u, vv, _ in T[t]:
                                gidx.append(group.setdefault((x, z, round(u, 4), round(vv, 4), 0.0), len(group)))
                    flush()
            partof.append(np_)
    return VB, IB, PB, partof


# ---- 10. Mobiliario ----------------------------------------------------------------------------------------------------------------------
walk = ~np.isin(cell, (G_BUILDING, G_WATER, G_ROCK))
lab, _ = label(walk)
main_l = np.bincount(lab[np.isin(cell, (G_ROAD, G_CROSS))]).argmax()
taken_ = set()


def free(x, z, r=2.4):
    k = (int(x / r), int(z / r))
    if k in taken_:
        return False
    taken_.add(k)
    return True


for x, z, *_ in props:
    free(x, z)
stops = []
for i, (a, b, l, h, cls, name) in enumerate(edges):
    if cls in (TUNNEL, HIGHWAY, RAMP, BRIDGE):
        continue
    ra, rb_ = trim[i][0] + 5, trim[i][1] + 5
    for k, s in enumerate(np.arange(ra, l.length - rb_, 40.0 if cls == RURAL else 14.0)):
        for sd in (1, -1):
            x, z = offset(l, s, sd * (h + .95))
            ix, iz = offset(l, s, 0)
            dx, dz = ix - x, iz - z
            if elevated.distance(Point(x, z)) < .5:
                continue
            yaw = math.atan2(dx, dz)
            if cls == RURAL:
                if (sd > 0) == (k % 2 == 0) and at(x, z) != G_WATER and k % 3 == 0:
                    prop(x, z, "Lamp", LAMP(dx, dz))
                continue
            if at(x, z) in (G_SIDEWALK, G_PLAZA) and free(x, z):
                d, f = red.zone(x, z), rng.random()
                if (k + (sd > 0)) % 2 == 0:
                    prop(x, z, "Lamp", LAMP(dx, dz))
                elif h > 6 and f < .42 and d in (BEACH, DOWNTOWN, FINANCIAL, SUBURB):
                    prop(x, z, "Palm0" if f < .27 else "Palm1", rng.uniform(0, 6), rng.uniform(.85, 1.2))
                elif f < .16 and d in (RESIDENTIAL, SUBURB, DOWNTOWN):
                    prop(x, z, str(rng.choice(["Tree", "Tree2", "Palm0"])), rng.uniform(0, 6), rng.uniform(.8, 1.1))
                elif f < .52:
                    prop(x, z, "Bench", yaw)
                elif f < .62:
                    prop(x, z, "Bin", yaw)
                elif f < .68:
                    prop(x, z, "Hydrant", yaw)
                elif f < .71 and h > 6:
                    prop(x, z, "Billboard" if d != SUBURB else "Sign", yaw)
                elif f < .75 and d in (BEACH, DOWNTOWN):
                    prop(x, z, "Kiosk", yaw)
            if 4 < h < 6 and rng.random() < .30:
                px, pz = offset(l, s + 5, sd * (h - 1.02))
                qx, qz = offset(l, min(l.length, s + 6), sd * (h - 1.02))
                if at(px, pz) == G_ROAD and s + 9 < l.length - rb_:
                    spots.append([px, pz, math.atan2(qx - px, qz - pz) + (0 if sd < 0 else math.pi)])
    if h > 6 and l.length > 130 and cls == AVENUE and rng.random() < .42:
        for sd in (1, -1):
            s = l.length * (.5 + .12 * sd)
            x, z = offset(l, s, sd * (h + 1.9))
            ix, iz = offset(l, s, 0)
            if at(x, z) in (G_SIDEWALK, G_PLAZA):
                prop(x, z, "BusStop", math.atan2(ix - x, iz - z))
signals = [n not in air and len(arms[n]) > 2 and sum(edges[e][3] > 6 for e, _ in arms[n]) >= 3 and not any(edges[e][4] == RURAL for e, _ in arms[n]) for n in range(N)]
for n in range(N):
    if signals[n]:
        for e, end in arms[n]:
            if edges[e][4] in (HIGHWAY,) or e in one_way and end == 0:
                continue
            l, h = away(e, end), edges[e][3]
            t = min(l.length * .4, trim[e][end] + 4.4)
            x, z = offset(l, t, h + .8)          # a la derecha de quien llega al cruce
            q = l.interpolate(t + 8)
            q0 = l.interpolate(t)
            prop(x, z, "Signal", math.atan2(q.x - q0.x, q.y - q0.y))
for b in buildings:  # detras y a los lados de los edificios
    f, r = np.array([b["s"], b["c"]]), np.array([b["c"], -b["s"]])
    c, w, d = np.array([b["x"], b["z"]]), b["w"], b["d"]
    z_, st = b["zone"], STYLES[b["style"]]
    for k in range(4 if z_ in (SUBURB, INDUSTRIAL) else 2):
        if rng.random() < .35:
            continue
        s, u = int(rng.integers(0, 4)) if z_ == SUBURB else int(rng.integers(1, 4)), rng.uniform(-.45, .45)
        n, t, D, W = (f, r, d, w) if s == 0 else (-f, r, d, w) if s == 2 else (r, f, w, d) if s == 1 else (-r, f, w, d)
        p = c + n * (D / 2 + rng.uniform(1.4, 3.6)) + t * W * u
        g = at(*p)
        if g not in (G_PLAZA, G_YARD, G_CONCRETE, G_PARK) or not free(*p) or (s == 0 and abs(u) < .16):
            continue
        yaw = math.atan2(n[0], n[1])
        if g == G_PARK or z_ in (SUBURB, RESIDENTIAL):
            prop(*p, str(rng.choice(["Palm0", "Palm1", "Tree", "Bush", "Hedge", "Tree2", "Table"], p=[.24, .1, .18, .24, .12, .08, .04])), rng.uniform(0, 6), rng.uniform(.7, 1.1))
        elif z_ == INDUSTRIAL:
            prop(*(p + n * 1.2), str(rng.choice(["Container", "Container", "Tank", "Barrier", "Pole"])), yaw + math.pi / 2, 1, int(rng.integers(1, 4)))
        else:
            prop(*p, str(rng.choice(["Bin", "Bush", "Palm0", "Table", "Palm1"])), yaw)
    if st == "Hotel" and z_ == BEACH or st == "Villa":
        p = c - f * (d / 2 + 5)
        if at(*p) in (G_PLAZA, G_PARK, G_YARD) and at(*(p - f * 3)) in (G_PLAZA, G_PARK, G_YARD):
            prop(*p, "Pool", math.atan2(f[0], f[1]))
    if z_ == SUBURB and st in ("House", "Bungalow", "Villa"):     # coche en la entrada
        p = c + f * (d / 2 + 3.6) + r * w * (.3 if b["seed"] & 1 else -.3)
        if at(*p) in (G_PARK, G_YARD) and rng.random() < .42:
            spots.append([p[0], p[1], math.atan2(f[0], f[1]) + (math.pi if b["seed"] & 2 else 0)])
for z in np.arange(1090, 2860, 9.0):     # playa: sombrillas y palmeras
    for _ in range(3):
        x = rng.uniform(3610, 3672)
        if at(x, z) == G_SAND and gy(x, z) > .1:
            prop(x, z + rng.uniform(-4, 4), "Umbrella" if rng.random() < .62 else "Palm0" if x < 3626 else "Umbrella", rng.uniform(0, 6))
for x in np.arange(2060, 2900, 26):      # puerto
    for z in (3610, 3632, 3654):
        if red.dry.contains(Point(x, z)) and at(x, z) not in (G_BUILDING, G_ROAD, G_CROSS, G_SIDEWALK) and rng.random() < .7:
            prop(x, z, "Container", 0, 1, int(rng.integers(1, 4)))
for x in (2200, 2420, 2640):
    if red.dry.contains(Point(x, 3680)):
        prop(x, 3672, "Crane", 0)
for x, z, w in ((3222, 3626, 0), (3250, 3628, .3), (3190, 3624, -.2), (3010, 1700, 1.5), (3012, 2300, 1.6), (3150, 1300, 1.4), (3146, 2560, 1.7), (3500, 3480, .2)):
    prop(x, z, "Boat", w)
prop(3662, 3566, "Lighthouse")
for x in np.arange(470, 1200, 60):
    prop(float(x), 3612, "Lamp2")
for z in (3368, 3380, 3392):          # aparcamiento del aeropuerto
    for x in np.arange(476, 1190, 3.2):
        if at(x, z) == G_CONCRETE and at(x, z - 3) == G_CONCRETE and at(x, z + 3) == G_CONCRETE and rng.random() < .3:
            spots.append([float(x), z, 0 if rng.random() < .5 else math.pi])
low_deck = shapely.union_all([LineString([a[:2], b[:2]]).buffer(h + 1.2, cap_style="flat") for kd, h, c, _ in chains for a, b in zip(c, c[1:]) if min(a[2], b[2]) - float(gy((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)) < 6.2])
shapely.prepare(low_deck)
props = [p for p in props if not shapely.contains_xy(low_deck, p[0], p[1])]      # nada de pie donde el tablero pasa bajo
props = [p for p in props if p[2] in (PK["Boat"], PK["Signal"]) or at(p[0], p[1]) not in (G_ROAD, G_CROSS, G_WATER, G_BUILDING, G_RURAL, G_RUNWAY)]
spots = [s for s in spots if at(s[0], s[1]) not in (G_BUILDING, G_WATER, G_ROCK)]

# ---- 11. Rutas -----------------------------------------------------------------------------------------------------------------------------
pts, eout, narm, nout = [], [], [], []
CLS = {STREET: 1, AVENUE: 0, RURAL: 2, HIGHWAY: 4, RAMP: 5, TUNNEL: 2, BRIDGE: 0}
SPEED = {STREET: 11.0, AVENUE: 15.5, RURAL: 16.0, HIGHWAY: 28.0, RAMP: 13.0, TUNNEL: 15.0, BRIDGE: 17.0}
for i, (a, b, l, h, cls, name) in enumerate(edges):
    c = list(shapely.segmentize(l, 12).coords)
    s = np.concatenate([[0], np.cumsum([math.dist(p, q) for p, q in zip(c, c[1:])])])
    if i in edge_y:
        y = np.interp(s, *edge_y[i])
    elif cls == TUNNEL:
        y = np.full(len(c), 122.0)
    else:
        y = np.array([float(gy(*p)) for p in c])
        for n, k in ((a, 0), (b, -1)):                          # la boca del tunel, a la cota del tunel y no a la del monte
            if any(math.dist(p, nodes[n]) < 5 for p in (net.T1, net.T2)): y[k] = 122.0
    fst = len(pts)
    pts += [(p[0], float(v), p[1], float(q)) for p, v, q in zip(c, y, s)]
    m = l.interpolate(.5, normalized=True)
    zn = red.zone(m.x, m.y)
    town_e = cls in (STREET, AVENUE) and i < BASE
    sw = {DOWNTOWN: 3.9, FINANCIAL: 4.0, BEACH: 3.6}.get(zn, 2.9) if town_e else 0
    sp = [0.0, 0.0, 0]
    if cls == TUNNEL:
        sp = [0.0, float(s[-1]), 2]
    if cls == BRIDGE:
        sp = [0.0, float(s[-1]), 1]
    eout.append(struct.pack("<HHBBBB8fBBHII", a, b, CLS[cls], int(i in one_way), 2 if h > 6 else 1, zn if zn != WATERS else BEACH, h, sw, trim[i][0], trim[i][1], float(s[-1]), SPEED[cls], sp[0], sp[1], sp[2], 0, len(c), text(name), fst))
for n in range(N):
    y = hy(*air[n]) if n in air else 122.0 if any(math.dist(p, nodes[n]) < 5 for p in (net.T1, net.T2)) else float(gy(*nodes[n]))
    rur = any(edges[e][4] == RURAL for e, _ in arms[n])
    kind = 0 if n in air or len(arms[n]) < 3 else 1 if signals[n] else 2 if not rur else 0
    nout.append(struct.pack("<4fBBH", nodes[n][0], y, nodes[n][1], node_r[n], kind, len(arms[n]), len(narm)))
    narm += [e * 2 + end for e, end in arms[n]]
seen, todo = {0}, [0]
while todo:
    n = todo.pop()
    for e, end in arms[n]:
        m = edges[e][1 if end == 0 else 0]
        if m not in seen:
            seen.add(m), todo.append(m)
assert len(seen) == N, f"hay {N - len(seen)} cruces sin conectar"
km = sum(e[2].length for e in edges) / 1000

# ---- 12. Tableros con sus petos y pilares -------------------------------------------------------------------------------------------------------
decks = []
area = [(LineString([(p[0], p[1]) for p in c]).buffer(h - .25, cap_style="flat"), h, c) for k, h, c, _ in chains]
flat_lines = [(l, h) for _, _, l, h, cls, _ in edges[:BASE] if cls in (STREET, AVENUE, RURAL)]
tree = shapely.STRtree([l for l, _ in flat_lines])
for ci, (kd, h, c, _) in enumerate(chains):
    run = 0.0
    for a, b in zip(c, c[1:]):
        L = math.dist(a[:2], b[:2])
        nx, nz = (b[1] - a[1]) / L, -(b[0] - a[0]) / L          # izquierda de la marcha
        flags, g = 0, float(gy(a[0], a[1]))
        for bit, sd in ((2, 1), (4, -1)):
            for t in (.15, .5, .85):
                p = Point(a[0] + (b[0] - a[0]) * t + nx * sd * (h + .1), a[1] + (b[1] - a[1]) * t + nz * sd * (h + .1))
                y = a[2] + (b[2] - a[2]) * t
                for cj, (pa, hh, cc) in enumerate(area):
                    if cj != ci and pa.contains(p):
                        q = np.array(cc)
                        j = int(np.argmin(np.hypot(q[:, 0] - p.x, q[:, 1] - p.y)))
                        if abs(q[j, 2] - y) < 1.4:
                            flags |= bit
        run += L
        if kd != 3 or True:
            if run > (24 if kd == 0 else 26) and a[2] - max(g, -1) > 4.2:
                near_r = min((flat_lines[j][0].distance(Point(a[:2])) - flat_lines[j][1] for j in tree.query(Point(a[:2]).buffer(14))), default=99)
                below = any(cj != ci and pa.distance(Point(a[:2])) < 1.5 and np.array(cc)[np.argmin(np.hypot(np.array(cc)[:, 0] - a[0], np.array(cc)[:, 1] - a[1])), 2] < a[2] - 3 for cj, (pa, hh, cc) in enumerate(area))
                if near_r > 2.2 and not below:
                    flags |= 1
                    run = 0
        decks.append((a[0], a[1], b[0], b[1], a[2], b[2], h, kd, flags))
decks.append((1180, 590, 1332, 590, 122.0, 122.0, 5.0, 1, 0))
print(len(decks), "tableros", km, "km de calles", len(edges), "tramos", N, "cruces")

# ---- 13. Mapa y horizonte -------------------------------------------------------------------------------------------------------------------------------
PALM = [(24, 74, 118), (36, 96, 140), (66, 96, 62), (92, 118, 74), (120, 112, 92), (150, 142, 124), (212, 196, 150), (62, 66, 74), (232, 232, 236), (250, 208, 96), (244, 150, 70), (134, 140, 152), (168, 172, 180), (106, 148, 92), (112, 92, 110), (60, 82, 74)]
MW = 936
k4 = S / MW
base = {G_WILD: 3, G_ROCK: 4, G_ROAD: 7, G_CROSS: 7, G_SIDEWALK: 5, G_PLAZA: 5, G_PARK: 13, G_YARD: 5, G_CONCRETE: 5, G_WATER: 0, G_BUILDING: 11, G_RURAL: 7, G_SAND: 6, G_FOREST: 2, G_MARSH: 15, G_RUNWAY: 14}
mi = np.clip((np.arange(MW) + .5) * k4 / CELL, 0, NC - 1).astype(int)
mp = np.vectorize(base.get)(cell[np.ix_(mi, mi)]).astype(np.uint8)
hh = gy((np.arange(MW) + .5) * k4, np.full(MW, 0.0))
yy = gy(*np.meshgrid((np.arange(MW) + .5) * k4, (np.arange(MW) + .5) * k4))
mp[(mp == 3) & (yy > 95)] = 4
mp[(mp == 0) & (yy > -2.2)] = 1
im = Image.fromarray(mp, "L")
d3 = ImageDraw.Draw(im)
P4 = lambda l: [(x / k4 - .5, z / k4 - .5) for x, z in l.coords]
for b in buildings:
    if b["floors"] > 7:
        d3.polygon(P4(b["poly"].exterior), fill=12)
for cls, col, w in ((STREET, 7, 2), (RURAL, 8, 1), (AVENUE, 8, 3), (BRIDGE, 8, 3), (TUNNEL, 7, 1), (RAMP, 9, 1), (HIGHWAY, 9, 4)):
    for _, _, l, h, c, _ in edges:
        if c == cls:
            d3.line(P4(l), fill=col, width=w)
mp = np.array(im)
FAR = 96                                         # terreno lejano: un vertice cada 39 m, tres casillas por trozo
fx_, fz_ = np.meshgrid(np.arange(FAR + 1) * 39.0, np.arange(FAR + 1) * 39.0)
farh = np.round(gy(fx_, fz_) * 64).astype(np.int16)
farm = np.zeros((FAR, FAR), np.uint8)
fi = (np.arange(FAR + 1) * 39 / CELL).astype(int)
for j in range(FAR):
    for i in range(FAR):
        farm[j, i] = np.bincount(cell[fi[j]:fi[j + 1], fi[i]:fi[i + 1]].ravel(), minlength=16).argmax()
zones = np.array([[red.zone((i + .5) * 18, (j + .5) * 18) for i in range(208)] for j in range(208)], np.uint8)

# ---- 14. Parque de vehiculos y padron ----------------------------------------------------------------------------------------------------------------------
so = lambda x, z: min(SUBS - 1, max(0, int(z / SUB))) * SUBS + min(SUBS - 1, max(0, int(x / SUB)))
buildings.sort(key=lambda b: so(b["x"], b["z"]))
props.sort(key=lambda p: so(p[0], p[1]))
spots.sort(key=lambda p: so(p[0], p[1]))
FLEET = [("Downtown", 180, .5), ("Residential City", 160, .42), ("Suburban City", 100, .36), ("Financial District", 90, .5), ("Autopistas", 140, 1), ("Vice Beach", 100, .46), ("Industrial District", 70, .4), ("Aeropuerto", 50, .16), ("Bosques y montañas", 60, .8), ("Carreteras rurales", 50, 1)]
airport = lambda x, z: 400 < x < 1240 and z > 3290
fz = {DOWNTOWN: 0, RESIDENTIAL: 1, SUBURB: 2, FINANCIAL: 3, BEACH: 5, INDUSTRIAL: 6}
spot_by, edge_by = {i: [] for i in range(10)}, {i: [] for i in range(10)}
for i, q in enumerate(spots):
    z = 7 if airport(q[0], q[1]) else fz.get(red.zone(q[0], q[1]))
    if z is not None:
        spot_by[z].append(i)
for i, (a, b, l, h, cls, name) in enumerate(edges):
    m = l.interpolate(.5, normalized=True)
    if l.length < 24:
        continue
    if cls == HIGHWAY:
        edge_by[4].append(i)
    elif cls == RURAL:
        edge_by[8 if red.mountain.contains(m) or red.zone(m.x, m.y) == FOREST and rng.random() < .6 else 9].append(i)
    elif cls in (STREET, AVENUE):
        z = 7 if airport(m.x, m.y) else fz.get(red.zone(m.x, m.y))
        if z is not None:
            edge_by[z].append(i)
edge_by[7] = edge_by[7] or [i for i in range(BASE) if edges[i][5] == "Acceso al Aeropuerto"]
CARS = catalogo.build()
left = [2] * len(CARS)
frng = np.random.default_rng(1000)
fleet, busy_edge = [], {}
like = {4: {catalogo.TRUCK: 3, catalogo.VAN: 1.5, catalogo.SPORT: 1.5}, 5: {catalogo.SPORT: 3, catalogo.MOTO: 3}, 6: {catalogo.TRUCK: 9, catalogo.VAN: 6, catalogo.PICKUP: 3, catalogo.SPORT: .1}, 7: {catalogo.TAXI: 9, catalogo.VAN: 2}, 8: {catalogo.PICKUP: 5, catalogo.SUV: 3, catalogo.SPORT: .2, catalogo.BUS: 0},
        9: {catalogo.PICKUP: 5, catalogo.VAN: 2, catalogo.TRUCK: 2, catalogo.BUS: 0}, 0: {catalogo.TAXI: 4, catalogo.BUS: 3, catalogo.POLICE: 3}, 3: {catalogo.TAXI: 3, catalogo.TRUCK: .1}, 2: {catalogo.SUV: 2, catalogo.TRUCK: .05, catalogo.BUS: .2}, 1: {catalogo.HATCH: 2, catalogo.TRUCK: .1, catalogo.BUS: 1}}
for z, (zn, n, moving) in enumerate(FLEET):
    free_spots = list(frng.permutation(spot_by[z])) if spot_by[z] else []
    for k in range(n):
        mov = frng.random() < moving or not free_spots
        w = np.array([0 if not left[m] else like.get(z, {}).get(c["kind"], 1.0) * (1.6 if left[m] == 2 else 1) for m, c in enumerate(CARS)], float)
        if not mov:
            w *= [0 if c["kind"] in (catalogo.BUS, catalogo.TRUCK) else 1 for c in CARS]
        if w.sum() == 0:
            w = np.array(left, float)
            mov = True
        m = int(frng.choice(len(CARS), p=w / w.sum()))
        left[m] -= 1
        d = s = 0
        if mov:
            for _ in range(60):
                e = int(frng.choice(edge_by[z], p=(lambda q: q / q.sum())(np.array([edges[i][2].length for i in edge_by[z]]))))
                d = 0 if e in one_way else int(frng.integers(2))
                s = float(frng.uniform(trim[e][0] + 4, edges[e][2].length - trim[e][1] - 4)) if edges[e][2].length - sum(trim[e]) > 10 else edges[e][2].length / 2
                if all(abs(s - q) > 13 for q in busy_edge.get((e, d), [])):
                    break
            busy_edge.setdefault((e, d), []).append(s)
            where = e
        else:
            where = int(free_spots.pop())
        fleet.append((m, int(frng.integers(16)), z, where, int(mov), d, s, int(frng.integers(1, 2 ** 31))))
rep_ = np.bincount([f[0] for f in fleet], minlength=len(CARS))
print("vehiculos:", len(fleet), "de", int((rep_ > 0).sum()), "modelos; como mucho", int(rep_.max()), "iguales;", sum(f[4] for f in fleet), "circulando;", {FLEET[z][0]: sum(f[2] == z for f in fleet) for z in range(10)})
FOLK = [("Downtown", 520), ("Residential City", 600), ("Financial District", 320), ("Vice Beach", 300), ("Suburban City", 300), ("Industrial District", 140), ("Aeropuerto", 100), ("Parques", 120), ("Bosques y montañas", 60), ("Carreteras rurales", 40)]
HOMES = {ST[k] for k in ("Walkup", "Slab", "Corner", "Row", "House", "Bungalow", "Villa", "Court", "Deco", "Motel")}
WORKS = {ST[k] for k in ("Tower", "Twin", "Octagon", "Fins", "Cross", "Office", "Mall", "Shops", "Hotel", "Hospital", "Civic", "Warehouse", "Factory", "Garage", "Corner", "Gas", "Terminal", "Hangar", "Deco")}
bz = [7 if airport(b["x"], b["z"]) else b["zone"] for b in buildings]
homes = [i for i, b in enumerate(buildings) if b["style"] in HOMES and bz[i] in (RESIDENTIAL, SUBURB, DOWNTOWN, BEACH)]
hx = np.array([[buildings[i]["x"], buildings[i]["z"]] for i in homes])
hw_ = np.array([buildings[i]["floors"] ** .8 for i in homes])
ZK = [DOWNTOWN, RESIDENTIAL, FINANCIAL, BEACH, SUBURB, INDUSTRIAL]
folk = []
place_id = {n: i for i, (n, _, _) in enumerate(places)}
parks_i = [i for i, (n, _, _) in enumerate(places) if n.startswith(("Parque", "Plaza", "Jardín"))]
wild_i = [place_id[n] for n in ("Mirador Centella", "Mirador del Viento", "Mirador del Halcón", "Laguna del Monte", "Laguna Escondida", "Bosque Alto")]
rural_i = [place_id[n] for n in ("Humedal del Sur", "Laguna del Monte", "Bosque Alto")]
beach_i = [place_id[n] for n in ("Playa del Lido", "Paseo de la Bahía", "Faro del Cayo", "Muelle del Cayo")]
for z, (zn, n) in enumerate(FOLK):
    if z < 6:
        cand = [i for i, b in enumerate(buildings) if bz[i] == ZK[z] and b["style"] in (WORKS if z != 1 and z != 4 else WORKS | HOMES)]
    elif z == 6:
        cand = [i for i, b in enumerate(buildings) if bz[i] == 7]
    else:
        cand = []
    wt = np.array([min(buildings[i]["floors"], 14) ** .7 for i in cand], float)
    for k in range(n):
        fun = int(frng.choice(parks_i + beach_i)) if z < 7 else int(frng.choice(parks_i if z == 7 else wild_i if z == 8 else rural_i))
        w = int(frng.choice(cand, p=wt / wt.sum())) if cand else 0xFFFF
        cx_, cz_ = (buildings[w]["x"], buildings[w]["z"]) if cand else places[fun][1:]
        q = hw_ * np.exp(-np.hypot(hx[:, 0] - cx_, hx[:, 1] - cz_) / 520) + 1e-9
        h = homes[int(frng.choice(len(homes), p=q / q.sum()))]
        job = int(frng.choice([0, 1, 1, 3, 5, 6], p=[.44, .2, .1, .08, .08, .1])) if z in (0, 2) else int(frng.choice([1, 3, 6, 4, 5], p=[.36, .16, .26, .12, .1])) if z == 3 else 8 if z == 6 else 2 if z == 5 else 7 if z in (8, 9) else int(frng.choice([4, 5, 6], p=[.4, .4, .2])) if z == 7 else int(frng.choice([0, 1, 4, 5, 9], p=[.24, .26, .18, .22, .1]))
        folk.append((int(frng.integers(1, 2 ** 32)), h, w, fun, z, job, int(frng.integers(80)), int(frng.integers(80))))
print("padron:", len(folk), {FOLK[z][0]: sum(f[4] == z for f in folk) for z in range(10)})

# ---- 15. Escritura ----------------------------------------------------------------------------------------------------------------------------------------
count = lambda L, f: np.searchsorted([f(p) for p in L], np.arange(SUBS * SUBS + 1)).astype(np.uint32).tobytes()
KINDS = ["casa", "depto", "market", "gas", "clothes", "cafe", "food", "garage", "dealer", "hospital", "police", "bank", "gym", "bar", "taxi", "motel", "oficina", "varadero", "casa2", "casa3", "armeria"]
poi_b = b""
for name, kind, b in pois:
    i = next(j for j, q in enumerate(buildings) if q is b)
    reach = b["d"] / 2 + 1.3
    x, z = b["x"] + b["s"] * reach, b["z"] + b["c"] * reach
    y = float(gy(x, z)) + (CURB if at(x, z) in raised else 0)
    poi_b += struct.pack("<IIii4f", text(name), text(kind), i, KINDS.index(kind), x, y, z, math.atan2(-b["s"], -b["c"]))
prop_b = b"".join(struct.pack("<HHhBBBB", int(round(x * 16)), int(round(z * 16)), int(round((float(gy(x, z)) + (CURB if at(x, z) in raised else 0)) * 64)) if k != PK["Boat"] else -64, k, int(round(y / 2 / math.pi * 256)) % 256, int(round(s * 64)), v) for x, z, k, y, s, v in props)
ps = [b"\0" * (64 * 16), b"".join(nout), np.array(narm, np.uint16).tobytes(), b"".join(eout), np.array(pts, np.float32).tobytes(),
      b"".join(struct.pack("<7fBBH", *d, 0) for d in decks),
      b"".join(struct.pack("<5f6BHI", b["x"], b["z"], b["y"], b["c"], b["s"], int(b["w"] * 2), int(b["d"] * 2), b["floors"], b["style"], b["zone"], b["sign"], 0, b["seed"]) for b in buildings), count(buildings, lambda b: so(b["x"], b["z"])),
      prop_b, count(props, lambda p: so(p[0], p[1])),
      b"".join(struct.pack("<4f", x, float(gy(x, z)) + (CURB if at(x, z) in raised else 0), z, y) for x, z, y in spots), count(spots, lambda p: so(p[0], p[1])),
      poi_b, b"".join(struct.pack("<Ifff", text(n), x, float(gy(x, z)), z) for n, x, z in places), None, zones.tobytes(), (mp[:, 0::2] | mp[:, 1::2] << 4).astype(np.uint8).tobytes(),
      np.array([(r >> 3) << 11 | (g >> 2) << 5 | b >> 3 for r, g, b in PALM], np.uint16).tobytes(), farh.tobytes(), farm.tobytes(),
      b"".join(struct.pack("<HBBHBBfI", *f) for f in fleet), b"".join(struct.pack("<IHHHBBHH", *f) for f in folk)]
ps[14] = bytes(texts) + b"\0" * (-len(texts) % 4)
size = [16, 20, 2, 52, 16, 32, 32, 4, 10, 4, 16, 4, 32, 16, 1, 1, 1, 2, 2, 1, 16, 16]
HEAD = 32 + 8 * len(ps)
out, table = bytearray(HEAD), b""
for p, z in zip(ps, size):
    out += b"\0" * (-len(out) % 8)
    assert len(p) % z == 0, (len(table) // 8, len(p), z)
    table += struct.pack("<II", len(out), len(p) // z)
    out += p
index = len(out) + (-len(out) % 4096)
out += b"\0" * (index - len(out))
sect, worst = b"", 0
for sj in range(8):
    for si in range(8):
        V, I, P, of = sector_ground(si, sj)
        cc = cell[sj * 208:sj * 208 + 208, si * 208:si * 208 + 208]
        hc = HQ[sj * 52:sj * 52 + 53, si * 52:si * 52 + 53]
        body = [(cc[:, 0::2] | cc[:, 1::2] << 4).astype(np.uint8).tobytes(), hc.tobytes(), bytes(V), bytes(P), np.array(of, np.uint32).tobytes(), bytes(I)]
        blob, tb = bytearray(8 * len(body)), b""
        for q, z in zip(body, (1, 2, 8, 16, 4, 1)):
            blob += b"\0" * (-len(blob) % 8)
            tb += struct.pack("<II", len(blob), len(q) // z)
            blob += q
        blob[:len(tb)] = tb
        blob += b"\0" * (-len(blob) % 16)
        sect += struct.pack("<IIII", len(out), len(blob), zlib.crc32(blob), 0)
        worst = max(worst, len(blob))
        out += blob
        out += b"\0" * (-len(out) % 4096)
o0 = struct.unpack("<I", table[:4])[0]
out[o0:o0 + len(sect)] = sect
out[32:32 + len(table)] = table
out[:32] = struct.pack("<8I", 0x31574956, 1, index, 0, len(out), worst, len(ps), 0)
crc = zlib.crc32(out[:index])
out[12:16] = struct.pack("<I", crc)
open(sys.argv[1], "wb").write(out)
open(sys.argv[1].replace("mundo.bin", "rotulos.txt"), "w", encoding="utf8").write("\n".join(p[0] for p in pois) + "\n")
# ---- 16. Resumen --------------------------------------------------------------------------------------------------------------------------------------------
zc_ = np.bincount(zones.ravel(), minlength=10) / zones.size * S * S / 1e6
print(f"{len(out) / 1024:.0f} KB (indice {index / 1024:.0f}, sector mayor {worst / 1024:.0f}); {len(buildings)} edificios, {len(props)} objetos, {len(spots)} aparcamientos, {len(pois)} locales, {len(places)} lugares, {nparks} parques, {sum(signals)} cruces con semaforo")
print("km2:", {red.ZONES[i]: round(float(v), 2) for i, v in enumerate(zc_)}, "total", round(float(zc_.sum()), 2))
print("cota maxima", H.max(), "bosque", round((cell == G_FOREST).mean() * 14.02, 2), "km2 arbolados")
if len(sys.argv) > 2:
    pal = np.array([[96, 118, 70], [128, 118, 104], [70, 70, 76], [120, 120, 126], [170, 166, 158], [196, 180, 156], [84, 140, 74], [186, 170, 140], [150, 150, 148], [40, 104, 150], [230, 210, 190], [82, 78, 76], [236, 220, 170], [44, 92, 50], [70, 110, 84], [90, 90, 98]], float)
    im = pal[cell]
    sh = np.clip(1 + (gy(cx - 2.25, cz - 2.25) - gy(cx + 2.25, cz + 2.25)) * .12, .5, 1.5)
    img = Image.fromarray(np.clip(im * sh[..., None], 0, 255).astype(np.uint8))
    d3 = ImageDraw.Draw(img)
    q = lambda p: (p[0] / CELL, p[1] / CELL)
    for b in buildings:
        v = min(255, 120 + b["floors"] * 4)
        d3.polygon([q(p) for p in b["poly"].exterior.coords], fill=(v, int(v * .86), int(v * .8)))
    for dk in decks:
        d3.line((*q(dk[:2]), *q(dk[2:4])), fill=(90, 92, 104), width=int(dk[6] * 2 / CELL))
    for name, kind, b in pois:
        x, z = q((b["x"], b["z"]))
        d3.ellipse((x - 4, z - 4, x + 4, z + 4), fill=(255, 40, 40))
    img.save(sys.argv[2])
