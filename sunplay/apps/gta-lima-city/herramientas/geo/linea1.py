"""Linea 1 del Metro de Lima en San Juan de Lurigancho: eje del viaducto, cola de via, ramal y patio de maniobras de Bayovar, estaciones y pilares.

De donde sale cada cosa:
  VERIFICADO con OpenStreetMap (Overture Maps): el trazado de cada via, la bifurcacion al norte de Bayovar, las seis vias del patio, los andenes y los dos
      cuerpos de cada estacion, con su largo, su ancho y su sitio.
  PUBLICADO: vigas prefabricadas y cabezales de 7,5 x 1,7 x 1,5 m (Construccion y Vivienda, 2015), columna con cabezal en "martillo" (tesis UNI).
  ESTIMADO: alturas. Los datos dan el nivel (elevado o a ras), no los metros. Se usa 9,2 m de carril a pista, y la bajada al patio con menos del 4 %.

  DEL PROYECTO, desde Caja de Agua hacia el sur: los dos puentes en voladizos sucesivos. Puente Huascar, sobre la Via de Evitamiento, vanos de 75 + 124 + 75 m, y
      la cota del carril, el pie y la posicion UTM de sus cuatro pilares (plano del modulo M05 de la AATE, en Pfleiderer, UPC 2014, figura 1 y tabla 1). Puente
      Rimac, 65 + 110 + 65 m (ULMA Construction). Canto de la viga cajon: 7 m sobre los pilares y 3,2 en el centro el primero; 6 y 2,75 el segundo.
  VERIFICADO con OpenStreetMap: bajo el viaducto quedan 7 m libres en la avenida Aviacion y 12 en la estacion Miguel Grau (min_height), que tiene los andenes en el
      nivel 3; los de las demas, en el 2. Y donde arranca cada escalera (estaciones.py).

El patio NO es el final de la estacion: pasada Bayovar, las dos vias siguen por el viaducto, cruzan la avenida y se separan. Dos continuan 290 m sobre la
berma (cola de via) y una baja al patio, donde se abre en seis."""
import math

import numpy as np
import shapely
import shapely.ops
from scipy.ndimage import gaussian_filter1d
from shapely import LineString, Point, STRtree

from comun import smooth

PASO = 24.0                 # metros entre puntos del eje: casi el vano de las vigas
ANCHO, ANCHO1 = 4.6, 2.5    # media anchura del tablero de dos vias y del de una
GALIBO = 9.2                # del terreno al carril, en linea
COLA = ("w549565844", "w550454251")                                              # las dos vias que siguen al norte
RAMAL = ("w548976910", "w553559185", "w279157097")                               # la que baja al patio, y su prolongacion dentro de el
PATIO = ("w548911993", "w548911994", "w549565828", "w549565830", "w549565832")   # las otras cinco
KINDS = VIADUCTO, UNA, TERRAPLEN, CAJON = 4, 5, 6, 3                              # Deck::kind. CAJON: viga continua de canto variable, los dos puentes en voladizo
# Pilares del puente Huascar: UTM 18 Sur norte y este, cota del carril y del terreno. Es WGS84: el eje de OpenStreetMap pasa a 8 m y respeta los vanos
HUASCAR = [("O18", 8668683, 280942, 202.350, 176.938), ("O17", 8668610, 280924, 202.349, 176.848), ("O16", 8668490, 280894, 200.713, 175.527), ("O15", 8668417, 280876, 199.202, 173.788)]
NUEVAS = ("Presbítero Maestro", "El Ángel", "Miguel Grau", "Gamarra", "Arriola")     # las que trae la etapa 2, de norte a sur
LIBRE = {"Miguel Grau": 12.0}                      # metros libres bajo el tablero en cada estacion; en las demas, los de GALIBO
TABLERO = 1.7                                      # del carril a la cara de abajo de las vigas: losa de 0,32 y viga de 1,38 (src/metro.cpp)


def _coords(l, paso):
    return shapely.get_coordinates(shapely.line_interpolate_point(l, np.unique(np.append(np.arange(0, l.length, paso), l.length))))


def trazado(rail, P):
    """rail: (linea, nombre, nivel, id). Devuelve el eje de norte a sur, desde el final de la cola de via, y las vias del patio."""
    por = {i.split("@")[0]: l for l, _, _, i in rail if i}
    falta = [i for i in COLA + RAMAL + PATIO if i not in por]
    assert not falta, f"OpenStreetMap ya no trae estas vias del patio de Bayovar: {falta}"
    largas = sorted([l for l, nm, _, _ in rail if l.length > 20000 and nm == "Metro de Lima"], key=lambda l: -l.length)[:2]
    assert len(largas) == 2
    vias = []
    for l in largas:
        c = shapely.get_coordinates(l)
        if c[0, 1] > c[-1, 1]:
            c = c[::-1]                                  # de norte a sur
        cola = min((shapely.get_coordinates(por[i]) for i in COLA), key=lambda q: min(math.dist(q[0], c[0]), math.dist(q[-1], c[0])))
        if math.dist(cola[0], c[0]) < math.dist(cola[-1], c[0]):
            cola = cola[::-1]
        assert math.dist(cola[-1], c[0]) < 1.5, "la cola de via no llega a la linea"
        vias.append(LineString(np.vstack([cola, c[1:]])))
    # El eje, entre las dos vias. Al sur sigue 260 m mas alla del limite del distrito, sobre el rio
    a, b = vias
    a = shapely.intersection(a, P.buffer(260))
    a = max(getattr(a, "geoms", [a]), key=lambda l: l.length)
    c = _coords(a, 6)
    o = shapely.get_coordinates(shapely.line_interpolate_point(b, shapely.line_locate_point(b, shapely.points(c))))
    m = np.where((np.hypot(*(c - o).T) < 14)[:, None], (c + o) / 2, c)
    fin = m[[0, -1]].copy()
    m = np.column_stack([gaussian_filter1d(m[:, 0], 3, mode="nearest"), gaussian_filter1d(m[:, 1], 3, mode="nearest")])
    m[0], m[-1] = fin
    if m[0, 1] > m[-1, 1]:
        m = m[::-1]
    eje = LineString(m)

    def desde(l, p):
        c = shapely.get_coordinates(l)
        return c if math.dist(c[0], p) < math.dist(c[-1], p) else c[::-1]
    nudo = shapely.get_coordinates(por[RAMAL[0]])
    corte = eje.project(Point(nudo[0])), eje.project(Point(nudo[-1]))
    r0 = desde(por[RAMAL[0]], nudo[0] if eje.distance(Point(nudo[0])) < eje.distance(Point(nudo[-1])) else nudo[-1])
    r1 = desde(por[RAMAL[1]], r0[-1])
    r2 = desde(por[RAMAL[2]], r1[-1])
    ramal = LineString(np.vstack([r0, r1[1:], r2[1:]]))
    patio = []
    for i in PATIO:
        l = por[i]
        c = shapely.get_coordinates(l)
        patio.append(LineString(c if ramal.distance(Point(c[0])) < ramal.distance(Point(c[-1])) else c[::-1]))
    return dict(eje=eje, vias=vias, ramal=ramal, patio=patio, bajada=LineString(r0).length, nudo=float(eje.project(Point(r0[0]))), corte=corte)


def sigue(rail, M, P, atras=1310):
    """La linea de la etapa anterior, prolongada hacia el sur hasta donde sale de `P`. Lo que ya estaba no cambia: el eje sale de las mismas vias, muestreadas desde el
    mismo sitio, y solo es nuevo de Caja de Agua en adelante (corte). atras: a cuantos metros del final viejo empieza lo nuevo; en la punta, el eje se suavizo sin saber que seguia."""
    largas = sorted([l for l, nm, _, _ in rail if l.length > 20000 and nm == "Metro de Lima"], key=lambda l: -l.length)[:2]
    assert len(largas) == 2
    viejo, vias = M["eje"], []
    for l, v in zip(largas, M["vias"]):
        c = shapely.get_coordinates(l)
        if c[0, 1] > c[-1, 1]:
            c = c[::-1]
        v = min(M["vias"], key=lambda q: q.distance(Point(c[0])))
        cola = shapely.get_coordinates(v)
        k = int(np.argmin(np.hypot(*(cola - c[0]).T)))       # la cola de via ya estaba cosida a la cabeza de la linea
        vias.append(LineString(np.vstack([cola[:k + 1], c[1:]])))
    a, b = vias
    if min(vias[0].distance(Point(shapely.get_coordinates(M["vias"][0])[0])), 9) > .1:
        a, b = b, a
    fin = max(a.project(Point(q)) for g in getattr(shapely.intersection(a, P), "geoms", [shapely.intersection(a, P)]) for q in shapely.get_coordinates(g))
    a = shapely.ops.substring(a, 0, fin + 40)
    c = _coords(a, 6)
    o = shapely.get_coordinates(shapely.line_interpolate_point(b, shapely.line_locate_point(b, shapely.points(c))))
    m = np.where((np.hypot(*(c - o).T) < 14)[:, None], (c + o) / 2, c)
    fin = m[[0, -1]].copy()
    m = np.column_stack([gaussian_filter1d(m[:, 0], 3, mode="nearest"), gaussian_filter1d(m[:, 1], 3, mode="nearest")])
    m[0], m[-1] = fin
    eje = LineString(m)
    corte = viejo.length - atras                             # 1310: recien pasada la cubierta de Caja de Agua
    s = np.arange(0, corte, 24.0)
    d = np.hypot(*(shapely.get_coordinates(shapely.line_interpolate_point(eje, s)) - shapely.get_coordinates(shapely.line_interpolate_point(viejo, s))).T).max()
    assert d < .01, f"la linea vieja se ha movido {d:.3f} m"
    return {**M, "eje": eje, "vias": vias, "corte_sur": float(corte)}


def separa(edges, eje):
    """Las dos calzadas de una avenida, y las que llevan el viaducto por la berma: que quepan. El ancho medido entre fachadas no ve la berma central, y salian
    calzadas de once metros montadas una sobre otra y encima de los pilares."""
    L = np.array([e["l"] for e in edges])
    T = STRtree(L)
    n = [0, 0]
    for i, e in enumerate(edges):
        if e["k"] > 3 or e["link"]:
            continue
        l, tope = e["l"], 1e9
        s = np.arange(4, max(5, l.length - 3), 12.0)
        p = shapely.get_coordinates(shapely.line_interpolate_point(l, s))
        q = shapely.get_coordinates(shapely.line_interpolate_point(l, np.minimum(s + 1, l.length))) - shapely.get_coordinates(shapely.line_interpolate_point(l, np.maximum(s - 1, 0)))
        d = q / np.maximum(np.hypot(*q.T), 1e-6)[:, None]
        lado = []
        for a, u in zip(p, d):                             # la otra calzada, enfrente
            v = np.array([-u[1], u[0]])
            corte = LineString([a - v * 24, a + v * 24])
            for j in T.query(corte, predicate="intersects"):
                f = edges[j]
                if j == i or not (e["one"] and f["one"]) or f["k"] > 3 or f["link"]:
                    continue
                x = shapely.intersection(corte, L[j])
                for g in getattr(x, "geoms", [x]):
                    if g.geom_type != "Point":
                        continue
                    t = L[j].project(g)
                    w0, w1 = L[j].interpolate(max(0, t - 1)), L[j].interpolate(min(L[j].length, t + 1))
                    w = np.array([w1.x - w0.x, w1.y - w0.y])
                    if abs(w @ u) > .94 * np.hypot(*w) and math.dist((g.x, g.y), a) > 3.5:
                        lado.append(math.dist((g.x, g.y), a))
        if lado:
            tope = min(tope, (float(np.percentile(lado, 25)) - 1.0) / 2)
        if eje is not None and l.distance(eje) < 12 and l.length > 8:
            z = shapely.distance(shapely.points(p), eje)
            cerca = z < 12
            c = shapely.get_coordinates(shapely.line_interpolate_point(eje, shapely.line_locate_point(eje, shapely.points(p + d)))) - shapely.get_coordinates(shapely.line_interpolate_point(eje, shapely.line_locate_point(eje, shapely.points(p - d))))
            junto = np.abs((c * d).sum(1)) > .9 * np.maximum(np.hypot(*c.T), 1e-6)
            if (cerca & junto).sum() >= max(1, .5 * len(p)):
                n[1] += 1
                k = float(np.percentile(z[cerca & junto], 15))
                if k < 4.5:                                # el dato la trae casi debajo del viaducto: se aparta lo justo (menos de 2 m)
                    e["aparta"] = True
                    k = 4.5
                tope = min(tope, k - 1.55)
        if tope < e["hw"]:
            e["ancha"], e["hw"] = e["hw"], round(max(2.9, tope) * 16) / 16
            e["sw"] = round(min(3.4, max(.75, e["free"] - e["hw"] - .1)) * 8) / 8
            n[0] += 1
    return n


def aparta(edges, nodes, eje):
    """Lleva a 4,5 m del eje las calzadas que el dato pone mas cerca. Se mueven los cruces y con ellos sus calles, asi que nada se desconecta."""
    mueve = {}
    for e in edges:
        if not e.get("aparta"):
            continue
        for k in (e["a"], e["b"]):
            p = Point(nodes[k])
            z = eje.distance(p)
            if .4 < z < 4.5:
                q = eje.interpolate(eje.project(p))
                u = np.array([p.x - q.x, p.y - q.y]) / z
                mueve[k] = (q.x + u[0] * 4.5, q.y + u[1] * 4.5)
    for k, p in mueve.items():
        nodes[k] = p
    for e in edges:
        if e["a"] not in mueve and e["b"] not in mueve and not e.get("aparta"):
            continue
        c = shapely.get_coordinates(e["l"]).copy()
        if e.get("aparta"):
            for j in range(1, len(c) - 1):
                p = Point(c[j])
                z = eje.distance(p)
                if .4 < z < 4.5:
                    q = eje.interpolate(eje.project(p))
                    c[j] = q.x + (p.x - q.x) / z * 4.5, q.y + (p.y - q.y) / z * 4.5
        c[0], c[-1] = nodes[e["a"]], nodes[e["b"]]
        if len({tuple(p) for p in c.round(3).tolist()}) > 1:
            e["l"] = LineString(c)
    return len(mueve)


def rasante(T, G, st):
    """Alturas del carril. Eje: (s, y). Ramal y patio: lista de (puntos xyz, clase de tablero)."""
    eje = T["eje"]
    ss = np.append(np.arange(0, eje.length - PASO / 2, PASO), eje.length)
    c = shapely.get_coordinates(shapely.line_interpolate_point(eje, ss))
    g = G(c[:, 0], c[:, 1]).astype(float)
    # Junto a la bifurcacion el tablero va lo mas bajo que deja la avenida (7 m): de ahi sale la bajada al patio
    alto = GALIBO - 2.2 * np.exp(-((ss - T["nudo"]) / 95.0) ** 2)
    y = gaussian_filter1d(gaussian_filter1d(g, 5, mode="nearest") + alto, 3, mode="nearest")
    y = np.maximum(y, g + 6.4)
    # En las estaciones la via va a nivel, y en ningun sitio sube o baja mas del 3,5 %. Las dos cosas a la vez, por aproximaciones
    D_ = .034 * np.abs(ss[:, None] - ss[None, :])
    for _ in range(40):
        for q in st:
            m = np.abs(ss - q["s"]) < q["largo"] / 2 + 20
            y[m] = y[m].mean()
        y = ((y[None, :] + D_).min(1) + (y[None, :] - D_).max(1)) / 2
    for q in st:
        m = np.abs(ss - q["s"]) < q["largo"] / 2 + 20
        y[m] = y[m].mean()
    ry = lambda s: float(np.interp(s, ss, y))
    out = []
    r = T["ramal"]
    s = np.unique(np.append(np.arange(0, r.length, 12.0), r.length))
    p = shapely.get_coordinates(shapely.line_interpolate_point(r, s))
    suelo = gaussian_filter1d(G(p[:, 0], p[:, 1]).astype(float), 2, mode="nearest") + .55 + .5 * np.exp(-((s - T["bajada"]) / 40.0) ** 2)
    # Mientras los dos tableros se tocan van a la misma altura; al separarse, rampa constante, que acaba 40 m dentro del patio, ya sobre terraplen
    lado = shapely.distance(shapely.points(p), eje)
    sale, boca = float(s[np.argmax(lado > ANCHO + ANCHO1 + .1)]), T["bajada"] + 40
    y0, y1 = ry(float(eje.project(r.interpolate(sale)))), float(np.interp(boca, s, suelo))
    junto = np.array([ry(float(eje.project(Point(q)))) for q in p]) - .03
    yr = np.where(s <= sale, junto, np.where(s < boca, y0 + (y1 - y0) * (s - sale) / (boca - sale), suelo))
    T["pendiente"], T["sale"] = (y0 - y1) / (boca - sale), sale
    out.append((np.column_stack([p, yr]), s, True))
    for l in T["patio"]:
        s = np.unique(np.append(np.arange(0, l.length, 12.0), l.length))
        p = shapely.get_coordinates(shapely.line_interpolate_point(l, s))
        q = gaussian_filter1d(G(p[:, 0], p[:, 1]).astype(float), 2, mode="nearest") + .55
        a = r.project(Point(p[0]))                       # arranca del ramal a su misma altura
        ya = float(np.interp(a, out[0][1], out[0][0][:, 2]))
        out.append((np.column_stack([p, q + (ya - q[0]) * (1 - smooth(0, 60, s))]), s, False))
    return ss, y, out


def puentes_mayores(T, agua):
    """Los dos puentes en voladizo: sus cuatro apoyos a lo largo del eje, el canto en los apoyos centrales, en medio del vano y en los extremos, y su nombre."""
    from comun import E0, N0
    eje = T["eje"]
    h = [eje.project(Point(e - E0, N0 - n)) for _, n, e, _, _ in HUASCAR]
    assert np.abs(np.diff(h) - (75, 124, 75)).max() < 2, "los pilares del puente Huascar no caen donde dice el plano"
    # El vano de 110 m salva el cauce: se centra en el
    x = [g for a in agua for g in getattr(shapely.intersection(shapely.ops.substring(eje, T["corte_sur"], h[0]), a), "geoms", [shapely.intersection(shapely.ops.substring(eje, T["corte_sur"], h[0]), a)]) if g.length > 60]
    c = max(x, key=lambda g: g.length)
    c = eje.project(c.interpolate(.5, normalized=True))
    return [dict(nombre="Puente Rímac", s=[c - 120, c - 55, c + 55, c + 120], canto=(6.0, 2.75, 2.75)), dict(nombre="Puente Huáscar", s=[float(v) for v in h], canto=(7.0, 3.2, 2.75))]


def rasante_sur(T, G, st, viejo, mayores, edges):
    """Alturas del carril de Caja de Agua en adelante. Hasta la cubierta de Caja de Agua, las que ya habia. Fijas: las cuatro cotas del plano y, en cada estacion, lo que
    dejan libre por debajo. Entre medias, el galibo sobre el terreno, sin pasar del 3,4 %."""
    eje, corte = T["eje"], T["corte_sur"]
    ss = np.append(np.arange(0, eje.length - PASO / 2, PASO), eje.length)
    c = shapely.get_coordinates(shapely.line_interpolate_point(eje, ss))
    g = G(c[:, 0], c[:, 1]).astype(float)
    so, yo = viejo
    fijo = {}
    caja = max((q for q in st if q["s"] < corte), key=lambda q: q["s"])
    y_caja = float(np.interp(caja["s"], so, yo))
    for q in st:
        if q["s"] > corte:
            m = np.abs(ss - q["s"]) < q["largo"] / 2 + 14
            calle = float(np.median(g[np.abs(ss - q["s"]) < q["largo"] / 2]))
            for i in np.nonzero(m)[0]:
                fijo[i] = calle + (LIBRE[q["name"]] + TABLERO if q["name"] in LIBRE else GALIBO)
    a = mayores[1]["s"]
    cotas = [v[3] for v in HUASCAR]
    for i in np.nonzero((ss >= a[0] - 1) & (ss <= a[3] + 1))[0]:
        fijo[i] = float(np.interp(ss[i], a, cotas))
    viejos = ss <= caja["s"] + caja["largo"] / 2 + 14
    for i in np.nonzero(viejos)[0]:
        fijo[i] = float(np.interp(ss[i], so, yo))
    # Entre Caja de Agua y el puente Huascar la via va casi a nivel: las dos cotas difieren en un metro. Lo que baja es el terreno
    k = np.array(sorted(fijo))
    fk = np.array([fijo[i] for i in k])
    D_ = .034 * np.abs(ss[:, None] - ss[k][None, :])
    techo, suelo = (fk + D_).min(1), (fk - D_).max(1)
    assert (techo >= suelo - 1e-6).all(), "las cotas fijas piden mas del 3,4 %"
    meta = gaussian_filter1d(gaussian_filter1d(g, 5, mode="nearest") + GALIBO, 3, mode="nearest")
    # Donde cruza una calle, 5,5 m libres; en el resto, los 7 que da OpenStreetMap
    minimo = g + 7.0 + TABLERO - .6
    L = STRtree([e["l"] for e in edges])
    for i in np.nonzero(~viejos)[0]:
        p = Point(c[i])
        if len(L.query(p, predicate="dwithin", distance=9)):
            minimo[i] = max(minimo[i], g[i] + 5.5 + TABLERO)
    meta = np.maximum(meta, minimo)
    entre = (ss > caja["s"]) & (ss < a[0])
    meta[entre] = np.maximum(meta[entre], np.interp(ss[entre], [caja["s"], a[0]], [y_caja, cotas[0]]))
    y = np.clip(meta, suelo, techo)
    E_ = .034 * np.abs(ss[:, None] - ss[None, :])
    for _ in range(60):
        y = ((y[None, :] + E_).min(1) + (y[None, :] - E_).max(1)) / 2
        y = np.clip(np.maximum(y, np.minimum(minimo, techo)), suelo, techo)
        z = gaussian_filter1d(y, 1.0, mode="nearest")
        y = np.where(viejos, y, np.clip(z, suelo, techo))
        y[k] = fk
    y[viejos] = np.interp(ss[viejos], so, yo)
    return ss, y


def _marco(eje, g, paso=3):
    """Extension de una forma a lo largo del eje y a cada lado (positivo, a la izquierda yendo al sur)."""
    q = shapely.get_coordinates(shapely.segmentize(g.exterior if g.geom_type == "Polygon" else g, paso))
    s = shapely.line_locate_point(eje, shapely.points(q))
    a, b = (shapely.get_coordinates(shapely.line_interpolate_point(eje, np.clip(s + k, 0, eje.length))) for k in (-.5, .5))
    d = (b - a) / np.maximum(np.hypot(*(b - a).T), 1e-9)[:, None]
    m = (a + b) / 2
    lat = (q - m)[:, 0] * d[:, 1] - (q - m)[:, 1] * d[:, 0]
    return float(s.min()), float(s.max()), float(np.percentile(lat, 4)), float(np.percentile(lat, 96))


def estaciones(T, infra, h, G, solo=None):
    """Cada una con sus medidas: largo, centro, y de donde a donde llega la cubierta de cada anden."""
    eje, out = T["eje"], []
    cuerpos = [h["poly"][i] for i, k in enumerate(h["cls"]) if k == "train_station"]
    for p, nm in infra["subway_station"]:
        if solo and nm not in solo:
            continue
        c = [_marco(eje, g) for g in cuerpos if g.distance(p) < 120]
        a = [_marco(eje, g) for g, _ in infra["anden"] if g.distance(p) < 120]
        assert len(c) == 2 and len(a) == 2, nm
        c.sort(key=lambda q: q[2] + q[3])
        a.sort(key=lambda q: q[2] + q[3])
        if solo:                                     # en Gamarra, lo que el dato llama estacion son los accesos de las veredas: la cubierta va sobre los andenes
            c = [q if min(q[3], r[3]) - max(q[2], r[2]) > 1.0 or abs(q[2] + q[3] - r[2] - r[3]) < 7 else (r[0] - 2, r[1] + 2, r[2] - (1.7 if r[2] < 0 else 0), r[3] + (1.7 if r[2] > 0 else 0)) for q, r in zip(c, a)]
        s0, s1 = min(q[0] for q in c), max(q[1] for q in c)
        # Cubierta: por dentro nunca pasa del eje, y por fuera llega al menos a cubrir el anden
        out.append(dict(name=nm, s=(s0 + s1) / 2, largo=s1 - s0, anden=(min(q[0] for q in a) + max(q[1] for q in a)) / 2, landen=max(q[1] - q[0] for q in a),
                        der=(min(-.2, c[0][3]), min(c[0][2], -6.4)), izq=(max(.2, c[1][2]), max(c[1][3], 6.4))))
    return sorted(out, key=lambda q: q["s"])


def corredor(T, st, desde=0.0):
    """Lo que ocupa el ferrocarril: el tablero con medio metro a cada lado, las estaciones enteras y las vias a ras del patio. desde: solo de ese metro del eje en adelante."""
    eje = T["eje"]
    g = [eje.buffer(ANCHO + .6, cap_style="flat"), T["ramal"].buffer(ANCHO1 + .6, cap_style="flat")] + [l.buffer(2.4, cap_style="flat") for l in T["patio"]]
    if "plantas" in T:                                       # desde la etapa 2, con su obra de verdad (estaciones.obra): lo que pisa cada sala y cada escalera
        g = [shapely.ops.substring(eje, desde, eje.length).buffer(ANCHO + .6, cap_style="flat")] + (g[1:] if not desde else [])
        g += [p for n, p in T["plantas"] if st[n]["s"] >= desde]
        for q in st:
            if q["s"] >= desde:
                g.append(shapely.ops.substring(eje, q["s"] - q["largo"] / 2 - 2, q["s"] + q["largo"] / 2 + 2).buffer(max(q["izq"][1], -q["der"][1]) + .6, cap_style="flat"))
        return shapely.union_all(g)
    for q in st:
        g.append(shapely.ops.substring(eje, max(0, q["s"] - q["largo"] / 2 - 2), q["s"] + q["largo"] / 2 + 2).buffer(max(q["izq"][1], -q["der"][1]) + 1.2, cap_style="flat"))
        for k in (-1, 1):                                    # escaleras: del anden a la berma, por el lado izquierdo (src/metro.h: kE0, kE1), y el paso bajo las vias
            a, b = sorted((q["anden"] + k * q["landen"] / 2, q["anden"] + k * (q["landen"] / 2 + 27)))
            l = shapely.ops.substring(eje, max(0, a), b)
            g.append(l.buffer(-8.2, cap_style="flat", single_sided=True))   # negativo: z crece hacia el sur
            g.append(shapely.ops.substring(eje, *sorted((q["anden"] + k * (q["landen"] / 2 - 1), q["anden"] + k * (q["landen"] / 2 + 11.5)))).buffer(7.6, cap_style="flat"))
    return shapely.union_all(g)


def invaden(T, st, casa, desde=0.0):
    """Casas dentro del corredor. Se quita la que tiene dentro el centro o mas de la cuarta parte: es la propia estacion, el tablero o un tren vistos desde el
    satelite como un tejado, o una vivienda mal puesta. La que solo asoma, se recorta. Las de enfrente no se tocan."""
    C = corredor(T, st, desde)
    shapely.prepare(C)
    X, Z, FX, FZ, W_, D_ = (np.asarray(casa[k], float) for k in ("x", "z", "fx", "fz", "w", "d"))
    r, f, o = np.column_stack([FZ, -FX]) * (W_ / 2)[:, None], np.column_stack([FX, FZ]) * (D_ / 2)[:, None], np.column_stack([X, Z])
    p = shapely.polygons(np.stack([o + r + f, o - r + f, o - r - f, o + r - f], axis=1))
    toca = np.nonzero(shapely.intersects(C, p))[0]
    k = shapely.area(shapely.intersection(p[toca], C)) / shapely.area(p[toca])
    dentro = shapely.contains_xy(C, X[toca], Z[toca])
    fuera = np.zeros(len(X), bool)
    fuera[toca[(k > .25) | dentro]] = True
    asoma = toca[~((k > .25) | dentro)]
    for _ in range(6):                                       # se encogen por donde tocan, sin mover la fachada
        if not len(asoma):
            break
        casa["w"][asoma] *= .88
        casa["d"][asoma] *= .88
        W_, D_ = np.asarray(casa["w"], float), np.asarray(casa["d"], float)
        r, f = np.column_stack([FZ, -FX]) * (W_ / 2)[:, None], np.column_stack([FX, FZ]) * (D_ / 2)[:, None]
        q = shapely.polygons(np.stack([o + r + f, o - r + f, o - r - f, o + r - f], axis=1)[asoma])
        asoma = asoma[shapely.intersects(C, q)]
    fuera[asoma] = True
    return fuera, dict(tocaban=len(toca), quitadas=int(fuera.sum()), recortadas=len(toca) - int(fuera.sum()))


def pilares(T, ss, y, G, edges, st, mayores=(), viejos=None, bocas=None, evita=()):
    """Un pilar por vano, en el sitio libre mas cercano. Devuelve por tramo la posicion (0..1) o -1, y las distancias que quedan entre pilares. mayores: los puentes en
    voladizo, con sus cuatro apoyos y ninguno mas. viejos: los que ya estaban puestos. evita: metros del eje con una puerta o unos torniquetes. bocas: trozos del eje en los que se anda bajo las vias."""
    eje = T["eje"]
    L = np.array([e["l"] for e in edges])
    tr = STRtree(L)
    hw = np.array([e["hw"] for e in edges])

    # Bajo las vias, en las dos puntas de cada estacion, se cruza de un anden al otro: alli no puede ir un pilar (vi::kTramo1, kDesc en src/metro.h)
    paso_ = [q["anden"] + k * (q["landen"] / 2 + 5.2 / .62 + 1.2) for q in st for k in (-1, 1)] if bocas is None else []

    def libre(s, holgura):
        if any(abs(s - q) < 2.6 for q in paso_) or any(abs(s - q) < 1.5 for q in evita):
            return False
        p = eje.interpolate(s)
        return all(L[i].distance(p) > hw[i] + holgura for i in tr.query(p.buffer(14)))
    at, sitio = -np.ones(len(ss) - 1), []
    for j in range(len(ss) - 1):
        paso = ss[j + 1] - ss[j]
        if viejos is not None and j < len(viejos):
            at[j] = viejos[j]
            if at[j] >= 0:
                sitio.append(ss[j] + at[j] * paso)
            continue
        m = next((q for q in mayores if q["s"][0] - 15 < ss[j] + paso / 2 < q["s"][3] + 15), None)
        if m:
            for a in m["s"]:
                if ss[j] <= a < ss[j + 1]:
                    at[j] = min(.9, round((a - ss[j]) / paso, 1))
                    sitio.append(ss[j] + at[j] * paso)
            continue
        p = eje.interpolate(ss[j])
        if y[j] - float(G(p.x, p.y)) < 2.2:
            continue
        for f in (0, .1, .2, .3, .4, .5, .6, .7, .8, .9):    # donde cruza una calle, el pilar se corre hasta su orilla
            if libre(ss[j] + f * paso, 1.15):
                at[j] = f
                sitio.append(ss[j] + f * paso)
                break
    d = np.diff(sitio)
    # Dos muy juntos (uno corrido hasta el siguiente): sobra el segundo
    for k in np.nonzero(d < 9)[0]:
        if any(abs(sitio[k + 1] - a) < 3 for m in mayores for a in m["s"]):
            continue
        j = int(np.searchsorted(ss, sitio[k + 1], side="right") - 1)
        if 0 <= j < len(at):
            at[j] = -1
    sitio = [ss[j] + at[j] * (ss[j + 1] - ss[j]) for j in range(len(at)) if at[j] >= 0]
    return at, np.diff(sitio)
