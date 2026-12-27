"""Trazado del mundo de GTA VI The Single Edition: zonas, costa, avenidas, autopistas, montes y relieve.

3744 x 3744 m (14,02 km2): 8 x 8 sectores de 468 m, y cada sector 4 x 4 trozos de 117 m. +x es el este y +z el sur.
Las calles principales estan puestas a mano; las menores parten cada hueco segun su forma."""
import math
import numpy as np
import shapely
from scipy.interpolate import splev, splprep
from scipy.ndimage import distance_transform_edt, gaussian_filter
from shapely import LineString, Point, Polygon, STRtree, box
from shapely.ops import split as cut_poly
from shapely.ops import substring

S = 3744.0
SECTOR, SUB, HC, CELL = 468, 117, 9.0, 2.25      # sector, trozo, casilla de altura y celda de superficie
NH, NC = int(S / HC) + 1, int(S / CELL)          # 417 vertices de altura y 1664 celdas por lado
WATER = -1.1                                     # cota del agua, la misma en todas partes
(DOWNTOWN, FINANCIAL, RESIDENTIAL, SUBURB, BEACH, INDUSTRIAL, FOREST, MOUNTAIN, WATERS, PARKS) = range(10)
ZONES = ["Downtown", "Financial District", "Residential City", "Suburban City", "Vice Beach", "Industrial District", "Bosque", "Sierra", "Agua", "Parques y humedales"]
STREET, AVENUE, RURAL, HIGHWAY, RAMP, TUNNEL, BRIDGE = range(7)


def smooth(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def curve(pts, step=6.0, closed=False):
    p = np.array(pts, float)
    if closed:
        p = np.vstack([p, p[:1]])
    if len(p) == 2:
        return LineString(p)
    tck, _ = splprep(p.T, s=0, k=min(3, len(p) - 1), per=closed)
    n = max(8, int(LineString(p).length / step))
    q = np.array(splev(np.linspace(0, 1, n + 1), tck)).T
    if closed:
        q[-1] = q[0]
    return LineString(q)


# ---- Agua -----------------------------------------------------------------------------------------------
SHORE = curve([(3010, 940), (2990, 1060), (2976, 1200), (2996, 1500), (2968, 1800), (2990, 2100), (2962, 2400), (2996, 2700), (2980, 3000), (3000, 3200), (3006, 3400), (2970, 3560), (2900, 3690), (2880, 3800)])
SEA = curve([(3730, -40), (3696, 200), (3716, 460), (3680, 700), (3700, 900), (3664, 990)])          # costa norte
ISLAND = curve([(3310, 1012), (3480, 1000), (3610, 1080), (3664, 1300), (3650, 1600), (3676, 1900), (3656, 2200), (3678, 2500), (3640, 2780), (3560, 2990), (3380, 3040), (3216, 2960), (3146, 2760), (3162, 2440), (3144, 2100), (3162, 1760), (3146, 1420), (3180, 1130)], closed=True)
KEY_A = curve([(3066, 3330), (3180, 3262), (3330, 3250), (3440, 3300), (3462, 3400), (3440, 3520), (3340, 3600), (3200, 3610), (3090, 3540), (3050, 3430)], closed=True)
KEY_B = curve([(3520, 3310), (3600, 3280), (3668, 3340), (3690, 3450), (3650, 3570), (3570, 3610), (3510, 3540), (3500, 3420)], closed=True)
LAKE = curve([(500, 1950), (600, 1880), (730, 1890), (830, 1960), (850, 2060), (780, 2150), (650, 2180), (540, 2130), (480, 2040)], closed=True)
POND = curve([(1400, 1290), (1470, 1262), (1530, 1300), (1540, 1370), (1480, 1412), (1410, 1390), (1376, 1340)], closed=True)
WETLAND = curve([(-60, 2480), (120, 2500), (260, 2440), (400, 2470), (470, 2580), (440, 2700), (480, 2860), (430, 3010), (470, 3150), (430, 3290), (440, 3500), (420, 3790)])
MARSH = [curve(p, closed=True) for p in ([(90, 2880), (170, 2850), (220, 2910), (190, 2990), (110, 3000)], [(120, 3080), (210, 3060), (260, 3130), (220, 3220), (130, 3210)], [(70, 3300), (150, 3290), (200, 3360), (170, 3450), (90, 3440)],
                                         [(180, 3520), (270, 3500), (310, 3580), (250, 3660), (170, 3640)], [(330, 3260), (390, 3250), (410, 3310), (370, 3350), (325, 3320)])]
RIVER = curve([(1500, 1350), (1580, 1470), (1720, 1560), (1810, 1640), (1850, 1790), (1900, 1930), (2050, 2030), (2200, 2000), (2400, 1965), (2560, 2010), (2740, 1985), (2960, 1965)])
RIVER_W = 14.0
poly = lambda l: Polygon(l.coords).buffer(0)
island, key_a, key_b, lake, pond = map(poly, (ISLAND, KEY_A, KEY_B, LAKE, POND))
mainland = Polygon([(-60, -60)] + list(SEA.coords)[:] + [(3480, 962), (3300, 940), (3120, 926)] + list(SHORE.coords) + [(2260, 3800), (2180, 3716), (1960, 3712), (1700, 3700), (1440, 3712), (1300, 3730), (1240, 3810), (-60, 3810)]).buffer(0)
river = RIVER.buffer(RIVER_W, cap_style="flat")
fresh = shapely.union_all([lake, pond, river] + [poly(m) for m in MARSH])
dry = shapely.union_all([mainland, island, key_a, key_b]).difference(fresh)      # tierra firme
# Falda de los montes: la sierra queda al noroeste
wetland = Polygon(list(WETLAND.coords) + [(-60, 3790)]).buffer(0)
FOOT = curve([(-60, 1500), (110, 1450), (300, 1500), (520, 1560), (760, 1580), (980, 1500), (1130, 1440), (1240, 1360), (1330, 1240), (1500, 1180), (1700, 1120), (1850, 1020), (1920, 900), (2040, 760), (2180, 640), (2330, 420), (2400, 200), (2380, -60)])
mountain = Polygon(list(FOOT.coords) + [(-60, -60)]).buffer(0)
AIRPORT = box(430, 3330, 1236, 3744)
RUNWAY = (452, 1212, 3640, 23)                    # x0, x1, z y media anchura


def zone(x, z, wet=True):
    p = Point(x, z)
    if wet and not dry.contains(p):
        return WATERS
    if island.contains(p):
        return BEACH
    if x > 3020 and z > 3180:
        return SUBURB
    if mountain.contains(p):
        return MOUNTAIN
    if x > 1258 and z > 3352 and x < 2010:
        return SUBURB
    if x > 2000 and z > 3356:
        return INDUSTRIAL
    if x > 1262 and z > 2990 and x < 2000:
        return SUBURB
    if x > 2270 and z > 2536:
        return FINANCIAL
    if x > 1990 and 1226 < z < 2550:
        return DOWNTOWN
    if x > 1262 and z > 1440:
        return RESIDENTIAL
    if x > 1985 and z > 700 and x < 2915:
        return RESIDENTIAL
    if x > 2890 and 330 < z:
        return SUBURB
    if 880 < x and 2590 < z < 3352 or 410 < x and z > 3300:
        return INDUSTRIAL
    if wetland.contains(p):
        return PARKS
    return FOREST


class Net:
    """Lineas: (LineString, media calzada, clase, nombre)."""
    M1, M2, M3 = (1010, 720), (1400, 520), (900, 330)
    T1, T2 = (1180, 590), (1332, 590)
    NAMES = ["Almendro", "Marlín", "Yagruma", "Corales", "Mangle", "Pelícano", "Caoba", "Tamarindo", "Alcatraz", "Nácar", "Bugambilia", "Caracola", "Majagua", "Delfín", "Sábalo", "Tucán", "Laurel", "Guanábana", "Espuma", "Brisa", "Ensenada", "Farallón", "Arrecife", "Ámbar",
             "Colibrí", "Jazmín", "Timón", "Goleta", "Mareas", "Anacaona", "Níspero", "Ancla"]
    TARGET = {DOWNTOWN: 9200, FINANCIAL: 9800, RESIDENTIAL: 11500, SUBURB: 14500, BEACH: 9000, INDUSTRIAL: 26000}
    WANDER = {DOWNTOWN: 2.5, FINANCIAL: 3, RESIDENTIAL: 5, SUBURB: 15, BEACH: 3, INDUSTRIAL: 4}

    def __init__(self, rng):
        self.rng, self.lines = rng, []

    def primary(self):
        add = lambda n, half, cls, *p: self.lines.append((curve(p), half, cls, n))
        av = lambda n, *p: add(n, 7.5, AVENUE, *p)
        # Norte-sur
        av("Avenida Bahía", (2890, 938), (2872, 1200), (2885, 1500), (2858, 1800), (2880, 2100), (2850, 2400), (2885, 2700), (2870, 3000), (2892, 3220), (2826, 3380))
        av("Avenida Flamenco", (2600, 712), (2590, 1000), (2610, 1400), (2590, 1780), (2620, 2150), (2580, 2520), (2600, 2900), (2580, 3350))
        av("Avenida Ceiba", (2290, 722), (2300, 1050), (2270, 1420), (2300, 1800), (2270, 2160), (2300, 2540), (2270, 2900), (2290, 3360))
        av("Avenida Poniente", (1990, 900), (2010, 1250), (1985, 1500), (2010, 1850), (1980, 2200), (2010, 2600), (1985, 3000), (2010, 3350), (1990, 3655))
        av("Avenida Guayacán", (1640, 1500), (1655, 1700), (1630, 2050), (1655, 2400), (1630, 2750), (1650, 3000), (1630, 3350), (1650, 3642))
        av("Avenida del Bosque", (1270, 1480), (1290, 1800), (1262, 2150), (1290, 2500), (1265, 2850), (1280, 3010), (1262, 3400), (1300, 3664))
        # Este-oeste
        av("Bulevar del Norte", (1990, 900), (2150, 884), (2290, 890), (2600, 900), (2890, 938), (3130, 862), (3380, 880), (3560, 850))
        av("Bulevar Esmeralda", (2010, 1250), (2150, 1236), (2290, 1246), (2600, 1226), (2872, 1200))
        av("Bulevar Coral", (1270, 1480), (1450, 1470), (1640, 1500), (1985, 1500), (2145, 1486), (2275, 1490), (2610, 1470), (2885, 1500))
        av("Calle del Sol", (1290, 1800), (1470, 1776), (1652, 1784), (2004, 1800), (2150, 1786), (2300, 1800), (2590, 1780), (2858, 1800))
        av("Avenida Central", (1262, 2150), (1450, 2120), (1632, 2110), (1980, 2200), (2145, 2196), (2270, 2160), (2620, 2150), (2880, 2100))
        av("Avenida Habana", (1290, 2500), (1460, 2468), (1655, 2440), (2010, 2560), (2145, 2558), (2300, 2540), (2580, 2520), (2850, 2430))
        av("Avenida Jacaranda", (1270, 2900), (1450, 2880), (1638, 2860), (1988, 2920), (2145, 2912), (2270, 2900), (2600, 2900), (2876, 2860))
        av("Paseo de los Pinos", (1280, 3010), (1460, 3030), (1650, 3000), (1985, 3010))
        av("Avenida del Puerto", (1262, 3360), (1450, 3372), (1630, 3350), (2010, 3350), (2150, 3362), (2290, 3360), (2580, 3350), (2826, 3380))
        av("Costanera Sur", (1300, 3664), (1470, 3652), (1650, 3642), (1990, 3655), (2150, 3640), (2290, 3560), (2580, 3570), (2760, 3530), (2826, 3380))
        # Norte: urbanizacion de la costa
        add("Paseo Arrecife", 5.5, AVENUE, (3130, 862), (3110, 700), (3160, 540), (3300, 430), (3470, 440), (3580, 560), (3590, 720), (3560, 850))
        # Vice Beach
        av("Paseo Océano", (3300, 1066), (3440, 1056), (3540, 1130), (3582, 1300), (3568, 1600), (3592, 1900), (3572, 2200), (3594, 2500), (3560, 2740), (3480, 2890), (3370, 2926))
        av("Avenida Lido", (3300, 1066), (3392, 1240), (3400, 1480), (3388, 1800), (3404, 2100), (3390, 2420), (3400, 2660), (3370, 2926))
        av("Ribera del Lido", (3300, 1066), (3244, 1200), (3230, 1480), (3246, 1800), (3230, 2100), (3248, 2420), (3236, 2700), (3290, 2880), (3370, 2926))
        # Los Cayos
        add("Vuelta del Cayo", 5.0, AVENUE, (3110, 3420), (3180, 3318), (3320, 3304), (3398, 3360), (3400, 3452), (3330, 3540), (3200, 3552), (3128, 3490), (3110, 3420))
        add("Camino del Farol", 5.0, AVENUE, (3566, 3440), (3590, 3350), (3630, 3420), (3610, 3520), (3566, 3440))
        # Puentes sobre la bahia
        br = lambda n, h, *p: add(n, h, BRIDGE, *p)
        br("Puente Coral", 7.5, (2885, 1500), (3060, 1494), (3230, 1480))
        br("Puente Habana", 7.5, (2850, 2430), (3050, 2436), (3248, 2420))
        br("Puente de los Cayos", 5.5, (2826, 3380), (2970, 3410), (3110, 3420))
        br("Puente del Farol", 5.0, (3400, 3400), (3480, 3422), (3566, 3440))

    def country(self):
        r = lambda n, *p, cls=RURAL, h=4.2: self.lines.append((curve(p, 5), h, cls, n))
        r("Carretera del Lago", (1262, 2150), (1080, 2190), (900, 2240), (690, 2280), (430, 2230), (330, 2060), (350, 1880), (480, 1760), (700, 1740), (900, 1800), (1080, 1780), (1290, 1800))
        r("Camino de los Pantanos", (430, 2230), (350, 2400), (330, 2560), (322, 2700), (330, 2900), (380, 3060), (470, 3190), (600, 3260), (760, 3290))
        r("Subida a Centella", (1270, 1480), (1180, 1400), (1050, 1350), (950, 1240), (1030, 1130), (1150, 1070), (1080, 970), (930, 960), (820, 880), (870, 780), self.M1)
        r("Puerto del Viento", (1990, 900), (1890, 830), (1790, 868), (1670, 810), (1610, 700), (1700, 610), (1660, 500), (1530, 460), self.M2)
        r("Paso de la Cumbre", self.M1, (1100, 640), self.T1)
        self.lines.append((LineString([self.T1, self.T2]), 4.2, TUNNEL, "Túnel de la Cumbre"))
        r("Paso de la Cumbre", self.T2, (1372, 570), self.M2)
        r("Carretera del Norte", (2290, 722), (2190, 610), (2050, 520), (1900, 410), (1750, 320), (1590, 290), (1450, 360), self.M2)
        r("Pista del Bosque Alto", (2600, 712), (2640, 570), (2560, 430), (2660, 310), (2830, 260), (2990, 340), (3060, 470), (3110, 700))
        r("Mirador del Halcón", self.M1, (850, 650), (680, 620), (570, 500), (600, 360), (750, 280), self.M3)
        r("Valle Hondo", (820, 880), (640, 940), (470, 1040), (380, 1200), (310, 1400), (330, 1620), (350, 1880))
        # Poligono industrial y aeropuerto
        r("Ronda Industrial", (1270, 2900), (1100, 2880), (960, 2900), (910, 3020), (930, 3180), (1000, 3290), (1130, 3340), (1262, 3360), cls=AVENUE, h=5.5)
        r("Acceso al Aeropuerto", (1000, 3290), (880, 3300), (760, 3290), cls=AVENUE, h=5.5)
        r("Vía del Almacén", (1100, 2880), (1090, 3020), (1100, 3180), (1130, 3340), cls=AVENUE, h=5.0)

    def highways(self):
        """Autopistas elevadas en la ciudad y a ras de suelo en el campo. Los enlaces salen siempre por la derecha."""
        self.h1 = curve([(2190, 610), (2160, 760), (2145, 1000), (2150, 1400), (2142, 1900), (2150, 2350), (2145, 2690), (2140, 3000), (2150, 3200), (2150, 3362)], 9)
        self.h2 = curve([(322, 2700), (520, 2688), (800, 2702), (1100, 2690), (1450, 2700), (1800, 2684), (2145, 2690), (2450, 2700), (2740, 2684), (2960, 2700), (3180, 2690), (3400, 2660)], 9)
        self.hw = []                               # (linea, media, clase, nombre, sentido unico)
        H = [("Autopista del Litoral", self.h1), ("Vía Rápida del Sol", self.h2)]
        self.extra = [l.coords[i] for _, l in H for i in (0, -1)] + [(3610, 3520), (3200, 3552)]
        # Rombos: rampas entre la autopista y la avenida que pasa por debajo
        self.ramps = []
        def diamond(hw, at, reach=165, side=21):
            c = hw.project(Point(at))
            p = np.array(hw.interpolate(c).coords[0])
            f = np.array(hw.interpolate(c + 5).coords[0]) - np.array(hw.interpolate(c - 5).coords[0])
            f /= np.hypot(*f)
            right = np.array([-f[1], f[0]])        # a la derecha de la marcha (+x este, +z sur)
            up, down = hw.interpolate(c - reach), hw.interpolate(c + reach)
            for d in (1, -1):                              # un cruce de la avenida a cada lado
                self.extra.append(tuple(p + right * d * (side + 9)))
            self.ramps.append((hw, c, reach, side, p, f, right, up, down))
        diamond(self.h1, (2145, 1486)), diamond(self.h1, (2145, 2196)), diamond(self.h1, (2145, 2912), 120)
        diamond(self.h2, (1262, 2696)), diamond(self.h2, (2590, 2692)), diamond(self.h2, (2875, 2694), 130)
        return H

    # ---- Red plana: corta todas las lineas donde se cruzan ---------------------------------------------
    def weave(self):
        L = [l for l, *_ in self.lines]
        tree = STRtree(L)
        cuts = [set((0.0, round(l.length, 3))) for l in L]
        flat = [self.lines[i][2] not in (TUNNEL, BRIDGE) for i in range(len(L))]
        for i, l in enumerate(L):
            for j in tree.query(l.buffer(1.5)):
                if j == i or not flat[i]:
                    continue
                if flat[j]:
                    g = l.intersection(L[j])
                    for p in getattr(g, "geoms", [g]):
                        if not p.is_empty:
                            cuts[i].add(round(l.project(p.centroid), 3))
                for e in (Point(L[j].coords[0]), Point(L[j].coords[-1])):
                    if l.distance(e) < 14 and self.lines[i][2] in (AVENUE, STREET, RURAL):
                        cuts[i].add(round(l.project(e), 3))
        for p in self.extra:                               # bocas de las rampas y de las autopistas
            i = min((i for i in range(len(L)) if self.lines[i][2] in (AVENUE, RURAL)), key=lambda i: L[i].distance(Point(p)))
            cuts[i].add(round(L[i].project(Point(p)), 3))
        nodes, edges = [], []

        def node(p, tol):
            best = min(range(len(nodes)), key=lambda k: math.dist(nodes[k], p), default=None)
            if best is not None and math.dist(nodes[best], p) < tol:
                return best
            nodes.append((p[0], p[1]))
            return len(nodes) - 1
        order = sorted(range(len(L)), key=lambda i: -self.lines[i][1])
        tol = lambda i: 17 if self.lines[i][2] in (STREET, AVENUE, BRIDGE) else 9
        for i in order:
            for s in sorted(cuts[i]):
                node(L[i].interpolate(s).coords[0], tol(i))
        for i in order:
            l, half, cls, name = self.lines[i]
            prev = None
            for s in sorted(cuts[i]):
                k = node(l.interpolate(s).coords[0], tol(i))
                if prev is not None and k != prev[0]:
                    g = substring(l, prev[1], s)
                    q = [nodes[prev[0]]] + [x for x in g.coords[1:-1] if min(math.dist(x, nodes[prev[0]]), math.dist(x, nodes[k])) > 6] + [nodes[k]]
                    edges.append([prev[0], k, LineString(q).simplify(.22), half, cls, name])
                    prev = (k, s)
                elif prev is None:
                    prev = (k, s)
        seen, out = set(), []
        for e in edges:
            key = (min(e[0], e[1]), max(e[0], e[1]))
            if key in seen and any(o[2].hausdorff_distance(e[2]) < 18 for o in out if (min(o[0], o[1]), max(o[0], o[1])) == key):
                continue
            seen.add(key)
            out.append(e)
        return nodes, out

    # ---- Calles menores -----------------------------------------------------------------------------------
    def fill(self, poly, out, depth=0):
        rng = self.rng
        c = poly.representative_point()
        d = zone(c.x, c.y)
        want = self.TARGET.get(d, 1e9) * rng.uniform(.6, 1.5)
        if poly.area < want * 1.35 or depth > 9:
            out.append(poly)
            return
        r = np.array(poly.minimum_rotated_rectangle.exterior.coords)[:4]
        u, v = r[1] - r[0], r[2] - r[1]
        if np.hypot(*u) < np.hypot(*v):
            u, v = v, u
        L = np.hypot(*u)
        u, mid, W = u / L, r.mean(0), self.WANDER[d]
        for t in range(240):
            o = mid + u * L * rng.uniform(-.2, .2) * (1 + t / 160)
            ang = math.atan2(u[1], u[0]) + math.pi / 2 + math.radians(rng.normal(0, W))
            e = np.array([math.cos(ang), math.sin(ang)])
            n = np.array([-e[1], e[0]])
            b1, b2 = rng.normal(0, .008 + W / 190, 2)
            inside = LineString([o - e * 900, o, o + e * 900]).intersection(poly)
            seg = min(getattr(inside, "geoms", [inside]), key=lambda g: g.distance(Point(o)))
            if seg.geom_type != "LineString" or seg.length < 40:
                continue
            A, B = np.array(seg.coords[0]), np.array(seg.coords[-1])
            ln = math.dist(A, B)
            line = curve([A, A + (B - A) * .34 + n * ln * b1 * .5, A + (B - A) * .67 + n * ln * b2 * .5, B], 7)
            if not line.is_simple or not poly.buffer(.5).contains(line):
                continue
            ring, ok = poly.exterior, True
            for P, Q in ((A, np.array(line.coords[2])), (B, np.array(line.coords[-3]))):
                if any((P[0] - x[0]) ** 2 + (P[1] - x[1]) ** 2 < (27 - t * .03) ** 2 for x in self.joints):
                    ok = False
                    break
                s = ring.project(Point(P))
                a, b = ring.interpolate((s - 6) % ring.length), ring.interpolate((s + 6) % ring.length)
                tx, ty, q = b.x - a.x, b.y - a.y, Q - P
                if abs(tx * q[0] + ty * q[1]) / (math.hypot(tx, ty) * math.hypot(*q) + 1e-9) > .5 + t * .0008:
                    ok = False
                    break
            if not ok:
                continue
            ext = LineString([A - (np.array(line.coords[1]) - A) / 14] + list(line.coords[1:-1]) + [B - (np.array(line.coords[-2]) - B) / 14])
            try:
                parts = [g for g in cut_poly(poly, ext).geoms if g.geom_type == "Polygon"]
            except Exception:
                continue
            if len(parts) != 2 or min(p.area for p in parts) < .28 * self.TARGET[d] or any(p.buffer(-13).is_empty or p.buffer(-13).geom_type != "Polygon" for p in parts):
                continue
            self.joints += [tuple(A), tuple(B)]
            self.lines.append((line, 5.0, STREET, "Calle " + str(rng.choice(self.NAMES)) + " " + str(int(rng.integers(2, 99)))))
            for p in parts:
                self.fill(p, out, depth + 1)
            return
        out.append(poly)

    def build(self):
        self.primary()
        self.country()
        H = self.highways()
        nodes, edges = self.weave()
        self.joints = list(nodes)
        self.leaf = []
        self.faces = [f for f in shapely.polygonize([e[2] for e in edges if e[4] in (AVENUE, STREET)]).geoms if zone(*f.representative_point().coords[0], False) in self.TARGET]
        park = box(2030, 2580, 2262, 2806)                 # hueco del enlace: sin calles ni edificios
        self.park = park
        for f in sorted(self.faces, key=lambda f: -f.area):
            if f.area < 900 or f.intersection(fresh).area > .1 * f.area or f.contains(Point(2145, 2690)) or f.intersection(AIRPORT).area > .3 * f.area:
                continue
            self.fill(f, self.leaf)
        nodes, edges = self.weave()
        return nodes, edges, H


# ---- Relieve ----------------------------------------------------------------------------------------------
G = np.arange(NH) * HC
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


def mask(g):
    """Que vertices de altura caen dentro de una forma."""
    return shapely.contains_xy(g, GX, GZ)


def dist_in(m):   # metros hasta salir de la mascara
    return distance_transform_edt(m) * HC


def relief():
    """Cotas sin carreteras. Devuelve tambien la distancia al borde de la sierra."""
    mtn, dryg = mask(mountain), mask(dry)
    urban = np.zeros(GX.shape, bool)
    urban[(GX > 1230) & (GZ > 1420)] = True
    urban[(GX > 1950) & (GZ > 690)] = True
    urban[(GX > 2900) & (GZ > 380)] = True
    urban[(GX > 860) & (GZ > 2560)] = True
    urban[(GX > 400) & (GZ > 3230)] = True
    urban &= ~mtn
    dw = dist_in(dryg)                                   # tierra: distancia al agua
    dm = dist_in(mtn)
    dc = dist_in(~urban)
    base = 3.2 + 2.6 * noise(GX, GZ, 1 / 420, 5) + 1.2 * noise(GX, GZ, 1 / 170, 6)
    base += 5 * smooth(2100, 1300, GX) * smooth(3400, 2300, GZ)
    wild = base + smooth(20, 330, dc) * (17 * noise(GX, GZ, 1 / 260, 11) ** 1.4 + 7 * noise(GX, GZ, 1 / 95, 12))
    marsh = smooth(470, 330, GX) * smooth(2380, 2600, GZ)
    wild = wild * (1 - marsh) + marsh * (1.0 + 1.1 * noise(GX, GZ, 1 / 60, 13))
    t = smooth(0, 620, dm)
    ridge = sum(.5 ** o * (1 - np.abs(2 * noise(GX, GZ, 2.1 ** o / 330, 40 + o) - 1)) for o in range(4))
    up = wild + t * (34 + 112 * ridge * (.30 + .70 * t)) + 9 * smooth(0, 130, dm) * (noise(GX, GZ, 1 / 46, 9) - .5)
    H = np.where(mtn, up, wild)
    rim = np.minimum(GX, GZ) / 70                       # al norte y al oeste, paredes: por ahi no se sale
    H = H + 58 * np.clip(1 - rim, 0, 1) ** 1.5 * np.where(GZ < 2500, 1, .0) * smooth(0, 60, dw)
    H = 1.9 + (H - 1.9) * smooth(6, 150, dw)             # la orilla, baja
    H = gaussian_filter(H, .8)
    # Fondo del agua: se hunde despacio en la playa y de golpe en los muelles
    do = dist_in(~dryg)
    H = np.where(dryg, H, 1.9 - 4.6 * smooth(-6, 26, do))
    # Playas: arena que baja hacia el mar
    e = np.interp(GZ, *np.array([(q[1], q[0]) for q in sorted(ISLAND.coords, key=lambda q: q[1]) if q[0] > 3440]).T) - GX
    sand = (GX > 3590) & (GZ > 1040) & (GZ < 2900)
    H = np.where(sand & (e < 60), np.clip(-1.6 + 3.5 * smooth(-10, 52, e), -4, 2.1), H)
    return H, dm, mtn


def sample(h, x, z):
    """Dos triangulos por casilla, con la misma diagonal que en la consola."""
    u, v = np.clip(np.asarray(x) / HC, 0, NH - 1.001), np.clip(np.asarray(z) / HC, 0, NH - 1.001)
    i, j = u.astype(int), v.astype(int)
    a, b = u - i, v - j
    h00, h10, h01, h11 = h[j, i], h[j, i + 1], h[j + 1, i], h[j + 1, i + 1]
    return np.where(a + b <= 1, h00 + (h10 - h00) * a + (h01 - h00) * b, h11 + (h01 - h11) * (1 - a) + (h10 - h11) * (1 - b))
