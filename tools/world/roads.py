"""Red de carreteras: nodos, tramos, calles locales, perfil de alturas, puentes y tunel."""
import numpy as np
from scipy import sparse
from scipy.sparse.linalg import spsolve
from shapely import LineString, Point, Polygon, STRtree
from shapely.ops import polygonize, unary_union
import terrain as T

# clase: ancho de calzada, acera, carriles por sentido, velocidad km/h
CLASS = {"avenue": (14.0, 4.2, 2, 50), "street": (10.4, 3.2, 1, 36), "rural": (7.6, 0.0, 1, 50), "ring": (8.0, 0.0, 1, 26),
         "viaduct": (8.6, 0.0, 1, 60)}
CLASS_ID = {k: i for i, k in enumerate(CLASS)}
STEP = 3.0

G0 = (1195.0, 480.0)  # glorieta central
GR = 23.0
_ga = [0, 90, 180, 270]
NODES = {
    "C0": (706, 905), "C1": (900, 912), "C2": (1060, 905), "C3": (1210, 896), "C4": (1390, 884), "C5": (1560, 900), "C6": (1722, 902),
    "K1": (1196, 760), "K2": (1215, 630), "K3": (1232, 330), "K4": (1205, 185), "K5": (1265, 55),
    "GE": (G0[0] + GR, G0[1]), "GS": (G0[0], G0[1] + GR), "GW": (G0[0] - GR, G0[1]), "GN": (G0[0], G0[1] - GR),
    "W0": (560, 470), "B1": (830, 500), "B2": (1000, 468), "E1": (1400, 482), "E2": (1600, 440), "E3": (1820, 470), "E4": (1935, 430),
    "R1": (1588, 620), "R2": (1608, 760), "M1": (765, 760), "M2": (795, 630), "X1": (1000, 640), "X2": (1400, 650), "X3": (990, 770), "X4": (1400, 765),
    "H1": (868, 330), "H2": (985, 205), "H3": (1420, 215), "H4": (1600, 165), "H5": (1800, 205),
    "Q0": (1060, 46), "Q1": (1480, 60), "Q2": (1700, 46), "Q3": (1920, 95),
    "I1": (1835, 650), "I2": (1800, 800), "P1": (1704, 785), "I3": (1935, 640),
    "S1": (330, 470), "S2": (425, 340), "S3": (205, 335), "S4": (380, 112), "S5": (592, 122), "S6": (775, 105),
    "N1": (455, 645), "N2": (205, 790), "N3": (475, 900), "N4": (92, 640),
}
EDGES = [  # a, b, puntos intermedios, clase, nombre, marcas
    ("C0", "C1", [(800, 915)], "avenue", "Paseo del Mar", ""), ("C1", "C2", [(980, 914)], "avenue", "Paseo del Mar", ""),
    ("C2", "C3", [(1130, 898)], "avenue", "Paseo del Mar", ""), ("C3", "C4", [(1300, 892)], "avenue", "Paseo del Mar", ""),
    ("C4", "C5", [(1480, 884)], "avenue", "Paseo del Mar", ""), ("C5", "C6", [(1640, 912)], "avenue", "Paseo del Mar", ""),
    ("C3", "K1", [(1196, 830)], "avenue", "Avenida Aurora", ""), ("K1", "K2", [(1202, 690)], "avenue", "Avenida Aurora", ""),
    ("K2", "GS", [(1207, 560)], "avenue", "Avenida Aurora", ""), ("GN", "K3", [(1196, 428), (1220, 385)], "avenue", "Avenida Aurora", ""),
    ("K3", "K4", [(1238, 255)], "avenue", "Avenida Aurora", ""), ("K4", "K5", [(1222, 120)], "avenue", "Avenida Aurora", ""),
    ("W0", "B1", [(640, 474), (720, 498)], "avenue", "Avenida del Puente", "B"), ("B1", "B2", [(915, 470)], "avenue", "Avenida del Puente", ""),
    ("B2", "GW", [(1090, 482)], "avenue", "Avenida del Puente", ""), ("GE", "E1", [(1310, 478)], "avenue", "Avenida del Este", ""),
    ("E1", "E2", [(1500, 474)], "avenue", "Avenida del Este", ""), ("E2", "E3", [(1700, 440), (1765, 474)], "avenue", "Avenida del Este", ""),
    ("E3", "E4", [(1880, 462)], "avenue", "Avenida del Este", ""),
    ("E2", "R1", [(1612, 530)], "avenue", "Ronda Este", ""), ("R1", "R2", [(1582, 700)], "avenue", "Ronda Este", ""), ("R2", "C5", [(1594, 835)], "avenue", "Ronda Este", ""),
    ("C0", "M1", [(728, 835)], "avenue", "Calle de los Mercados", ""), ("M1", "M2", [(772, 690)], "avenue", "Calle de los Mercados", ""),
    ("M2", "B1", [(812, 565)], "avenue", "Calle de los Mercados", ""),
    ("M2", "X1", [(900, 622)], "street", "Calle Comercio", ""), ("X1", "K2", [(1110, 650)], "street", "Calle Comercio", ""),
    ("K2", "X2", [(1300, 622)], "street", "Calle Comercio", ""), ("X2", "R1", [(1500, 650)], "street", "Calle Comercio", ""),
    ("M1", "X3", [(880, 782)], "street", "Calle del Faro", ""), ("X3", "K1", [(1090, 756)], "street", "Calle del Faro", ""),
    ("K1", "X4", [(1300, 772)], "street", "Calle del Faro", ""), ("X4", "R2", [(1500, 752)], "street", "Calle del Faro", ""),
    ("B1", "H1", [(838, 415)], "street", "Camino Alto", ""), ("H1", "H2", [(880, 262), (935, 222)], "street", "Camino Alto", ""),
    ("H2", "K4", [(1090, 192)], "street", "Camino Alto", ""), ("K4", "H3", [(1310, 178)], "street", "Camino Alto", ""),
    ("H3", "H4", [(1505, 216)], "street", "Camino Alto", ""), ("H4", "H5", [(1700, 162)], "street", "Camino Alto", ""),
    ("H5", "E3", [(1822, 290), (1800, 390)], "street", "Calle Jacaranda", ""), ("H1", "K3", [(960, 336), (1090, 362)], "street", "Calle Olmo", ""),
    ("K3", "E1", [(1320, 338), (1398, 370), (1392, 430)], "street", "Calle Olmo", ""), ("H3", "E1", [], "street", "", "X"),
    ("S6", "Q0", [(860, 70), (960, 36)], "street", "Calle Horizonte", ""), ("Q0", "K5", [(1160, 60)], "street", "Calle Horizonte", ""),
    ("K5", "Q1", [(1370, 48)], "street", "Calle Horizonte", ""), ("Q1", "Q2", [(1590, 66)], "street", "Calle Horizonte", ""),
    ("Q2", "Q3", [(1815, 54)], "street", "Calle Horizonte", ""), ("Q3", "E4", [(1962, 180), (1940, 320)], "street", "Calle Horizonte", ""),
    ("S6", "H2", [(870, 140), (930, 150)], "street", "Camino Alto", ""),
    ("E3", "I1", [(1812, 560)], "avenue", "Avenida del Puerto", ""), ("I1", "I2", [(1842, 730)], "avenue", "Avenida del Puerto", ""), ("I2", "C6", [(1770, 860)], "avenue", "Avenida del Puerto", ""),
    ("R1", "I1", [(1710, 628)], "street", "Calle Fundici\u00f3n", ""), ("R2", "P1", [], "street", "Calle Astillero", ""), ("P1", "I2", [(1755, 800)], "street", "Calle Astillero", ""),
    ("E4", "I3", [(1950, 530)], "street", "Calle Dique", ""), ("I3", "I1", [], "street", "Calle Dique", ""),
    ("I3", "C6", [(1945, 760), (1900, 885), (1800, 905)], "street", "Calle Dique", ""),
    ("H4", "P1", [(1652, 230), (1690, 330), (1712, 470), (1700, 620), (1712, 710)], "viaduct", "Viaducto Norte", "V"),
    ("W0", "S1", [(500, 520), (400, 512)], "rural", "Carretera de la Sierra", ""), ("S1", "S2", [(270, 440), (310, 392), (420, 412), (450, 372)], "rural", "Carretera de la Sierra", ""),
    ("S2", "S3", [(400, 300), (350, 316), (300, 372), (240, 372)], "rural", "Carretera de la Sierra", ""),
    ("S3", "S4", [(130, 300), (120, 200), (190, 120), (290, 128)], "rural", "Carretera de la Sierra", ""),
    ("S4", "S5", [(440, 72), (520, 84)], "rural", "Carretera de la Sierra", ""), ("S5", "S6", [(680, 126)], "rural", "Carretera de la Sierra", "B"),
    ("W0", "S5", [(575, 420), (552, 365), (540, 270), (548, 190)], "rural", "T\u00fanel de la Cresta", "T"),
    ("W0", "N1", [(556, 560), (500, 625)], "rural", "Carretera del Lago", ""), ("N1", "N2", [(400, 690), (300, 690), (222, 720)], "rural", "Carretera del Lago", ""),
    ("N2", "N3", [(195, 880), (260, 930), (380, 930)], "rural", "Carretera del Lago", ""), ("N3", "C0", [(560, 893), (640, 908)], "rural", "Carretera del Lago", "B"),
    ("N1", "N3", [(480, 740), (510, 830)], "rural", "Camino de la Huerta", ""), ("N2", "N4", [(120, 760)], "rural", "Camino de la Ermita", ""),
    ("N4", "S1", [(120, 530), (210, 500)], "rural", "Camino de la Ermita", ""),
]
STREETS = ["Acacia", "Bah\u00eda", "Cedro", "Delta", "Espuma", "Faro Viejo", "Gaviota", "Higuera", "Iris", "Jazm\u00edn", "Kiosco", "Laurel", "Mirto", "Nogal",
           "Oleaje", "Palmeral", "Quebrada", "Romero", "Salitre", "Tilo", "Urraca", "Vela", "Yedra", "Zafiro", "Ancla", "Brisa", "Coral", "Duna", "Encina", "Farol",
           "Granado", "Hierbabuena", "Isla", "Junco", "Lim\u00f3n", "Marea", "N\u00e1car", "Olivo", "Perla", "Retama", "Sauce", "Trigal", "Vi\u00f1a", "Almendro", "Boj",
           "Canela", "Drago", "Esparto", "Fresno", "Ginesta", "Hinojo", "Lirio", "Magnolia", "Naranjo", "Orqu\u00eddea", "Pinar", "Roble", "Sabina", "Tomillo", "Verbena"]


def zone_at(x, z):
    """0 centro, 1 residencial, 2 montana, 3 comercial, 4 industrial, 5 naturaleza."""
    x, z = np.asarray(x, float), np.asarray(z, float)
    rx = np.interp(z, T._RIV[:, 1], T._RIV[:, 0])
    n1, n2 = 14 * np.sin(z * .021), 12 * np.sin(x * .017)
    wst = np.where(z < 585 + 2 * n2, 2, 5)
    est = np.where(x < 1000 + n1, 3, np.where(x < 1600 + n1, 0, 4))
    est = np.where(z < np.where(x < 1000, 485, np.where(x < 1600, 425, 455)) + n2, 1, est)
    out = np.where(x < rx, wst, est)
    return np.where(z > 932, 5, out)


ZONES = ["Centro", "Residencial", "Monta\u00f1a", "Comercial", "Industrial", "Naturaleza"]


class Edge:
    __slots__ = "a b pts cls name flag s len y trim id bridge tunnel portal closed".split()

    def __init__(s, a, b, pts, cls, name, flag):
        s.a, s.b, s.pts, s.cls, s.name, s.flag = a, b, pts, cls, name, flag
        s.bridge, s.tunnel, s.portal = None, None, []

    @property
    def hw(s):
        return CLASS[s.cls][0] / 2

    @property
    def sw(s):
        return CLASS[s.cls][1]


def spline(p):
    p = np.asarray(p, float)
    if len(p) == 2:
        d = np.linalg.norm(p[1] - p[0])
        return p[0] + (p[1] - p[0]) * np.linspace(0, 1, max(2, int(d / STEP) + 1))[:, None]
    q = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    for i in range(1, len(q) - 2):  # Catmull-Rom centripeto
        a, b, c, d = q[i - 1:i + 3]
        t = [0]
        for u, v in ((a, b), (b, c), (c, d)):
            t.append(t[-1] + np.sqrt(np.linalg.norm(v - u)) + 1e-6)
        n = max(2, int(np.linalg.norm(c - b) / 1.5))
        for k in np.linspace(t[1], t[2], n, endpoint=False):
            a1 = (t[1] - k) / (t[1] - t[0]) * a + (k - t[0]) / (t[1] - t[0]) * b
            a2 = (t[2] - k) / (t[2] - t[1]) * b + (k - t[1]) / (t[2] - t[1]) * c
            a3 = (t[3] - k) / (t[3] - t[2]) * c + (k - t[2]) / (t[3] - t[2]) * d
            b1 = (t[2] - k) / (t[2] - t[0]) * a1 + (k - t[0]) / (t[2] - t[0]) * a2
            b2 = (t[3] - k) / (t[3] - t[1]) * a2 + (k - t[1]) / (t[3] - t[1]) * a3
            out.append((t[2] - k) / (t[2] - t[1]) * b1 + (k - t[1]) / (t[2] - t[1]) * b2)
    return np.array(out + [p[-1]])


def resample(p, step=STEP):
    d = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]
    n = max(2, int(round(d[-1] / step)) + 1)
    s = np.linspace(0, d[-1], n)
    return np.c_[np.interp(s, d, p[:, 0]), np.interp(s, d, p[:, 1])]


class Net:
    def __init__(self, seed=7):
        self.rng = np.random.default_rng(seed)
        self.node = {k: np.array(v, float) for k, v in NODES.items()}
        self.edges = []
        for a, b, mid, cls, name, flag in EDGES:
            if "X" in flag:
                continue
            self.edges.append(Edge(a, b, resample(spline([self.node[a], *mid, self.node[b]])), cls, name, flag))
        for i in range(4):  # glorieta: anillo de sentido unico antihorario (visto desde arriba)
            k = ["GE", "GN", "GW", "GS"]
            a0 = [0, -90, -180, -270][i]
            t = np.radians(np.linspace(a0, a0 - 90, 13))
            self.edges.append(Edge(k[i], k[(i + 1) % 4], np.c_[G0[0] + GR * np.cos(t), G0[1] + GR * np.sin(t)], "ring", "Glorieta Aurora", "O"))
        self.nstreet = 0
        self.split_blocks()
        for i, e in enumerate(self.edges):
            e.id = i
        self.finish()

    # ---- Calles locales: particion recursiva de las supermanzanas -----------------
    def split_blocks(self):
        lines = [LineString(e.pts) for e in self.edges if e.cls != "viaduct"]
        self.viaduct = LineString(next(e for e in self.edges if e.cls == "viaduct").pts)
        faces = [f for f in polygonize(unary_union(lines)) if f.area > 6000]
        faces.sort(key=lambda f: (round(f.centroid.x), round(f.centroid.y)))
        for f in faces:
            z = int(zone_at(f.centroid.x, f.centroid.y))
            if f.centroid.x < 700 or z in (2, 5) or f.intersects(LineString(T._RIV).buffer(12)):
                continue
            self.recurse(f, z, 0)

    def degree(self, n):
        return sum((e.a == n) + (e.b == n) for e in self.edges)

    def near_nodes(self, p, r):
        return [n for n, q in self.node.items() if np.hypot(*(q - p)) < r]

    def recurse(self, f, zone, depth):
        target = {0: 9500, 1: 13500, 3: 14000, 4: 26000}[zone] * self.rng.uniform(.8, 1.25)
        if f.area < target or depth > 7:
            return
        best = None
        box = np.array(f.minimum_rotated_rectangle.exterior.coords)[:4]
        u, v = box[1] - box[0], box[2] - box[1]
        if np.linalg.norm(u) < np.linalg.norm(v):
            u, v = v, u
        L, M = np.linalg.norm(u), np.linalg.norm(v)
        u, v, c = u / L, v / M, box.mean(0)
        for _ in range(70):
            t = self.rng.uniform(-.24, .24) * L
            a = np.radians(self.rng.uniform(-13, 13))
            d = v * np.cos(a) + u * np.sin(a)
            o = c + u * t
            g = LineString([o - d * M * 2, o + d * M * 2]).intersection(f)
            if g.geom_type != "LineString":
                continue
            p, q = np.array(g.coords[0]), np.array(g.coords[-1])
            if np.hypot(*(p - q)) < 58:
                continue
            sc, ends, ok = 0, [], True
            for e in (p, q):  # se engancha a un cruce cercano o exige distancia a los demas
                n = [k for k in self.near_nodes(e, 30) if self.degree(k) < 4 and k[0] != "G"]
                if n:
                    n = min(n, key=lambda k: np.hypot(*(self.node[k] - e)))
                    e = self.node[n]
                    sc += .5
                elif self.near_nodes(e, 44):
                    ok = False
                    break
                ends.append((n or None, e))
            if not ok or ends[0][0] and ends[0][0] == ends[1][0]:
                continue
            p, q = ends[0][1], ends[1][1]
            w = np.array([-(q - p)[1], (q - p)[0]]) / np.hypot(*(q - p))
            bow = self.rng.uniform(-.055, .055) * np.hypot(*(q - p))
            path = resample(spline([p, (p + q) / 2 + w * bow, q]))
            line = LineString(path)
            if line.difference(f.buffer(.5)).length > .5 or line.distance(Point(G0)) < 60:
                continue
            vi = self.viaduct
            if line.buffer(15).intersection(vi).length > 48:
                continue
            x = line.intersection(vi)
            if not x.is_empty and not 185 < vi.project(x.centroid) < vi.length - 125:
                continue
            inner = LineString(path[9:-9]) if len(path) > 20 else LineString()
            if inner.length and inner.distance(f.exterior) < 22:
                continue
            u0, u1 = path[0] - path[1], path[-1] - path[-2]  # sobresale un poco para cortar el borde
            cut = LineString(np.vstack([path[0] + u0, path, path[-1] + u1]))
            for (n, e), k in ((ends[0], 1), (ends[1], -1)):
                di = path[min(6, len(path) - 1)] - e if k == 1 else path[-min(7, len(path))] - e
                di = di / np.hypot(*di)
                for h in self.arms(n, e):
                    an = np.degrees(np.arccos(np.clip(di @ h, -1, 1)))
                    if an < 58:
                        ok = False
                    sc += abs(an - 90) / 60 if an < 130 else 0
            if not ok:
                continue
            parts = [x for x in polygonize(unary_union([f.exterior, cut])) if x.area > 50]
            if len(parts) != 2:
                continue
            r = min(x.area for x in parts) / max(x.area for x in parts)
            if r < .4:
                continue
            thin = min(4 * np.pi * x.area / x.length ** 2 for x in parts)
            if thin < .42:
                continue
            sc += (1 - r) * 1.2 + (.8 - thin) * 2
            if best is None or sc < best[0]:
                best = (sc, ends, path, parts)
        if not best:
            return
        _, ends, path, parts = best
        ids = [n or self.insert_node(e) for n, e in ends]
        path[0], path[-1] = self.node[ids[0]], self.node[ids[1]]
        name = "Calle " + STREETS[self.nstreet % len(STREETS)]
        if self.nstreet >= len(STREETS):
            name = "Pasaje " + STREETS[self.nstreet % len(STREETS)]
        self.nstreet += 1
        self.edges.append(Edge(ids[0], ids[1], path, "street", name, ""))
        for x in parts:
            self.recurse(x, zone, depth + 1)

    def arms(self, n, p):
        out = []
        for e in self.edges:
            if e.cls == "viaduct":
                continue
            if n and n in (e.a, e.b):
                q = e.pts if e.a == n else e.pts[::-1]
                d = q[min(6, len(q) - 1)] - q[0]
                out.append(d / np.hypot(*d))
            elif not n:
                i = np.hypot(*(e.pts - p).T).argmin()
                if np.hypot(*(e.pts[i] - p)) < 3 and 0 < i < len(e.pts) - 1:
                    d = e.pts[i + 1] - e.pts[i - 1]
                    d = d / np.hypot(*d)
                    out += [d, -d]
        return out

    def insert_node(self, p):
        """Parte el tramo que pasa por p y devuelve el nodo nuevo."""
        for e in self.edges:
            if e.cls == "viaduct":
                continue
            ln = LineString(e.pts)
            if ln.distance(Point(p)) < .6:
                s = ln.project(Point(p))
                if 5 < s < ln.length - 5:
                    q = np.array(ln.interpolate(s).coords[0])
                    n = f"L{len(self.node)}"
                    self.node[n] = q
                    d = np.r_[0, np.cumsum(np.hypot(*np.diff(e.pts, axis=0).T))]
                    p1, p2 = np.vstack([e.pts[d < s - .3], q]), np.vstack([q, e.pts[d > s + .3]])
                    self.edges.append(Edge(n, e.b, p2, e.cls, e.name, e.flag))
                    e.b, e.pts = n, p1
                    return n
        raise RuntimeError(f"sin tramo en {p}")

    # ---- Medidas finales: longitudes, recortes en los cruces y alturas -------------
    def finish(self):
        for e in self.edges:
            e.pts = resample(e.pts)
            e.s = np.r_[0, np.cumsum(np.hypot(*np.diff(e.pts, axis=0).T))]
            e.len = e.s[-1]
        self.adj = {n: [] for n in self.node}
        for e in self.edges:
            self.adj[e.a].append((e, 0))
            self.adj[e.b].append((e, 1))
        self.trims()
        self.profile()

    def dir_at(self, e, end, d=8.0):
        q = e.pts if end == 0 else e.pts[::-1]
        k = min(len(q) - 1, max(1, int(d / STEP)))
        v = q[k] - q[0]
        return v / np.hypot(*v)

    def trims(self):
        for e in self.edges:
            e.trim = [0.0, 0.0]
        for n, arms in self.adj.items():
            for e, k in arms:
                ln = LineString(e.pts if k == 0 else e.pts[::-1])
                t = 4.0
                for o, m in arms:
                    if o is e and m == k:
                        continue
                    other = LineString(o.pts if m == 0 else o.pts[::-1])
                    # avanza hasta que la calzada del tramo sale de la calzada+radio del vecino
                    corner = 3.0 if "ring" in (o.cls, e.cls) else 6.5 if o.cls != "rural" and e.cls != "rural" else 5.0
                    while t < min(60, e.len * .45):
                        p = np.array(ln.interpolate(t).coords[0])
                        q = np.array(ln.interpolate(t + .5).coords[0])
                        w = np.array([-(q - p)[1], (q - p)[0]]) / .5 * e.hw
                        an = self.dir_at(e, k) @ self.dir_at(o, m)
                        need = o.hw + (corner if an > -.85 else 0)
                        if an <= -.85 and o.hw <= e.hw + .1 and len(arms) == 2:
                            break
                        if an <= -.85:
                            break
                        if min(other.distance(Point(p + w)), other.distance(Point(p - w))) >= need:
                            break
                        t += .5
                e.trim[k] = t

    def profile(self):
        """Alturas por minimos cuadrados: siguen el terreno, sin escalones ni cuestas imposibles."""
        idx, n = {}, 0
        for k in self.node:
            idx[k] = n
            n += 1
        rows = []
        for e in self.edges:
            m = len(e.pts)
            v = np.empty(m, int)
            flat0, flat1 = e.s <= e.trim[0] + 3, e.s >= e.len - e.trim[1] - 3
            for i in range(m):
                if flat0[i]:
                    v[i] = idx[e.a]
                elif flat1[i]:
                    v[i] = idx[e.b]
                else:
                    v[i] = n
                    n += 1
            rows.append(v)
        for i in range(1, 4):  # la glorieta es llana
            idx_k = idx[["GE", "GN", "GW", "GS"][i]]
            for v in rows:
                v[v == idx_k] = idx["GE"]
        gl = [v for e, v in zip(self.edges, rows) if e.cls == "ring"]
        for v in gl:
            v[:] = idx["GE"]
        lam = [np.full(len(e.pts), 160.0) for e in self.edges]
        ground = [T.nat(*e.pts.T) for e in self.edges]
        for _ in range(9):
            A, B, r, c = [], [], [], []
            k = 0
            for e, v, lm, y in zip(self.edges, rows, lam, ground):
                wt = np.full(len(y), .35 if e.cls != "rural" else .22)
                if "B" in e.flag:
                    d, _p = T.dist_path(*e.pts.T, T._RIV)
                    wt[d < 26] = 0
                    if e.name.startswith("Carretera de la Sierra"):
                        wt[d < 48] = 0
                if "V" in e.flag:  # viaducto: alto sobre las calles que cruza
                    s = e.s
                    y = y + 9.4 * T.sm(60, 185, s) * T.sm(e.len - 15, e.len - 130, s) + 2.4 * T.sm(225, 285, s) * T.sm(395, 335, s)
                    wt[:] = 1.6
                if "T" in e.flag:
                    wt[(e.s > 95) & (e.s < e.len - 60)] = 0
                for i in range(len(y)):
                    if wt[i]:
                        r.append(k), c.append(v[i]), A.append(wt[i]), B.append(y[i] * wt[i])
                        k += 1
                for i in range(1, len(y) - 1):
                    if v[i - 1] == v[i] == v[i + 1]:
                        continue
                    f = lm[i] / (STEP * STEP) * .5
                    r += [k] * 3
                    c += [v[i - 1], v[i], v[i + 1]]
                    A += [-f, 2 * f, -f]
                    B.append(0)
                    k += 1
            M = sparse.csr_matrix((A, (r, c)), shape=(k, n))
            y = spsolve((M.T @ M + sparse.eye(n) * 1e-9).tocsc(), M.T @ np.array(B))
            worst = 0
            for e, v, lm in zip(self.edges, rows, lam):
                e.y = y[v]
                g = np.abs(np.gradient(e.y, STEP))
                cap = .115 if e.cls == "rural" else .085
                worst = max(worst, (g / cap).max())
                lm *= np.where(np.convolve(g > cap * .9, np.ones(25))[12:12 + len(g)] > 0, 2.6, 1.0)
            if worst < 1:
                break
        self.node_y = {k: float(y[idx["GE"] if k[0] == "G" and len(k) == 2 else idx[k]]) for k in self.node}
        for e in self.edges:  # estructuras: puente donde vuela, tunel donde el monte cubre
            na = T.nat(*e.pts.T)
            if "V" in e.flag:
                hi = np.where(e.y - na > 3.4)[0]
                e.bridge = (e.s[hi[0]], e.s[hi[-1]])
            elif "B" in e.flag:
                hi = np.where((T.dist_path(*e.pts.T, T._RIV)[0] < 24) | (e.y - na > 6))[0]
                hi = hi[(e.s[hi] > 12) & (e.s[hi] < e.len - 12)]
                if len(hi):
                    e.bridge = (e.s[hi[0]], e.s[hi[-1]])
            elif "T" in e.flag:
                lo = np.where(na - e.y > 7.6)[0]
                lo = lo[(e.s[lo] > 28) & (e.s[lo] < e.len - 28)]  # las bocas, lejos de los cruces
                e.tunnel = (e.s[lo[0]], e.s[lo[-1]])

    def at(self, e, s):
        return np.array([np.interp(s, e.s, e.pts[:, 0]), np.interp(s, e.s, e.pts[:, 1])]).T, np.interp(s, e.s, e.y)

    def spans(self, e, a, b):
        """Trozos [s0,s1,tipo] entre a y b: 0 suelo, 1 puente, 2 tunel."""
        cut = e.bridge or e.tunnel
        if not cut:
            return [(a, b, 0)]
        k = 1 if e.bridge else 2
        return [x for x in ((a, cut[0], 0), (max(a, cut[0]), min(b, cut[1]), k), (cut[1], b, 0)) if x[1] - x[0] > .01]

    def check(self):
        """Comprobaciones: conexion total, pendientes y cruces a distinto nivel."""
        out, seen, todo = [], set(), ["C0"]
        while todo:
            n = todo.pop()
            if n not in seen:
                seen.add(n)
                todo += [e.b if k == 0 else e.a for e, k in self.adj[n]]
        out.append(("nodos sin conectar", len(self.node) - len(seen)))
        out.append(("pendiente maxima %", round(max(np.abs(np.gradient(e.y, STEP)).max() for e in self.edges) * 100, 1)))
        ls = [LineString(e.pts) for e in self.edges]
        tree, bad = STRtree(ls), 0
        for i, a in enumerate(ls):
            for j in tree.query(a):
                if j <= i or not a.intersects(ls[j]):
                    continue
                e, f = self.edges[i], self.edges[j]
                g = a.intersection(ls[j])
                for p in getattr(g, "geoms", [g]):
                    p = p.centroid
                    if min(np.hypot(p.x - self.node[n][0], p.y - self.node[n][1]) for n in (e.a, e.b, f.a, f.b)) < 2:
                        continue
                    dy = abs(self.at(e, a.project(p))[1] - self.at(f, ls[j].project(p))[1])
                    if dy < 5.2:
                        bad += 1
        out.append(("cruces sin nodo ni altura", bad))
        out.append(("tramos", len(self.edges))), out.append(("cruces", len(self.node)))
        out.append(("km de carretera", round(sum(e.len for e in self.edges) / 1000, 2)))
        return out
