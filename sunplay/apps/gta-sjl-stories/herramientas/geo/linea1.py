"""Linea 1 del Metro de Lima en San Juan de Lurigancho: eje del viaducto, cola de via, ramal y patio de maniobras de Bayovar, estaciones y pilares.

De donde sale cada cosa:
  VERIFICADO con OpenStreetMap (Overture Maps): el trazado de cada via, la bifurcacion al norte de Bayovar, las seis vias del patio, los andenes y los dos
      cuerpos de cada estacion, con su largo, su ancho y su sitio.
  PUBLICADO: vigas prefabricadas y cabezales de 7,5 x 1,7 x 1,5 m (Construccion y Vivienda, 2015), columna con cabezal en "martillo" (tesis UNI).
  ESTIMADO: alturas. Los datos dan el nivel (elevado o a ras), no los metros. Se usa 9,2 m de carril a pista, y la bajada al patio con menos del 4 %.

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
KINDS = VIADUCTO, UNA, TERRAPLEN = 4, 5, 6                                       # Deck::kind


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


def _marco(eje, g, paso=3):
    """Extension de una forma a lo largo del eje y a cada lado (positivo, a la izquierda yendo al sur)."""
    q = shapely.get_coordinates(shapely.segmentize(g.exterior if g.geom_type == "Polygon" else g, paso))
    s = shapely.line_locate_point(eje, shapely.points(q))
    a, b = (shapely.get_coordinates(shapely.line_interpolate_point(eje, np.clip(s + k, 0, eje.length))) for k in (-.5, .5))
    d = (b - a) / np.maximum(np.hypot(*(b - a).T), 1e-9)[:, None]
    m = (a + b) / 2
    lat = (q - m)[:, 0] * d[:, 1] - (q - m)[:, 1] * d[:, 0]
    return float(s.min()), float(s.max()), float(np.percentile(lat, 4)), float(np.percentile(lat, 96))


def estaciones(T, infra, h, G):
    """Las ocho del distrito, cada una con sus medidas: largo, centro, y de donde a donde llega la cubierta de cada anden."""
    eje, out = T["eje"], []
    cuerpos = [h["poly"][i] for i, k in enumerate(h["cls"]) if k == "train_station"]
    for p, nm in infra["subway_station"]:
        c = [_marco(eje, g) for g in cuerpos if g.distance(p) < 120]
        a = [_marco(eje, g) for g, _ in infra["anden"] if g.distance(p) < 120]
        assert len(c) == 2 and len(a) == 2, nm
        c.sort(key=lambda q: q[2] + q[3])
        s0, s1 = min(q[0] for q in c), max(q[1] for q in c)
        # Cubierta: por dentro nunca pasa del eje, y por fuera llega al menos a cubrir el anden
        out.append(dict(name=nm, s=(s0 + s1) / 2, largo=s1 - s0, anden=(min(q[0] for q in a) + max(q[1] for q in a)) / 2, landen=max(q[1] - q[0] for q in a),
                        der=(min(-.2, c[0][3]), min(c[0][2], -6.4)), izq=(max(.2, c[1][2]), max(c[1][3], 6.4))))
    return sorted(out, key=lambda q: q["s"])


def corredor(T, st):
    """Lo que ocupa el ferrocarril: el tablero con medio metro a cada lado, las estaciones enteras y las vias a ras del patio."""
    eje = T["eje"]
    g = [eje.buffer(ANCHO + .6, cap_style="flat"), T["ramal"].buffer(ANCHO1 + .6, cap_style="flat")] + [l.buffer(2.4, cap_style="flat") for l in T["patio"]]
    for q in st:
        g.append(shapely.ops.substring(eje, max(0, q["s"] - q["largo"] / 2 - 2), q["s"] + q["largo"] / 2 + 2).buffer(max(q["izq"][1], -q["der"][1]) + 1.2, cap_style="flat"))
        for k in (-1, 1):                                    # escaleras: del anden a la berma, por el lado izquierdo (src/metro.h: kE0, kE1), y el paso bajo las vias
            a, b = sorted((q["anden"] + k * q["landen"] / 2, q["anden"] + k * (q["landen"] / 2 + 27)))
            l = shapely.ops.substring(eje, max(0, a), b)
            g.append(l.buffer(-8.2, cap_style="flat", single_sided=True))   # negativo: z crece hacia el sur
            g.append(shapely.ops.substring(eje, *sorted((q["anden"] + k * (q["landen"] / 2 - 1), q["anden"] + k * (q["landen"] / 2 + 11.5)))).buffer(7.6, cap_style="flat"))
    return shapely.union_all(g)


def invaden(T, st, casa):
    """Casas dentro del corredor. Se quita la que tiene dentro el centro o mas de la cuarta parte: es la propia estacion, el tablero o un tren vistos desde el
    satelite como un tejado, o una vivienda mal puesta. La que solo asoma, se recorta. Las de enfrente no se tocan."""
    C = corredor(T, st)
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


def pilares(T, ss, y, G, edges, st):
    """Un pilar por vano, en el sitio libre mas cercano. Devuelve por tramo la posicion (0..1) o -1, y las distancias que quedan entre pilares."""
    eje = T["eje"]
    L = np.array([e["l"] for e in edges])
    tr = STRtree(L)
    hw = np.array([e["hw"] for e in edges])

    # Bajo las vias, en las dos puntas de cada estacion, se cruza de un anden al otro: alli no puede ir un pilar (vi::kTramo1, kDesc en src/metro.h)
    paso_ = [q["anden"] + k * (q["landen"] / 2 + 5.2 / .62 + 1.2) for q in st for k in (-1, 1)]

    def libre(s, holgura):
        if any(abs(s - q) < 2.6 for q in paso_):
            return False
        p = eje.interpolate(s)
        return all(L[i].distance(p) > hw[i] + holgura for i in tr.query(p.buffer(14)))
    at, sitio = -np.ones(len(ss) - 1), []
    for j in range(len(ss) - 1):
        paso = ss[j + 1] - ss[j]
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
        j = int(np.searchsorted(ss, sitio[k + 1], side="right") - 1)
        if 0 <= j < len(at):
            at[j] = -1
    sitio = [ss[j] + at[j] * (ss[j + 1] - ss[j]) for j in range(len(at)) if at[j] >= 0]
    return at, np.diff(sitio)
