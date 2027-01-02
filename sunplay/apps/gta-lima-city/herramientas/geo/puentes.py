"""Puentes y pasos elevados: a que altura va cada calzada que el dato marca por encima del suelo.

De donde sale: OpenStreetMap dice que trozo de cada calle es elevado, no cuantos metros. Las alturas son ESTIMADAS:
  sobre un cauce o una hondonada, el tablero es la recta entre sus dos orillas;
  sobre otra calle o sobre la via del tren se levanta lo justo para pasar (GALIBO), con rampas a los lados, mas tendidas cuanto mas sitio hay.
Si entre dos cruces a ras de suelo no cabe la rampa, el paso se queda a nivel y se dice: no se inventa una cuesta imposible."""
import collections
import heapq
import math

import numpy as np
import shapely
from scipy.ndimage import gaussian_filter1d
from shapely import STRtree

from territorios import CLAVE

GALIBO = 5.4                                       # de calzada a calzada
SUBE, TOPE = .075, .135                            # pendiente que se busca y la mayor que se admite
MINIMO = 4.4                                       # con menos no se pasa por debajo
CARRETERA, RAMPA, PASARELA = 7, 8, 9               # Deck::kind


def eleva(B, edges, nodes, ny, arms, line, length, prof, fijos, say):
    """Como _eleva, que es quien lo cuenta. Un tablero a metro y pico de la via que cruza no es un puente, es un tapon: donde la rampa no cabe, esa calle va por el suelo."""
    quita, y0, p0 = set(), ny.copy(), {i: prof[i] for i in range(len(edges))} if not isinstance(prof, dict) else dict(prof)
    if CLAVE not in ("sjl", "este"):                # lo publicado se queda como esta
        for _ in range(6):
            bajos = _eleva(B, edges, nodes, ny, arms, line, length, prof, fijos, lambda *a: None, quita)[3]
            ny[:] = y0
            for i, q in p0.items():
                prof[i] = q
            if not bajos - quita:
                break
            quita |= bajos
        say("tableros que iban a quedar a menos de 2,4 m de la via de abajo, al suelo:", len(quita), sorted({edges[i]["name"] for i in quita}))
    return _eleva(B, edges, nodes, ny, arms, line, length, prof, fijos, say, quita)[:3]


def _eleva(B, edges, nodes, ny, arms, line, length, prof, fijos, say, quita):
    """Cambia `prof` y `ny`. Devuelve: por calle elevada, (s, cota, si es tablero); la cota de los cruces elevados; y que puntos del perfil siguen pisando el suelo."""
    L = [(l, k, v) for l, k, v, a_pie in B["puentes"] if not a_pie and l.length > 2]
    T = STRtree([q[0] for q in L])
    todas = STRtree(line)
    tren = STRtree(B["tren"]) if B["tren"] else None
    metro = STRtree(B["metro_ras"]) if B.get("metro_ras") else None     # la Linea 1 a ras de suelo: hace falta mas, por la catenaria
    est = {}                                       # calle -> por cada punto del perfil, si va sobre un tablero
    for i, e in enumerate(edges):
        if e["lv"] <= 0 or i in quita:
            continue
        s, _ = prof[i]
        p = shapely.get_coordinates(shapely.line_interpolate_point(line[i], s))
        q = shapely.get_coordinates(shapely.line_interpolate_point(line[i], np.minimum(s + .5, length[i]))) - shapely.get_coordinates(shapely.line_interpolate_point(line[i], np.maximum(s - .5, 0)))
        m = np.zeros(len(s), bool)
        for j in range(len(s)):
            for t in T.query(shapely.Point(p[j]), predicate="dwithin", distance=3.0):
                l = L[t][0]
                a = l.project(shapely.Point(p[j]))
                u, v = l.interpolate(max(0, a - .5)), l.interpolate(min(l.length, a + .5))
                d = np.array([v.x - u.x, v.y - u.y])
                m[j] |= abs(d @ q[j]) > .9 * np.hypot(*d) * np.hypot(*q[j])
        for n, d in ((e["a"], s), (e["b"], length[i] - s)):
            if len(arms[n]) == 1 and n not in fijos:
                m &= d > 12                        # la calle se corta aqui porque lo de al lado no esta construido: acaba en un estribo, no en el aire
        if m.any():
            est[i] = m
    # Cruces sobre un tablero: los que tienen estructura a los dos lados. Con una sola, es el estribo: esta en el suelo, con las demas calles
    sobre = np.zeros(len(nodes), int)
    for i, m in est.items():
        for end, n in ((0, edges[i]["a"]), (-1, edges[i]["b"])):
            sobre[n] += bool(m[end])
    sobre = sobre > 1
    for n in fijos:
        sobre[n] = False
    libre = lambda n: n not in fijos and (sobre[n] or len(arms[n]) == 2)     # su cota puede subir
    # ---- la recta entre orillas
    for _ in range(400):                           # los cruces sobre el tablero, alineados con lo que tienen a los lados
        for n in np.nonzero(sobre)[0]:
            w = [(ny[edges[i]["b"] if not end else edges[i]["a"]], 1 / max(length[i], 6)) for i, end in arms[n] if i in est]
            if w:
                ny[n] = sum(a * b for a, b in w) / sum(b for _, b in w)
    fuera = {}
    for i, m in est.items():
        s, y = prof[i]
        y = y + (ny[edges[i]["a"]] - y[0]) * (1 - s / length[i]) + (ny[edges[i]["b"]] - y[-1]) * s / length[i]
        k = 0
        while k < len(s):
            if not m[k]:
                k += 1
                continue
            j = k
            while j + 1 < len(s) and m[j + 1]:
                j += 1
            a, b = max(0, k - 1), min(len(s) - 1, j + 1)
            y[a:b + 1] = y[a] + (y[b] - y[a]) * (s[a:b + 1] - s[a]) / max(s[b] - s[a], 1e-6)
            k = j + 1
        prof[i] = (s, y)
        fuera[i] = ~m
    # ---- lo que pasa por debajo
    pide = collections.defaultdict(list)           # calle -> (s, metros)
    for i, m in est.items():
        s = prof[i][0]
        for j in todas.query(line[i], predicate="intersects"):
            if j == i or {edges[i]["a"], edges[i]["b"]} & {edges[j]["a"], edges[j]["b"]}:
                continue
            x = shapely.intersection(line[i], line[j])
            for g in getattr(x, "geoms", [x]):
                if g.geom_type != "Point":
                    continue
                a, b = line[i].project(g), line[j].project(g)
                if m[int(np.argmin(np.abs(s - a)))] and not (j in est and est[j][int(np.argmin(np.abs(prof[j][0] - b)))]):
                    pide[i].append((a, GALIBO))
        for j in (tren.query(line[i], predicate="intersects") if tren else []):
            x = shapely.intersection(line[i], tren.geometries[j])
            for g in getattr(x, "geoms", [x]):
                if g.geom_type == "Point" and m[int(np.argmin(np.abs(s - line[i].project(g))))]:
                    pide[i].append((line[i].project(g), GALIBO + .6))
        for j in (metro.query(line[i], predicate="intersects") if metro else []):
            x = shapely.intersection(line[i], metro.geometries[j])
            if x.geom_type == "Point" and m[int(np.argmin(np.abs(s - line[i].project(x))))]:
                pide[i].append((line[i].project(x), GALIBO + 1.5))
    # ---- hasta donde puede subir cada cruce: cuesta TOPE desde el cruce a ras mas cercano, y llano en la boca del cruce: si no, la rampa pisa la calzada de al lado
    llano = np.array([0.0 if libre(n) or len(arms[n]) < 4 else 7.0 for n in range(len(nodes))])
    sube = lambda n, d: np.maximum(0, d - llano[n])
    U = np.where([libre(n) for n in range(len(nodes))], 1e9, 0.0)
    cola = [(0.0, n) for n in range(len(nodes)) if U[n] == 0 and any(libre(edges[i]["b"] if not end else edges[i]["a"]) for i, end in arms[n])]
    while cola:
        u, n = heapq.heappop(cola)
        if u > U[n] or u > 9:
            continue
        for i, end in arms[n]:
            o = edges[i]["b"] if not end else edges[i]["a"]
            if (w := u + TOPE * float(sube(n, length[i]))) < U[o]:
                U[o] = w
                heapq.heappush(cola, (U[o], o))
    def resuelve(pide):
        bajo = 0
        pide = dict(pide)
        for i in list(pide):
            a, b = edges[i]["a"], edges[i]["b"]
            bien = [(c, h) for c, h in pide[i] if min(U[a] + TOPE * sube(a, c), U[b] + TOPE * sube(b, length[i] - c)) >= MINIMO + max(0, h - GALIBO - .6)]
            bajo += len(pide[i]) - len(bien)
            pide[i] = bien
        # lo que se pide, repartido en rampas
        R = np.zeros(len(nodes))
        cola = []
        for i, l in pide.items():
            for c, h in l:
                for n, d in ((edges[i]["a"], c), (edges[i]["b"], length[i] - c)):
                    v = min(U[n], h - SUBE * max(0, d - 5))
                    if v > R[n] + .01:
                        R[n] = v
                        cola.append((-v, n))
        heapq.heapify(cola)
        while cola:
            v, n = heapq.heappop(cola)
            if -v < R[n] - .01:
                continue
            for i, end in arms[n]:
                o = edges[i]["b"] if not end else edges[i]["a"]
                w = min(U[o], R[n] - SUBE * length[i])
                if w > R[o] + .05:
                    R[o] = w
                    heapq.heappush(cola, (-w, o))
        alto, pend = {}, 0.0
        for i in set(est) | {i for n in np.nonzero((R > .05) | sobre)[0] for i, _ in arms[n]}:
            s, y = prof[i]
            a, b, m = edges[i]["a"], edges[i]["b"], est.get(i, np.zeros(len(s), bool))
            y = y + (ny[a] - y[0]) * (1 - s / max(length[i], 1e-6)) + (ny[b] - y[-1]) * s / max(length[i], 1e-6)   # el cruce puede haberse movido al alinear el tablero
            fino = np.unique(np.concatenate([np.linspace(0, length[i], max(2, math.ceil(length[i] / 3) + 1)), s]))
            yf = np.interp(fino, s, y)
            mf = np.interp(fino, s, m.astype(float)) > .5
            h = np.maximum(R[a] - SUBE * fino, R[b] - SUBE * (length[i] - fino))
            for c, k in pide.get(i, []):
                h = np.maximum(h, k - SUBE * np.maximum(0, np.abs(fino - c) - 5))
            h = np.clip(np.minimum(h, np.minimum(min(U[a], 99) + TOPE * sube(a, fino), min(U[b], 99) + TOPE * sube(b, length[i] - fino))), 0, None)
            h[0], h[-1] = R[a], R[b]
            if len(h) > 6:
                g = gaussian_filter1d(h, 1.2, mode="nearest")
                h = np.where((fino > 4) & (fino < length[i] - 4), g, h)
            if h.max() < .25 and not m.any() and not sobre[a] and not sobre[b]:
                continue
            y = yf + h
            largo = max(length[i], 1e-6)
            g = max(TOPE * 1.1, abs(y[-1] - y[0]) / largo * 1.15)   # sin escalones: ninguna cuesta mayor que la tope, salvo que ya lo sea de punta a punta
            D_ = g * np.abs(fino[:, None] - fino[None, :])
            z = ((y[None, :] + D_).min(1) + (y[None, :] - D_).max(1)) / 2
            z += (y[0] - z[0]) * (1 - fino / largo) + (y[-1] - z[-1]) * fino / largo
            alto[i] = (fino, z, mf)
            pend = max(pend, float(np.abs(np.diff(z) / np.maximum(np.diff(fino), .5)).max()))
        return pide, alto, R, bajo, pend

    nivel = 0                                      # un puente por encima de otro puente: lo que suba el de abajo, tambien el de arriba
    for vuelta in range(4):
        hecho, alto, R, bajo, pend = resuelve(pide)
        mas = 0
        for i in alto:
            for j in todas.query(line[i], predicate="crosses"):
                if j not in alto or edges[i]["lv"] <= edges[j]["lv"] or {edges[i]["a"], edges[i]["b"]} & {edges[j]["a"], edges[j]["b"]}:
                    continue
                x = shapely.intersection(line[i], line[j])
                for g in getattr(x, "geoms", [x]):
                    if g.geom_type != "Point":
                        continue
                    a = line[i].project(g)
                    aqui = float(np.interp(a, *alto[i][:2]))
                    falta = GALIBO - (aqui - float(np.interp(line[j].project(g), *alto[j][:2])))
                    if falta > .3:
                        pide[i] = [q for q in pide[i] if abs(q[0] - a) > 1] + [(a, aqui - float(np.interp(a, *prof[i])) + falta)]
                        mas += 1
        nivel = max(nivel, mas)
        if not mas:
            break
    pide = hecho
    nalto = np.full(len(nodes), np.nan)
    for n in np.nonzero(sobre | (R > .05))[0]:
        nalto[n] = ny[n] + R[n]
    say("puentes:", len(est), "calles con tablero;", sum(map(len, pide.values())), "pasos por debajo;", bajo, "sin sitio para la rampa, a nivel;", len(alto), "calles elevadas o en rampa;", nivel, "de un puente sobre otro; pendiente mayor", round(pend * 100, 1), "%")
    bajos = set()
    for i in est:
        for j in todas.query(line[i], predicate="crosses"):
            if i not in alto or edges[i]["lv"] <= edges[j]["lv"] or {edges[i]["a"], edges[i]["b"]} & {edges[j]["a"], edges[j]["b"]}:
                continue
            x = shapely.intersection(line[i], line[j])
            for g in getattr(x, "geoms", [x]):
                if g.geom_type == "Point":
                    a, b = line[i].project(g), line[j].project(g)
                    if est[i][int(np.argmin(np.abs(prof[i][0] - a)))] and float(np.interp(a, *alto[i][:2])) - float(np.interp(b, *(alto[j][:2] if j in alto else prof[j]))) < 2.4:
                        bajos.add(i)
    return alto, nalto, fuera, bajos
