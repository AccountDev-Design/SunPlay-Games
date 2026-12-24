"""Trazado organico de Neon Requiem: relieve, calles curvas y manzanas de forma libre.

Se dibuja como crecen las ciudades. Primero lo que condiciona el terreno (rio, bahia, montes), despues las
avenidas principales, que se curvan para rodearlo, y por ultimo cada hueco se parte en calles menores que
siguen la forma del propio hueco. Por eso ninguna manzana hereda la direccion de la de al lado."""
import math
import numpy as np
import shapely
from scipy.interpolate import splev, splprep
from scipy.ndimage import gaussian_filter
from shapely import LineString, Point, Polygon, STRtree
from shapely.ops import split as cut_poly
from shapely.ops import substring

S = 2048.0
NEO, CRYSTAL, RED, INDUSTRIAL, MOUNTAIN, CORPORATE = range(6)
STREET, AVENUE, HIGHWAY, RURAL, TUNNEL = range(5)


def smooth(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def curve(pts, step=6.0, closed=False):
    """Curva suave que pasa por los puntos."""
    p = np.array(pts, float)
    if closed:
        p = np.vstack([p, p[:1]])
    if len(p) == 2:
        return LineString(p)
    k = min(3, len(p) - 1)
    tck, _ = splprep(p.T, s=0, k=k, per=closed)
    n = max(8, int(LineString(p).length / step))
    q = np.array(splev(np.linspace(0, 1, n + 1), tck)).T
    if closed:
        q[-1] = q[0]
    return LineString(q)


# ---- Lo que ya estaba: rio, bahia y falda de los montes ------------------------------------------
FOOT = curve([(38, 548), (180, 512), (360, 534), (520, 498), (690, 520), (860, 556), (1040, 512), (1215, 498), (1390, 540), (1560, 506), (1740, 548), (1880, 520), (2002, 556)])
COAST = curve([(42, 1652), (170, 1716), (330, 1790), (510, 1802), (660, 1744), (800, 1672), (960, 1640), (1110, 1678), (1240, 1742), (1420, 1800), (1610, 1812), (1790, 1758), (1920, 1700), (2004, 1640)])
WEST = curve([(38, 548), (64, 690), (48, 860), (86, 1040), (70, 1220), (40, 1390), (58, 1530), (42, 1652)])
EAST = curve([(2002, 556), (1986, 720), (2000, 900), (1962, 1080), (1994, 1250), (1976, 1440), (2004, 1640)])
RIVER = curve([(1222, 440), (1218, 500), (1262, 610), (1322, 740), (1300, 880), (1246, 1010), (1290, 1150), (1362, 1270), (1330, 1410), (1238, 1520), (1226, 1640), (1262, 1760), (1270, 1960)])
RIVER_W = 15.0  # media anchura del agua


def river_road(side):
    r = RIVER.simplify(1).parallel_offset(41 + 0, side)
    return LineString([p for p in r.coords])


class Net:
    def __init__(self, rng):
        self.rng = rng
        self.lines = []      # (LineString, media calzada, clase, nombre)
        self.cuts = []

    def district(self, x, z):
        """Distritos con frontera irregular: centros de influencia y ruido."""
        w = 60 * math.sin(x / 97 + 1.3) * math.cos(z / 131) + 45 * math.sin(z / 73 + x / 211)
        if z < np.interp(x, *FOOT.coords.xy) - 4:
            return MOUNTAIN
        seeds = [(NEO, 830, 1010, 0), (NEO, 960, 1240, 90), (CRYSTAL, 1600, 640, -40), (CRYSTAL, 1130, 610, 70), (RED, 270, 860, -40), (RED, 380, 1240, -30), (RED, 690, 1470, 60), (RED, 1050, 1470, 110),
                 (INDUSTRIAL, 1560, 1640, -60), (INDUSTRIAL, 330, 1700, 60), (INDUSTRIAL, 960, 1690, 110), (CORPORATE, 1680, 1090, -40), (CORPORATE, 1520, 1330, 70)]
        return min(((math.hypot(x - a, (z - b)) + c + w * (1 if d in (RED, NEO) else -1) * .6, d) for d, a, b, c in seeds))[1]

    # ---- Avenidas principales, a mano: la estructura que se reconoce desde el aire -------------------
    def primary(self):
        a = lambda n, half, *p: self.lines.append((curve(p), half, AVENUE, n))
        for l, n in ((FOOT, "Avenida de la Falda"), (COAST, "Paseo de la Bahía"), (WEST, "Ronda de Poniente"), (EAST, "Ronda de Levante")):
            self.lines.append((l, 7.5, AVENUE, n))
        ring = [(830 + r * math.sin(t), 1030 + r * .86 * math.cos(t)) for t, r in zip(np.linspace(0, 2 * math.pi, 11)[:-1], (300, 268, 318, 292, 262, 334, 300, 252, 296, 322))]
        self.lines.append((curve(ring, closed=True), 7.5, AVENUE, "Bulevar Requiem"))
        for side, name in (("left", "Ribera de Levante"), ("right", "Ribera de Poniente")):  # solo entre la falda y la bahia
            r = river_road(side)
            a0, a1 = sorted((r.project(r.intersection(FOOT).centroid), r.project(r.intersection(COAST).centroid)))
            self.lines.append((substring(r, a0, a1), 5.5, AVENUE, name))
        self.gran = curve([(80, 1010), (230, 962), (400, 1000), (560, 1072), (720, 1064), (880, 984), (1040, 968), (1190, 1030), (1330, 1050), (1500, 984), (1680, 968), (1830, 1030), (1968, 1064)])
        self.lines.append((self.gran, 15.5, AVENUE, "Gran Vía Requiem"))
        a("Avenida Kuro", 7.5, (690, 520), (706, 640), (770, 770), (800, 890), (786, 1030), (836, 1180), (820, 1330), (740, 1480), (700, 1610), (716, 1712))
        a("Diagonal Cobalto", 7.5, (286, 524), (352, 640), (470, 760), (580, 880), (700, 960), (840, 1080), (980, 1210), (1090, 1330), (1196, 1440), (1210, 1490))
        a("Avenida Solace", 7.5, (1500, 518), (1512, 640), (1470, 780), (1540, 920), (1640, 1040), (1628, 1190), (1560, 1330), (1580, 1480), (1660, 1620), (1650, 1806))
        a("Avenida Vantia", 7.5, (1800, 540), (1760, 680), (1800, 820), (1770, 960), (1820, 1120), (1790, 1290), (1850, 1440), (1830, 1560), (1868, 1722))
        a("Avenida Escarlata", 7.5, (62, 1240), (190, 1290), (330, 1262), (470, 1330), (600, 1380), (740, 1470), (900, 1450), (1040, 1490), (1200, 1500), (1330, 1530), (1480, 1480), (1660, 1500), (1830, 1440), (1978, 1470))
        a("Avenida Lumen", 7.5, (52, 800), (180, 770), (330, 800), (470, 750), (620, 676), (770, 640), (930, 662), (1080, 712), (1250, 742), (1370, 780), (1500, 740), (1660, 770), (1800, 730), (1990, 772))
        a("Avenida Umbra", 6.5, (240, 526), (206, 640), (250, 790), (300, 900), (270, 1010), (330, 1130), (300, 1270), (240, 1400), (290, 1540), (262, 1762))
        a("Avenida Helix", 6.5, (1990, 1250), (1880, 1210), (1760, 1250), (1620, 1200), (1480, 1230), (1380, 1244), (1230, 1262), (1130, 1212), (1092, 1130))
        a("Avenida Praxis", 6.5, (580, 1180), (500, 1150), (400, 1166), (322, 1120))
        a("Camino de Obsidiana", 6.5, (470, 512), (450, 640), (520, 760), (490, 880), (530, 1060), (470, 1200), (530, 1360), (480, 1520), (520, 1660), (510, 1800))

    # ---- Montana: puertos con curvas, un tunel y tres miradores ------------------------------------------
    M1, M2, M3, T1, T2 = (640, 170), (1180, 216), (1690, 186), (840, 176), (1000, 176)

    def mountain(self):
        def foot(x):
            return (x, float(np.interp(x, *FOOT.coords.xy)))
        r = lambda n, cls, *p: self.lines.append((curve(p, 5), 4.2, cls, n))
        r("Subida de Obsidiana", RURAL, foot(360), (356, 455), (290, 402), (190, 382), (118, 320), (148, 236), (258, 208), (350, 268), (450, 270), (504, 200), (566, 162), self.M1)
        r("Carretera del Mirador", RURAL, foot(968), (962, 455), (900, 400), (800, 390), (704, 340), (722, 262), (664, 222), self.M1)
        r("Paso de Basalto", RURAL, self.M1, (740, 176), (800, 176), self.T1)
        r("Túnel de Basalto", TUNNEL, self.T1, self.T2)
        r("Paso de Basalto", RURAL, self.T2, (1040, 176), (1110, 192), self.M2)
        r("Curvas del Cuervo", RURAL, foot(1010), (1030, 440), (1120, 420), (1240, 410), (1336, 358), (1314, 288), (1236, 280), self.M2)
        r("Cresta Negra", RURAL, self.M2, (1300, 182), (1400, 222), (1500, 200), (1600, 222), self.M3)
        r("Subida del Observatorio", RURAL, foot(1624), (1632, 452), (1704, 412), (1822, 400), (1904, 332), (1864, 254), (1772, 236), self.M3)

    # ---- Red plana: corta todas las lineas donde se cruzan ---------------------------------------------
    def weave(self):
        """Parte cada linea en los cruces y junta los que quedan casi encima."""
        L = [l for l, *_ in self.lines]
        tree = STRtree(L)
        cutsAt = [set((0.0, round(l.length, 3))) for l in L]
        for i, l in enumerate(L):
            for j in tree.query(l.buffer(1.5)):
                if j == i:
                    continue
                g = l.intersection(L[j])
                for p in getattr(g, "geoms", [g]):
                    if p.is_empty:
                        continue
                    c = p.centroid
                    cutsAt[i].add(round(l.project(c), 3))
                for e in (Point(L[j].coords[0]), Point(L[j].coords[-1])):
                    if l.distance(e) < 14:
                        cutsAt[i].add(round(l.project(e), 3))
        nodes, edges = [], []

        def node(p, tol):
            for k, q in enumerate(nodes):
                if math.hypot(q[0] - p[0], q[1] - p[1]) < tol:
                    return k
            nodes.append((p[0], p[1]))
            return len(nodes) - 1
        for i in range(len(L)):  # primero los cruces de calles grandes: los demas se acercan a ellos
            pass
        order = sorted(range(len(L)), key=lambda i: -self.lines[i][1])
        for i in order:
            for s in sorted(cutsAt[i]):
                p = L[i].interpolate(s)
                node((p.x, p.y), 17 if self.lines[i][2] != RURAL else 6)
        for i in order:
            l, half, cls, name = self.lines[i]
            c, prev = sorted(cutsAt[i]), None
            for s in c:
                p = l.interpolate(s)
                k = node((p.x, p.y), 17 if cls != RURAL else 6)
                if prev is not None and k != prev[0]:
                    g = substring(l, prev[1], s)
                    q = [nodes[prev[0]]] + [x for x in g.coords[1:-1] if min(math.dist(x, nodes[prev[0]]), math.dist(x, nodes[k])) > 6] + [nodes[k]]
                    edges.append([prev[0], k, LineString(q).simplify(.26), half, cls, name])
                    prev = (k, s)
                elif prev is None:
                    prev = (k, s)
        seen, out = set(), []
        for e in edges:  # dos tramos identicos entre los mismos cruces: sobra uno
            key = (min(e[0], e[1]), max(e[0], e[1]))
            if key in seen and any(o[2].hausdorff_distance(e[2]) < 18 for o in out if (min(o[0], o[1]), max(o[0], o[1])) == key):
                continue
            seen.add(key)
            out.append(e)
        return nodes, out

    # ---- Calles menores: cada hueco se parte segun su forma -----------------------------------------------
    TARGET = {NEO: 10500, CRYSTAL: 13500, RED: 8200, INDUSTRIAL: 19000, CORPORATE: 15000, MOUNTAIN: 1e9}
    WANDER = {NEO: 7, CRYSTAL: 20, RED: 17, INDUSTRIAL: 8, CORPORATE: 10, MOUNTAIN: 0}
    NAMES = ["Kuro", "Vanta", "Nexo", "Orión", "Kaido", "Sable", "Lumen", "Aster", "Hélix", "Ónix", "Cénit", "Praxis", "Umbra", "Cobalto", "Tesela", "Cuanta", "Iridio", "Sol", "Vector", "Mirai"]

    def fill(self, poly, holes, out, depth=0):
        rng = self.rng
        c = poly.representative_point()
        d = self.district(c.x, c.y)
        want = self.TARGET[d] * rng.uniform(.55, 1.6)
        if poly.area < want * 1.35 or depth > 9:
            out.append(poly)
            return
        r = np.array(poly.minimum_rotated_rectangle.exterior.coords)[:4]
        u, v = r[1] - r[0], r[2] - r[1]
        if np.hypot(*u) < np.hypot(*v):
            u, v = v, u
        L = np.hypot(*u)
        u = u / L
        mid = r.mean(0)
        for t in range(220):
            o = mid + u * L * rng.uniform(-.24, .24) * (1 + t / 160)
            ang = math.atan2(u[1], u[0]) + math.pi / 2 + math.radians(rng.normal(0, self.WANDER[d]))
            e = np.array([math.cos(ang), math.sin(ang)])
            n = np.array([-e[1], e[0]])
            R = 900
            b1, b2 = rng.normal(0, .04 + self.WANDER[d] / 190, 2)
            raw = LineString([o - e * R, o, o + e * R])
            inside = raw.intersection(poly)
            seg = min(getattr(inside, "geoms", [inside]), key=lambda g: g.distance(Point(o)))
            if seg.geom_type != "LineString" or seg.length < 40:
                continue
            A, B = np.array(seg.coords[0]), np.array(seg.coords[-1])
            ln = math.dist(A, B)
            m1, m2 = A + (B - A) * .34 + n * ln * b1 * .5, A + (B - A) * .67 + n * ln * b2 * .5  # calle con caida: recta, curva o en S
            line = curve([A, m1, m2, B], 7)
            if not line.is_simple or not poly.buffer(.5).contains(line):
                continue
            ring = poly.exterior
            ok = True
            for P, Q in ((A, np.array(line.coords[2])), (B, np.array(line.coords[-3]))):
                if any((P[0] - x[0]) ** 2 + (P[1] - x[1]) ** 2 < ((25 if d != RED else 22) - t * .03) ** 2 for x in self.joints):
                    ok = False
                    break
                s = ring.project(Point(P))
                a, b = ring.interpolate((s - 6) % ring.length), ring.interpolate((s + 6) % ring.length)
                tx, ty = b.x - a.x, b.y - a.y
                q = Q - P
                k = abs(tx * q[0] + ty * q[1]) / (math.hypot(tx, ty) * math.hypot(*q) + 1e-9)
                if k > .55 + t * .0008:  # menos de 52 grados: esquina demasiado aguda
                    ok = False
                    break
            if not ok:
                continue
            ext = LineString([A - (np.array(line.coords[1]) - A) / 7 * .5] + list(line.coords[1:-1]) + [B - (np.array(line.coords[-2]) - B) / 7 * .5])
            try:
                parts = [g for g in cut_poly(poly, ext).geoms if g.geom_type == "Polygon"]
            except Exception:
                continue
            if len(parts) != 2 or min(p.area for p in parts) < .28 * self.TARGET[d]:
                continue
            if any(p.buffer(-13).is_empty or p.buffer(-13).geom_type != "Polygon" for p in parts):
                continue
            self.joints += [tuple(A), tuple(B)]
            self.lines.append((line, 5.0, STREET, "Calle " + str(rng.choice(self.NAMES)) + " " + str(int(rng.integers(2, 99)))))
            for p in parts:
                self.fill(p, holes, out, depth + 1)
            return
        out.append(poly)

    def build(self):
        self.primary()
        self.mountain()
        nodes, edges = self.weave()
        self.joints = list(nodes)
        faces = list(shapely.polygonize([e[2] for e in edges]).geoms)
        river = RIVER.buffer(RIVER_W)
        leaf = []
        n0 = len(self.lines)
        for f in sorted(faces, key=lambda f: -f.area):
            if f.area < 900 or f.centroid.y < 470:
                continue
            if f.intersection(river).area > .12 * f.area:  # la ribera: sin calles dentro
                continue
            self.fill(f, None, leaf)
        self.secondary = len(self.lines) - n0
        return self.weave()


# ---- Relieve ----------------------------------------------------------------------------------------------
G = np.arange(257) * 8.0
GX, GZ = np.meshgrid(G, G)


def noise(x, z, f, seed):
    i, j = np.floor(x * f).astype(int), np.floor(z * f).astype(int)
    a, b = x * f - i, z * f - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)

    def h(p, q):
        n = (p * 374761393 + q * 668265263 + seed * 1274126177) & 0xFFFFFFFF
        n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
        return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0
    return (h(i, j) * (1 - a) + h(i + 1, j) * a) * (1 - b) + (h(i, j + 1) * (1 - a) + h(i + 1, j + 1) * a) * b


def bump(x, z, cx, cz, h, r):
    return h * np.exp(-((x - cx) ** 2 + (z - cz) ** 2) / (2 * r * r))


def relief():
    """Cotas de la ciudad (lomas suaves) y de los montes, sin las carreteras todavia."""
    foot = np.interp(GX, *FOOT.coords.xy)
    riv = np.array(RIVER.coords)
    d = np.full(GX.shape, 1e9)
    for p in riv[::2]:
        d = np.minimum(d, np.hypot(GX - p[0], GZ - p[1]))
    city = 3 + 9 * smooth(1500, 640, GZ)
    for b in ((1700, 650, 32, 245), (1100, 590, 12, 150), (150, 880, 24, 210), (400, 640, 14, 170), (1720, 1090, 12, 210), (820, 1040, 7, 260), (560, 1430, 8, 150), (1830, 1420, 10, 150)):
        city = city + bump(GX, GZ, *b)
    city = city + 5 * (noise(GX, GZ, 1 / 170, 5) - .5)
    city = 2.2 + (city - 2.2) * smooth(22, 400, d)
    coast = np.interp(GX, *COAST.coords.xy)
    city = 2 + (city - 2) * smooth(coast + 20, coast - 260, GZ)
    city = gaussian_filter(city, 5.5)
    t = np.clip((foot - GZ) / 460, 0, 1)
    up = smooth(0, .62, t)
    ridge = sum(.5 ** o * (1 - np.abs(2 * noise(GX, GZ, 2.1 ** o / 215, 40 + o) - 1)) for o in range(4))
    wild = city + up * (30 + 76 * ridge * (.35 + .65 * up)) + 8 * smooth(.02, .2, t) * (noise(GX, GZ, 1 / 40, 9) - .5)
    rim = np.minimum(np.minimum(GX, 2048 - GX), GZ) / 40
    wild = wild + 46 * np.clip(1 - rim, 0, 1) * smooth(.02, .15, t)
    return np.where(GZ < foot, wild, city), foot


def sample(h, x, z):
    """Como City::terrain: dos triangulos por casilla."""
    u, v = np.clip(np.asarray(x) / 8, 0, 255.999), np.clip(np.asarray(z) / 8, 0, 255.999)
    i, j = u.astype(int), v.astype(int)
    a, b = u - i, v - j
    h00, h10, h01, h11 = h[j, i], h[j, i + 1], h[j + 1, i], h[j + 1, i + 1]
    return np.where(a + b <= 1, h00 + (h10 - h00) * a + (h01 - h00) * b, h11 + (h01 - h11) * (1 - a) + (h10 - h11) * (1 - b))


def entropy(bearings, weights):
    """Orden del callejero segun Boeing (2019): 1 = cuadricula perfecta, 0 = todas las direcciones por igual."""
    b = (np.concatenate([bearings, np.asarray(bearings) + 180]) + 5) % 360
    h, _ = np.histogram(b, 36, (0, 360), weights=np.concatenate([weights, weights]))
    p = h / h.sum()
    H = -sum(q * math.log(q) for q in p if q > 0)
    return 1 - ((H - math.log(4)) / (math.log(36) - math.log(4))) ** 2
