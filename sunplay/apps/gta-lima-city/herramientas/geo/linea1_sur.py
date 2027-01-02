"""La Linea 1 de Arriola a Villa El Salvador: 17,8 km. Lo anterior no se mueve: mismo eje, mismas cotas y mismos pilares hasta 150 m antes de donde acababa.

  VERIFICADO con OpenStreetMap: el trazado de las dos vias; por donde va en viaducto y por donde a ras de suelo (nivel y puente de cada trozo de la via); que calles cruza y
      cuales le pasan por encima; los andenes; las vias del patio de Villa El Salvador y las dos vias muertas de Atocongo y de Parque Industrial.
  PUBLICADO (Wikipedia): veinte estaciones elevadas y seis en superficie, de San Juan a Villa El Salvador.
  ESTIMADO: las cotas. Elevada, 9,2 m de la pista al carril; en Atocongo, que tiene un piso mas, 12,3. A ras, 0,6 m sobre el terreno. Nunca mas del 3,5 %. Donde la via salva una
      avenida a menos de 200 m de una estacion a ras (El Sol) no hay sitio para subir del todo: la avenida se hunde lo que falta, como un paso a desnivel."""
import numpy as np
import shapely
import shapely.ops
from scipy.ndimage import distance_transform_edt, gaussian_filter, gaussian_filter1d
from shapely import Point, STRtree

import linea1
from comun import HC, smooth
from estaciones_sur import NOMBRES, PUENTES, SUPERFICIE

PASO, TABLERO = linea1.PASO, linea1.TABLERO
RAS, TOPE = .6, .035                               # del terreno al carril, a ras; pendiente
ANCHO_RAS = 3.9                                    # media anchura de la plataforma a ras, con sus dos vias
ALTO = {"Atocongo": 12.3}
# Metros de la via del dato contados desde su extremo norte, y como va hasta el siguiente: E elevada, R a ras de suelo. Nivel y puente de w549565841, version 11
TRAMOS = [(0, "E"), (25869, "R"), (26808, "E"), (27381, "R"), (28815, "E"), (28960, "R"), (30288, "E"), (30992, "R"), (31985, "E"), (32080, "R"), (32975, "E"), (33062, "R")]
CERO = ("La Cultura", 16496.0)                     # un punto conocido en las dos cuentas: la del dato y la del eje, que empieza en la cola de via de Bayovar
# Patio de Villa El Salvador y vias muertas
PATIO = ("w704103603", "w392003068", "w1408756568", "w143657540", "w1408756583", "w1408756578", "w1408756570", "w550432320", "w1408756582", "w26407274", "w143657528", "w143657529")
MUERTAS = ("w553560551", "w553560552")


def estaciones(T, C, orden=NOMBRES):
    """Medidas de las trece: centro y largo de la cubierta, anden, y de donde a donde llega a cada lado. Lo que el dato no trae se toma del otro lado."""
    eje, out = T["eje"], []
    for n in orden:
        q = C[n]
        c = sorted((linea1._marco(eje, g) for g in q["cuerpos"]), key=lambda m: m[2] + m[3])
        a = sorted((linea1._marco(eje, g) for g in q["andenes"]), key=lambda m: m[2] + m[3])
        a = [m for m in a if m[1] - m[0] > 80]
        s0, s1 = float(np.mean([m[0] for m in a])), float(np.mean([m[1] for m in a]))
        if n in SUPERFICIE:
            fuera = {1: max([m[3] for m in a if m[3] > 2] + [0]), -1: -min([m[2] for m in a if m[2] < -2] + [0])}
            for w in (1, -1):                      # al menos 3,4 m de anden, y nunca encima de la calzada (obra lo vuelve a mirar)
                fuera[w] = float(np.clip(fuera[w] or fuera[-w], 7.2, 8.6))
            # La marquesina acaba donde empieza la boveda del vestibulo, que tambien cubre las escaleras: quince metros menos por ese lado, y el centro se corre la mitad
            k = PUENTES[n]["lado"]
            out.append(dict(name=n, s=(s0 + s1) / 2 + 7.5 * k, largo=s1 - s0 - 15.0, anden=(s0 + s1) / 2, landen=s1 - s0, der=(-1.9, -fuera[-1] - .5), izq=(1.9, fuera[1] + .5), tope=8.9, estilo=NOMBRES.index(n) + 1, tipo=1))
            continue
        if len(c) >= 2:
            b0, b1, der, izq = min(m[0] for m in c[:2]), max(m[1] for m in c[:2]), c[0], c[1]
        else:                                      # Atocongo: un solo cuerpo
            b0, b1, der, izq = c[0][0], c[0][1], (0, 0, c[0][2], -.6), (0, 0, .6, c[0][3])
        if n == "San Borja Sur":                   # los otros dos cuerpos son sus edificios de acceso
            m = [m for m in c if m[1] - m[0] > 80]
            b0, b1, der, izq = min(v[0] for v in m), max(v[1] for v in m), m[0], m[-1]
        out.append(dict(name=n, s=(b0 + b1) / 2, largo=b1 - b0, anden=(s0 + s1) / 2, landen=min(s1 - s0, 122.0), der=(min(-.2, der[3]), min(der[2], -6.4)), izq=(max(.2, izq[2]), max(izq[3], 6.4)), estilo=NOMBRES.index(n) + 1, tipo=0))
    return out


def separa(edges, T, C):
    """Junto a los andenes de superficie, la calzada deja sitio a la estacion: el ancho medido entre fachadas no la ve."""
    eje, n = T["eje"], 0
    for q in estaciones(T, C):
        if q["tipo"] != 1:
            continue
        z = shapely.ops.substring(eje, q["anden"] - q["landen"] / 2 - 36, q["anden"] + q["landen"] / 2 + 36)
        for e in edges:
            d = e["l"].distance(z)
            if 6 < d < 24 and e["hw"] > (t := max(2.6, d - max(q["izq"][1], -q["der"][1]) - .9)):
                e["ancha"], e["hw"] = e.get("ancha", e["hw"]), round(t * 16) / 16
                e["sw"] = round(min(3.4, max(.75, e["free"] - e["hw"] - .1)) * 8) / 8
                n += 1
    return n


def aparta(edges, nodes, ras, fijos=()):
    """Las calles que corren pegadas a la via a ras: el dato las trae con un solo eje y la calzada medida pisaria los rieles. Se corren lo justo -dos metros como mucho- y se quedan en dos carriles."""
    u, cabe, n = shapely.union_all(ras), 3.6, 0
    quiere = ANCHO_RAS + .9 + cabe

    def corre(p):
        g = Point(p)
        d = g.distance(u)
        if d >= quiere or d < 1:
            return p
        o = shapely.get_coordinates(shapely.line_interpolate_point(u, shapely.line_locate_point(u, g)) if u.geom_type == "LineString" else shapely.ops.nearest_points(u, g)[0])[0]
        return p + (p - o) * ((quiere - d) / d)
    junto = [e for e in edges if e["lv"] == 0 and 1 < e["l"].distance(u) < ANCHO_RAS + .9 + e["hw"]]
    tocan = {k for e in junto for k in (e["a"], e["b"])} - set(fijos)
    for k in tocan:
        nodes[k] = corre(np.array(nodes[k]))
    for e in edges:
        suyo = any(e is q for q in junto) if e["a"] in tocan or e["b"] in tocan else False
        if not suyo and e["a"] not in tocan and e["b"] not in tocan:
            continue
        c = np.array(shapely.get_coordinates(e["l"]))
        if suyo:
            c[1:-1] = [corre(p) for p in c[1:-1]] if len(c) > 2 else c[1:-1]
            n += 1
        c[0], c[-1] = nodes[e["a"]], nodes[e["b"]]
        e["l"] = shapely.LineString(c)
        if suyo:
            e["hw"] = round(min(e["hw"], max(2.6, e["l"].distance(u) - ANCHO_RAS - .9)) * 16) / 16
    return n


def tipos(T, C, ss):
    """Por tramo de 24 m del eje: 0 elevada, 1 a ras."""
    d = T["eje"].project(C[CERO[0]]["punto"]) - CERO[1]
    r = np.zeros(len(ss) - 1, int)
    for k, (a, t) in enumerate(TRAMOS):
        b = TRAMOS[k + 1][0] if k + 1 < len(TRAMOS) else 1e9
        m = (ss[:-1] + ss[1:]) / 2
        if t == "R":
            r[(m >= a + d) & (m < b + d)] = 1
    return r


def rasante(T, G, st, C, viejo, edges, llano=()):
    """Cotas del carril. viejo: (s, y) de lo ya hecho, que manda hasta corte_sur. Devuelve s, y, tipos, y las hondonadas: (metro, metros que hay que bajar la calle)."""
    eje, corte = T["eje"], T["corte_sur"]
    ss = np.append(np.arange(0, eje.length - PASO / 2, PASO), eje.length)
    c = shapely.get_coordinates(shapely.line_interpolate_point(eje, ss))
    g = G(c[:, 0], c[:, 1]).astype(float)
    gs = gaussian_filter1d(g, 3, mode="nearest")
    tipo = tipos(T, C, ss)
    t_ = np.r_[tipo[0], tipo, tipo[-1]]
    en = t_[:-1] & t_[1:]                          # por punto: a ras, si lo van los dos tramos que se tocan en el
    viejos = ss <= corte
    fijo = {i: float(np.interp(ss[i], *viejo)) for i in np.nonzero(viejos)[0]}
    for q in st:
        if q["s"] < corte:
            continue
        m = np.abs(ss - q["anden"]) < max(q["largo"], q["landen"]) / 2 + 14
        suelo = float(np.median(g[np.abs(ss - q["anden"]) < q["landen"] / 2]))
        for i in np.nonzero(m)[0]:
            fijo[i] = suelo + (RAS + .5 if q["name"] in SUPERFICIE else ALTO.get(q["name"], linea1.GALIBO))
    k = np.array(sorted(fijo))
    fk = np.array([fijo[i] for i in k])
    D_ = TOPE * np.abs(ss[:, None] - ss[k][None, :])
    techo, suelo = (fk + D_).min(1), (fk - D_).max(1)
    assert (techo >= suelo - 1e-6).all(), "las estaciones piden mas del 3,5 %"
    meta = np.where(en == 1, gs + RAS, gaussian_filter1d(gaussian_filter1d(g, 5, mode="nearest") + linea1.GALIBO, 3, mode="nearest"))
    minimo = np.where(en == 1, gs + .25, g + 4.2)
    # Las calles que pasan por debajo
    L = STRtree([e["l"] for e in edges])
    pide = []
    for i in L.query(eje, predicate="intersects"):
        e = edges[i]
        if e["lv"] > 0:
            continue
        x = shapely.intersection(e["l"], eje)
        for p in getattr(x, "geoms", [x]):
            if p.geom_type == "Point" and (s := eje.project(p)) > corte:
                pide.append((float(s), float(G(p.x, p.y)), e["hw"], e["name"]))
                j = int(np.searchsorted(ss, s)) - 1
                for q in (j, j + 1):
                    if en[q] == 0 or tipo[min(j, len(tipo) - 1)] == 0:
                        minimo[q] = max(minimo[q], float(G(p.x, p.y)) + 5.0 + TABLERO)
    meta = np.maximum(meta, minimo)
    y = np.clip(meta, suelo, techo)
    E_ = TOPE * np.abs(ss[:, None] - ss[None, :])
    for _ in range(80):
        y = ((y[None, :] + E_).min(1) + (y[None, :] - E_).max(1)) / 2
        y = np.clip(np.maximum(y, np.minimum(minimo, techo)), suelo, techo)
        y = np.clip(gaussian_filter1d(y, 1.0, mode="nearest"), suelo, techo)
        y[k] = fk
    hondo = []
    for s, yc, hw, n in pide:
        falta = yc + 4.7 + TABLERO - float(np.interp(s, ss, y))
        if falta > .05:
            hondo.append((s, falta * 1.45, n))       # al suavizar las calles se pierde un tercio
    return ss, y, tipo, hondo, pide


def allana(H, T, ss, y, tipo, cerca=8.0, lejos=30.0, hondo=(), patio=None):
    """El terreno, bajo la via a ras, a 0,6 m del carril; y las avenidas que pasan por debajo sin sitio, hundidas en cubeta. Solo de corte_sur en adelante."""
    eje = T["eje"]
    H = H.copy()
    nz, nx = H.shape
    ras = [shapely.ops.substring(eje, ss[j], ss[j + 1]) for j in np.nonzero(tipo)[0] if ss[j] > T["corte_sur"]]
    if ras:
        u = shapely.union_all(ras)
        b = u.buffer(lejos + 12).bounds
        i0, j0, i1, j1 = int(b[0] // HC), int(b[1] // HC), min(nx, int(b[2] // HC) + 2), min(nz, int(b[3] // HC) + 2)
        gx, gz = np.meshgrid(np.arange(i0, i1) * HC, np.arange(j0, j1) * HC)
        p = shapely.points(gx, gz)
        cer = shapely.dwithin(p, u, lejos)
        d = shapely.distance(p[cer], u)
        s = shapely.line_locate_point(eje, p[cer])
        quiere = np.interp(s, ss, y) - RAS
        h = H[j0:j1, i0:i1]
        w = smooth(cerca, lejos, d)
        # un terraplen alto no arrastra las calles de al lado: solo se llena o se vacia metro y medio; lo demas lo hacen los muros del tablero
        h[cer] = h[cer] + np.clip(quiere - h[cer], -2.6, 1.2) * (1 - w)
    if hondo:                                      # las dos calzadas de una avenida comparten la cubeta
        baja = np.zeros(H.shape)
        for s, m, _ in hondo:
            p = eje.interpolate(s)
            i, j = np.meshgrid(np.arange(nx) * HC - p.x, np.arange(nz) * HC - p.y)
            baja = np.maximum(baja, m * np.exp(-((i * i + j * j) / (2 * 46.0 ** 2)) ** 1.6))
        H -= baja
    if patio is not None:
        i, j = np.meshgrid(np.arange(nx) * HC, np.arange(nz) * HC)
        m = shapely.contains_xy(patio, i, j)
        w = smooth(0, 40, distance_transform_edt(m) * HC)
        H = H * (1 - w) + gaussian_filter(H, 9) * w
    return H


def patio(rail, G, T, ss, y):
    """Las vias del patio de Villa El Salvador y las dos vias muertas, a ras: como las de Bayovar, (puntos xyz, metros, False)."""
    por = {i.split("@")[0]: l for l, _, _, i in rail if i}
    eje, out = T["eje"], []
    for n in MUERTAS + PATIO:
        l = por.get(n)
        if l is None:
            print("    sin la via", n)
            continue
        if n in PATIO and eje.project(l.interpolate(.5, normalized=True)) < eje.project(Point(l.coords[0])):
            l = shapely.reverse(l)
        # En recta, tramos de hasta 38 m: en un sector caben 256 (WorldData)
        q_ = l.simplify(.9)
        s = np.unique(np.concatenate([np.linspace(u, v, max(1, int(np.ceil((v - u) / 38))) + 1) for u, v in zip(*(lambda k: (k[:-1], k[1:]))(np.unique([l.project(Point(c)) for c in q_.coords])))]).round(2))
        s = s[np.concatenate([[True], np.diff(s) > 9])]
        p = shapely.get_coordinates(shapely.line_interpolate_point(l, s))
        d = shapely.distance(shapely.points(p), eje)
        lib = d > 4.1 + 1.0                         # donde la plataforma de las vias principales ya la lleva, no se repite
        q = gaussian_filter1d(G(p[:, 0], p[:, 1]).astype(float), 2, mode="nearest") + .42
        junto = np.interp(shapely.line_locate_point(eje, shapely.points(p)), ss, y)
        w = smooth(5, 26, d)
        q = np.where(np.abs(junto - q) < 1.6, junto * (1 - w) + q * w, q)
        k = np.nonzero(lib)[0]
        if len(k) > 2:
            out.append((np.column_stack([p, q])[k[0]:k[-1] + 1], s[k[0]:k[-1] + 1] - s[k[0]], False))
    return out


def recinto(rail):
    """El terreno del patio de Villa El Salvador: lo que encierran sus vias, con 12 m alrededor."""
    por = {i.split("@")[0]: l for l, _, _, i in rail if i}
    return shapely.convex_hull(shapely.union_all([por[n] for n in PATIO if n in por])).buffer(12)
