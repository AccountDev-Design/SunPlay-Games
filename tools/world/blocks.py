"""Contenido de las parcelas: edificios distintos entre si, parques, aparcamientos, mobiliario,
arboles, coches aparcados y establecimientos."""
import numpy as np
import shapely
from shapely import LineString, Point, Polygon, STRtree
from shapely.affinity import rotate, translate
import roads as R
import terrain as T
from ground import M, frame

BAY = 3.2
KINDS = ["deco", "brick", "tower", "house", "shop", "warehouse", "office", "hotel", "gas", "villa", "landmark"]
K = {k: i for i, k in enumerate(KINDS)}
PROPS = ["lamp", "lamp2", "palm0", "palm1", "tree", "tree2", "pine", "bush", "bench", "bin", "hydrant", "signal", "stop", "busstop", "pole", "fence", "container", "tank",
         "crane", "umbrella", "fountain", "rock", "table", "sign", "chimney", "boat", "kiosk", "barrier", "pool", "swing", "hedge", "lighthouse", "billboard", "cone"]
PR = {k: i for i, k in enumerate(PROPS)}
PROP_R = {"lamp": .2, "lamp2": .2, "palm0": .3, "palm1": .3, "tree": .3, "tree2": .3, "pine": .3, "bench": .5, "hydrant": .2, "signal": .2, "pole": .2, "container": 0, "tank": 3.2,
          "crane": 0, "fountain": 3.0, "rock": 1.0, "kiosk": 1.6, "lighthouse": 3.2, "billboard": .4, "chimney": 1.6, "busstop": 0, "boat": 0, "stop": .1, "umbrella": .1}
PARKS = [("Parque Aurora", 1290, 555, "park"), ("Plaza del Reloj", 1120, 545, "plaza"), ("Parque de los Olmos", 1065, 250, "park"),
         ("Canchas del Norte", 1480, 130, "court"), ("Jard\u00edn del Este", 1865, 330, "park"), ("Plaza de los Mercados", 860, 700, "plaza"), ("Parque del Muelle", 1650, 850, "park")]
# establecimientos: nombre, tipo, punto deseado, tipos de edificio validos
SHOPS = [("Apartamento", "home", 1130, 850, (0, 7)), ("S\u00faper Bah\u00eda", "market", 930, 640, (4,)), ("Moda Prisma", "clothes", 1240, 700, (0, 1, 6)),
         ("Caf\u00e9 Nube", "cafe", 1100, 870, (0, 1)), ("Restaurante La Marea", "food", 1330, 860, (0, 1)), ("Taller Rueda Libre", "garage", 1660, 560, (5,)),
         ("Autos Horizonte", "dealer", 880, 580, (4, 6)), ("Hospital Santa Clara", "hospital", 1500, 560, (6, 1, 2)), ("Comisar\u00eda Central", "police", 1330, 480, (6, 1)),
         ("Banco Austral", "bank", 1180, 580, (6, 2, 1)), ("Gimnasio Pulso", "gym", 840, 830, (4, 1)), ("Tienda Sierra", "market", 1500, 300, (4, 3)),
         ("Cafeter\u00eda del Puerto", "cafe", 1780, 760, (4, 5)), ("Taxis Aurora", "taxi", 1060, 700, (1, 4, 6))]


def rect(c, u, w, d):
    v = np.array([-u[1], u[0]])
    return Polygon([c - u * w / 2 - v * d / 2, c + u * w / 2 - v * d / 2, c + u * w / 2 + v * d / 2, c - u * w / 2 + v * d / 2])


class City:
    def __init__(self, net, g, seed=11):
        self.net, self.g, self.rng = net, g, np.random.default_rng(seed)
        self.stops = {1: [], -1: []}
        self.buildings, self.props, self.patches, self.parked, self.pois, self.parks, self.solid = [], [], [], [], [], [], []
        self.viaduct = shapely.union_all([Polygon([q.r0[0], q.r0[1], q.r1[1], q.r1[0]]) for q in g.decks if q.edge.cls == "viaduct"] +
                                         [p for q, p in zip(g.strips, g.quads) if q.kind == 3])
        land = [p for p in getattr(g.land, "geoms", [g.land]) if p.geom_type == "Polygon"]
        self.blocks = sorted([p for p in land if p.centroid.x > 716 and p.centroid.y < 935 and 900 < p.area < 70000], key=lambda p: (round(p.centroid.x), round(p.centroid.y)))
        self.big = [p for p in land if p.area >= 70000]
        parks = {}
        for name, x, z, kind in PARKS:
            b = min(range(len(self.blocks)), key=lambda i: self.blocks[i].distance(Point(x, z)) + self.blocks[i].centroid.distance(Point(x, z)) * .01 + (1e6 if i in parks else 0))
            parks[b] = (name, kind)
        isl = [i for i, b in enumerate(self.blocks) if b.contains(Point(R.G0))]
        for i, b in enumerate(self.blocks):
            if i in isl:
                self.prop("fountain", *R.G0)
                for k in range(8):
                    self.prop("palm0" if k % 2 else "bush", R.G0[0] + 11 * np.cos(k * .785), R.G0[1] + 11 * np.sin(k * .785), k)
                self.patches.append((b, M["grass"], None, None, 0))
            elif i in parks:
                self.park(b, *parks[i])
            else:
                self.fill(b, int(R.zone_at(b.centroid.x, b.centroid.y)))
        self.viaduct_free()
        self.streets()
        self.coast()
        self.wild()
        self.assign()

    def prop(self, kind, x, z, yaw=0.0, s=1.0):
        self.props.append([PR[kind], float(x), float(z), float(yaw), float(s)])

    # ---- Edificios -------------------------------------------------------------------
    def spec(self, zone, c, L, front):
        """Tipo y tamano segun zona y posicion. Devuelve tipo, vanos, fondo, plantas, retranqueo, separacion."""
        r = self.rng
        x, z = c
        core = np.exp(-((x - 1260) / 260) ** 2 - ((z - 640) / 170) ** 2)
        if zone == 0:
            if z > 800:
                k = r.choice(["deco", "deco", "deco", "hotel", "brick"])
            else:
                k = r.choice(["tower", "office", "brick", "deco", "hotel"], p=[.30 * core + .02, .28, .40 - .25 * core, .22 - .10 * core, .08 + .05 * core])
            bays = {"tower": r.integers(5, 9), "office": r.integers(5, 9), "hotel": r.integers(5, 9), "brick": r.integers(3, 8), "deco": r.integers(3, 8)}[k]
            fl = {"tower": int(r.integers(10, 18) + 6 * core), "office": r.integers(4, 9), "hotel": r.integers(5, 10), "brick": r.integers(3, 7), "deco": r.integers(2, 5) + (r.random() < .15) * 2}[k]
            dep = r.integers(4, 7) if k in ("tower", "office", "hotel") else r.integers(3, 6)
            return k, int(bays), int(dep), int(fl), r.uniform(0, .5), 0 if r.random() < .72 else r.uniform(2.6, 5)
        if zone == 1:
            big = front == "avenue" and r.random() < .5
            if big:
                return r.choice(["brick", "deco"]), int(r.integers(4, 7)), 4, int(r.integers(2, 5)), r.uniform(3, 6), r.uniform(4, 9)
            k = "villa" if r.random() < (.35 if x > 1500 or z < 120 else .12) else "house"
            return k, int(r.integers(3, 6)), int(r.integers(3, 5)), int(r.integers(1, 3)), r.uniform(5, 8.5), r.uniform(5, 9)
        if zone == 3:
            k = r.choice(["shop", "brick", "deco", "office"], p=[.52, .26, .10, .12])
            return k, int(r.integers(4, 10) if k == "shop" else r.integers(3, 7)), int(r.integers(4, 6)), int(1 if k == "shop" else r.integers(1, 4)), r.uniform(0, 1.5) if k != "shop" or r.random() < .4 else r.uniform(9, 12), r.uniform(0, 6)
        k = r.choice(["warehouse", "warehouse", "warehouse", "shop", "brick"])
        return k, int(r.integers(6, 12) if k == "warehouse" else r.integers(4, 7)), int(r.integers(5, 9) if k == "warehouse" else 4), int(1 if k != "brick" else 2), r.uniform(4, 9), r.uniform(5, 11)

    def fill(self, b, zone):
        r = self.rng
        b0 = b
        b = b.simplify(1.7).buffer(-.05)
        if b.geom_type != "Polygon" or b.area < 300:
            return
        mat = {0: "paving", 1: "grass", 3: "paving", 4: "concrete"}[zone]
        yard = []
        ext = np.array(shapely.geometry.polygon.orient(b, 1).exterior.coords)[:-1]  # antihorario en xz: interior a la izquierda
        keep = list(ext)
        sides = [(keep[i], keep[(i + 1) % len(keep)]) for i in range(len(keep))]
        sides.sort(key=lambda s: -np.hypot(*(s[1] - s[0])))
        placed = []
        roomy = b0.buffer(.02).union(b)
        for p, q in sides:
            L = np.hypot(*(q - p))
            if L < 9:
                continue
            u = (q - p) / L
            inn = np.array([-u[1], u[0]])
            mid = (p + q) / 2 - inn * 9
            e = min((e for e in self.net.edges if e.cls != "viaduct"), key=lambda e: np.hypot(*(e.pts - mid).T).min())
            if np.hypot(*(e.pts - mid).T).min() > 26:
                continue
            t, tries = r.uniform(.2, 1.5), 0
            while t < L - 8 and tries < 90:
                tries += 1
                k, bays, dep, fl, sb, gap = self.spec(zone, p + u * t, L, e.cls)
                for shrink in range(4):
                    w, d = bays * BAY, dep * BAY
                    c = p + u * (t + w / 2) + inn * (sb + d / 2 + .25)
                    rc = rect(c, u, w, d)
                    ok = t + w <= L + .3 and roomy.contains(rc) and not any(rc.buffer(.02 if zone in (0, 3) else 1.6).intersects(x) for x in placed)
                    if ok or bays <= 3:
                        break
                    bays, dep = max(3, bays - 1), max(3, dep - (shrink > 0))
                if not ok:
                    t += 2.2
                    continue
                placed.append(rc)
                self.add_building(k, c, u, bays, dep, fl, zone)
                f = p + u * (t + w / 2)  # punto de la acera frente a la puerta
                if zone == 1:
                    self.garden(b0, k, c, u, inn, w, d, sb, yard, rc)
                elif sb > 7:  # aparcamiento delantero
                    pk = rect(f + inn * (sb / 2 - .2), u, w - .4, sb - 1.6)
                    yard.append((pk, M["parking"], f - u * w / 2, u, 2.6))
                    for i in range(int(w / 2.6)):
                        if r.random() < .33:
                            self.parked.append((*(f - u * (w / 2 - 1.5 - 2.6 * i) + inn * (sb / 2)), np.arctan2(*(inn if r.random() < .5 else -inn)), 1))
                t += w + gap
        # interior de la manzana
        rest = b.buffer(-2.5)
        for x in placed:
            rest = rest.difference(x.buffer(2.0))
        for part in getattr(rest, "geoms", [rest]):
            if part.geom_type != "Polygon" or part.area < 60:
                continue
            self.courtyard(part, zone, yard)
        for x in yard:
            g = x[0].intersection(b0.buffer(-.02))
            for y in getattr(g, "geoms", [g]):
                if y.geom_type == "Polygon" and y.area > 1.5:
                    self.patches.append((y, *x[1:]))
        self.patches.append((b0, M[mat], None, None, 0))
        self.solid += placed

    def add_building(self, k, c, u, bays, dep, fl, zone):
        yaw = np.arctan2(-u[0] * 0 + u[1] * -1, u[0])  # eje X del modelo = u; frente (+Z) hacia la calle
        self.buildings.append(dict(kind=K[str(k)], x=float(c[0]), z=float(c[1]), u=(float(u[0]), float(u[1])), bays=bays, depth=dep, floors=fl, zone=zone, seed=int(self.rng.integers(1, 1 << 30)), shop=-1, yaw=float(yaw)))

    def garden(self, b, k, c, u, inn, w, d, sb, yard, rc):
        r = self.rng
        side = 1 if r.random() < .5 else -1
        f = c - inn * (d / 2)
        drv = rect(f + u * side * (w / 2 - 1.7) - inn * (sb / 2 + 1.0), u, 3.0, sb + 2.2)
        yard.append((drv, M["concrete"], None, None, 0))
        door = rect(f - inn * (sb / 2 + 1.0) - u * side * .8, u, 1.3, sb + 2.0)
        yard.append((door, M["paving"], None, None, 0))
        if r.random() < .55:
            self.parked.append((*(f + u * side * (w / 2 - 1.7) - inn * (sb / 2 - .1)), np.arctan2(*(inn if r.random() < .6 else -inn)), 1))
        for _ in range(r.integers(1, 4)):
            q = f - inn * r.uniform(1.4, max(1.6, sb - 1)) + u * r.uniform(-w / 2, w / 2 - 3.6) * side
            if not drv.buffer(1).contains(Point(q)) and not door.buffer(.6).contains(Point(q)):
                self.prop(r.choice(["tree", "tree2", "palm0", "bush", "bush"]), *q, r.uniform(0, 6))
        back = c + inn * (d / 2 + r.uniform(5, 8))
        if b.contains(rect(back, u, 9, 7)) and not any(rect(back, u, 9, 7).intersects(s) for s in self.solid[-12:]):
            if r.random() < (.75 if k == "villa" else .25):
                self.prop("pool", *back, np.arctan2(-u[1], u[0]))
            elif r.random() < .5:
                self.prop(r.choice(["tree", "tree2", "swing"]), *back, r.uniform(0, 6))
        n = int(w / 2.4)
        if r.random() < .5:  # seto o valla en el frente
            kind = r.choice(["hedge", "fence"])
            for i in range(n):
                q = f - inn * (sb - .5) + u * ((i + .5) * w / n - w / 2)
                if not drv.buffer(.9).contains(Point(q)) and not door.buffer(1.1).contains(Point(q)):
                    self.prop(kind, *q, np.arctan2(-u[1], u[0]))

    def courtyard(self, part, zone, yard):
        r = self.rng
        box4 = np.array(part.minimum_rotated_rectangle.exterior.coords)[:3]
        u = box4[1] - box4[0]
        u = u / np.hypot(*u)
        if zone in (0, 3) and part.area > 1500 and r.random() < .6:  # patio ajardinado
            yard.append((part.buffer(-.5), M["grass"], None, None, 0))
            zone = 1
        elif zone in (0, 3) and part.area > 260:
            yard.append((part.buffer(-.5), M["parking"], np.array(part.centroid.coords[0]), u, 2.6))
        minx, minz, maxx, maxz = part.bounds
        n = int(part.area / {0: 260, 1: 170, 3: 300, 4: 240}[zone])
        inner = part.buffer(-1.5)
        for _ in range(n):
            q = np.array([r.uniform(minx, maxx), r.uniform(minz, maxz)])
            if not inner.contains(Point(q)):
                continue
            if zone == 4:
                k = r.choice(["container", "container", "container", "tank", "barrier", "chimney"], p=[.3, .25, .2, .1, .1, .05])
                if k == "container":
                    c = rect(q, u, 6.4, 2.8)
                    if inner.contains(c) and not any(c.buffer(.3).intersects(s) for s in self.solid[-40:]):
                        self.solid.append(c)
                        self.prop(k, *q, np.arctan2(-u[1], u[0]), r.integers(1, 3))
                elif part.buffer(-5).contains(Point(q)) and not any(s.distance(Point(q)) < 5 for s in self.solid[-40:]):
                    self.solid.append(Point(q).buffer(3.4 if k == "tank" else 1.8))
                    self.prop(k, *q, 0)
            elif zone == 1:
                self.prop(r.choice(["tree", "tree2", "bush", "palm0"]), *q, r.uniform(0, 6))
            elif r.random() < .3:
                self.prop(r.choice(["tree", "bush", "bin"]), *q, r.uniform(0, 6))

    def park(self, b, name, kind):
        r = self.rng
        c = np.array(b.representative_point().coords[0]) if not b.contains(b.centroid) else np.array(b.centroid.coords[0])
        self.parks.append((name, float(c[0]), float(c[1])))
        ring = b.buffer(-7)
        if kind == "court":
            u = np.array([1.0, .12]) / np.hypot(1, .12)
            for i in (-1, 1):
                q = c + u * i * 17
                g = rect(q, u, 28, 15)
                if b.buffer(-2).contains(g):
                    self.patches.append((g, M["court"], q - u * 14 - np.array([-u[1], u[0]]) * 7.5, u, 28))
                    self.solid.append(g)
        else:
            hub = Point(c).buffer(8, quad_segs=4)
            self.patches.append((hub, M["paving"], None, None, 0))
            self.prop("fountain", *c)
            ways = []
            ex = b.exterior
            for i in range(5):
                q = np.array(ex.interpolate((i + .35) / 5, normalized=True).coords[0])
                d = (q - c) / np.hypot(*(q - c))
                ways.append(LineString([c + d * 7, (c + q) / 2 + np.array([-d[1], d[0]]) * r.uniform(-7, 7), q + d]).buffer(1.5, cap_style="flat"))
                self.prop("bench", *(c + d * 6.6 + np.array([-d[1], d[0]]) * 2.4), np.arctan2(-d[0], -d[1]))
            w = shapely.union_all(ways).difference(hub).intersection(b)
            for g in getattr(w, "geoms", [w]):
                if g.geom_type == "Polygon" and g.area > 2:
                    self.patches.append((g, M["path"], None, None, 0))
            if kind == "plaza":
                self.prop("kiosk", *(c + [13, 6]), .4)
                for k in range(7):
                    self.prop("table", *(c + [13 + 4 * np.cos(k), 6 + 4 * np.sin(k)]), k)
                    self.prop("umbrella", *(c + [13 + 4 * np.cos(k), 6 + 4 * np.sin(k)]), k)
        path = shapely.union_all([p[0] for p in self.patches[-12:]])
        minx, minz, maxx, maxz = b.bounds
        for _ in range(int(b.area / (110 if kind == "park" else 260))):
            q = np.array([r.uniform(minx, maxx), r.uniform(minz, maxz)])
            if b.buffer(-1.5).contains(Point(q)) and path.distance(Point(q)) > 1.2:
                self.prop(r.choice(["tree", "tree2", "palm1", "bush"]), *q, r.uniform(0, 6), r.uniform(.9, 1.25))
        for i in range(int(ring.length / 26) if not ring.is_empty and ring.geom_type == "Polygon" else 0):
            q = ring.exterior.interpolate(i * 26)
            self.prop("lamp2", q.x, q.y)
        self.patches.append((b, M["grass" if kind != "plaza" else "paving"], None, None, 0))

    def viaduct_free(self):
        v = self.viaduct.buffer(1.2)
        self.buildings = [b for b in self.buildings if not v.intersects(rect(np.array([b["x"], b["z"]]), np.array(b["u"]), b["bays"] * BAY, b["depth"] * BAY))]
        self.props = [p for p in self.props if p[0] in (PR["bush"],) or v.distance(Point(p[1], p[2])) > 2.5]

    # ---- Mobiliario de calle ----------------------------------------------------------
    def streets(self):
        r = self.rng
        v = self.viaduct.buffer(1.0)
        self.bus = []
        for e in self.net.edges:
            if e.cls in ("viaduct", "ring"):
                continue
            a, b = e.trim[0] + 3, e.len - e.trim[1] - 3
            zone = int(R.zone_at(*e.pts[len(e.pts) // 2]))
            st = {"avenue": 30.0, "street": 36.0, "rural": 60.0}[e.cls]
            n = int((b - a) / st)
            cut = e.bridge or e.tunnel or (1e9, 1e9)
            for i in range(n + 1 if b > a else 0):
                s = a + (b - a) * (i + .5) / (n + 1)
                p, nn, _ = frame(self.net, e, s)
                if cut[0] - 2 < s < cut[1] + 2:
                    continue
                sides = (1, -1) if e.cls == "avenue" else ((1,) if i % 2 else (-1,))
                for sd in sides:
                    if e.cls == "rural" and i % 2:
                        continue
                    q = p + nn * sd * (e.hw + (.55 if e.sw else 1.6))
                    if not v.contains(Point(q)):
                        self.prop("lamp", *q, np.arctan2(*(-nn * sd)) - np.pi / 2)
            if not e.sw:
                continue
            gap = 13 if zone in (1,) else 15 if e.cls == "avenue" else 22
            kinds = ["palm0", "palm1"] if (e.name == "Paseo del Mar" or e.name == "Avenida Aurora") else ["tree", "tree2"] if zone == 1 else ["tree", "palm0"] if zone != 4 else []
            for i in range(int((b - a - 8) / gap)):
                s = a + 5 + i * gap + 5
                p, nn, _ = frame(self.net, e, s)
                if cut[0] - 3 < s < cut[1] + 3 or not kinds:
                    continue
                for sd in (1, -1):
                    if r.random() < .72:
                        q = p + nn * sd * (e.hw + .8)
                        if not v.contains(Point(q)):
                            self.prop(kinds[(i // 3) % len(kinds)], *q, r.uniform(0, 6), r.uniform(.9, 1.15))
            if e.cls == "avenue" and b - a > 46:  # marquesinas de autobus, una por sentido
                for sd, f in ((1, .60), (-1, .40)):
                    s = a + (b - a) * f
                    p, nn, _ = frame(self.net, e, s)
                    q = p + nn * sd * (e.hw + e.sw - 1.15)
                    if all(np.hypot(q[0] - o[0], q[1] - o[1]) > 135 for o in self.stops[sd]) and not v.contains(Point(q)) and not cut[0] - 6 < s < cut[1] + 6:
                        self.stops[sd].append(q)
                        self.prop("busstop", *q, np.arctan2(*(-nn * sd)))
            for i in range(int((b - a) / 40)):  # papeleras, bocas de riego, bancos
                s, sd = r.uniform(a + 3, b - 3), 1 if r.random() < .5 else -1
                p, nn, _ = frame(self.net, e, s)
                k = r.choice(["bin", "hydrant", "bench", "sign"])
                if cut[0] - 3 < s < cut[1] + 3:
                    continue
                q = p + nn * sd * (e.hw + (.5 if k != "bench" else .9))
                self.prop(k, *q, np.arctan2(*(nn * sd)) if k == "bench" else r.uniform(0, 6))
            if e.cls == "street":  # coches aparcados en los laterales
                for sd in (1, -1):
                    s = a + 12
                    while s < b - 12:
                        if r.random() < (.42 if zone != 4 else .15):
                            p, nn, _ = frame(self.net, e, s)
                            q = p + nn * sd * (e.hw - 1.05)
                            if not v.contains(Point(q)):
                                d = np.array([nn[1], -nn[0]])
                                self.parked.append((*q, np.arctan2(*(d * sd)), 0))
                        s += r.uniform(6.2, 7.5)
        for n, arms in self.net.adj.items():
            if self.g.signal(n) or (self.g.crossing(n) and len(arms) >= 3):
                sig = self.g.signal(n)
                for e, k in arms:
                    if e.cls in ("viaduct", "rural"):
                        continue
                    s = e.trim[k] + .3
                    p, nn, _ = frame(self.net, e, s if k == 0 else e.len - s)
                    if k == 1:
                        nn = -nn  # derecha mirando hacia fuera del cruce
                    out = np.array([nn[1], -nn[0]])
                    q = p - nn * (e.hw + .6)  # a la derecha de quien llega
                    if sig:
                        self.prop("signal", *q, np.arctan2(*out))
                    elif e.cls != "avenue" and any(o.cls == "avenue" for o, _ in arms):
                        self.prop("stop", *q, np.arctan2(*out))

    def coast(self):
        r = self.rng
        for x in np.arange(730, 1560, 9):  # playa con sombrillas y palmeras
            z = float(T.shore(x)) - 14 + r.uniform(-9, 3)
            if r.random() < .6:
                self.prop("umbrella", x + r.uniform(-3, 3), z, r.uniform(0, 6))
            if r.random() < .3:
                self.prop("palm1" if r.random() < .5 else "palm0", x, z - r.uniform(12, 18), r.uniform(0, 6), r.uniform(1, 1.3))
        self.prop("lighthouse", 1555, 948)
        for i, x in enumerate(range(1650, 1900, 58)):
            self.prop("crane", x, 936, 0)
        for x in range(1630, 1900, 9):
            if r.random() < .7:
                self.prop("container", x, 925 + r.uniform(-.5, .5), np.pi / 2, r.integers(1, 3))
        for x in (800, 940, 1090, 1260, 1450):
            self.prop("kiosk", x, 936, 0)
        for x in (1700, 1790, 1880):
            self.prop("boat", x, 985, r.uniform(-.2, .2))

    def wild(self):
        """Bosque, matorral y rocas del oeste y de los bordes."""
        r = self.rng
        road = shapely.prepared.prep(self.g.road.buffer(3.2))
        pts = [(x + r.uniform(0, 7), z + r.uniform(0, 7)) for x in np.arange(3, 1994, 7.5) for z in np.arange(3, 930, 7.5)]
        pts = np.array([p for p in pts if p[0] < 716 or p[1] < 38 or p[0] > 1962])
        d = T.noise(pts[:, 0], pts[:, 1], 75, 21) * .65 + T.noise(pts[:, 0], pts[:, 1], 28, 22) * .35
        y = T.nat(pts[:, 0], pts[:, 1])
        sl = np.hypot(T.nat(pts[:, 0] + 3, pts[:, 1]) - y, T.nat(pts[:, 0], pts[:, 1] + 3) - y) / 3
        w = T.water_level(pts[:, 0], pts[:, 1])
        for p, dd, yy, s, ww in zip(pts, d, y, sl, w):
            if ww > yy - .4 or r.random() > (dd - .36) * 4.2 + (.25 if p[0] > 716 else 0) or road.contains(Point(p)):
                continue
            if s > .75:
                if r.random() < .3:
                    self.prop("rock", *p, r.uniform(0, 6), r.uniform(.7, 2.2))
                continue
            k = "pine" if yy > 34 or r.random() < .35 else r.choice(["tree", "tree2", "bush"], p=[.4, .35, .25])
            self.prop(k, *p, r.uniform(0, 6), r.uniform(.85, 1.5))
        for x, z, s in ((92, 655, 1), (250, 620, 1)):
            self.prop("billboard", x + 14, z, .6)

    def assign(self):
        """Cada establecimiento usa un edificio real cercano y del tipo adecuado."""
        used = set()
        # tres gasolineras en esquinas despejadas: sustituyen a una tienda
        for name, x, z in (("Gasolinera Ola", 760, 720), ("Gasolinera Norte", 1420, 250), ("Gasolinera Puerto", 1760, 640)):
            c = [(np.hypot(b["x"] - x, b["z"] - z), i) for i, b in enumerate(self.buildings) if i not in used and b["bays"] >= 4]
            i = min(c)[1]
            self.buildings[i].update(kind=K["gas"], floors=1)
            used.add(i)
            self.pois.append([name, "gas", i])
        for name, kind, x, z, ok in SHOPS:
            c = [(np.hypot(b["x"] - x, b["z"] - z), i) for i, b in enumerate(self.buildings) if i not in used and b["kind"] in ok]
            i = min(c)[1]
            used.add(i)
            self.pois.append([name, kind, i])
        for p in self.pois:  # numero de rotulo: el orden de SHOPS; 14 = gasolina (ver T_SIGN0)
            self.buildings[p[2]]["shop"] = 14 if p[1] == "gas" else next(j for j, q in enumerate(SHOPS) if q[0] == p[0])
