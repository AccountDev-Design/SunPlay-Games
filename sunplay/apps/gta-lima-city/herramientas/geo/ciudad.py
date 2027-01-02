#!/usr/bin/env python3
"""Segunda parte: de la base a la ciudad.   TERRITORIO=este ciudad.py base.pkl ciudad.pkl [ciudad_vecina.pkl ...]

  bocas de los cruces, rasantes, viviendas alineadas con su calle, alturas y acabados estimados, zonas y barrios, viaducto de la Linea 1."""
import collections
import math
import pickle
import sys
import time

import numpy as np
import shapely
import shapely.ops
from scipy.ndimage import distance_transform_edt, gaussian_filter, gaussian_filter1d, minimum_filter
from scipy.spatial import cKDTree
from shapely import LineString, MultiPoint, Point, Polygon, STRtree

import correr
import estaciones
import linea1
from territorios import CLAVE, T as TERR
from comun import D, GX, GZ, HC, NHX, NHZ, SECTOR, SUB, W, Relief, smooth

T0 = time.time()
say = lambda *a: print(f"[{time.time() - T0:5.1f}]", *a, flush=True)
B = pickle.load(open(sys.argv[1], "rb"))
P, H, nodes, edges = B["P"], B["H"], B["nodes"], B["edges"]
shapely.prepare(P)
rng = np.random.default_rng(1967)                  # el distrito se creo el 13 de enero de 1967
VEC = [correr.carga(a) for a in sys.argv[3:]]       # territorios ya construidos, llevados a esta esquina
costura = dict(B.get("costura", {}))               # cruce de aqui -> (vecino, cruce de alli)


def encaja(H, cerca, lejos):
    """El relieve de un vecino ya construido manda en su lado de la frontera; el de aqui llega a el poco a poco, entre `cerca` y `lejos` metros."""
    for V in VEC:
        h = V["H"]
        gx, gz = np.meshgrid(np.arange(h.shape[1]) * HC, np.arange(h.shape[0]) * HC)
        suyo = shapely.contains_xy(V["B"]["P"], gx, gz)
        w = smooth(cerca, lejos, distance_transform_edt(~suyo) * HC)
        H = H.copy()
        H[:h.shape[0], :h.shape[1]] = h * (1 - w) + H[:h.shape[0], :h.shape[1]] * w
    return H


H = encaja(H, 18, 90)
if CLAVE != "sjl":
    # El modelo de superficie, suavizado para quitar tejados, deja el Rimac al ras de sus orillas. El cauce se rehunde 2,4 m (estimado): sin eso los puentes no salvan nada
    rio_ = shapely.union_all([g for k, g, _ in B["water"] if k == "river" and "Polygon" in g.geom_type])
    gx, gz = np.meshgrid(np.arange(NHX) * HC, np.arange(NHZ) * HC)
    dentro = distance_transform_edt(shapely.contains_xy(rio_, gx, gz)) * HC
    hondo = 2.4 * smooth(0, 20, dentro)
    for V in VEC:                                  # en la frontera, que va por medio del rio, el fondo es el que ya tiene el vecino
        hondo *= smooth(30, 150, distance_transform_edt(~shapely.contains_xy(V["B"]["P"], gx, gz)) * HC)
    H = H - hondo
    say("cauce del rio rehundido en", round(float((hondo > 1).sum()) * HC * HC / 1e4), "ha")


def offset(l, s, o):                               # punto a `s` metros, `o` a la izquierda de la marcha
    L = l.length
    a, b = l.interpolate(max(0, s - .4)), l.interpolate(min(L, s + .4))
    p, k = l.interpolate(s), max(1e-6, math.hypot(b.x - a.x, b.y - a.y))
    return p.x + (b.y - a.y) / k * o, p.y - (b.x - a.x) / k * o


def away(i, end):
    if not end:
        return line[i]
    if i not in rev:
        rev[i] = LineString(list(line[i].coords)[::-1])
    return rev[i]


def tablas():
    global N, E, line, length, hw, sw, kind, arms, rev
    N, E, rev = len(nodes), len(edges), {}
    line = np.array([e["l"] for e in edges])
    length = shapely.length(line)
    hw, sw = np.array([e["hw"] for e in edges]), np.array([e["sw"] for e in edges])
    kind = np.array([e["k"] for e in edges])
    arms = [[] for _ in range(N)]
    for i, e in enumerate(edges):
        arms[e["a"]].append((i, 0)), arms[e["b"]].append((i, 1))


def bocas(n):
    """Hasta donde llega cada calle antes del cruce, la plaza que queda en medio y su radio."""
    A = [(i, end, away(i, end), hw[i]) for i, end in arms[n]]
    if len(A) == 1:
        return [(A[0][0], A[0][1], .5)], None, 4.0
    if len(A) == 2 and abs(A[0][3] - A[1][3]) < .8:   # la misma calle que sigue: sin plaza en medio
        p, r = [np.array(a[2].interpolate(min(6, a[2].length)).coords[0]) - nodes[n] for a in A]
        if p @ r / max(1e-6, np.hypot(*p) * np.hypot(*r)) < -.80:
            c, o = [], []
            for i, end, l, h in A:
                t = min(1.0, l.length * .3)
                o.append((i, end, t))
                c += [offset(l, t, h), offset(l, t, -h)]
            return o, shapely.convex_hull(MultiPoint(c)), 4.0
    corners, o, r = [], [], 4.0
    for i, end, l, h in A:
        most, t = min(30, l.length * .43), 2.0 + edges[i].get("deja", (0, 0))[end]
        while t < most:
            seg = LineString([offset(l, t, h + .8), offset(l, t, -h - .8)])
            if all((f == i and q == end) or seg.distance(m) > k + .4 for f, q, m, k in A):
                break
            t += 1
        t = min(t, most)
        o.append((i, end, t))
        r = max(r, min(t, 16))
        corners += [offset(l, t, h), offset(l, t, -h)]
    return o, shapely.convex_hull(MultiPoint(corners + [nodes[n]])), r


# ---- 0. Un cruce, un nudo --------------------------------------------------------------------------------------------------------------------
# El dato parte un mismo cruce en varios nudos: uno por calzada, o dos esquinas a pocos metros. Entre ellos quedan tramos en los que no cabe un carro, y los que
# paran ahi tapan todo el cruce. Donde entre las dos bocas no hay sitio para uno, los nudos se juntan; las calles conservan su trazado y solo se alargan hasta el centro.
def funde():
    global nodes, edges, costura
    libre = length.copy()
    for n in range(N):
        for i, _, t in bocas(n)[0]:
            libre[i] -= t
    par, de = list(range(N)), {n: [n] for n in range(N)}

    def raiz(a):
        while par[a] != a:
            par[a] = par[par[a]]
            a = par[a]
        return a

    dentro, hechos = collections.Counter(), 0
    for i in sorted(np.flatnonzero((libre < 9) & (length < 40) & (kind <= 4)), key=lambda i: length[i]):
        a, b = raiz(edges[i]["a"]), raiz(edges[i]["b"])
        if a == b or min(len(arms[edges[i]["a"]]), len(arms[edges[i]["b"]])) < 2:
            continue
        m = de[a] + de[b]
        sale = {e for n in m for e, _ in arms[n]}
        ms = set(m)
        brazos = sum((edges[e]["a"] in ms) != (edges[e]["b"] in ms) for e in sale) + 2 * sum(edges[e]["a"] in ms and edges[e]["b"] in ms and length[e] >= 45 for e in sale)
        q = nodes[m]
        if brazos > 8 or np.hypot(*(q.max(0) - q.min(0))) > 46:   # ocho calles por cruce es lo que admite el juego (WorldData::kArms)
            continue
        par[b] = a
        de[a] = m
        del de[b]
        hechos += 1
    if not hechos:
        return 0
    nuevo, pos = {}, []
    for r, m in de.items():
        nuevo[r] = len(pos)
        w = np.array([len(arms[n]) for n in m], float)
        pos.append((nodes[m] * w[:, None]).sum(0) / w.sum())
    out, visto = [], collections.defaultdict(list)
    for i, e in enumerate(edges):
        a, b = nuevo[raiz(e["a"])], nuevo[raiz(e["b"])]
        if a == b and e["a"] != e["b"] and length[i] < 45:
            continue
        c, deja = list(e["l"].coords), list(e.get("deja", (0, 0)))
        for end, n in ((0, a), (1, b)):
            v = c[0] if not end else c[-1]
            d = math.dist(v, pos[n])
            if d < 1e-6:
                continue
            if d < 1.2:
                c[-end] = tuple(pos[n])
            else:
                c.insert(len(c) if end else 0, tuple(pos[n]))
                deja[end] += d
        l = LineString(c)
        if any(l.hausdorff_distance(o) < 5 for o in visto[(min(a, b), max(a, b))]):   # la misma calle dos veces
            continue
        visto[(min(a, b), max(a, b))].append(l)
        out.append({**e, "l": l, "a": a, "b": b, "deja": tuple(deja)})
    nodes, edges = np.array(pos), out
    costura = {nuevo[raiz(n)]: v for n, v in costura.items()}
    return hechos


tablas()
for _ in range(4):
    antes, k = (N, E), funde()
    tablas()
    say("cruces de varios nudos juntados:", k, "nudos y calles", antes, "->", (N, E))
    if k < 5:
        break

# ---- 0b. La Linea 1 en los distritos del sur va a trozos a ras de suelo: el terreno se hace a ella antes de dar cota a las calles -----------------------
VIA = None
if CLAVE == "sur":
    import linea1_sur
    EST_ = linea1_sur.estaciones(B["metro"], B["crudas"])
    TODO = [e for V in VEC for e in V["edges"]] + edges
    VIA = linea1_sur.rasante(B["metro"], Relief(H), EST_, B["crudas"], VEC[-1]["rail"], TODO)
    PATIO_ = linea1_sur.recinto(B["rail"])
    H = linea1_sur.allana(H, B["metro"], *VIA[:3], hondo=VIA[3], patio=PATIO_)
    say("calles bajo la via:", len(VIA[4]), "; hundidas por falta de sitio:", [(n, round(s), round(m, 1)) for s, m, n in VIA[3]])
    B["metro_ras"] = [shapely.ops.substring(B["metro"]["eje"], VIA[0][j], VIA[0][j + 1]) for j in np.nonzero(VIA[2])[0]]
    say("calles corridas para no pisar la via a ras:", linea1_sur.aparta(edges, nodes, B["metro_ras"], costura))
    tablas()

# ---- 1. Rasantes: cada calle sigue el terreno suavizado, y el terreno se allana a lo ancho de la calzada -----------------------------
G = Relief(H)
ny = G(nodes[:, 0], nodes[:, 1]).astype(float)
nn = np.array([(e["a"], e["b"]) for e in edges])


def fija():
    """En la costura, la cota que ya tiene el vecino: las calles de aqui se adaptan a ella."""
    for n, (v, m) in costura.items():
        ny[n] = COTA[n]


COTA = {n: float(Relief(VEC[v]["H"])(*nodes[n])) for n, (v, m) in costura.items()}
for _ in range(60):                                # los cruces cercanos se acercan entre si: sin escalones
    s, w = np.zeros(N), np.zeros(N)
    k = 1 / np.maximum(length, 12)
    np.add.at(s, nn[:, 0], ny[nn[:, 1]] * k), np.add.at(w, nn[:, 0], k), np.add.at(s, nn[:, 1], ny[nn[:, 0]] * k), np.add.at(w, nn[:, 1], k)
    ny = .82 * ny + .18 * (.6 * s / np.maximum(w, 1e-9) + .4 * G(nodes[:, 0], nodes[:, 1]))
    fija()
MAXG = .24                                         # pendiente maxima de una calle con coches
for _ in range(500):
    d = ny[nn[:, 1]] - ny[nn[:, 0]]
    over = np.abs(d) - MAXG * length
    m = over > .02
    if not m.any():
        break
    k = np.sign(d[m]) * over[m] * .25
    np.add.at(ny, nn[m, 0], k), np.add.at(ny, nn[m, 1], -k)
    fija()
grade = np.abs(ny[nn[:, 1]] - ny[nn[:, 0]]) / length
say("pendiente de las calles, percentiles 50 90 99 max:", (np.percentile(grade, [50, 90, 99, 100]) * 100).round(1), "%")
prof, sx, sz, sy, sh = [], [], [], [], []
for i in range(E):
    n = max(2, int(length[i] / 4.5) + 1)
    s = np.linspace(0, length[i], n)
    c = shapely.get_coordinates(shapely.line_interpolate_point(line[i], s))
    lin = ny[nn[i, 0]] + (ny[nn[i, 1]] - ny[nn[i, 0]]) * s / length[i]
    g = gaussian_filter1d(G(c[:, 0], c[:, 1]), 3, mode="nearest")
    y = lin + (g - lin) * .75 * smooth(0, 14, np.minimum(s, length[i] - s))
    D_ = MAXG * 1.15 * np.abs(s[:, None] - s[None, :])
    y = ((y[None, :] + D_).min(1) + (y[None, :] - D_).max(1)) / 2
    y += (ny[nn[i, 0]] - y[0]) * (1 - s / length[i]) + (ny[nn[i, 1]] - y[-1]) * s / length[i]
    prof.append((s, y))
    sx.append(c[:, 0]), sz.append(c[:, 1]), sy.append(y), sh.append(np.full(n, hw[i]))
if CLAVE != "sjl":
    import puentes
    alto, nalto, fuera_ = puentes.eleva(B, edges, nodes, ny, arms, line, length, prof, set(costura), say)
    # Bajo un puente el terreno sigue siendo el suyo: sus puntos no allanan nada
    for i, m in fuera_.items():
        sx[i], sz[i], sy[i], sh[i] = sx[i][m], sz[i][m], prof[i][1][m], sh[i][m]
else:
    alto, nalto = {}, np.full(N, np.nan)
S = np.column_stack([np.concatenate(sx), np.concatenate(sz)])
Y, HWs = np.concatenate(sy), np.concatenate(sh)
tree = cKDTree(S)
gx, gz = np.meshgrid(np.arange(NHX) * HC, np.arange(NHZ) * HC)
Q = np.column_stack([gx.ravel(), gz.ravel()])
d, q = tree.query(Q, k=4, distance_upper_bound=40, workers=4)
ok = np.isfinite(d)
qq = np.where(ok, q, 0)
e_ = np.where(ok, d - HWs[qq], 1e9)                # metros desde el borde de la calzada
w = np.where(ok, 1 / np.maximum(e_ + 6, .8) ** 3, 0)
ry = (w * Y[qq]).sum(1) / np.maximum(w.sum(1), 1e-12)
near = e_.min(1).reshape(H.shape)
ry = ry.reshape(H.shape)
H = encaja(np.where(near < 24, ry + (H - ry) * smooth(4, 24, near), H), 2, 36)
if VIA:                                            # entre las dos calzadas, otra vez a la cota de la via
    H = linea1_sur.allana(H, B["metro"], *VIA[:3], cerca=6.0, lejos=13.0)
G = Relief(H)
say("relieve allanado bajo las calles; separacion media entre calzada y terreno", round(float(np.abs(G(S[:, 0], S[:, 1]) - Y).mean()), 3), "m")

# ---- 2. Bocas de los cruces ---------------------------------------------------------------------------------------------------------------
trim = np.zeros((E, 2))
hulls, node_r = [None] * N, np.full(N, 4.0)
for n in range(N):
    ts, hulls[n], node_r[n] = bocas(n)
    for i, end, t in ts:
        trim[i, end] = t
say("cruces", N, "radio medio", round(float(node_r.mean()), 1))
sig = [(g.x, g.y) for g, _ in B["infra"]["traffic_signals"]]
signal = np.zeros(N, bool)
nt = cKDTree(nodes)
for p in sig:
    c = [n for n in nt.query_ball_point(p, 38) if len(arms[n]) >= 3 and max(hw[i] for i, _ in arms[n]) > 3]
    if c:
        signal[min(c, key=lambda n: math.dist(nodes[n], p) - 6 * len(arms[n]))] = True
say("semaforos en los datos", len(sig), "-> cruces con semaforo", int(signal.sum()))

# ---- 3. Zonas y barrios, por trozos de 117 m --------------------------------------------------------------------------------------------------
Z_CENTRO, Z_FINAN, Z_RESID, Z_LADERA, Z_PLAYA, Z_INDUS, Z_BOSQUE, Z_CERRO, Z_AGUA, Z_PARQUE = range(10)
h = B["house"]
CX, CZ = GX * 4, GZ * 4
cx, cz = np.meshgrid((np.arange(CX) + .5) * SUB, (np.arange(CZ) + .5) * SUB)
cnt = np.histogram2d(h["z"], h["x"], bins=[CZ, CX], range=[[0, D], [0, W]])[0]
hsl = np.hypot(*np.gradient(gaussian_filter(H, 3), HC))
slope = Relief(hsl)
zslope = slope(cx, cz)
shops = np.histogram2d([p["z"] for p in B["places"]], [p["x"] for p in B["places"]], bins=[CZ, CX], range=[[0, D], [0, W]])[0]
busy = gaussian_filter(shops, 1.1)
zone = np.full((CZ, CX), Z_CERRO, np.uint8)
urban = gaussian_filter((cnt > 6).astype(float), .8) > .25
zone[urban] = Z_RESID
zone[urban & (zslope > .13)] = Z_LADERA
main = shapely.union_all([line[i] for i in range(E) if kind[i] <= 2])
dmain = shapely.distance(shapely.points(cx, cz), main)
zone[urban & (busy > 3.2) & (dmain < 260)] = Z_CENTRO
zone[urban & (busy > 7.5) & (dmain < 160)] = Z_FINAN     # los ejes comerciales mas llenos
ind = shapely.union_all([g for k, g, _ in B["land"] if k == "industrial" and g.area < (300000 if CLAVE == "sjl" else 900000)])   # los poligonos enormes del dato son canteras y cerro
zone[shapely.intersects(shapely.box(cx - 40, cz - 40, cx + 40, cz + 40), ind)] = Z_INDUS
rio = shapely.union_all([g if "Polygon" in g.geom_type else g.buffer(12) for k, g, _ in B["water"] if k in ("river", "canal")])
zone[shapely.dwithin(shapely.points(cx, cz), rio, 40) & ~urban] = Z_AGUA
parks = shapely.union_all([g for k, g, _ in B["land"] if k == "park" and g.area > 9000])
zone[shapely.area(shapely.intersection(shapely.box(cx - 58, cz - 58, cx + 58, cz + 58), parks)) > 6500] = Z_PARQUE
say("trozos por zona", dict(collections.Counter(zone.ravel().tolist())))
hoods = [(n, x, z) for n, t, x, z in B["hoods"] if t != "locality" and not n.startswith("San Juan de Lur")]
if CLAVE != "sjl":                                 # el nombre de un distrito no es el de un barrio
    hoods = [h_ for h_ in hoods if h_[0] not in TERR["distritos"]]
    if CLAVE == "sur":                             # el dato trae aqui 538, muchos de una sola manzana: los que mandan en tres trozos o mas
        d_, q_ = cKDTree([(x, z) for _, x, z in hoods]).query(np.column_stack([cx.ravel(), cz.ravel()]))
        n_ = np.bincount(q_[(d_ < 1500) & urban.ravel()], minlength=len(hoods))
        say("barrios:", len(hoods), "en el dato;", int((n_ > 2).sum()), "con tres trozos o mas")
        hoods = [h_ for h_, k_ in zip(hoods, n_) if k_ > 2]
hk = cKDTree([(x, z) for _, x, z in hoods])
dist, near_h = hk.query(np.column_stack([cx.ravel(), cz.ravel()]))
hood = np.where((dist < 1500) & (cnt.ravel() + urban.ravel() > 0), near_h + 1, 0).reshape(CZ, CX).astype(np.uint8 if len(hoods) < 255 else np.uint16)
zone_at = lambda x, z: zone[np.clip((np.asarray(z) / SUB).astype(int), 0, CZ - 1), np.clip((np.asarray(x) / SUB).astype(int), 0, CX - 1)]

# ---- 4. Viviendas: cada una mira a su calle -------------------------------------------------------------------------------------------------------
n = len(h["x"])
x, z, w_, d_ = h["x"].copy(), h["z"].copy(), h["w"].copy(), h["d"].copy()
tr = STRtree(line)
pts = shapely.points(x, z)
q, dd = tr.query_nearest(pts, return_distance=True, all_matches=False)
near_e = np.zeros(n, int)
near_e[q[0]] = q[1]
ld = np.full(n, 1e9)
ld[q[0]] = dd
s = shapely.line_locate_point(line[near_e], pts)
p = shapely.get_coordinates(shapely.line_interpolate_point(line[near_e], s))
a = shapely.get_coordinates(shapely.line_interpolate_point(line[near_e], np.maximum(s - 3, 0)))
b = shapely.get_coordinates(shapely.line_interpolate_point(line[near_e], np.minimum(s + 3, length[near_e])))
t = b - a
t /= np.maximum(np.hypot(*t.T), 1e-6)[:, None]
side = np.sign((x - p[:, 0]) * t[:, 1] - (z - p[:, 1]) * t[:, 0])          # +1: a la izquierda de la marcha
side[side == 0] = 1
nrm = np.column_stack([-t[:, 1] * side, t[:, 0] * side])                    # de la casa a la calle
# el lado del rectangulo que mira a la calle
U = np.column_stack([h["ux"], h["uz"]])
V = np.column_stack([-U[:, 1], U[:, 0]])
du, dv = np.abs((U * nrm).sum(1)), np.abs((V * nrm).sum(1))
swap = du > dv
f = np.where(swap[:, None], U, V)
f *= np.sign((f * nrm).sum(1))[:, None]
w_, d_ = np.where(swap, h["d"], h["w"]), np.where(swap, h["w"], h["d"])
turn = np.degrees(np.arccos(np.clip((f * nrm).sum(1), -1, 1)))
half = hw[near_e] + sw[near_e]                                              # del eje al limite de los lotes
gap = ld - d_ / 2 - half
# Medidas: el rectangulo que envuelve una planta irregular es mayor que ella
k = np.sqrt(np.clip(h["fill"], .55, 1))
w_, d_ = w_ * k, d_ * k
ends = (s > trim[near_e, 0] * .5) & (s < length[near_e] - trim[near_e, 1] * .5)
row = (gap < 4.5) & (gap > -d_ * .8 - 1) & (turn < 24) & ends & (ld < 40)   # primera fila
f = np.where((row & (turn < 24))[:, None], nrm, f)
say("en primera fila", int(row.sum()), "de", n)
# Primera fila: la fachada, en el limite del lote; el fondo se conserva
back = ld + d_ / 2                                                          # la trasera no se mueve
nd = np.clip(back - half, 3.0, None)
depth = np.where(row, np.minimum(nd, d_ + 5), d_)
lat = np.where(row, half + depth / 2, ld)
cxz = p - nrm * lat[:, None]
x, z, d_ = np.where(row, cxz[:, 0], x), np.where(row, cxz[:, 1], z), depth
# Los de atras no invaden la calzada
bad = ~row & (ld < half + np.minimum(w_, d_) / 2 - .3)
push = half + np.minimum(w_, d_) / 2 + .2
x[bad], z[bad] = (p - nrm * push[:, None])[bad].T
rec = []                                                                    # x, z, w, d, fx, fz, origen, tramo, lado, s, fila
order = np.lexsort((s, side, near_e))
of = collections.defaultdict(list)
for i in order:
    if row[i]:
        of[near_e[i], side[i]].append(i)
s0, s1 = s - w_ / 2, s + w_ / 2
for (e, sd), l in of.items():                       # vecinas en la misma acera: ni se pisan ni dejan rendijas
    for i, j in zip(l, l[1:]):
        g = s0[j] - s1[i]
        if g < 0:                                   # se reparten el solape
            m = (max(s0[i] + 1.2, min(s0[j], s1[i])) + min(s1[j] - 1.2, max(s0[j], s1[i]))) / 2
            s1[i] = s0[j] = m
        elif g < 2.6:
            m = s1[i] + g / 2
            s1[i] = s0[j] = m
nw = np.where(row, np.maximum(s1 - s0, 1.2), w_)
sm = np.where(row, (s0 + s1) / 2, s)
c = shapely.get_coordinates(shapely.line_interpolate_point(line[near_e], np.clip(sm, 0, length[near_e])))
shift = (sm - np.clip(sm, 0, length[near_e]))[:, None] * t
c = c + shift - nrm * lat[:, None]
x, z, w_ = np.where(row, c[:, 0], x), np.where(row, c[:, 1], z), nw
area = w_ * d_
slp, zn = slope(x, z), zone_at(x, z)
big = (area > 420) | np.isin(np.array([str(q) for q in h["cls"]]), ["school", "church", "industrial", "commercial", "hospital", "university", "college", "retail", "train_station", "kindergarten", "apartments", "stadium", "temple", "chapel", "grandstand", "roof"])
# Consolidacion: 0, recien levantado en la ladera; 1, casco antiguo junto a una avenida
main_d = shapely.distance(shapely.points(x, z), main)
elev = G(x, z)
if CLAVE == "sjl":
    cons = np.clip(1.08 - 3.0 * np.maximum(slp - .04, 0) - main_d / 2600 - np.maximum(elev - 330, 0) / 700 + .12 * (z > 13500), 0, 1)
else:                                              # el valle sube de 180 a 900 m: cuenta la altura sobre su fondo, no la del mar
    fondo = gaussian_filter(minimum_filter(H[::10, ::10], 35), 8)
    sobre = elev - Relief(fondo, HC * 10)(x, z)
    cons = np.clip(1.08 - 3.0 * np.maximum(slp - .04, 0) - main_d / 2600 - np.maximum(sobre - 60, 0) / 320, 0, 1)
r = rng.random(n)
ave = row & (kind[near_e] <= 2)
fl = np.zeros(n, int)
TAB = np.array([[.72, .96, 1, 1, 1, 1], [.42, .86, .985, 1, 1, 1], [.20, .62, .92, .99, 1, 1], [.11, .40, .78, .95, .99, 1]])
kc = np.clip((cons * 4).astype(int), 0, 3)
fl = 1 + (r[:, None] > TAB[kc]).sum(1)
fl += (ave & (rng.random(n) < .45)) + (ave & (rng.random(n) < .18))
fl = np.where(area < 22, np.minimum(fl, 2), fl)
fl = np.where((area < 14) | (np.minimum(w_, d_) < 2.6), 1, fl)
fl = np.where(~row & (rng.random(n) < .35), np.maximum(1, fl - 1), fl)
known = h["floors"] > 0
fl = np.where(known, np.clip(h["floors"], 1, 20), np.where(h["height"] > 0, np.maximum(1, np.round(h["height"] / 2.7)), fl)).astype(int)
est_floor = ~known & ~(h["height"] > 0)
say("plantas (media por consolidacion)", [round(float(fl[kc == q].mean()), 2) for q in range(4)], "con altura en los datos:", int((~est_floor).sum()))

# Lotes anchos: varias casas pegadas que el dato trae como una sola
out = {k: [] for k in ("x", "z", "w", "d", "fx", "fz", "floors", "cons", "row", "edge", "src", "cls", "name", "s", "side", "split")}
many = np.where(row & ~big & (w_ > 12.5) & (d_ > 5), np.clip(np.round(w_ / 7.6), 1, 8), 1).astype(int)
many2 = np.where(~row & ~big & (np.maximum(w_, d_) > 16) & (np.minimum(w_, d_) > 5), np.clip(np.round(w_ / 8.5), 1, 6), 1).astype(int)
many = np.maximum(many, many2)
rx, rz = f[:, 1], -f[:, 0]                          # derecha de la fachada
for i in range(n):
    m = many[i]
    cut = np.cumsum(np.concatenate([[0], rng.uniform(.8, 1.2, m)])) if m > 1 else np.array([0, 1.0])
    cut = cut / cut[-1]
    for j in range(m):
        u = (cut[j] + cut[j + 1]) / 2 - .5
        out["x"].append(x[i] + rx[i] * u * w_[i]), out["z"].append(z[i] + rz[i] * u * w_[i])
        out["w"].append(w_[i] * (cut[j + 1] - cut[j])), out["d"].append(d_[i])
        out["fx"].append(f[i, 0]), out["fz"].append(f[i, 1])
        out["floors"].append(fl[i] if m == 1 or est_floor[i] is False else max(1, fl[i] + (int(rng.integers(-1, 2)) if m > 1 else 0)))
        out["cons"].append(cons[i]), out["row"].append(row[i]), out["edge"].append(near_e[i]), out["src"].append(h["src"][i]), out["cls"].append(h["cls"][i] or ("big" if big[i] else "")), out["name"].append(h["name"][i]), out["s"].append(s[i]), out["side"].append(side[i]), out["split"].append(m > 1)
casa = {k: np.array(v) if k not in ("cls", "name", "src") else v for k, v in out.items()}
say("edificios", len(casa["x"]), "(", int(casa["split"].sum()), "salen de partir plantas de varias casas )")

# ---- 5. Linea 1: eje del viaducto, de la cola de via al otro lado del rio, ramal y patio de Bayovar --------------------------------------------------------
MT = B["metro"]
mayores, obra, tipo_via = [], [], None
if VIA:                                            # de Arriola a Villa El Salvador: las trece estaciones de antes y todo lo suyo, tal cual; detras, las nuevas
  axis, ANTES = MT["eje"], VEC[-1]
  st, mayores = [dict(q) for q in ANTES["stations"]] + EST_, ANTES["mayores"]
  ss, rail_y, tipo_via = VIA[:3]
  nj = int(np.searchsorted(ss, MT["corte_sur"]))
  ya = ANTES["pilar"][:nj]
  patio = ANTES["patio"] + linea1_sur.patio(B["rail"], G, MT, ss, rail_y)
  libre_ = [(round(float(np.interp(s, ss, rail_y)) - linea1.TABLERO - float(G(*MT["eje"].interpolate(s).coords[0])), 1), n, round(s)) for s, _, _, n in VIA[4]]
  say("pendiente mayor de la via:", round(float(np.abs(np.diff(rail_y) / np.diff(ss)).max()) * 100, 1), "%; metros libres sobre cada calle que pasa por debajo, el menor:", min(libre_), sorted(libre_)[:9])
  assert [q["name"] for q in st] == list(estaciones.TODAS) + list(linea1_sur.NOMBRES)
  obra, bocas = estaciones.obra(MT, st, B["crudas"], ss, rail_y, G, TODO, [ss[j] + ya[j] * (ss[j + 1] - ss[j]) for j in range(nj) if ya[j] >= 0], hechas=ANTES["obra"])
  at_, vanos = linea1.pilares(MT, ss, rail_y, G, TODO, st, mayores, ya, bocas, evita=bocas)
  at_[(tipo_via == 1) & (np.arange(len(at_)) >= nj)] = -1
  say("Linea 1:", round(axis.length), "m;", [(q["name"], round(q["s"])) for q in st[13:]], "; piezas de las estaciones:", len(obra), "; a ras:", int(tipo_via.sum()) * 24, "m")
  say("pilares", int((at_ >= 0).sum()), "vanos: mediana", round(float(np.median(vanos)), 1))
elif MT and TERR["linea1"] == "sigue":               # de Caja de Agua a Arriola: pasa tambien por distritos ya hechos, asi que mira las calles y el relieve de todos
  axis, ANTES = MT["eje"], VEC[0]
  C_ = B["crudas"]
  st = [dict(q) for q in ANTES["stations"]] + linea1.estaciones(MT, dict(subway_station=[(q["punto"], n_) for n_, q in C_.items()], anden=[(a, "") for q in C_.values() for a in q["andenes"]]),
                                                               dict(poly=[c for q in C_.values() for c in q["cuerpos"]], cls=["train_station"] * sum(len(q["cuerpos"]) for q in C_.values())), G, linea1.NUEVAS)
  assert [q["name"] for q in st] == list(estaciones.TODAS), [q["name"] for q in st]
  TODO = [e for V in VEC for e in V["edges"]] + edges
  rios = [g for S_ in VEC + [dict(B=B)] for k_, g, _ in S_["B"]["water"] if k_ == "river" and "Polygon" in g.geom_type]
  mayores = linea1.puentes_mayores(MT, [shapely.union_all(rios)])
  ss, rail_y = linea1.rasante_sur(MT, G, st, ANTES["rail"], mayores, TODO)
  patio = ANTES["patio"]
  say("pendiente mayor de la via:", round(float(np.abs(np.diff(rail_y) / np.diff(ss)).max()) * 100, 1), "%")
  say("puentes en voladizo:", [(q["nombre"], [round(v) for v in q["s"]]) for q in mayores])
  nj = int(np.searchsorted(ss, MT["corte_sur"]))   # hasta aqui, los pilares que ya estaban
  ya = ANTES["pilar"][:nj]
  obra, bocas = estaciones.obra(MT, st, C_, ss, rail_y, G, TODO, [ss[j] + ya[j] * (ss[j + 1] - ss[j]) for j in range(nj) if ya[j] >= 0])
  at_, vanos = linea1.pilares(MT, ss, rail_y, G, TODO, st, mayores, ya, bocas)
  say("Linea 1:", round(axis.length), "m;", [(q["name"], round(q["s"])) for q in st], "; piezas de las estaciones:", len(obra))
  say("pilares", int((at_ >= 0).sum()), "vanos: mediana", round(float(np.median(vanos)), 1), "; los mayores", np.sort(vanos)[-8:].round(1))
elif MT:
  axis = MT["eje"]
  st = linea1.estaciones(MT, B["infra"], h, G)
  ss, rail_y, patio = linea1.rasante(MT, G, st)
  say("pendiente mayor de la via:", round(float(np.abs(np.diff(rail_y) / np.diff(ss)).max()) * 100, 1), "%")
  at_, vanos = linea1.pilares(MT, ss, rail_y, G, edges, st)
  say("Linea 1:", round(axis.length), "m; bajada al patio", round(MT["pendiente"] * 100, 1), "%;", [(q["name"], round(q["s"])) for q in st])
  say("pilares", int((at_ >= 0).sum()), "vanos: mediana", round(float(np.median(vanos)), 1), "mayor", round(float(vanos.max()), 1), "; de mas de 40 m:", int((vanos > 40).sum()))
else:                                              # el este no tiene Linea 1 propia: pasa por El Agustino, y la trae la etapa 2
  axis, st, ss, rail_y, patio, at_ = None, [], np.zeros(0), np.zeros(0), [], np.zeros(0)

# ---- La calzada, libre -----------------------------------------------------------------------------------------------------------------------------
# Las calles y las casas salen de fuentes distintas y alguna se cruza. Se toman puntos a lo ancho de cada calzada: la casa que pisa la mitad central se quita, y la que
# solo asoma, se encoge.
pts, medio = [], []
for i, e in enumerate(edges):
    if e["k"] > 5:
        continue
    l, a, b = e["l"], trim[i][0], trim[i][1]
    for s_ in np.arange(min(a, 2.0), l.length - min(b, 2.0), 2.0):
        p0, p1 = np.array(l.interpolate(s_).coords[0]), np.array(l.interpolate(min(l.length, s_ + .5)).coords[0])
        d0 = p1 - p0
        if (n0 := np.hypot(*d0)) > 1e-6:
            for k in (-1, -.5, 0, .5, 1):
                pts.append(p0 + np.array([-d0[1], d0[0]]) / n0 * k * (hw[i] + (.35 if e["k"] <= 4 else 0))), medio.append(abs(k) < .6)
pts, medio = shapely.points(np.array(pts)), np.array(medio)
fuera, quien = linea1.invaden(MT, st, casa) if MT else (np.zeros(len(casa["x"]), bool), {})
for V in VEC:                                      # el viaducto del vecino se asoma a este lado
    if V["metro"] and not MT:
        mas, quien = linea1.invaden(V["metro"], V["stations"], casa)
        fuera |= mas
say("en el corredor del tren:", quien)
for vuelta in range(4):
    X_, Z_, FX, FZ, W_, D_ = (np.asarray(casa[k], float) for k in ("x", "z", "fx", "fz", "w", "d"))
    r_, f_, o_ = np.column_stack([FZ, -FX]) * (W_ / 2)[:, None], np.column_stack([FX, FZ]) * (D_ / 2)[:, None], np.column_stack([X_, Z_])
    arbol = STRtree(pts)
    h_, q_ = arbol.query(shapely.polygons(np.stack([o_ + r_ + f_, o_ - r_ + f_, o_ - r_ - f_, o_ + r_ - f_], axis=1)), predicate="contains")
    vive = ~fuera[h_]
    h_, q_ = h_[vive], q_[vive]
    centro = np.unique(h_[medio[q_]])
    asoma = np.setdiff1d(np.unique(h_), centro)
    if not vuelta:
        say("casas que pisan la calzada:", len(centro), "por el medio y", len(asoma), "por el borde")
    fuera[centro] = True
    casa["w"][asoma] *= .86
    casa["d"][asoma] *= .86
    fuera[asoma[(casa["w"][asoma] < 2.6) | (casa["d"][asoma] < 2.6)]] = True
fuera[np.unique(h_)] = True
# Duplicadas: dos fuentes vieron el mismo tejado. Si una tapa mas del 60 % de otra, sobra la pequena; si se muerden menos, la pequena cede fondo
X_, Z_, FX, FZ, W_, D_ = (np.asarray(casa[k], float) for k in ("x", "z", "fx", "fz", "w", "d"))
r_, f_, o_ = np.column_stack([FZ, -FX]) * (W_ / 2)[:, None], np.column_stack([FX, FZ]) * (D_ / 2)[:, None], np.column_stack([X_, Z_])
plantas = shapely.polygons(np.stack([o_ + r_ + f_, o_ - r_ + f_, o_ - r_ - f_, o_ + r_ - f_], axis=1))
i_, j_ = STRtree(plantas).query(plantas, predicate="intersects")
m = (i_ < j_) & ~fuera[i_] & ~fuera[j_]
i_, j_ = i_[m], j_[m]
peq = np.where(W_[i_] * D_[i_] <= W_[j_] * D_[j_], i_, j_)
come = shapely.area(shapely.intersection(plantas[i_], plantas[j_])) / (W_[peq] * D_[peq])
fuera[peq[come > .6]] = True
cede = np.unique(peq[(come > .12) & (come <= .6)])
cede = cede[~fuera[cede]]
nd_ = np.maximum(casa["d"][cede] * .74, np.minimum(casa["d"][cede], 3.0))
casa["x"][cede] += np.asarray(casa["fx"])[cede] * (casa["d"][cede] - nd_) / 2     # la fachada no se mueve: se acorta por detras
casa["z"][cede] += np.asarray(casa["fz"])[cede] * (casa["d"][cede] - nd_) / 2
casa["d"][cede] = nd_
say("duplicadas quitadas:", int((come > .6).sum()), "; recortadas por detras:", len(cede))
for k in list(casa):
    casa[k] = [v for v, q in zip(casa[k], fuera) if not q] if isinstance(casa[k], list) else casa[k][~fuera]
say("quitadas", int(fuera.sum()), "de", len(fuera))
pickle.dump(dict(territorio=CLAVE, distritos=B.get("distritos"), costura=costura, alto=alto, nalto=nalto, puentes=B.get("puentes", []), tren=B.get("tren", []), B=dict(P=P, limit=B["limit"], land=B["land"], water=B["water"], trees=B["trees"], peaks=B["peaks"], infra=B["infra"], foot=B["foot"], places=B["places"], hoods=hoods, origin=B["origin"], YMIN=B["YMIN"]), H=H, nodes=nodes, ny=ny, edges=edges, prof=prof, trim=trim, hulls=hulls, node_r=node_r, signal=signal, arms=arms, zone=zone, hood=hood, casa=casa, axis=axis, rail=(ss, rail_y), stations=st, patio=patio, pilar=at_, metro=MT, mayores=mayores, obra=obra, tipo_via=tipo_via, edificios=[(n, c, float(a), float(b)) for n, c, a, b in zip(h["name"], h["cls"], h["x"], h["z"]) if n and c != "train_station"]), open(sys.argv[2], "wb"))
say("listo")
