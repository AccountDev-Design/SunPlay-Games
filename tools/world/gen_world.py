#!/usr/bin/env python3
"""Genera el plano completo del mundo (world.bin) que despues convierte tools/bake_world.cpp.
Uso: gen_world.py SALIDA.bin [informe.txt]      Mismo resultado siempre: todo usa semillas fijas."""
import hashlib, os, pickle, struct, sys, time
from collections import Counter
import numpy as np
import shapely
from shapely import Point, Polygon, box
import blocks as B
import ground as G
import roads as R
import terrain as T
from ground import M

t0 = time.time()
log = []


def say(*a):
    log.append(" ".join(str(x) for x in a))
    print(f"[{time.time() - t0:5.1f}s]", log[-1], flush=True)


def load_net(out):
    """La red tarda; se guarda junto a la salida mientras no cambie el codigo que la crea."""
    here = os.path.dirname(os.path.abspath(__file__))
    h = hashlib.sha1(b"".join(open(os.path.join(here, f), "rb").read() for f in ("roads.py", "terrain.py"))).hexdigest()[:12]
    c = f"{out}.net-{h}.pkl"
    if os.path.exists(c):
        return pickle.load(open(c, "rb"))
    n = R.Net()
    pickle.dump(n, open(c, "wb"))
    return n


class Soup:
    """Triangulos por sector: material, posicion, normal, uv; y muros para colisiones."""

    def __init__(self):
        self.t = [[] for _ in range(200)]
        self.seg = [[] for _ in range(200)]

    def sector(self, x, z):
        return min(9, max(0, int(z // 100))) * 20 + min(19, max(0, int(x // 100)))

    def tri(self, m, p, n, uv, solid=1, sec=None):
        c = np.mean(p, axis=0)
        self.t[self.sector(c[0], c[2]) if sec is None else sec].append((m, solid, np.asarray(p, "f4"), np.asarray(n, "f4"), np.asarray(uv, "f4")))

    def quad(self, m, a, b, c, d, uv=None, solid=0, sec=None, n=None):
        """a b c d antihorario visto desde fuera."""
        a, b, c, d = (np.asarray(q, float) for q in (a, b, c, d))
        if n is None:
            n = np.cross(c - a, d - b)
            l = np.linalg.norm(n)
            if l < 1e-9:
                return
            n = n / l
        if uv is None:
            w, h = np.linalg.norm(b - a) / 4, np.linalg.norm(d - a) / 4
            uv = [(0, h), (w, h), (w, 0), (0, 0)]
        s = self.sector(*(np.mean([a, b, c, d], axis=0)[[0, 2]])) if sec is None else sec
        N = [n] * 3
        if np.linalg.norm(np.cross(b - a, c - a)) > 1e-6:
            self.tri(m, [a, b, c], N, [uv[0], uv[1], uv[2]], solid, s)
        if np.linalg.norm(np.cross(c - a, d - a)) > 1e-6:
            self.tri(m, [a, c, d], N, [uv[0], uv[2], uv[3]], solid, s)

    def wall(self, x0, z0, x1, z1, y0, y1):
        self.seg[self.sector((x0 + x1) / 2, (z0 + z1) / 2)].append((x0, z0, x1, z1, y0, y1))


def main(out, report=None):
    net = load_net(out)
    say("red:", net.check())
    g = G.Ground(net)
    city = B.City(net, g)
    faces = g.partition(city.patches)
    rp, kind, data, patch = g.classify(city.patches)
    area = sum(f.area for f in faces)
    say(f"particion: {len(faces)} caras, {area:.2f} m2")
    assert abs(area - 2_000_000) < 1, "el mundo debe medir exactamente 2 km2"

    # --- Alturas de cada vertice -------------------------------------------------------
    rings = [[np.array(r.coords)[:-1] for r in (f.exterior, *f.interiors)] for f in faces]
    over = np.full(len(faces), -1)  # cara situada encima de un tunel: ignora la trinchera de acceso
    for p, d, n, y, e, sg in g.portals:
        v = rp - p
        a, l = v @ d, np.abs(v @ n)
        over[(a > 0) & (a < 60) & (l < 60) & (kind == 3)] = e.id
    uniq, inv = np.unique(np.round(np.vstack([q for r in rings for q in r]) * 100).astype(int), axis=0, return_inverse=True)
    xy = uniq / 100.0
    say("vertices:", len(xy))
    H = {-1: g.height(xy)}
    N = {-1: g.normal(xy)}
    for e in set(over) - {-1}:
        H[e], N[e] = g.height(xy, e), g.normal(xy, e)
    rural = shapely.STRtree([q for q, s in zip(g.quads, g.strips) if s.edge.cls == "rural"] + [p for n, p in g.node_poly.items() if not g.urban(n)])
    _, dist = rural.query_nearest(shapely.points(xy), return_distance=True, all_matches=False)
    lift = G.CURB * T.sm(0, 8, dist) * T.sm(700, 716, xy[:, 0]) * T.sm(948, 938, xy[:, 1])
    vid, k = [], 0
    for r in rings:
        rr = []
        for q in r:
            rr.append(inv[k:k + len(q)])
            k += len(q)
        vid.append(rr)
    fy = []  # altura por cara y vertice
    for i, rr in enumerate(vid):
        h = H[over[i]]
        d = {}
        ramp = kind[i] == 0 and g.strips[data[i]].kind == 3
        for q in rr:
            for v in q:
                if ramp:
                    e = g.strips[data[i]].edge
                    s = np.interp(shapely.line_locate_point(shapely.LineString(e.pts), Point(xy[v])), e.s, e.y)
                    d[v] = float(s)
                else:
                    d[v] = float(h[v] + (G.CURB if kind[i] == 2 else lift[v] if kind[i] == 3 else 0))
        fy.append(d)
    soup = Soup()
    # --- Triangulos del suelo ------------------------------------------------------------
    tris = shapely.constrained_delaunay_triangles(np.array(faces, dtype=object))
    where = {tuple(q): i for i, q in enumerate(uniq.tolist())}
    tot, skipped = Counter(), 0
    wlv = T.water_level(xy[:, 0], xy[:, 1])
    wood = T.noise(rp[:, 0], rp[:, 1], 75, 21) > .52
    field = shapely.contains_xy(Polygon([(110, 545), (250, 512), (330, 505), (420, 560), (330, 640), (150, 640)]), rp[:, 0], rp[:, 1])
    for i, tc in enumerate(tris):
        d, hk = fy[i], over[i]
        cx, cz = rp[i]
        sec = soup.sector(cx, cz)
        st = g.strips[data[i]] if kind[i] == 0 else None
        for t in tc.geoms:
            c = np.array(t.exterior.coords)[:3]
            v = [where[(int(round(a * 100)), int(round(b * 100)))] for a, b in c]
            p = np.array([[xy[a][0], d[a], xy[a][1]] for a in v])
            e1, e2 = p[1] - p[0], p[2] - p[0]
            fn = np.array([e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]])
            if fn[1] < 0:
                v, p, fn = v[::-1], p[::-1], -fn
            fn = fn / (np.linalg.norm(fn) + 1e-12)
            wl = wlv[v]
            if kind[i] == 3 and (p[:, 1] < wl - 1.0).all():
                skipped += 1
                continue
            nn = N[hk][v]
            pt = city.patches[patch[i]] if patch[i] >= 0 and kind[i] == 3 else None
            if kind[i] == 0:
                m, uv = st.mat, []
                for q in p[:, [0, 2]]:
                    a, b = st.r0, st.r1
                    d0, d1 = abs((q - a[3]) @ np.array([a[4][1], -a[4][0]])), abs((q - b[3]) @ np.array([b[4][1], -b[4][0]]))
                    f = d0 / max(d0 + d1, 1e-6)
                    ce, nm = a[3] * (1 - f) + b[3] * f, a[4] * (1 - f) + b[4] * f
                    flip = -1 if m == M["crosswalk"] and st.v1 < st.v0 else 1  # la linea de detencion, en el carril de llegada
                    uv.append((.5 + .5 * flip * ((q - ce) @ nm) / st.edge.hw, st.v0 + (st.v1 - st.v0) * f))
            elif pt and pt[2] is not None:
                m = pt[1]
                w = np.array([-pt[3][1], pt[3][0]])
                q = p[:, [0, 2]] - pt[2]
                uv = np.c_[q @ pt[3] / pt[4], q @ w / (15.0 if m == M["court"] else 11.0)]
            else:
                if kind[i] == 1:
                    m = M["asphalt"]
                elif kind[i] == 2:
                    m = M["sidewalk"]
                elif pt:
                    m = pt[1]
                else:
                    my = p[:, 1].mean()
                    mz = p[:, 2].mean()
                    near = (wl > -900).any() and my < wl.max() + 1.0
                    m = M["rock"] if fn[1] < .84 else M["sand"] if (mz > 931 and my < 2.75) or near else M["field"] if field[i] else \
                        M["forest"] if wood[i] else M["grass"]
                sc = {M["asphalt"]: 5, M["sidewalk"]: 3, M["rock"]: 9, M["sand"]: 7, M["paving"]: 4, M["concrete"]: 6, M["path"]: 4, M["field"]: 8}.get(m, 7)
                uv = p[:, [0, 2]] / sc
                if m == M["rock"] and abs(fn[0]) + abs(fn[2]) > .8:
                    uv = np.c_[(p[:, 0] if abs(fn[2]) > abs(fn[0]) else p[:, 2]) / sc, -p[:, 1] / sc]
            tot[G.MATS[m]] += 1
            soup.tri(m, p, nn if fn[1] > .6 or m == M["rock"] else [fn] * 3, uv, 1, sec)
    say("suelo:", sum(tot.values()), "triangulos", dict(tot.most_common()), "bajo el agua:", skipped)
    # --- Bordillos y muros donde dos caras vecinas no estan a la misma altura --------------
    edge = {}
    for i, rr in enumerate(vid):
        for q in rr:
            for a, b in zip(q, np.roll(q, -1)):
                edge.setdefault((min(a, b), max(a, b)), []).append(i)
    curbs = walls = open_edges = 0
    for (a, b), fs in edge.items():
        if len(fs) != 2:
            p, q = xy[a], xy[b]
            if not (max(p[0], q[0]) <= .01 or min(p[0], q[0]) >= 1999.99 or max(p[1], q[1]) <= .01 or min(p[1], q[1]) >= 999.99):
                open_edges += 1
            continue
        i, j = fs
        ya, yb = (fy[i][a], fy[i][b]), (fy[j][a], fy[j][b])
        df = max(abs(ya[0] - yb[0]), abs(ya[1] - yb[1]))
        if df < .02:
            continue
        lo, hi = (i, j) if sum(ya) < sum(yb) else (j, i)
        yl, yh = (fy[lo][a], fy[lo][b]), (fy[hi][a], fy[hi][b])
        yh = (max(yl[0], yh[0]), max(yl[1], yh[1]))
        tun = over[hi] >= 0 and over[lo] < 0 and kind[lo] == 0
        if tun:  # dintel de la boca del tunel
            yl = (min(yl[0] + 5.2, yh[0]), min(yl[1] + 5.2, yh[1]))
        p, q = xy[a], xy[b]
        side = (q[0] - p[0]) * (rp[lo][1] - p[1]) - (q[1] - p[1]) * (rp[lo][0] - p[0])  # el muro mira hacia la cara baja
        P0, P1 = (q, p) if side > 0 else (p, q)  # visto desde la cara baja, antihorario
        l0, l1, h0, h1 = (yl[1], yl[0], yh[1], yh[0]) if side > 0 else (yl[0], yl[1], yh[0], yh[1])
        L = np.hypot(*(q - p))
        ramp = (kind[lo] == 0 and g.strips[data[lo]].kind == 3) or (kind[hi] == 0 and g.strips[data[hi]].kind == 3)
        m = M["curb"] if df < .3 else M["wall_concrete"] if ramp or over[hi] >= 0 else M["wall_rock"]
        sc = 1.2 if m == M["curb"] else 4.0
        soup.quad(m, (P1[0], l1, P1[1]), (P0[0], l0, P0[1]), (P0[0], h0, P0[1]), (P1[0], h1, P1[1]),
                  [(0, 0), (L / sc, 0), (L / sc, -(h0 - l0) / sc if df > .3 else -.2), (0, -(h1 - l1) / sc if df > .3 else -.2)], 0, soup.sector(*rp[lo]))
        curbs, walls = curbs + (df < .3), walls + (df >= .3)
        if df > .55:
            soup.wall(*P0, *P1, min(l0, l1), max(h0, h1))
    say("bordillos:", curbs, "muros:", walls, "bordes abiertos:", open_edges)
    assert open_edges == 0, "la particion tiene huecos"
    structures(net, g, soup)
    water(soup)
    # --- Edificios y objetos ----------------------------------------------------------------
    sol = shapely.STRtree(faces)

    def ground_at(pts):
        pts = np.atleast_2d(pts)
        y = g.height(pts)
        a, b = sol.query(shapely.points(pts), predicate="intersects")
        r = np.zeros(len(pts))
        _, ds = rural.query_nearest(shapely.points(pts), return_distance=True, all_matches=False)
        lf = G.CURB * T.sm(0, 8, ds) * T.sm(700, 716, pts[:, 0]) * T.sm(948, 938, pts[:, 1])
        r[a] = np.where(kind[b] == 2, G.CURB, np.where(kind[b] == 3, lf[a], 0))
        return y + r

    probe = []
    for b in city.buildings:
        u = np.array(b["u"])
        v = np.array([-u[1], u[0]])  # hacia el interior de la manzana
        w, d = b["bays"] * B.BAY / 2, b["depth"] * B.BAY / 2
        c = np.array([b["x"], b["z"]])
        probe += [c - v * d, c - u * w - v * d, c + u * w - v * d, c - u * w + v * d, c + u * w + v * d]
    for b, h in zip(city.buildings, ground_at(np.array(probe)).reshape(-1, 5)):
        b["y"], b["plinth"] = float(h[0]) + .02, float(max(0, h[0] - h.min()) + .4)
    pr = np.array(city.props, dtype=float)
    py = ground_at(pr[:, 1:3])
    pk = np.array(city.parked, dtype=float)
    ky = ground_at(pk[:, :2])
    # auditoria previa: ninguna especificacion de edificio repetida
    sig = Counter((b["kind"], b["bays"], b["depth"], b["floors"], b["seed"]) for b in city.buildings)
    say("edificios:", len(city.buildings), "especificaciones repetidas:", sum(v - 1 for v in sig.values()))
    say("objetos:", dict(Counter(B.PROPS[int(p)] for p in pr[:, 0])), "aparcados:", len(pk))
    zx, zz = np.meshgrid(np.arange(2.5, 2000, 5), np.arange(2.5, 1000, 5))
    z5 = R.zone_at(zx, zz)
    zs = {R.ZONES[i]: int((z5 == i).sum() * 25) for i in range(6)}
    say("zonas m2:", zs, "total", sum(zs.values()))
    assert sum(zs.values()) == 2_000_000
    # --- Escritura ----------------------------------------------------------------------------
    f = open(out, "wb")
    w32 = lambda *a: f.write(struct.pack(f"<{len(a)}i", *[int(x) for x in a]))
    wf = lambda *a: f.write(struct.pack(f"<{len(a)}f", *[float(x) for x in a]))

    def ws(s):
        b = s.encode("utf-8")
        w32(len(b)), f.write(b)

    f.write(b"GWB1")
    names = list(net.node)
    idx = {n: i for i, n in enumerate(names)}
    w32(len(names))
    for n in names:
        p, arms = net.node[n], net.adj[n]
        wf(p[0], net.node_y[n], p[1], max(e.trim[k] for e, k in arms))
        w32(1 if g.signal(n) else 2 if g.crossing(n) else 3 if n[0] == "G" else 0, len(arms))
    w32(len(net.edges))
    for e in net.edges:
        w32(idx[e.a], idx[e.b], R.CLASS_ID[e.cls], int("O" in e.flag))
        sp = e.bridge or e.tunnel or (0, 0)
        wf(e.hw, e.sw, e.trim[0], e.trim[1], sp[0], sp[1], R.CLASS[e.cls][3] / 3.6)
        w32(1 if e.bridge else 2 if e.tunnel else 0, R.CLASS[e.cls][2], int(R.zone_at(*e.pts[len(e.pts) // 2])))
        ws(e.name)
        r = G.rungs(net, e, 0, e.len, sorted([e.trim[0], e.len - e.trim[1]]))
        w32(len(r))
        for s in r:
            p, _, y = G.frame(net, e, s)
            wf(p[0], y, p[1], s)
    w32(len(city.buildings))
    for b in city.buildings:
        w32(b["kind"], b["bays"], b["depth"], b["floors"], b["zone"], b["seed"], b["shop"])
        wf(b["x"], b["y"], b["z"], -b["u"][0], -b["u"][1], b["plinth"])  # el frente (+Z del modelo) mira a la calle, no al patio
    w32(len(pr))
    for p, y in zip(pr, py):
        w32(p[0]), wf(p[1], y, p[2], p[3], p[4])
    w32(len(pk))
    for p, y in zip(pk, ky):
        w32(p[3]), wf(p[0], y, p[1], p[2])
    w32(len(city.pois))
    for n, k, i in city.pois:
        ws(n), ws(k), w32(i)
    w32(len(city.parks))
    for n, x, z in city.parks:
        ws(n), wf(x, ground_at([[x, z]])[0], z)
    z10 = R.zone_at(*np.meshgrid(np.arange(5, 2000, 10), np.arange(5, 1000, 10)))
    f.write(z10.astype("u1").tobytes())
    gx, gz = np.meshgrid(np.arange(-300, 2301, 25.0), np.arange(-300, 1301, 25.0))
    gy = np.where((gx >= 0) & (gx <= 2000) & (gz >= 0) & (gz <= 1000), g.height(np.c_[gx.ravel(), gz.ravel()]).reshape(gx.shape), 0)
    ox, oz = np.maximum(np.maximum(-gx, gx - 2000), 0), np.maximum(-gz, 0)  # montes de fondo fuera del mapa
    edgey = g.height(np.c_[np.clip(gx, 0, 2000).ravel(), np.clip(gz, 0, 1000).ravel()]).reshape(gx.shape)
    o = np.hypot(ox, oz)
    hill = edgey + (70 * T.noise(gx, gz, 170, 31) + 25 * T.noise(gx, gz, 60, 32)) * T.sm(0, 190, o) * T.sm(1000, 700, gz)
    gy = np.where(o > 0, hill, gy)
    gy = np.where(gz > 1000, -6, gy)
    w32(*gy.shape), wf(-300, -300, 25)
    f.write(gy.astype("<f4").tobytes())
    big = 0
    for s in range(200):
        t, q = soup.t[s], soup.seg[s]
        big = max(big, len(t))
        w32(len(t))
        if t:
            f.write(np.array([x[0] for x in t], "u1").tobytes() + np.array([x[1] for x in t], "u1").tobytes())
            f.write(np.array([x[2] for x in t], "<f4").tobytes() + np.array([x[3] for x in t], "<f4").tobytes() + np.array([x[4] for x in t], "<f4").tobytes())
        w32(len(q))
        f.write(np.array(q, "<f4").tobytes())
    f.close()
    say("sector con mas triangulos:", big, " archivo:", os.path.getsize(out) // 1024, "KB")
    if report:
        open(report, "w").write("\n".join(log) + "\n")


def structures(net, g, soup):
    """Tableros de puente, viaducto y tunel."""
    n = 0
    for q in g.decks:
        e = q.edge
        a, b = q.r0, q.r1
        tun = q.kind == 2
        w = e.hw + (0 if tun else e.sw)
        cut = e.tunnel if tun else e.bridge
        P = lambda r, x, dy: np.array([r[3][0] + r[4][0] * x, r[2] + dy, r[3][1] + r[4][1] * x])
        ya, yb = a[2], b[2]
        for r, s in ((a, q.s0), (b, q.s1)):  # encaja con el suelo en los estribos
            if e.cls != "viaduct" and min(abs(s - cut[0]), abs(s - cut[1])) < .05:
                y = float(g.height([r[3]])[0])
                ya, yb = (y, yb) if r is a else (ya, y)
        a, b = (*a[:2], ya, *a[3:]), (*b[:2], yb, *b[3:])
        sec = soup.sector(*((a[3] + b[3]) / 2))
        nrm = np.cross(P(b, 0, 0) - P(a, 0, 0), np.array([-a[4][0], 0, -a[4][1]]))
        nrm = nrm / np.linalg.norm(nrm) * (1 if nrm[1] > 0 else -1)
        soup.quad(q.mat, P(a, -e.hw, 0), P(a, e.hw, 0), P(b, e.hw, 0), P(b, -e.hw, 0), [(0, q.v0), (1, q.v0), (1, q.v1), (0, q.v1)], 1, sec, nrm)
        L = q.s1 - q.s0
        n += 1
        if tun:
            W, Hh = e.hw + .5, 5.2
            for sd in (-1, 1):
                p0, p1, p2, p3 = P(a, sd * W, -.2), P(b, sd * W, -.2), P(b, sd * W, Hh), P(a, sd * W, Hh)
                uv = [(0, 1), (L / 5, 1), (L / 5, 0), (0, 0)]
                soup.quad(M["tunnel_wall"], *((p0, p1, p2, p3) if sd < 0 else (p1, p0, p3, p2)), uv, 0, sec)
                c0, c1 = P(a, sd * e.hw, 0), P(b, sd * e.hw, 0)
                w0, w1 = P(a, sd * W, 0), P(b, sd * W, 0)
                soup.quad(M["curb"], *((w0, c0, c1, w1) if sd < 0 else (c0, w0, w1, c1)), None, 1, sec, np.array([0, 1, 0]))
                soup.wall(p0[0], p0[2], p1[0], p1[2], min(ya, yb) - .5, max(ya, yb) + Hh)
            soup.quad(M["tunnel_wall"], P(a, W, Hh), P(a, -W, Hh), P(b, -W, Hh), P(b, W, Hh), [(0, .1), (.3, .1), (.3, .2), (0, .2)], 0, sec)
            m0, m1 = [(a[3] * (1 - t) + b[3] * t, ya * (1 - t) + yb * t) for t in (.3, .7)]
            for sd in (-1.6, 1.6):
                f = lambda m, x: np.array([m[0][0] + a[4][0] * x, m[1] + Hh - .06, m[0][1] + a[4][1] * x])
                soup.quad(M["tunnel_light"], f(m0, sd + .35), f(m0, sd - .35), f(m1, sd - .35), f(m1, sd + .35), None, 0, sec)
            continue
        th = 1.1
        for sd in (-1, 1):
            if e.sw:  # acera del puente
                i0, i1, o0, o1 = P(a, sd * e.hw, .15), P(b, sd * e.hw, .15), P(a, sd * w, .15), P(b, sd * w, .15)
                soup.quad(M["sidewalk"], *((o0, i0, i1, o1) if sd < 0 else (i0, o0, o1, i1)), None, 1, sec, nrm)
                c0, c1 = P(a, sd * e.hw, 0), P(b, sd * e.hw, 0)
                soup.quad(M["curb"], *((c0, c1, i1, i0) if sd > 0 else (c1, c0, i0, i1)), None, 0, sec)
            up = .95 if e.cls != "viaduct" else .85
            o = w + .25
            A = [P(a, sd * w, 0), P(a, sd * w, up), P(a, sd * o, up), P(a, sd * o, -th)]
            Bq = [P(b, sd * w, 0), P(b, sd * w, up), P(b, sd * o, up), P(b, sd * o, -th)]
            for k in range(3):
                v = (A[k], Bq[k], Bq[k + 1], A[k + 1]) if sd > 0 else (Bq[k], A[k], A[k + 1], Bq[k + 1])
                soup.quad(M["deck_side"], *v, None, 0, sec)
            soup.wall(A[0][0], A[0][2], Bq[0][0], Bq[0][2], min(ya, yb) - .4, max(ya, yb) + up)
        o = w + .25
        soup.quad(M["deck_side"], P(b, -o, -th), P(b, o, -th), P(a, o, -th), P(a, -o, -th), None, 0, sec)
    # pilares: solo donde no invaden una calzada ni el agua profunda
    for e in net.edges:
        if not e.bridge:
            continue
        s = e.bridge[0] + 13
        while s < e.bridge[1] - 9:
            p, nn, y = G.frame(net, e, s)
            for ds in (0, 3, -3, 6, -6, 9):
                p, nn, y = G.frame(net, e, s + ds)
                if g.road.distance(Point(p)) > 1.5:
                    break
            else:
                s += 13
                continue
            y0 = float(g.height([p])[0]) - .5
            if y - y0 > 3:
                r = .75 if e.cls == "viaduct" else 1.0
                for x in ((0,) if e.cls == "viaduct" else (-e.hw * .7, e.hw * .7)):
                    c = p + nn * x
                    for k in range(8):
                        t0_, t1 = k * np.pi / 4, (k + 1) * np.pi / 4
                        q0, q1 = c + r * np.array([np.cos(t0_), np.sin(t0_)]), c + r * np.array([np.cos(t1), np.sin(t1)])
                        soup.quad(M["deck_side"], (q1[0], y0, q1[1]), (q0[0], y0, q0[1]), (q0[0], y - 1.1, q0[1]), (q1[0], y - 1.1, q1[1]), None, 0)
                        if k % 2 == 0:
                            q2 = c + r * np.array([np.cos(t0_ + np.pi / 2), np.sin(t0_ + np.pi / 2)])
                            soup.wall(*q0, *q2, y0, y - 1)
                if e.cls == "viaduct":  # cabezal en T
                    d = np.array([nn[1], -nn[0]])
                    for sd in (-1, 1):
                        v = [p + nn * sd * 3.6 + d * .7, p + nn * sd * 3.6 - d * .7, p + nn * sd * .6 - d * .7, p + nn * sd * .6 + d * .7]
                        for i, j in ((0, 1), (1, 2), (3, 0)):
                            a_, b_ = v[i], v[j]
                            lo = lambda q_: y - 1.9 - 1.2 * (1 - min(1, abs((q_ - p) @ nn) / 3.6))
                            f = [(a_[0], lo(a_), a_[1]), (b_[0], lo(b_), b_[1]), (b_[0], y - 1.1, b_[1]), (a_[0], y - 1.1, a_[1])]
                            c0 = p + nn * sd * 2.1
                            nx = np.cross(np.subtract(f[1], f[0]), np.subtract(f[3], f[0]))
                            soup.quad(M["deck_side"], *(f if nx[[0, 2]] @ ((a_ + b_) / 2 - c0) > 0 else f[::-1]), None, 0)
            s += 26
    say("tableros de puente y tunel:", n)


def water(soup):
    W = M["water"]
    up = np.array([0, 1.0, 0])
    k = 0
    for x in range(0, 2000, 50):
        for z in (950, 975):  # mar dentro del mapa
            soup.quad(W, (x, 0, z + 25), (x + 50, 0, z + 25), (x + 50, 0, z), (x, 0, z), [(x / 12, (z + 25) / 12), ((x + 50) / 12, (z + 25) / 12), ((x + 50) / 12, z / 12), (x / 12, z / 12)], 0, None, up)
            k += 1
    lx, lz, lr, ll = T.LAKE
    lake = Point(0, 0).buffer(lr + 9, quad_segs=5)
    lake = shapely.affinity.translate(shapely.affinity.scale(lake, 1, 1 / 1.12), lx, lz)
    for i in range(20):
        for j in range(10):
            g = lake.intersection(box(i * 100, j * 100, i * 100 + 100, j * 100 + 100))
            if g.area > .5:
                for t in shapely.constrained_delaunay_triangles(g).geoms:
                    c = np.array(t.exterior.coords)[:3]
                    p = np.array([[a, ll, b] for a, b in c])
                    if np.cross(p[1] - p[0], p[2] - p[0])[1] < 0:
                        p = p[::-1]
                    soup.tri(W, p, [up] * 3, p[:, [0, 2]] / 12, 0)
    r = R.resample(T._RIV, 14.0)
    d = np.gradient(r, axis=0)
    d /= np.hypot(*d.T)[:, None]
    nn = np.c_[-d[:, 1], d[:, 0]]
    _, par = T.dist_path(r[:, 0], r[:, 1], T._RIV)
    y = T.river_level(par)
    for i in range(len(r) - 1):
        if not (0 < r[i:i + 2, 1].mean() < 1000):
            continue
        a, b = (r[i] - nn[i] * 15, r[i] + nn[i] * 15), (r[i + 1] - nn[i + 1] * 15, r[i + 1] + nn[i + 1] * 15)
        p = [(a[0][0], y[i], a[0][1]), (a[1][0], y[i], a[1][1]), (b[1][0], y[i + 1], b[1][1]), (b[0][0], y[i + 1], b[0][1])]
        uv = [(0, i * 14 / 12), (2.5, i * 14 / 12), (2.5, (i + 1) * 14 / 12), (0, (i + 1) * 14 / 12)]
        c = np.cross(np.subtract(p[1], p[0]), np.subtract(p[2], p[0]))
        soup.quad(W, *(p if c[1] > 0 else p[::-1]), uv if c[1] > 0 else uv[::-1], 0, None, up)


if __name__ == "__main__":
    main(*sys.argv[1:3])
