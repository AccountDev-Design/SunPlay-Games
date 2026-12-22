"""Suelo del mundo como particion plana exacta: calzada, cruces, aceras y parcelas comparten
vertices, asi que no hay huecos, solapes ni parpadeos. Tambien puentes, viaducto, tunel y agua."""
import numpy as np
import shapely
from scipy.spatial import cKDTree
from shapely import LineString, MultiPolygon, Point, Polygon, STRtree, box
from shapely.ops import polygonize, unary_union
import roads as R
import terrain as T

MATS = ["road4", "road2", "road_rural", "road_ring", "crosswalk", "asphalt", "sidewalk", "grass", "dirt", "rock", "sand", "paving", "concrete", "parking",
        "water", "curb", "wall_rock", "wall_concrete", "deck_side", "tunnel_wall", "tunnel_light", "field", "wood", "court", "path", "rail", "forest"]
M = {k: i for i, k in enumerate(MATS)}
GRID = .01
CURB = .15
ROAD_MAT = {"avenue": "road4", "street": "road2", "rural": "road_rural", "ring": "road_ring", "viaduct": "road_rural"}
ROAD_LEN = {"avenue": 14.0, "street": 12.0, "rural": 12.0, "ring": 12.0, "viaduct": 12.0}


def key(p):
    return (int(round(p[0] * 100)), int(round(p[1] * 100)))


class Strip:
    __slots__ = "edge s0 s1 r0 r1 mat v0 v1 kind".split()


def frame(net, e, s):
    p, y = net.at(e, s)
    a, _ = net.at(e, max(0, s - 1.2))
    b, _ = net.at(e, min(e.len, s + 1.2))
    d = (b - a) / np.hypot(*(b - a))
    return p, np.array([-d[1], d[0]]), y  # derecha respecto al avance a->b (x este, z sur)


def rungs(net, e, a, b, fixed):
    """Cortes transversales: juntos en curva o cambio de rasante, separados en recta."""
    out, s = [a], a
    while s < b - .01:
        d0 = frame(net, e, s)
        step = 12.0
        for t in (12, 9, 6, 4):
            m, q = net.at(e, min(b, s + t)), net.at(e, min(b, s + t / 2))
            bow = np.hypot(*(q[0] - (d0[0] + m[0]) / 2)) + 1.5 * abs(q[1] - (d0[2] + m[1]) / 2)
            step = t
            if bow < .10:
                break
        n = s + step
        for f in fixed:
            if s + .05 < f < n + 2.5:
                n = f
                break
        if b - n < 2.5:
            n = b
        out.append(n)
        s = n
    return out


class Ground:
    def __init__(self, net):
        self.net = net
        self.strips, self.decks = [], []
        self.build_strips()
        self.nodes_poly()
        self.build_walks()
        self.samples()

    # ---- Calzadas ------------------------------------------------------------------
    def urban(self, n):
        return any(e.sw > 0 for e, _ in self.net.adj[n])

    def signal(self, n):
        arms = self.net.adj[n]
        return n[0] != "G" and len(arms) >= 3 and sum(e.cls == "avenue" for e, _ in arms) >= 2

    def crossing(self, n):
        return n[0] != "G" and self.urban(n) and len(self.net.adj[n]) >= 3

    def build_strips(self):
        net, self.ends = self.net, {}
        for e in net.edges:
            a, b = e.trim[0], e.len - e.trim[1]
            marks = []
            if e.sw > 0:
                if self.crossing(e.a):
                    marks.append((a + .6, a + 5.4, 0))
                if self.crossing(e.b):
                    marks.append((b - 5.4, b - .6, 1))
            fixed = sorted([m for x in marks for m in x[:2]] + list(e.bridge or e.tunnel or ()))
            r = rungs(net, e, a, b, fixed)
            for s0, s1 in zip(r, r[1:]):
                q = Strip()
                q.edge, q.s0, q.s1 = e, s0, s1
                p0, n0, y0 = frame(net, e, s0)
                p1, n1, y1 = frame(net, e, s1)
                q.r0, q.r1 = (np.round(p0 - n0 * e.hw, 2), np.round(p0 + n0 * e.hw, 2), y0, p0, n0), (np.round(p1 - n1 * e.hw, 2), np.round(p1 + n1 * e.hw, 2), y1, p1, n1)
                L = ROAD_LEN[e.cls]
                q.mat, q.v0, q.v1 = M[ROAD_MAT[e.cls]], s0 / L, s1 / L
                m = (s0 + s1) / 2
                for x0, x1, end in marks:
                    if x0 - .1 < m < x1 + .1:
                        q.mat = M["crosswalk"]
                        q.v0, q.v1 = ((s0 - x0) / 4.8, (s1 - x0) / 4.8) if end == 0 else ((x1 - s0) / 4.8, (x1 - s1) / 4.8)
                q.kind = 0
                for x0, x1, k in net.spans(e, a, b):
                    if x0 <= m <= x1:
                        q.kind = k
                if e.cls == "viaduct" and q.kind == 0:
                    q.kind = 3  # rampa con muros: altura propia, no arrastra el terreno
                (self.strips if q.kind in (0, 3) else self.decks).append(q)
            self.ends[(e.id, 0)] = [q for q in (self.strips + self.decks) if q.edge is e][0].r0
            self.ends[(e.id, 1)] = [q for q in (self.strips + self.decks) if q.edge is e][-1].r1

    def nodes_poly(self):
        self.node_poly = {}
        for n, arms in self.net.adj.items():
            c = self.net.node[n]
            it = []
            for e, k in arms:
                l, r, y, p, nn = self.ends[(e.id, k)]
                if k == 1:
                    l, r, nn = r, l, -nn  # siempre vista saliendo del cruce
                d = np.array([nn[1], -nn[0]])
                it.append((np.arctan2(*(p - c)[::-1]), l, r, d))
            it.sort(key=lambda t: t[0])
            pts = []
            for i, (_, l, r, d) in enumerate(it):
                _, l2, r2, d2 = it[(i + 1) % len(it)]
                pts += [l, r]
                a, b = (r, l2)
                if len(it) == 1:
                    continue
                den = d[0] * d2[1] - d[1] * d2[0]
                gap = np.hypot(*(b - a))
                if gap < .3:
                    continue
                if abs(den) > .2:  # esquina redondeada tangente a los dos bordes
                    t = ((b - a)[0] * d2[1] - (b - a)[1] * d2[0]) / den
                    x = a + d * t
                    if t < 0 and np.hypot(*(x - a)) < 26 and np.hypot(*(x - b)) < 26:
                        for u in (.25, .5, .75):
                            pts.append(np.round((1 - u) ** 2 * a + 2 * u * (1 - u) * x + u * u * b, 2))
            g = Polygon(pts)
            if not g.is_valid:
                g = shapely.make_valid(g)
                g = max((p for p in getattr(g, "geoms", [g]) if p.geom_type == "Polygon"), key=lambda p: p.area)
            self.node_poly[n] = g

    def build_walks(self):
        quad = lambda q: Polygon([q.r0[0], q.r0[1], q.r1[1], q.r1[0]])
        self.quads = [quad(q) for q in self.strips]
        self.road = shapely.union_all(self.quads + list(self.node_poly.values()), grid_size=GRID)
        grow = []
        run = {}
        for q in self.strips:
            if q.edge.sw > 0:
                run.setdefault((q.edge.id, q.s0 > (q.edge.bridge or (1e9,))[0]), []).append(q)
        for qs in run.values():  # banda continua por tramo: borde exterior sin dientes
            w = qs[0].edge.hw + qs[0].edge.sw
            c = [(q.r0[3], q.r0[4]) for q in qs] + [(qs[-1].r1[3], qs[-1].r1[4])]
            band = Polygon([p - n * w for p, n in c] + [p + n * w for p, n in c[::-1]])
            grow.append(band if band.is_valid else band.buffer(0))
        for n, g in self.node_poly.items():
            sw = [e.sw for e, _ in self.net.adj[n]]
            if min(sw) > 0:
                grow.append(g.buffer(max(sw), quad_segs=3))
        c = Point(R.G0)
        isl = c.buffer(R.GR - 4, quad_segs=12)  # isleta de la glorieta
        walk = shapely.union_all(grow + [c.buffer(R.GR + 4 + 4.2, quad_segs=12)], grid_size=GRID)
        rural = shapely.union_all([g.buffer(.02) for q, g in zip(self.strips, self.quads) if q.edge.sw == 0 and q.edge.cls == "rural"])
        walk = walk.difference(self.road, grid_size=GRID).difference(rural, grid_size=GRID).difference(isl, grid_size=GRID)
        walk = walk.simplify(.06)
        walk = MultiPolygon([p for p in getattr(walk, "geoms", [walk]) if p.geom_type == "Polygon" and p.area > 4])
        self.island = isl
        self.walk = shapely.set_precision(walk, GRID)
        self.world = box(0, 0, T.W, T.H)
        self.land = self.world.difference(self.road, grid_size=GRID).difference(self.walk, grid_size=GRID)

    # ---- Altura ---------------------------------------------------------------------
    def samples(self):
        P, Y, C, E, D, S = [], [], [], [], [], []
        for q in self.strips:
            if q.kind == 3:
                continue
            e = q.edge
            n = max(1, int((q.s1 - q.s0) / 2.5))
            for t in np.linspace(q.s0, q.s1, n + 1):
                p, nn, y = frame(self.net, e, t)
                P.append(p), Y.append(y), C.append(e.hw + e.sw + .4), E.append(e.id), D.append([nn[1], -nn[0]])
                S.append(np.interp(t, e.s, np.gradient(e.y, R.STEP)))
        for n, g in self.node_poly.items():
            hw = max(e.hw + e.sw for e, _ in self.net.adj[n])
            for e, k in self.net.adj[n]:
                if e.cls == "viaduct":
                    continue
                for t in np.linspace(0, e.trim[k], max(2, int(e.trim[k] / 2.5) + 1)):
                    p, nn, _ = frame(self.net, e, t if k == 0 else e.len - t)
                    P.append(p), Y.append(self.net.node_y[n]), C.append(hw + .4), E.append(e.id), D.append([nn[1], -nn[0]]), S.append(0.0)
        self.sP, self.sY, self.sC, self.sE, self.sD, self.sS = map(np.array, (P, Y, C, E, D, S))
        self.tree = cKDTree(self.sP)
        self.portals = []
        for e in self.net.edges:
            if e.tunnel:
                for s, sg in ((e.tunnel[0], 1), (e.tunnel[1], -1)):
                    p, nn, y = frame(self.net, e, s)
                    self.portals.append((p, np.array([nn[1], -nn[0]]) * sg, nn, y, e, sg))

    def height(self, p, exclude=None):
        """Altura final del terreno en puntos Nx2 (sin bordillos)."""
        p = np.atleast_2d(np.asarray(p, float))
        n0 = T.nat(p[:, 0], p[:, 1])
        d, i = self.tree.query(p, k=14)
        dp = p[:, None] - self.sP[i]
        # plano local de la calzada: distancia al eje, corrige el muestreo cada 2,5 m
        run = (dp * self.sD[i]).sum(2)
        al = np.clip(run, -1.6, 1.6)
        d = np.sqrt(np.maximum((dp ** 2).sum(2) - al ** 2, 0))
        e = np.maximum(d - self.sC[i], 0)
        if exclude is not None:
            e = np.where(self.sE[i] == exclude, 1e6, e)
        w = 1 / (e + .02) ** 3
        y = (w * (self.sY[i] + self.sS[i] * np.clip(run, -5, 5))).sum(1) / w.sum(1)
        em = e.min(1)
        city = T.sm(700, 760, p[:, 0]) * T.sm(952, 930, p[:, 1])
        delta = np.abs(n0 - y)
        Db = np.clip(2.0 * delta, 9, 46) * (1 - city) + np.clip(5 * delta, 42, 80) * city
        t = T.sm(0, 1, em / Db)
        return y * (1 - t) + n0 * t

    def normal(self, p, exclude=None):
        h = 1.5
        p = np.asarray(p, float)
        gx = (self.height(p + [h, 0], exclude) - self.height(p - [h, 0], exclude)) / (2 * h)
        gz = (self.height(p + [0, h], exclude) - self.height(p - [0, h], exclude)) / (2 * h)
        n = np.c_[-gx, np.ones(len(p)), -gz]
        return n / np.linalg.norm(n, axis=1)[:, None]

    # ---- Particion ------------------------------------------------------------------
    def partition(self, patches):
        """patches: [(poligono, material, origen, direccion, escala)] zonas especiales dentro de las parcelas."""
        lines = []
        for g in self.quads + list(self.node_poly.values()):
            lines.append(g.exterior)
        for g in self.walk.geoms:
            lines += [g.exterior, *g.interiors]
        lines.append(self.world.exterior)
        sec = [LineString([(x, 0), (x, T.H)]) for x in range(100, 2000, 100)] + [LineString([(0, z), (T.W, z)]) for z in range(100, 1000, 100)]
        lines += sec
        fine = []
        west = box(0, 0, 716, 940)
        for x in np.arange(12.5, 716, 12.5):
            fine.append(LineString([(x, 0), (x, 940)]))
        for z in np.arange(12.5, 940, 12.5):
            fine.append(LineString([(0, z), (716, z)]))
        for x in np.arange(725, 2000, 25):
            fine.append(LineString([(x, 0), (x, 1000)]))
        for x in np.arange(25, 725, 25):
            fine.append(LineString([(x, 940), (x, 1000)]))
        for z in np.arange(25, 940, 25):
            fine.append(LineString([(716, z), (2000, z)]))
        for z in (940, 950, 960, 970, 980):
            fine.append(LineString([(0, z), (2000, z)]))
        patch_u = shapely.union_all([p[0] for p in patches], grid_size=GRID) if patches else Polygon()
        # las parcelas especiales y los edificios no se cortan con la malla del terreno
        open_land = self.land.difference(patch_u, grid_size=GRID)
        city = box(716, 0, 2000, 940)
        zone = shapely.union_all([open_land.intersection(city).buffer(-.8), open_land.difference(city)], grid_size=GRID)
        inner = shapely.union_all(fine).intersection(zone, grid_size=GRID)
        lines += [g for g in getattr(inner, "geoms", [inner]) if g.length > 1.5]
        for p in patches:
            g = p[0].intersection(self.land, grid_size=GRID)
            for q in getattr(g, "geoms", [g]):
                if q.geom_type == "Polygon":
                    lines.append(q.exterior)
        self.portal_lines = []
        for p, d, n, y, e, sg in self.portals:
            l = LineString([p - n * 26, p + n * 26])
            lines.append(l)
            self.portal_lines.append(l)
        net = shapely.union_all(lines, grid_size=GRID)
        net = shapely.segmentize(net, 14.0)
        net = shapely.union_all([net], grid_size=GRID)
        self.faces = [f for f in polygonize(net) if f.area > 1e-7]
        return self.faces

    def classify(self, patches):
        """Material, tipo y datos de cada cara."""
        rp = shapely.point_on_surface(np.array(self.faces, dtype=object))
        kind = np.full(len(rp), 3)  # 0 calzada, 1 cruce, 2 acera, 3 parcela
        data = np.full(len(rp), -1)
        for tag, geoms in ((2, list(self.walk.geoms)), (1, list(self.node_poly.values())), (0, self.quads)):
            a, b = STRtree(geoms).query(rp, predicate="within")
            kind[a], data[a] = tag, b
        patch = np.full(len(rp), -1)
        if patches:
            a, b = STRtree([p[0] for p in patches]).query(rp, predicate="within")
            o = np.argsort(-b)  # gana el primero de la lista
            patch[a[o]] = b[o]
        return np.array([(p.x, p.y) for p in rp]), kind, data, patch
