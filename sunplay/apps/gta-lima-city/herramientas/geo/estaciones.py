"""Estaciones de la Linea 1: lo que trae OpenStreetMap de cada una, y su obra por dentro.

crudas()   cuerpos, andenes, escaleras y pasos de peatones alrededor de cada estacion
obra()     las piezas con las que la consola la construye y por las que se anda: losas, tramos de escalera, muros, vidrio, torniquetes... (WPieza, en world_format.h)"""
import collections
import pathlib

import numpy as np
import pyarrow.parquet as pq
import shapely

from comun import xz

TODAS = ("Bayóvar", "Santa Rosa", "San Martín", "San Carlos", "Los Postes", "Los Jardines", "Pirámide del Sol", "Caja de Agua", "Presbítero Maestro", "El Ángel", "Miguel Grau", "Gamarra", "Arriola")


def _capa(src, n, cols):
    t = pq.read_table(pathlib.Path(src) / f"{n}.parquet", columns=["geometry"] + cols)
    return shapely.transform(shapely.from_wkb(t["geometry"].to_numpy(zero_copy_only=False)), xz), {c: t[c].to_pylist() for c in cols}


def crudas(carpetas, cuales=TODAS, minimo=2):
    """{estacion: punto, cuerpos, andenes, escaleras [(linea, nombre)], pasos [(linea, clase, nombre)]}. De cada una, lo que traiga la primera carpeta que la tenga entera.
    minimo: cuantos cuerpos y andenes ha de traer; en las de superficie, las dos cubiertas son un solo cuerpo y alguna no trae mas que un anden."""
    out = {}
    nom = lambda q: ((q or {}).get("primary") or "").strip().removeprefix("Estacion ").removeprefix("Estación ")
    for src in carpetas:
        gi, ci = _capa(src, "infrastructure", ["class", "names", "source_tags"])
        sitio = {nom(n): g.centroid for g, c, n in zip(gi, ci["class"], ci["names"]) if c == "subway_station" and nom(n) in cuales}
        falta = {n: p for n, p in sitio.items() if n not in out}
        if not falta:
            continue
        gb, cb = _capa(src, "building", ["class"])
        gs, cs = _capa(src, "segment", ["class", "subtype", "names"])
        est = np.array([c == "train_station" for c in cb["class"]])
        anden = np.array([dict(t or []).get("railway") == "platform" and "Polygon" in g.geom_type for g, t in zip(gi, ci["source_tags"])])
        if minimo == 1:                            # algunos del tramo 1 vienen sin la marca del ferrocarril, o dibujados solo por su borde
            anden |= np.array([dict(t or []).get("public_transport") == "platform" and g.length > 110 for g, t in zip(gi, ci["source_tags"])])
        pie = np.array([c in ("steps", "footway", "pedestrian", "path") for c in cs["class"]])
        for n, p in falta.items():
            cerca = lambda g, m, d: [i for i in np.nonzero(m)[0] if g[i].distance(p) < d]
            a = [gi[i] for i in cerca(gi, anden, 120)]
            c = [gb[i] for i in cerca(gb, est, 120)]
            if len(a) < minimo or len(c) < minimo:
                continue
            k = cerca(gs, pie, 130)
            out[n] = dict(punto=p, cuerpos=c, andenes=a, escaleras=[(gs[i], nom(cs["names"][i])) for i in k if cs["class"][i] == "steps"], pasos=[(gs[i], cs["class"][i], nom(cs["names"][i])) for i in k if cs["class"][i] != "steps"])
    assert set(out) == set(cuales), set(cuales) - set(out)
    return out


# ---- La obra -------------------------------------------------------------------------------------------------------------------------------
# Piezas: cajas en los ejes de la estacion (x hacia el norte por la via desde el centro de la cubierta; z hacia la izquierda yendo al sur; y desde el carril).
# En un tramo de escalera, y0 es la altura en x0 (o en z0, si `dato` lleva EJE_Z) e y1 la del otro extremo. El mismo orden que vi::Pieza (src/metro.h)
PISO, ESCALERA, MECANICA, MURO, ANTEPECHO, VIDRIO, REJA, TORNO, BOLETERIA, ASCENSOR, BORDE, LOSA, ENTRADA, COLUMNA, PORTICO, MAQUINA, PANEL = range(1, 18)
EJE_Z = 1
BORDE_ANDEN, ALTO_ANDEN = 3.52, 1.05               # del eje al canto del anden; del carril a su piso
PEND = .60                                         # pendiente de escaleras: 31 grados
ACERA = .16


class Estacion:
    """Los ejes de una estacion y lo que hay alrededor."""

    def __init__(self, n, q, T, ss, yy, G, edges, arbol, pilares):
        eje = T["eje"]
        self.n, self.q, self.G, self.s = n, q, G, q["s"]
        o = eje.interpolate(self.s).coords[0]
        a, b = (np.array(eje.interpolate(self.s + k).coords[0]) for k in (-30, 30))
        d = (a - b) / np.hypot(*(a - b))
        self.o, self.d = np.array(o), d
        self.y = float(np.interp(self.s, ss, yy))
        self.R = ALTO_ANDEN
        self.A, self.H = -(q["anden"] - q["s"]), q["landen"] / 2
        tope = q.get("tope", 7.2)                  # en las de superficie el anden puede ser mas ancho: no cuelga de nada
        self.zp = {1: min(q["izq"][1], tope) - .3, -1: min(-q["der"][1], tope) - .3}
        self.techo = {1: q["izq"][1], -1: -q["der"][1]}
        self.p = []
        self.pil = [-(s - self.s) for s in pilares if abs(s - self.s) < 95]
        # Calzadas alrededor, en estos ejes
        self.calles = []
        for i in arbol.query(shapely.Point(o).buffer(135)):
            e = edges[i]
            if e["k"] <= 5:
                c = self.local(shapely.get_coordinates(e["l"]))
                self.calles.append((shapely.LineString(c), e["hw"]))
        self.zona = shapely.union_all([l.buffer(h, cap_style="flat") for l, h in self.calles]) if self.calles else shapely.Polygon()

    def local(self, c):
        d = np.asarray(c, float)[:, :2] - self.o
        return np.column_stack([d[:, 0] * self.d[0] + d[:, 1] * self.d[1], -d[:, 0] * self.d[1] + d[:, 1] * self.d[0]])

    def mundo(self, x, z):
        return self.o[0] + x * self.d[0] - z * self.d[1], self.o[1] + x * self.d[1] + z * self.d[0]

    def suelo(self, x, z):                         # de la explanada, desde el carril
        return float(self.G(*self.mundo(x, z))) + ACERA - self.y

    def libre(self, x0, x1, w, tope=16.0):         # metros sin calzada hacia ese lado, entre dos puntos de la via
        r = shapely.box(min(x0, x1), 0 if w > 0 else -tope, max(x0, x1), tope if w > 0 else 0)
        g = shapely.intersection(r, self.zona)
        if g.is_empty:
            return tope
        b = g.bounds
        return max(0.0, b[1] if w > 0 else -b[3])

    def pon(self, t, x0, x1, z0, z1, y0, y1=None, dato=0):
        if x0 > x1:
            x0, x1 = x1, x0
            if t in (ESCALERA, MECANICA) and not dato & EJE_Z:
                y0, y1 = y1, y0
        if z0 > z1:
            z0, z1 = z1, z0
            if t in (ESCALERA, MECANICA) and dato & EJE_Z:
                y0, y1 = y1, y0
        self.p.append((self.n, t, dato, x0, x1, z0, z1, y0, y0 if y1 is None else y1))

    def largo(self, t, x0, x1, z0, z1, alto, hondo=.4, paso=10.0, dato=0):
        """Un muro o una reja apoyados en el terreno, a trozos: la explanada puede ir en cuesta."""
        n = max(1, int(np.ceil(max(abs(x1 - x0), abs(z1 - z0)) / paso)))
        for k in range(n):
            a, b, c, e = x0 + (x1 - x0) * k / n, x0 + (x1 - x0) * (k + 1) / n, z0 + (z1 - z0) * k / n, z0 + (z1 - z0) * (k + 1) / n
            if abs(x1 - x0) >= abs(z1 - z0):
                c, e = z0, z1
            else:
                a, b = x0, x1
            s = [self.suelo(u, v) for u in (a, b) for v in (c, e)]
            self.pon(t, a, b, c, e, min(s) - hondo, max(s) + alto, dato)


def _tops(E, c):
    """Las escaleras que trae el dato pegadas a los andenes: (lado, x de arriba, hacia donde baja, si sale por la punta del anden, si da la vuelta)."""
    out = []
    for g, nm in c["escaleras"]:
        r = E.local(shapely.get_coordinates(g))
        if np.abs(r[:, 0]).max() > 92 or np.abs(r[:, 1]).max() > 12 or len(set(np.sign(r[:, 1]))) > 1:
            continue
        w = int(np.sign(r[0, 1]))
        if abs(r[0, 1]) > abs(r[-1, 1]):
            r = r[::-1]
        ancho = r[:, 0].max() - r[:, 0].min()
        vuelta = ancho > 6 and abs(r[0, 0] - r[-1, 0]) < .35 * ancho
        lejos = r[np.argmax(np.abs(r[:, 0] - r[0, 0])), 0]
        d = 1 if lejos > r[0, 0] else -1
        punta = abs(abs(r[0, 0] - E.A) - E.H) < 6 and d == np.sign(r[0, 0] - E.A) and ancho > 6
        out.append((w, float(r[0, 0]), d, bool(punta), bool(vuelta)))
    return out


def _baja(E, w, x, d, z0, z1, ya, yb, mecanica=True):
    """Un tramo recto de `ya` a `yb` desde x hacia d, entre z0 y z1 metros del eje por el lado w. Con sitio, media anchura es mecanica. Devuelve donde acaba."""
    L = (ya - yb) / PEND
    if mecanica and z1 - z0 > 2.35:
        m = z1 - 1.05
        E.pon(ESCALERA, x, x + d * L, w * z0, w * (m - .04), ya, yb)
        E.pon(MECANICA, x, x + d * L, w * (m + .04), w * z1, ya, yb)
    else:
        E.pon(ESCALERA, x, x + d * L, w * z0, w * z1, ya, yb)
    return x + d * L


def _pie(E, x, d, z, ya):                          # donde toca el suelo una escalera que baja desde x a la altura ya
    L = 12.0
    for _ in range(8):
        L = (ya - E.suelo(x + d * L, z)) / PEND
    return x + d * L, E.suelo(x + d * L, z)


def _andenes(E, huecos, salidas, bordes=True):
    """Los dos andenes: la losa, que se estrecha donde baja una escalera; su cerramiento, abierto en cada rellano; y el canto a la via.

    huecos: {lado: [(x0, x1, z interior)]} lo que ocupa cada escalera; salidas: {lado: [(x0, x1, z exterior)]} los rellanos por los que se sale a ellas."""
    a, b, R = E.A - E.H, E.A + E.H, E.R
    for w in (1, -1):
        zp = E.zp[w]
        corte = sorted({a, b} | {min(max(v, a), b) for l in (huecos, salidas) for q in l[w] for v in q[:2]})
        for x0, x1 in zip(corte, corte[1:]):
            if x1 - x0 < .05:
                continue
            m = (x0 + x1) / 2
            z = min([zp] + [q[2] for q in huecos[w] if q[0] <= m <= q[1]])
            boca = next((q for q in salidas[w] if q[0] <= m <= q[1]), None)
            E.pon(PISO, x0, x1, w * BORDE_ANDEN, w * z, R)
            if boca:
                continue
            n = max(1, int(np.ceil((x1 - x0) / 24)))
            for k in range(n):
                E.pon(ANTEPECHO, x0 + (x1 - x0) * k / n, x0 + (x1 - x0) * (k + 1) / n, w * (z - .12), w * z, R - .75, R + 1.05)
        if bordes:
            E.pon(BORDE, a, b, w * (BORDE_ANDEN - .25), w * BORDE_ANDEN, R - .5, R + 2)


def _puntas(E, abiertas):
    """Las cuatro puntas de los dos andenes, cerradas salvo donde arranca una escalera. abiertas: {(lado, punta): (z0, z1)}"""
    R = E.R
    for w in (1, -1):
        for k in (1, -1):
            x = E.A + k * E.H
            z = abiertas.get((w, k))
            for z0, z1 in ([(BORDE_ANDEN, z[0]), (z[1], E.zp[w])] if z else [(BORDE_ANDEN, E.zp[w])]):
                if z1 - z0 > .1:
                    E.pon(ANTEPECHO, x - (.12 if k > 0 else 0), x + (0 if k > 0 else .12), w * z0, w * z1, R - .75, R + 1.05)


def _salida_punta(E, w, x, d, vuelta, abiertas):
    """La escalera de salida que arranca en la punta del anden."""
    k = 1 if x > E.A else -1
    x = E.A + k * E.H
    z0, z1, ya = 4.15, 5.65, E.R
    f, yb = _pie(E, x, d, w * 5, ya)
    if not vuelta and E.libre(x + d * 9.5, f + d * 1.5, w) < z1 + .3:
        vuelta = True
    if vuelta:
        if E.libre(x - d * 2, x + d * 11, w) < 7.5:
            return False
        ym = ya - 5.0
        m = _baja(E, w, x, d, z0, z1, ya, ym, False)
        E.pon(PISO, m, m + d * 1.6, w * z0, w * (z1 + 1.6), ym)
        E.pon(ANTEPECHO, m + d * 1.48, m + d * 1.6, w * z0, w * (z1 + 1.6), ym - .3, ym + 1.05)
        E.pon(ANTEPECHO, m, m + d * 1.6, w * (z0 - .1), w * z0, ym - .3, ym + 1.05), E.pon(ANTEPECHO, m, m + d * 1.6, w * (z1 + 1.5), w * (z1 + 1.6), ym - .3, ym + 1.05)
        f, yb = _pie(E, m, -d, w * 6.5, ym)
        _baja(E, w, m, -d, z1 + .1, z1 + 1.6, ym, yb, False)
        E.pon(COLUMNA, m + d * .6, m + d * 1.0, w * (z0 + 1.3), w * (z0 + 1.7), E.suelo(m + d * .8, w * 5.5) - .6, ym - .3)
    else:
        _baja(E, w, x, d, z0, z1, ya, yb, False)
        n = x + d * (f - x) * d * .45
        E.pon(COLUMNA, n - .2, n + .2, w * 4.7, w * 5.1, E.suelo(n, w * 5) - .6, ya - abs(n - x) * PEND - .35)
    abiertas[w, k] = (z0, z1)
    return True


def _salidas_calle(E, c):
    """Por donde se cruza de la estacion a la vereda: donde un paso de peatones deja la berma. {(x, lado)}"""
    out = set()
    for g, k, nm in c["pasos"]:
        r = E.local(shapely.get_coordinates(g))
        for a, b in zip(r, r[1:]):
            for lim in (-9.0, 9.0):
                if (a[1] - lim) * (b[1] - lim) < 0:
                    x = a[0] + (b[0] - a[0]) * (lim - a[1]) / (b[1] - a[1])
                    if abs(x) < 72:
                        out.add((round(float(x), 1), 1 if lim > 0 else -1))
    return sorted(out)


def _dos_niveles(E, c, tops=None, sala=None, mecanica=True):
    """Calle y andenes: la sala esta a pie de calle, bajo las vias, entre las dos calzadas. Asi son todas las del tramo 2 menos Miguel Grau. tops, sala y mecanica: los de
    estaciones_sur.py, para las que se entra de frente."""
    R, tops = E.R, _tops(E, c) if tops is None else tops
    huecos, rell, abiertas = {1: [], -1: []}, {1: [], -1: []}, {}
    dentro, hechas, nota = [], {1: 0, -1: 0}, []
    cruz = []                                      # calles que pasan por debajo, de lado a lado
    for l, h in E.calles:
        x = shapely.intersection(l, shapely.LineString([(-95, 0), (95, 0)]))
        for p in getattr(x, "geoms", [x]):
            if p.geom_type == "Point":
                cruz.append((p.x - h - 1.2, p.x + h + 1.2))
    parte = lambda a, b: any(min(a, b) < v and max(a, b) > u for u, v in cruz)
    for w, x, d, punta, vuelta in sorted(tops, key=lambda t: abs(t[1] - E.A)):
        if punta:
            if (w, 1 if x > E.A else -1) not in abiertas and not _salida_punta(E, w, x, d, vuelta, abiertas):
                nota.append("sin sitio en la calle para una salida de punta")
            continue
        x = float(np.clip(x, E.A - E.H + 2.2, E.A + E.H - 2.2))
        f, yb = _pie(E, x, d, w * 6, R)
        if parte(x + d * 9, f + d * 2.5) or not E.A - E.H - 24 < f < E.A + E.H + 24:
            d = -d                                 # el dato dibuja solo el arranque: si abajo hay una calle, baja hacia el otro lado
            f, yb = _pie(E, x, d, w * 6, R)
            if parte(x + d * 9, f + d * 2.5):
                nota.append("una escalera sin sitio abajo")
                continue
        if any(min(x - d * 1.9, f) < v + .5 and max(x - d * 1.9, f) > u - .5 for u, v, _ in huecos[w]):
            continue
        ancho = E.libre(x + d * 8.5, f + d * 2.5, w) - .2
        z0 = E.zp[w] + .05
        if ancho - z0 < 1.3:
            z0 = max(5.0, ancho - 2.6)
        z1 = min(ancho, z0 + 2.55)
        if z1 - z0 < 1.2:
            dentro.append((w, x, d, None))
            continue
        f = _baja(E, w, x, d, z0, z1, R, yb, mecanica)
        huecos[w].append((min(x, f), max(x, f), z0 - .05))
        rell[w].append((min(x, x - d * 1.7), max(x, x - d * 1.7), z1))
        a, b = sorted((x, x - d * 1.7))
        zi = min(E.zp[w], z0 - .05) if z0 < E.zp[w] else E.zp[w]
        E.pon(PISO, a, b, w * zi, w * z1, R)
        E.pon(ANTEPECHO, a, b, w * (z1 - .12), w * z1, R - .4, R + 1.05)
        E.pon(ANTEPECHO, x - d * 1.7, x - d * 1.58, w * zi, w * z1, R - .4, R + 1.05)
        # Apoyos del tramo y del rellano
        for t in (.02, .5):
            m = x + (f - x) * t
            E.pon(COLUMNA, m - .16, m + .16, w * (z1 - .42), w * (z1 - .1), E.suelo(m, w * z1) - .6, R - abs(m - x) * PEND - .35)
        # Ascensor, a la espalda del rellano de la primera escalera de cada lado
        xa = x - d * 1.85
        if not hechas[w] and z1 - zi > 1.5 and abs(xa - d * 2 - E.A) < E.H and E.libre(xa, xa - d * 2, w) > zi + 2.1 and not any(min(xa, xa - d * 2) < v and max(xa, xa - d * 2) > u for u, v, _ in huecos[w][:-1]):
            E.pon(ASCENSOR, xa, xa - d * 1.9, w * (zi + .02), w * (zi + 1.9), E.suelo(xa - d, w * (zi + 1)) - .2, R + 2.9)
        hechas[w] += 1
        dentro.append((w, x, d, f))
    # Un lado sin sitio en la calle: baja a un descanso, cruza bajo las vias y termina por el otro
    for w, x, d, f in [q for q in dentro if q[3] is None]:
        if hechas[w]:
            continue
        ym = R - 5.2
        m = x + d * 5.2 / PEND
        _baja(E, w, x, d, 4.5, min(6.9, E.techo[w]), R, ym, False)
        huecos[w].append((min(x, m), max(x, m), 4.45))
        zo = min(6.9, E.techo[w])
        rell[w].append((min(x, x - d * .05), max(x, x - d * .05), zo))
        o = -w                                     # por el otro lado, tambien por el descanso
        E.pon(PISO, m, m + d * 2.4, w * zo, o * 9.3, ym)
        for a_, b_ in ((m, m + d * .1), (m + d * 2.3, m + d * 2.4)):
            E.pon(ANTEPECHO, a_, b_, w * 4.45, o * 6.9, ym - .3, ym + 1.05)
        E.pon(ANTEPECHO, m, m + d * 2.4, w * (zo - .1), w * zo, ym - .3, ym + 1.05), E.pon(ANTEPECHO, m, m + d * 2.4, o * 9.2, o * 9.3, ym - .3, ym + 1.05)
        E.pon(ANTEPECHO, m + d * 2.3, m + d * 2.4, w * zo, w * 4.45, ym - .3, ym + 1.05)
        f2, yb = _pie(E, m + (0 if d < 0 else 0), -d, o * 8, ym)
        f2 = _baja(E, o, m, -d, 7.0, 9.2, ym, yb, False)
        E.p = [p for p in E.p if p[1] != ASCENSOR or not (p[3] < max(m, f2) + .4 and p[4] > min(m, f2) - .4 and p[5] * o < 9.4 and max(p[5] * o, p[6] * o) > 6.8)]   # el sitio es del tramo
        E.pon(COLUMNA, m + d * 1.0, m + d * 1.4, o * 8.9, o * 9.2, E.suelo(m, o * 9) - .6, ym - .3), E.pon(COLUMNA, m + d * 1.0, m + d * 1.4, o * 2.6, o * 2.2, E.suelo(m, o * 2) - .6, ym - .3)
        hechas[w] += 1
        dentro.append((o, m, -d, f2))
    _andenes(E, huecos, rell), _puntas(E, abiertas)
    pies = [(w, x, d, f) for w, x, d, f in dentro if f is not None]
    assert hechas[1] and hechas[-1], (E.q["name"], hechas, tops)
    return (sala or _sala)(E, c, pies, cruz, nota)


AL_SUR = ("El Ángel", "Arriola")                   # "el ingreso es unico en el lado sur de la estacion y se encuentra a nivel de calle" (Wikipedia, una ficha por estacion)


def _sala(E, c, pies, cruz, nota):
    """La sala a pie de calle: entrada por donde se cruza la avenida, boleteria, torniquetes, y detras las escaleras."""
    vanos = [-95.0] + sorted(v for q in cruz for v in q) + [95.0]
    centro = float(np.median([f for *_, f in pies]))
    a = max([v for u, v in cruz if (u + v) / 2 < centro] + [-95.0])
    b = min([u for u, v in cruz if (u + v) / 2 > centro] + [95.0])
    lo, hi = min(min(f + d * 3.0, f - d * 1.2) for _, x, d, f in pies), max(max(f + d * 3.0, f - d * 1.2) for _, x, d, f in pies)
    # A que altura pasa una escalera por encima de un punto: por debajo de una alta se entra
    def tapa(x, w):
        for w_, x_, d, f in pies:
            if w_ == w and min(x_, f) - .5 < x < max(x_, f) + .5 and abs(x - f) * PEND < 2.9:
                return True
        return False
    bocas = [(x, w) for x, w in _salidas_calle(E, c) if a + 4.5 < x < b - 4.5 and not tapa(x - 2, w) and not tapa(x + 2, w)]
    if E.q["name"] in AL_SUR:                      # una sola puerta, y al sur: el cruce del dato que haya alli, o la punta sur de la sala
        sur = [q for q in bocas if q[0] < -4]
        bocas = sorted(sur, key=lambda q: abs(q[0] - centro))[:1]
        for x in ([] if bocas else [x for x in np.arange(min(-6.0, centro), a + 4.5, -2.0)]):
            w = 1 if E.libre(x - 3, x + 3, 1) >= E.libre(x - 3, x + 3, -1) else -1
            w = next((v for v in (w, -w) if not tapa(x - 2, v) and not tapa(x + 2, v)), 0)
            if w:
                bocas = [(float(x), w)]
                nota.append("entrada al sur: publicado; el punto, estimado")
                break
    if not bocas:                                  # el dato no dice por donde: junto a la sala, por el lado con mas sitio
        for x in (lo - 5, hi + 5, lo + 6, hi - 6):
            w = 1 if E.libre(x - 3, x + 3, 1) > E.libre(x - 3, x + 3, -1) else -1
            if a + 4.5 < x < b - 4.5 and not tapa(x - 2, w) and not tapa(x + 2, w):
                bocas = [(x, w)]
                nota.append("entrada estimada")
                break
    assert bocas, E.q["name"]
    bocas.sort(key=lambda q: abs(q[0] - centro))
    x0 = bocas[0][0]
    bocas = [q for q in bocas if abs(q[0] - x0) < 3.5][:2]
    x0 = float(np.mean([q[0] for q in bocas]))
    lo, hi = max(a + .6, min(lo, x0 - 4.5)), min(b - .6, max(hi, x0 + 4.5))
    zh = {w: min(E.libre(lo, hi, w) - .15, max([E.zp[w] + .4] + [abs(p[5] if w > 0 else p[6]) * 0 + max(abs(p[5]), abs(p[6])) + .15 for p in E.p if p[1] in (ESCALERA, MECANICA) and np.sign(p[5] + p[6]) == w and p[3] < hi and p[4] > lo])) for w in (1, -1)}
    zh = {w: max(1.8, v) for w, v in zh.items()}
    # Muros largos: panos macizos y de reja, para que se vea que hay dentro; abiertos en la entrada
    for w in (1, -1):
        mia = [x0] if any(v == w for _, v in bocas) else []
        x = lo
        k = 0
        while x < hi - .05:
            n = min(hi, x + 6.0)
            for q in mia:
                if x < q - 2.6 < n:
                    n = q - 2.6
                if abs(x - (q - 2.6)) < .02:
                    n = q + 2.6
            if not any(abs((x + n) / 2 - q) < 2.55 for q in mia):
                E.largo(MURO if k % 2 == 0 else REJA, x, n, w * (zh[w] - .16), w * zh[w], 2.7)
            k += 1
            x = n
    for x, s in ((lo, 1), (hi, -1)):               # testeros: abiertos por donde los cruza una escalera
        corta = [(p[5] - .06, p[6] + .06) for p in E.p if p[1] in (ESCALERA, MECANICA) and p[3] - .3 < x + s * .08 < p[4] + .3 and p[7] + (p[8] - p[7]) * np.clip((x - p[3]) / (p[4] - p[3]), 0, 1) < E.suelo(x, (p[5] + p[6]) / 2) + 3.1]
        z = -zh[-1]
        for u, v in sorted(corta) + [(zh[1], zh[1])]:
            if u - z > .3:
                E.largo(MURO, x, x + s * .16, z, min(u, zh[1]), 2.7)
            z = max(z, v)
    # Entrada: portico con su marquesina y el punto en el que se pide el tren
    for w in {v for _, v in bocas}:
        y = E.suelo(x0, w * zh[w])
        E.pon(PORTICO, x0 - 3.1, x0 + 3.1, w * (zh[w] - .5), w * (zh[w] + min(1.6, max(.3, E.libre(x0 - 3, x0 + 3, w) - zh[w] - .2))), y, y + 3.6)
        E.pon(ENTRADA, x0, x0, w * (zh[w] + .9), w * (zh[w] + .9), y)
    # Ni un pie de escalera en medio de la puerta ni del paso a los torniquetes
    E.p = [p for p in E.p if p[1] != COLUMNA or not (x0 - 2.9 < (p[3] + p[4]) / 2 < x0 + 2.9 and np.sign(p[5] + p[6]) in {v for _, v in bocas})]
    # Torniquetes: una fila a cada lado de la entrada por el que queden escaleras
    evita = []
    for s in (1, -1):
        if not any((f - x0) * s > 2 for *_, f in pies):
            continue
        t = x0 + s * 4.4
        cerca = [p for p in E.pil if abs(p - t) < 1.9]
        if cerca:
            t = cerca[0] + (-1.95 if abs(cerca[0] - 1.95 - x0) > 3.0 and (cerca[0] - 1.95 - x0) * s > 0 else s * 1.95)
        pie_ = [f for *_, f in pies if (f - x0) * s > 2]
        t = min(t, min(pie_) - 1.2) if s > 0 else max(t, max(pie_) + 1.2)
        evita.append(t)
        z = -zh[-1] + .55
        while z < zh[1] - .4:
            y = E.suelo(t, z)
            E.pon(TORNO, t - .6, t + .6, z - .13, z + .13, y - .1, y + 1.02, s & 1)
            z += 1.12
    # Boleteria y maquinas, enfrente de la entrada
    w = -bocas[0][1] if len({v for _, v in bocas}) == 1 else 0
    if w:
        y = E.suelo(x0, w * (zh[w] - 1))
        if zh[w] > 4.4:
            E.pon(BOLETERIA, x0 - 1.9, x0 + 1.9, w * (zh[w] - 2.2), w * (zh[w] - .18), y - .3, y + 2.6)
    for k in (-1, 1):
        x, v = x0 + k * 3.3, bocas[0][1]
        y = E.suelo(x, v * (zh[v] - .7))
        E.pon(MAQUINA, x - .4, x + .4, v * (zh[v] - .8), v * (zh[v] - .2), y - .1, y + 1.85)
    return [E.s - t for t in evita] + [E.s - lo, E.s - hi], dict(sala=(round(lo), round(hi)), entrada=(round(x0, 1), [v for _, v in bocas]), escaleras=len(pies), nota=nota)


def _tres_niveles(E, c):
    """Miguel Grau: 1, la calle, con boleteria y torniquetes; 2, un entrepiso de paso bajo las vias, del que sale la pasarela de 2019 sobre la avenida; 3, los andenes."""
    R = E.R
    L = lambda g: E.local(shapely.get_coordinates(g))
    niv = [(nm, L(g)) for g, nm in c["escaleras"] if nm.startswith("Nivel")]
    sube = [r for nm, r in niv if nm == "Nivel 2-3"]
    calle = [r for nm, r in niv if nm == "Nivel 1-2"]
    assert len(sube) == 2 and len(calle) == 4, (len(sube), len(calle))
    huecos, rell = {1: [], -1: []}, {1: [], -1: []}
    ys = np.median([E.suelo(x, 0) for x in range(-50, 40, 10)])
    ym = float(ys) + 6.3                           # piso 2: seis metros sobre la calle y otros ocho hasta el anden
    nota, zm = [], {1: 8.3, -1: 7.4}
    xs = [v for r in sube + calle for v in r[:, 0]]
    m0, m1 = min(xs) - 3.5, max(xs) + 1.0
    # Del 2 al 3, por fuera de cada anden
    for r in sube:
        w = int(np.sign(r[:, 1].mean()))
        arriba = r[0] if abs(r[0, 0] - E.A) > abs(r[-1, 0] - E.A) else r[-1]
        x = float(r[np.argmax(np.abs(r[:, 0] - r[0, 0])), 0])
        d = 1 if r[0, 0] > x else -1               # el dato la dibuja desde el piso 2
        L_ = (R - ym) / PEND
        x = float(r[0, 0]) - d * L_ if abs(r[0, 0] - x) < L_ else x
        z0, z1 = E.zp[w] + .05, E.zp[w] + 1.7
        if z1 > zm[w] - .1:
            z1 = zm[w] - .1
            z0 = z1 - 1.6
        f = _baja(E, w, x, d, z0, z1, R, ym, False)
        huecos[w].append((min(x, f), max(x, f), z0 - .05)), rell[w].append((min(x, x - d * 1.7), max(x, x - d * 1.7), z1))
        a, b = sorted((x, x - d * 1.7))
        zi = min(E.zp[w], z0 - .05)
        E.pon(PISO, a, b, w * zi, w * z1, R), E.pon(ANTEPECHO, a, b, w * (z1 - .12), w * z1, R - .4, R + 1.05), E.pon(ANTEPECHO, x - d * 1.7, x - d * 1.58, w * zi, w * z1, R - .4, R + 1.05)
        # La mecanica y el ascensor, a continuacion: del mismo piso 2 al anden
        xa = x - d * 1.85
        E.pon(ASCENSOR, xa, xa - d * 1.9, w * (zi + .02), w * min(zi + 1.9, zm[w] - .1), ym - .2, R + 2.9)
        x2 = x - d * 6.0
        f2 = x2 - d * L_
        E.pon(MECANICA, x2, f2, w * z0, w * (z0 + 1.1), R, ym)
        huecos[w].append((min(x2, f2), max(x2, f2), z0 - .05)), rell[w].append((min(x2, x2 + d * 1.5), max(x2, x2 + d * 1.5), z0 + 1.1))
        a, b = sorted((x2, x2 + d * 1.5))
        E.pon(PISO, a, b, w * zi, w * (z0 + 1.1), R), E.pon(ANTEPECHO, a, b, w * (z0 + 1.0), w * (z0 + 1.1), R - .4, R + 1.05), E.pon(ANTEPECHO, x2 + d * 1.4, x2 + d * 1.5, w * zi, w * (z0 + 1.1), R - .4, R + 1.05)
        m0, m1 = min(m0, f2 - 2.5, f - 2.5), max(m1, f2 + 2.5, f + 2.5)
    # De la calle al 2: cuatro tramos, por los costados del entrepiso
    bocas2, pies = {1: [], -1: []}, []
    for r in calle:
        w = int(np.sign(r[:, 1].mean()))
        alto = r[0] if abs(r[0, 1]) < abs(r[-1, 1]) else r[-1]
        x = float(alto[0])
        d = 1 if x > E.A + 0 else -1               # hacia la punta de la estacion, que es por donde se entra
        d = -d if E.libre(x + d * 6, x + d * 14, w) < 7.0 else d
        z0 = zm[w] + .05
        ancho = min(E.libre(x + d * 4, x + d * 13, w) - .2, z0 + 2.0)
        if ancho - z0 < 1.3:
            z0, ancho = ancho - 1.7, ancho
        f, yb = _pie(E, x, d, w * 8, ym)
        bocas2[w].append((min(x, x - d * 1.6), max(x, x - d * 1.6), min(x, f), max(x, f), z0))
        _baja(E, w, x, d, z0, ancho, ym, yb, False)
        a, b = sorted((x, x - d * 1.6))
        E.pon(PISO, a, b, w * min(zm[w], z0 - .05), w * ancho, ym), E.pon(ANTEPECHO, a, b, w * (ancho - .12), w * ancho, ym - .3, ym + 1.05), E.pon(ANTEPECHO, x - d * 1.6, x - d * 1.48, w * min(zm[w], z0), w * ancho, ym - .3, ym + 1.05)
        pies.append((w, x, d, f))
    # Entrepiso: losa, barandas abiertas donde llegan las escaleras
    for w in (1, -1):
        corte = sorted({m0, m1} | {min(max(v, m0), m1) for q in bocas2[w] for v in q[:4]})
        for a, b in zip(corte, corte[1:]):
            if b - a < .05:
                continue
            m = (a + b) / 2
            hueco = next((q for q in bocas2[w] if q[2] <= m <= q[3]), None)
            z = min(zm[w], hueco[4] - .05) if hueco else zm[w]
            E.pon(PISO, a, b, 0, w * z, ym)
            if not any(q[0] <= m <= q[1] for q in bocas2[w]):
                E.pon(ANTEPECHO, a, b, w * (z - .12), w * z, ym - .35, ym + 1.05)
    # Pasarela de 2019: del extremo sur del entrepiso, sobre la calzada, a la vereda de enfrente, con escalera a los dos lados
    fuera = [L(g) for g, nm in c["escaleras"] if not nm and np.abs(E.local(shapely.get_coordinates(g))[:, 1]).max() > 12 and np.abs(E.local(shapely.get_coordinates(g))[:, 0]).max() < 92]
    pas = None
    if fuera:
        pas = float(np.median([r[np.argmin(np.abs(r[:, 1])), 0] for r in fuera]))
        w = int(np.sign(fuera[0][0, 1]))
        zf = float(np.median([abs(r[:, 1]).max() for r in fuera]))
        k = m0 if abs(pas - m0) < abs(pas - m1) else m1
        s = 1 if pas > k else -1
        E.pon(PISO, k, pas + s * 1.4, -1.5, 1.5, ym)
        E.pon(ANTEPECHO, k, pas - s * 1.4, -w * 1.5, -w * 1.4, ym - .35, ym + 1.05), E.pon(ANTEPECHO, pas - s * 1.4, pas + s * 1.4, -w * 1.5, -w * 1.4, ym - .35, ym + 1.05), E.pon(ANTEPECHO, k, pas - s * 1.4, w * 1.4, w * 1.5, ym - .35, ym + 1.05), E.pon(ANTEPECHO, pas + s * 1.3, pas + s * 1.4, -1.5, 1.5, ym - .35, ym + 1.05)
        E.pon(PISO, pas - 1.4, pas + 1.4, w * 1.5, w * (zf + 1.2), ym)
        for q in (-1, 1):
            E.pon(ANTEPECHO, pas + q * 1.3, pas + q * 1.4, w * 1.5, w * (zf - 1.0), ym - .35, ym + 1.05)
        E.pon(ANTEPECHO, pas - 1.4, pas + 1.4, w * (zf + 1.1), w * (zf + 1.2), ym - .35, ym + 1.05)
        for q in (-1, 1):
            f, yb = _pie(E, pas + q * 1.4, q, w * zf, ym)
            E.pon(ESCALERA, pas + q * 1.4, f, w * (zf - 1.0), w * (zf + 1.2), ym, yb)
            E.pon(ENTRADA, f + q * 1.2, f + q * 1.2, w * zf, w * zf, yb)
        for z in (w * (zf + .1),):
            E.pon(COLUMNA, pas - .35, pas + .35, z - .35, z + .35, E.suelo(pas, z) - .6, ym - .35)
        E.pon(COLUMNA, pas - .35, pas + .35, -.35, .35, E.suelo(pas, 0) - .6, ym - .35)
    for k, s in ((m0, 1), (m1, -1)):
        if pas is not None and abs(k - pas) == min(abs(m0 - pas), abs(m1 - pas)):
            for a, b in ((-zm[-1], -1.5), (1.5, zm[1])):
                E.pon(ANTEPECHO, k, k + s * .12, a, b, ym - .35, ym + 1.05)
        else:
            E.pon(ANTEPECHO, k, k + s * .12, -zm[-1], zm[1], ym - .35, ym + 1.05)
    _andenes(E, huecos, rell), _puntas(E, {})
    for x in np.arange(m0 + 4, m1 - 2, 11.0):      # el entrepiso cuelga de sus propios pies, fuera del paso
        for w in (1, -1):
            E.pon(COLUMNA, x - .2, x + .2, w * 5.4, w * 5.8, E.suelo(x, w * 5.6) - .6, ym - .35)
    cruz = []
    for l, h in E.calles:
        x = shapely.intersection(l, shapely.LineString([(-95, 0), (95, 0)]))
        for p in getattr(x, "geoms", [x]):
            if p.geom_type == "Point":
                cruz.append((p.x - h - 1.2, p.x + h + 1.2))
    bocas, info = _sala(E, c, pies, cruz, nota)
    return bocas, {**info, "pasarela": None if pas is None else round(pas)}


def _planta(E):
    """Lo que pisa: sin los bordes, los rotulos ni los puentes peatonales, que pasan por encima de las casas de nadie."""
    return shapely.union_all([shapely.Polygon([E.mundo(x, z) for x, z in ((p[3], p[5]), (p[4], p[5]), (p[4], p[6]), (p[3], p[6]))]).buffer(.5) for p in E.p if p[1] not in (BORDE, ENTRADA, PANEL) and p[4] - p[3] > .01 and p[6] - p[5] > .01])


def obra(T, st, crudas_, ss, yy, G, edges, pilares=(), hechas=()):
    """Todas las piezas y los puntos del eje en los que no puede caer un pilar. Imprime que ha salido en cada estacion. hechas: las piezas de las estaciones ya publicadas,
    que se copian tal cual."""
    import estaciones_sur
    L = np.array([e["l"] for e in edges])
    arbol = shapely.STRtree(L)
    out, evita, plantas = [], [], []
    ya = {p[0] for p in hechas}
    for n, q in enumerate(st):
        E = Estacion(n, q, T, ss, yy, G, edges, arbol, pilares)
        if n in ya:
            E.p = [p for p in hechas if p[0] == n]
            out += E.p
            plantas.append((n, _planta(E)))
            continue
        if q["name"] in estaciones_sur.NOMBRES:
            b, info = estaciones_sur.construye(E, crudas_[q["name"]], float(T["eje"].project(crudas_[q["name"]]["punto"])))
        else:
            b, info = (_tres_niveles if q["name"] == "Miguel Grau" else _dos_niveles)(E, crudas_[q["name"]])
        # El rotulo grande de cada costado va a la altura del carril, en el borde de la cubierta: su bastidor
        for w in (1, -1):
            if q["name"] in estaciones_sur.SUPERFICIE:
                break
            for x in (q["largo"] / 2 - 14, -q["largo"] / 2 + 14):
                E.pon(PANEL, x - 4.9, x + 4.9, w * (E.techo[w] - .02), w * (E.techo[w] + .09), .02, 1.4)
        # Las piezas se guardan en 1/256 m con 16 bits: si un puente peatonal se aleja a mas de 128 m del centro, todas se cuentan desde `corre`
        lo_, hi_ = min(p[3] for p in E.p), max(p[4] for p in E.p)
        q["corre"] = 0.0 if max(-lo_, hi_) < 127 else float(round((lo_ + hi_) / 2))
        for p in E.p:
            assert max(abs(p[3] - q["corre"]), abs(p[4] - q["corre"]), *(abs(v) for v in p[5:])) < 127.9, (q["name"], p)
        out += sorted(E.p, key=lambda p: p[1])
        plantas.append((n, _planta(E)))
        evita += b
        print("   ", q["name"], info, "piezas", len(E.p), flush=True)
    T["plantas"] = plantas
    return out, evita
