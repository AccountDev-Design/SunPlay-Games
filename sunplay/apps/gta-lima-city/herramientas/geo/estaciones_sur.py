"""Las trece estaciones de Arriola a Villa El Salvador. Ninguna sale de una plantilla: cada una lleva la planta que da OpenStreetMap y los niveles y accesos que
publica su ficha de Wikipedia en espanol (consultadas el 2 de enero de 2027; solo se toman datos).

  elevadas, dos niveles     La Cultura (dos accesos, sur y norte), Angamos (sur), Cabitos, Ayacucho y Jorge Chavez (norte). Se entra DE FRENTE, por un paseo bajo el
                            viaducto, como ensena la foto de Angamos de Wikimedia Commons; en las del tramo 2 se entra por el costado
  elevada, dos edificios    San Borja Sur, la unica con un ingreso para cada sentido: un edificio a cada lado de la avenida y un pasillo volado hasta su anden
  elevada, tres niveles     Atocongo: puentes peatonales desde las dos veredas, vestibulo en el segundo nivel y andenes en el tercero
  en superficie             San Juan, Maria Auxiliadora, Villa Maria, Pumacahua, Parque Industrial y Villa El Salvador: los andenes, abajo; el vestibulo, ENCIMA de las
                            vias, y se llega a el por un puente peatonal. Donde nace y por donde cruza cada puente, de OpenStreetMap

ESTIMADO: las medidas interiores, los materiales, la altura de los vestibulos y, en Jorge Chavez, que no los trae el dato, el sitio de las escaleras."""
import numpy as np
import shapely

import estaciones as e_
from estaciones import ANTEPECHO, ASCENSOR, BOLETERIA, BORDE_ANDEN, COLUMNA, EJE_Z, ENTRADA, ESCALERA, MAQUINA, MECANICA, MURO, PEND, PISO, REJA, TORNO, VIDRIO, _andenes, _baja, _pie, _puntas, _tops

NOMBRES = ("La Cultura", "San Borja Sur", "Angamos", "Cabitos", "Ayacucho", "Jorge Chávez", "Atocongo", "San Juan", "María Auxiliadora", "Villa María", "Pumacahua", "Parque Industrial", "Villa El Salvador")
SUPERFICIE = NOMBRES[7:]
# Piezas que no tienen las anteriores (vi::Tipo, en src/metro.h)
FACHADA, TECHO, BARANDA, TOTEM, SETO, GUIA, CERAMICO = range(18, 25)
BOVEDA = 8                                         # dato de un TECHO: de medio punto, con sus cerchas
MACIZO = 2                                         # dato de un PISO: baja hasta el terreno
# Aspecto (vi::kPinta, en src/metro.cpp): color de la cubierta, del canto, de la fachada y de las barandas
ESTILO = {n: k + 1 for k, n in enumerate(NOMBRES)}
VUELO = 5.2                                        # del anden al piso del vestibulo que va encima de las vias: 6,25 m libres sobre el carril, con el hilo de contacto a 5,1

# Por donde cruza cada puente y donde nacen sus escaleras, en metros desde el punto de la estacion del dato (x al norte por la via, z a la izquierda yendo al sur).
#   lado: hacia donde queda el vestibulo respecto a los andenes, 1 norte y -1 sur;  cuerpo: hasta donde llega
#   puente: rectangulos (x0, x1, z0, z1);  baja: escaleras (x de arriba, hacia donde, z0, z1, con vuelta)
PUENTES = {
    "San Juan": dict(lado=-1, cuerpo=-15, puente=[(-21.2, -18.4, -22.0, 26.0), (-18.4, -15.0, -1.7, 1.7)], baja=[(-18.4, 1, 23.6, 26.0, 0), (-18.4, 1, -22.0, -19.6, 0)]),
    "María Auxiliadora": dict(lado=1, cuerpo=11, puente=[(11.0, 19.4, -1.7, 1.7), (16.6, 19.4, 1.7, 25.0), (16.6, 43.6, -4.5, -1.7), (40.8, 43.6, -19.0, -4.5)], baja=[(19.4, 1, 22.6, 25.0, 0), (43.6, 1, -19.0, -16.6, 0)]),
    "Villa María": dict(lado=1, cuerpo=19, puente=[(19.0, 22.6, -1.7, 1.7), (19.8, 22.6, -18.0, 31.0)], baja=[(22.6, 1, 28.6, 31.0, 0), (19.8, 1, -35.0, -18.0, 2)]),
    "Pumacahua": dict(lado=-1, cuerpo=-18, puente=[(-21.4, -18.0, -1.7, 1.7), (-21.4, -18.6, -1.7, 27.5), (-44.4, -18.6, -21.0, -18.2), (-21.4, -18.6, -18.2, -1.7)], baja=[(-21.4, -1, 25.1, 27.5, 1), (-44.4, -1, -21.0, -18.6, 1)]),
    "Parque Industrial": dict(lado=1, cuerpo=10, puente=[(10.0, 15.2, -6.7, -3.9), (10.0, 15.2, 9.8, 12.6), (12.4, 15.2, -38.4, 28.2)], baja=[(12.4, -1, 25.8, 28.2, 0), (12.4, -1, -38.4, -36.0, 0)]),
    "Villa El Salvador": dict(lado=1, cuerpo=12, puente=[(12.0, 17.0, .5, 3.9), (14.2, 17.0, -38.6, 29.0)], baja=[(14.2, -1, 26.6, 29.0, 0), (17.0, 1, -38.6, -36.2, 0), (14.2, -1, -38.6, -36.2, 0)]),
}


def _cruces(E):
    cruz = []
    for l, h in E.calles:
        x = shapely.intersection(l, shapely.LineString([(-118, 0), (118, 0)]))
        for p in getattr(x, "geoms", [x]):
            if p.geom_type == "Point":
                cruz.append((p.x - h - 1.2, p.x + h + 1.2))
    return cruz


def _sin_pilar(E, x, s, margen=1.7):
    """El mismo punto, corrido hacia `s` hasta que no tenga un pilar al lado."""
    for k in range(12):
        if all(abs(p - x) > margen for p in E.pil):
            return x
        x += s * .5
    return x


# ---- Elevadas del primer tramo: se entra de frente, bajo el viaducto -------------------------------------------------------------------------------
def _sala_frontal(frentes):
    def sala(E, c, pies, cruz, nota):
        cruz, evita = _cruces(E), []
        centro = float(np.median([f for *_, f in pies]))
        a = max([v for u, v in cruz if (u + v) / 2 < centro] + [-112.0])
        b = min([u for u, v in cruz if (u + v) / 2 > centro] + [112.0])
        lo, hi = min(min(f + d * 3.0, f - d * 1.2) for _, x, d, f in pies), max(max(f + d * 3.0, f - d * 1.2) for _, x, d, f in pies)
        if 1 in frentes:
            hi = _sin_pilar(E, min(b - 5, hi + 9.0), -1)
        if -1 in frentes:
            lo = _sin_pilar(E, max(a + 5, lo - 9.0), 1)
        lo, hi = max(a + 1.0, lo), min(b - 1.0, hi)
        zh = {w: max(3.9, min(E.libre(lo, hi, w) - .15, max([E.zp[w] + .4] + [max(abs(p[5]), abs(p[6])) + .15 for p in E.p if p[1] in (ESCALERA, MECANICA) and np.sign(p[5] + p[6]) == w and p[3] < hi and p[4] > lo]))) for w in (1, -1)}
        for w in (1, -1):                          # costados: escaparate, pano oscuro y reja, para ver que hay dentro
            n = max(1, round((hi - lo) / 5.0))
            for k in range(n):
                u, v = lo + (hi - lo) * k / n, lo + (hi - lo) * (k + 1) / n
                E.largo((FACHADA, VIDRIO, FACHADA, REJA)[k % 4] if 1 in frentes else (FACHADA, REJA, FACHADA, VIDRIO)[k % 4], u, v, w * (zh[w] - .16), w * zh[w], 3.1)
        for x, s in ((lo, -1), (hi, 1)):
            if s not in frentes:                   # testero ciego, abierto por donde lo cruza una escalera
                corta = [(p[5] - .06, p[6] + .06) for p in E.p if p[1] in (ESCALERA, MECANICA) and p[3] - .3 < x < p[4] + .3 and p[7] + (p[8] - p[7]) * np.clip((x - p[3]) / max(p[4] - p[3], .1), 0, 1) < E.suelo(x, (p[5] + p[6]) / 2) + 3.3]
                z = -zh[-1]
                for u, v in sorted(corta) + [(zh[1], zh[1])]:
                    if u - z > .3:
                        E.largo(FACHADA, x, x - s * .16, z, min(u, zh[1]), 3.1)
                    z = max(z, v)
                continue
            y = E.suelo(x, 0)
            for w in (1, -1):
                E.largo(FACHADA, x, x - s * .2, w * 3.0, w * zh[w], 3.1)
            E.pon(FACHADA, x - .1, x + .1, -3.0, 3.0, y + 2.75, y + 3.7, 4)          # el dintel, con el nombre
            E.pon(TECHO, x, x + s * 1.7, -3.6, 3.6, y + 3.7, y + 3.86)
            E.pon(ENTRADA, x + s * 1.5, x + s * 1.5, 1.9, 1.9, y)
            t = _sin_pilar(E, x - s * 4.8, -s, 1.0)
            evita.extend((E.s - x, E.s - t))
            z = -zh[-1] + .55
            while z < zh[1] - .4:
                yt = E.suelo(t, z)
                E.pon(TORNO, t - .6, t + .6, z - .13, z + .13, yt - .1, yt + 1.02, 1)
                z += 1.12
            yb = E.suelo(x - s * 2, -zh[-1] + 1)
            if zh[-1] > 5.0:
                E.pon(BOLETERIA, x - s * .5, x - s * 3.6, -(zh[-1] - 1.9), -(zh[-1] - .18), yb - .3, yb + 2.6)
            for k in (1.3, 2.7):
                ym = E.suelo(x - s * k, zh[1] - .7)
                E.pon(MAQUINA, x - s * k - .4, x - s * k + .4, zh[1] - .8, zh[1] - .2, ym - .1, ym + 1.85)
            # El paseo: guia amarilla, setos a los dos lados y los totems de la linea
            fin = min(b - 2, x + 30) if s > 0 else max(a + 2, x - 30)
            if abs(fin - x) > 8:
                n = max(1, int(abs(fin - x) / 8))
                for k in range(n):
                    u, v = x + s * .3 + (fin - x) * k / n, x + s * .3 + (fin - x) * (k + 1) / n
                    yg = max(E.suelo(u, 1.5), E.suelo(v, 1.5))
                    E.pon(GUIA, u, v, 1.35, 1.65, yg + .01)
                for w in (1, -1):
                    zs = min(zh[w], E.libre(x + s * 4, fin, w) - .9)
                    if zs > 3.3:
                        E.largo(SETO, x + s * 3.0, fin, w * (zs - .7), w * zs, .75, .2)
                        yt = E.suelo(x + s * 7, w * (zs - 1.4))
                        E.pon(TOTEM, x + s * 7 - .12, x + s * 7 + .12, w * (zs - 1.9), w * (zs - 1.0), yt - .1, yt + 3.1)
        return evita, dict(sala=(round(lo), round(hi)), frentes=frentes, escaleras=len(pies), nota=nota)
    return sala


def _tops_de(E, c, filtro, x0):
    return [q for q in _tops(E, c) if filtro(q[1] - x0)]


# ---- San Borja Sur: un edificio a cada lado ------------------------------------------------------------------------------------------------------------
def _dos_edificios(E, c, X):
    """A la calle se baja por un pasillo volado que sale de la punta sur de cada anden y entra en su propio edificio, de dos plantas y 13 m."""
    R, sur = E.R, E.A - E.H
    _andenes(E, {1: [], -1: []}, {1: [], -1: []})
    _puntas(E, {(1, -1): (3.9, 6.4), (-1, -1): (3.9, 6.4)})
    info, evita = [], []
    for w, (b0, b1), (z0, z1) in ((1, (-34.0, -20.5), (20.4, 54.0)), (-1, (-37.0, -25.0), (16.6, 48.0))):
        x0, x1 = X(b0), X(b1)
        p0 = min(X(-32.0), sur - 2.6)              # el pasillo, de eje a eje
        p1 = p0 + 2.6
        E.pon(PISO, p0, sur, w * 3.9, w * 6.5, R)
        E.pon(PISO, p0, p1, w * 6.5, w * z0, R)
        E.pon(ANTEPECHO, p0, sur, w * 3.78, w * 3.9, R - .4, R + 1.05), E.pon(ANTEPECHO, p0, p0 + .12, w * 3.9, w * z0, R - .4, R + 2.1), E.pon(ANTEPECHO, p1 - .12, p1, w * 6.5, w * z0, R - .4, R + 2.1)
        E.pon(TECHO, p0 - .3, p1 + .3, w * 5.5, w * (z0 + .1), R + 2.9, R + 3.05)
        for z in np.arange(8.6, z0 - 1, 6.0):
            if all(l.distance(shapely.Point((p0 + p1) / 2, w * z)) > h + .7 for l, h in E.calles):
                E.pon(COLUMNA, (p0 + p1) / 2 - .35, (p0 + p1) / 2 + .35, w * (z - .35), w * (z + .35), E.suelo(p0, w * z) - .6, R - .32)
        # El edificio: arriba, el rellano al que llega el pasillo; un tramo largo de escalera con su descanso; abajo, la sala
        yb = E.suelo((x0 + x1) / 2, w * (z0 + 20))
        e0, e1 = max(x0 + .4, p0 - .2), max(x0 + .4, p0 - .2) + 2.5
        ym = R - (R - yb) / 2
        L = (R - ym) / PEND
        zr = z0 + 2.6
        E.pon(PISO, x0 + .2, x1 - .2, w * z0, w * zr, R)
        E.pon(ANTEPECHO, e1, x1 - .2, w * (zr - .12), w * zr, R - .3, R + 1.05), E.pon(ANTEPECHO, x0 + .2, e0, w * (zr - .12), w * zr, R - .3, R + 1.05)
        E.pon(ESCALERA, e0, e1, w * zr, w * (zr + L), R, ym, EJE_Z)
        E.pon(PISO, e0, e1, w * (zr + L), w * (zr + L + 1.5), ym)
        E.pon(ESCALERA, e0, e1, w * (zr + L + 1.5), w * (zr + 2 * L + 1.5), ym, yb, EJE_Z)
        for a in (e0 - .12, e1):
            E.pon(ANTEPECHO, a, a + .12, w * (zr + L), w * (zr + L + 1.5), ym - .3, ym + 1.05)
        pie = zr + 2 * L + 1.5
        z1 = max(z1, pie + 4.0)
        alto = R + 3.0
        # Muros con ventanales, y la puerta a la vereda de la avenida, al pie del pasillo
        px0, px1 = max(p1 + .4, e1 + .5), x1 - .6
        m = (px0 + px1) / 2
        for u, v in ((x0, m - 1.7), (m + 1.7, x1)):
            if v - u > .2:
                E.pon(MURO, u, v, w * z0, w * (z0 + .18), yb - .6, yb + 3.4)
        E.pon(MURO, x0, x1, w * z0, w * (z0 + .18), yb + 3.4, R - .35, 4)
        E.pon(VIDRIO, x0, p0, w * z0, w * (z0 + .1), R - .35, alto), E.pon(VIDRIO, p1, x1, w * z0, w * (z0 + .1), R - .35, alto)
        for a in (x0, x1 - .18):
            n = max(1, round((z1 - z0) / 8))
            for k in range(n):
                u, v = z0 + (z1 - z0) * k / n, z0 + (z1 - z0) * (k + 1) / n
                E.pon(MURO, a, a + .18, w * u, w * v, yb - .6, yb + 3.2), E.pon(VIDRIO if k % 2 == 0 else MURO, a, a + .18, w * u, w * v, yb + 3.2, alto, 4)
        E.pon(MURO, x0, x1, w * (z1 - .18), w * z1, yb - .6, alto)
        E.pon(TECHO, x0 - .3, x1 + .3, w * (z0 - .4), w * (z1 + .3), alto, alto + .3)
        for k in range(4):                          # el piso de la sala: el terreno de alli es un parque
            E.pon(PISO, x0 + .1, x1 - .1, w * (z0 + (z1 - z0) * k / 4), w * (z0 + (z1 - z0) * (k + 1) / 4), yb + .04)
        zt = z0 + 7.5                               # torniquetes, a lo ancho de la sala; la escalera queda detras
        E.pon(MURO, e1 + .1, e1 + .22, w * (z0 + .2), w * (pie - 1.0), yb - .3, yb + 2.6)
        x = e1 + .75
        while x < x1 - .5:
            E.pon(TORNO, x - .13, x + .13, w * (zt - .6), w * (zt + .6), yb - .1, yb + 1.02, EJE_Z)
            x += 1.12
        E.pon(BOLETERIA, x1 - 2.1, x1 - .2, w * (z0 + 3.0), w * (z0 + 6.3), yb - .3, yb + 2.6)
        for k in (2.0, 3.4):
            E.pon(MAQUINA, e1 + .3, e1 + .9, w * (z0 + k), w * (z0 + k + .8), yb - .1, yb + 1.85)
        E.pon(TECHO, m - 2.6, m + 2.6, w * (z0 - 1.5), w * z0, yb + 3.1, yb + 3.26)
        E.pon(ENTRADA, m, m, w * (z0 - 1.3), w * (z0 - 1.3), yb)
        info.append((round(x0), round(x1), round(w * z0), round(w * z1)))
    return evita, dict(edificios=info)


# ---- Vestibulo en alto: debajo de los andenes en Atocongo, encima de las vias en las de superficie -----------------------------------------------------------------
def _barandas(E, zonas, huecos, y):
    """Barandas por todo el borde de un conjunto de losas, menos donde hay una boca. zonas y huecos: (x0, x1, z0, z1)"""
    u = shapely.union_all([shapely.box(a, min(c, d), b, max(c, d)) for a, b, c, d in zonas], grid_size=.01)
    boca = shapely.union_all([shapely.box(a, min(c, d), b, max(c, d)) for a, b, c, d in huecos]) if huecos else shapely.Polygon()
    for g in getattr(u, "geoms", [u]):
        for r in [g.exterior] + list(g.interiors):
            p = shapely.get_coordinates(shapely.segmentize(r, 9.0))
            for a, b in zip(p, p[1:]):
                l = shapely.difference(shapely.LineString([a, b]), boca)
                for q in getattr(l, "geoms", [l]):
                    if q.geom_type == "LineString" and q.length > .2:
                        x0, z0, x1, z1 = q.bounds
                        E.pon(BARANDA, x0 - .04, x1 + .04, z0 - .04, z1 + .04, y - .3, y + 1.1, EJE_Z if z1 - z0 > x1 - x0 else 0)


def _losa_puente(E, puente, y):
    """El tablero de las pasarelas y sus apoyos, donde no estorban a la calzada ni a los trenes."""
    for a, b, c, d in puente:
        E.pon(PISO, a, b, c, d, y)
        largo_x = b - a > d - c
        n = np.arange((a if largo_x else c) + 1.4, (b if largo_x else d) - .9, 1.0)
        ult = -99.0
        for v in n:
            p = (v, (c + d) / 2) if largo_x else ((a + b) / 2, v)
            if v - ult > 9 and abs(p[1]) > 4.4 and all(l.distance(shapely.Point(p)) > h + .7 for l, h in E.calles):
                E.pon(COLUMNA, p[0] - .32, p[0] + .32, p[1] - .32, p[1] + .32, E.suelo(*p) - .6, y - .32)
                ult = v


def _bajadas(E, baja, y, X):
    """Las escaleras de un puente peatonal a la vereda. Devuelve las bocas que dejan en la baranda."""
    bocas = []
    for x, d, z0, z1, modo in baja:
        x, m = X(x), (z0 + z1) / 2
        if modo == 2:                              # de frente, a lo largo de z: sigue la direccion del puente
            x1 = x + 2.8 * d
            a, b = (z1, z0) if z1 <= 0 else (z0, z1)
            f = a + np.sign(b - a) * 1.0
            for _ in range(8):
                f = a + np.sign(b - a) * (y - E.suelo((x + x1) / 2, f)) / PEND
            E.pon(ESCALERA, x, x1, a, f, y, E.suelo((x + x1) / 2, f), EJE_Z)
            E.pon(ENTRADA, (x + x1) / 2, (x + x1) / 2, f + np.sign(b - a) * 1.2, f + np.sign(b - a) * 1.2, E.suelo((x + x1) / 2, f))
            bocas.append((min(x, x1) + .1, max(x, x1) - .1, a - .3, a + .3))
            continue
        if modo == 1:                              # de ida y vuelta, en el sitio de la espiral que trae el dato
            s = 1 if m > 0 else -1
            ym = (y + E.suelo(x + d * 4, m)) / 2
            L = (y - ym) / PEND
            f = x + d * L
            E.pon(ESCALERA, x, f, z0, z1, y, ym)
            zf0, zf1 = (z1, z1 + 2.3) if s > 0 else (z0 - 2.3, z0)
            E.pon(PISO, f, f + d * 2.2, min(z0, zf0), max(z1, zf1), ym)
            _barandas(E, [(min(f, f + d * 2.2), max(f, f + d * 2.2), min(z0, zf0), max(z1, zf1))], [(min(f - .2, f + .2), max(f - .2, f + .2), min(z0, zf0) + .05, max(z1, zf1) - .05)], ym)
            g, yb = _pie(E, f, -d, (zf0 + zf1) / 2, ym)
            E.pon(ESCALERA, f, g, zf0, zf1, ym, yb)
            E.pon(ENTRADA, g - d * 1.2, g - d * 1.2, (zf0 + zf1) / 2, (zf0 + zf1) / 2, yb)
            E.pon(COLUMNA, f + d * 1.1 - .3, f + d * 1.1 + .3, m - .3, m + .3, E.suelo(f, m) - .6, ym - .32)
        else:
            f, yb = _pie(E, x, d, m, y)
            E.pon(ESCALERA, x, f, z0, z1, y, yb)
            E.pon(ENTRADA, f + d * 1.2, f + d * 1.2, m, m, yb)
            n = x + (f - x) * .5
            E.pon(COLUMNA, n - .22, n + .22, m - .22, m + .22, E.suelo(n, m) - .6, y - abs(n - x) * PEND - .4)
        bocas.append((x - .3, x + .3, z0 + .05, z1 - .05))
    return bocas


def _vestibulo(E, xi, xf, zh, y, puertas, torno, bol, alto=3.0, abierto=(), vuelo=.7):
    """Losa, muros con ventanal y cubierta. Entre xi y xf (xf, la cara de la calle); puertas: vanos (z0, z1) en xf; torno: x de los torniquetes; bol: lado de la boleteria.
    abierto: vanos (z0, z1) en la cara xi, por los que arrancan las escaleras a los andenes; la cubierta vuela `vuelo` metros sobre ellas."""
    s = 1 if xf > xi else -1
    a, b = min(xi, xf), max(xi, xf)
    n = max(1, int(np.ceil((b - a) / 12)))
    for k in range(n):
        E.pon(PISO, a + (b - a) * k / n, a + (b - a) * (k + 1) / n, -zh, zh, y)
    for w in (1, -1):
        m = max(1, round((b - a) / 4.5))
        for k in range(m):
            u, v = a + (b - a) * k / m, a + (b - a) * (k + 1) / m
            if k % 2 == 0:
                E.pon(FACHADA, u, v, w * (zh - .14), w * zh, y - .32, y + alto)
            else:
                E.pon(FACHADA, u, v, w * (zh - .14), w * zh, y - .32, y + 1.0), E.pon(VIDRIO, u, v, w * (zh - .1), w * (zh - .02), y + 1.0, y + alto)
    for x, v, t in ((xf, puertas, s), (xi, abierto, -s)):
        z = -zh
        for p, q in sorted(v) + [(zh, zh)]:
            if p - z > .15:
                if t == s:
                    E.pon(FACHADA, x - .07, x + .07, z, p, y - .32, y + alto)
                else:
                    E.pon(FACHADA, x - .07, x + .07, z, p, y - .32, y + 1.0), E.pon(VIDRIO, x - .05, x + .05, z, p, y + 1.0, y + alto)
            if q > p:
                E.pon(FACHADA, x - .07, x + .07, p, q, y + 2.45, y + alto, 4)
            z = max(z, q)
    ta, tb = (a - vuelo, b + .7) if s > 0 else (a - .7, b + vuelo)
    E.pon(TECHO, ta, tb, -zh - .7, zh + .7, y + alto, y + alto + 3.4, BOVEDA)   # boveda de chapa azul sobre cerchas amarillas (fotos de Pumacahua)
    z = -zh + .6
    while z < zh - .4:
        E.pon(TORNO, torno - .6, torno + .6, z - .13, z + .13, y, y + 1.02, 1)
        z += 1.12
    E.pon(BOLETERIA, torno + s * 1.4, torno + s * 4.8, bol * (zh - 2.1), bol * (zh - .16), y, y + 2.6)
    for k in (1.8, 3.2):
        E.pon(MAQUINA, torno + s * k - .4, torno + s * k + .4, -bol * (zh - .8), -bol * (zh - .2), y, y + 1.85)


def _superficie(E, c, X):
    """Andenes a la cota de la calle y vestibulo encima de las vias, en la punta por la que llega el puente."""
    q = PUENTES[E.n_]
    s, R = q["lado"], E.R
    y = R + VUELO
    punta = E.A + s * E.H
    zh = 7.6
    _andenes(E, {1: [], -1: []}, {1: [], -1: []})
    # El anden es macizo, y lo cierra un muro forrado de ceramica ocre con su cenefa naranja (foto de Maria Auxiliadora, Wikimedia Commons)
    E.p = [(*p[:2], p[2] | MACIZO, *p[3:]) if p[1] == PISO else (p[0], CERAMICO, *p[2:7], R - .05, R + 2.9) if p[1] == ANTEPECHO else p for p in E.p]
    _puntas(E, {})
    # El vestibulo monta seis metros sobre los andenes: por esa franja se baja
    xi, xf = punta - s * 6.0, X(q["cuerpo"])
    if (xf - punta) * s < 8.0:
        xf = punta + s * 8.0
    escal = []
    mecanica = E.n_ == "Villa El Salvador"
    for w in (1, -1):
        z0, z1 = 4.55, min(E.zp[w] - .1, 7.1)
        _baja(E, w, xi, -s, z0, z1, y, R, mecanica)
        escal.append((w * z0, w * z1) if w > 0 else (w * z1, w * z0))
        E.pon(ASCENSOR, punta - s * .8, punta - s * 2.6, w * 5.1, w * min(E.zp[w] - .05, 6.9), R - .2, y + 2.9)
    puertas = [(a[2] + .1, a[3] - .1) for a in q["puente"] if abs(X(a[1 if s < 0 else 0]) - xf) < 1.5] or [(-1.6, 1.6)]
    _vestibulo(E, xi, xf, zh, y, puertas, xf - s * 6.2, 1 if E.n_ in ("San Juan", "Villa María", "Parque Industrial") else -1, abierto=escal, vuelo=VUELO / PEND + .8)
    # El puente, pegado a la puerta del vestibulo
    corre = xf - X(q["cuerpo"])
    Xc = lambda v: X(v) + corre
    puente = [(Xc(a), Xc(b), c0, c1) for a, b, c0, c1 in q["puente"]]
    _losa_puente(E, puente, y)
    bocas = _bajadas(E, q["baja"], y, Xc)
    _barandas(E, puente, bocas + [(xf - .4, xf + .4, a, b) for a, b in puertas], y)
    for x in np.arange(min(punta + s * 1.5, xf - s * .8), max(punta + s * 1.5, xf - s * .8) + .1, 6.5):
        for w in (1, -1):
            E.pon(COLUMNA, x - .28, x + .28, w * 3.75, w * 4.3, E.suelo(x, w * 4) - .6, y - .32)
    return [], dict(vestibulo=(round(xi), round(xf)), puente=len(puente), bajadas=len(q["baja"]), corrido=round(corre, 1))


def _entrepiso(E, c, X):
    """Atocongo: los puentes de las dos veredas entran en el segundo nivel, entre la calle y los andenes, y de alli se sube."""
    R = E.R
    y = float(np.median([E.suelo(x, 0) for x in range(-40, 41, 10)])) + 5.9
    px = X(-9.0)
    zh = 7.4
    huecos, rell = {1: [], -1: []}, {1: [], -1: []}
    L = (R - y) / PEND
    for w in (1, -1):
        for x, d in ((X(-31.0), 1), (X(5.6), -1)):     # de los andenes al vestibulo, hacia el centro, por donde las trae el dato
            z0, z1 = E.zp[w] + .05, E.zp[w] + 1.75
            # baja hacia fuera del centro, para dejar libre la sala: el pie cae a 9 m de la puerta
            d = -d
            _baja(E, w, x, d, z0, z1, R, y, False)
            f = x + d * L
            huecos[w].append((min(x, f), max(x, f), z0 - .05))
            rell[w].append((min(x, x - d * 1.7), max(x, x - d * 1.7), z1))
            a, b = sorted((x, x - d * 1.7))
            E.pon(PISO, a, b, w * E.zp[w], w * z1, R), E.pon(ANTEPECHO, a, b, w * (z1 - .12), w * z1, R - .4, R + 1.05), E.pon(ANTEPECHO, x - d * 1.7, x - d * 1.58, w * E.zp[w], w * z1, R - .4, R + 1.05)
        xa = X(-9.0) + 3.2
        E.pon(ASCENSOR, xa, xa + 1.9, w * (E.zp[w] + .02), w * (E.zp[w] + 1.9), y - .2, R + 2.9)
    _andenes(E, huecos, rell), _puntas(E, {})
    a, b = min(X(-31.0) - L, px - 24) - 2.6, max(X(5.6) + L, px + 24) + 2.6
    zl = max(E.zp.values()) + 2.1
    n = max(1, int(np.ceil((b - a) / 14)))
    for k in range(n):
        E.pon(PISO, a + (b - a) * k / n, a + (b - a) * (k + 1) / n, -zl, zl, y)
    puente = [(px - 1.5, px + 1.5, zl, 26.6), (px - 1.5, px + 1.5, -23.8, -zl)]
    _losa_puente(E, puente, y)
    bocas = _bajadas(E, [(-10.5, -1, 24.2, 26.6, 0), (-7.5, 1, -23.8, -21.4, 0)], y, X)
    _barandas(E, puente + [(a, b, -zl, zl)], bocas, y)
    for s in (1, -1):                              # torniquetes a los dos lados de la puerta
        t = px + s * 5.6
        z = -zl + .6
        while z < zl - .4:
            E.pon(TORNO, t - .6, t + .6, z - .13, z + .13, y, y + 1.02, 1)
            z += 1.12
    E.pon(BOLETERIA, px - 1.8, px + 1.8, -1.1, 1.1, y, y + 2.6)
    for s in (1, -1):
        for w in (1, -1):
            E.pon(MAQUINA, px + s * 3.4 - .4, px + s * 3.4 + .4, w * 2.2, w * 2.8, y, y + 1.85)
    for x in np.arange(a + 3, b - 2, 10.5):
        for w in (1, -1):
            if all(l.distance(shapely.Point(x, w * 6.2)) > h + .7 for l, h in E.calles):
                E.pon(COLUMNA, x - .24, x + .24, w * 5.9, w * 6.4, E.suelo(x, w * 6.2) - .6, y - .32)
    return [], dict(entrepiso=(round(a), round(b)), puente=round(px), alto=round(y, 1))


def construye(E, c, punto_s):
    """La obra de una de las trece. punto_s: metro del eje en el que cae el punto de la estacion del dato, desde el que se cuentan las medidas de arriba."""
    X = lambda x: x + E.s - punto_s
    n = E.n_ = E.q["name"]
    if n in SUPERFICIE:
        return _superficie(E, c, X)
    if n == "San Borja Sur":
        return _dos_edificios(E, c, X)
    if n == "Atocongo":
        return _entrepiso(E, c, X)
    def separa(l):
        """Dos escaleras del mismo lado que arrancan espalda con espalda comparten rellano en el dato: aqui necesita cada una el suyo."""
        l = [list(q) for q in l]
        for w in (1, -1):
            m = sorted((q for q in l if q[0] == w), key=lambda q: q[1])
            for p, q in zip(m, m[1:]):
                if p[2] < 0 < q[2] and q[1] - p[1] < 4.6:
                    c_ = (p[1] + q[1]) / 2
                    p[1], q[1] = c_ - 2.3, c_ + 2.3
                largo = 2 * (E.R - E.suelo((p[1] + q[1]) / 2, w * 6)) / PEND + 3.0
                if p[2] > 0 > q[2] and q[1] - p[1] < largo:    # bajan la una hacia la otra: que los dos pies no se pisen
                    c_ = (p[1] + q[1]) / 2
                    p[1], q[1] = max(c_ - largo / 2, E.A - E.H + 2.2), min(c_ + largo / 2, E.A + E.H - 2.2)
        return [tuple(q) for q in l]
    frentes = {"La Cultura": (-1, 1), "Angamos": (-1,), "Cabitos": (1,), "Ayacucho": (1,), "Jorge Chávez": (1,)}[n]
    if n == "Jorge Chávez":                        # el dato no trae ninguna: dos por anden, al norte de la avenida Antares, como en Ayacucho (estimado)
        tops = [(w, X(x), d, False, False) for w in (1, -1) for x, d in ((23.0, 1), (62.0, -1))]
    elif n == "Ayacucho":                          # la sala queda al norte de la avenida; las del sur son de emergencia
        tops = [q for q in _tops(E, c) if q[1] > X(38)]
        tops = [(w, x, d, False, False) for w, x, d, _, _ in tops]
    elif n == "Cabitos":
        tops = [q for q in _tops(E, c) if q[1] > X(-56)]
    else:
        tops = [q for q in _tops(E, c)]
    return e_._dos_niveles(E, c, separa(tops), _sala_frontal(frentes), n in ("La Cultura", "Ayacucho", "Jorge Chávez"))
