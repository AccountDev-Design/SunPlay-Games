#!/usr/bin/env python3
"""Tercera parte: viste la ciudad de un territorio.   TERRITORIO=este vestir.py ciudad.pkl vestida.pkl [REGISTRO]

  acabado de cada calle, estilo y planta baja de cada edificio, locales donde se entra, establecimientos con su nombre, muros y letreros.

Cada territorio se viste por separado, con sus propios numeros al azar: anadir uno no cambia ni una casa de los demas. mundo.py junta los territorios vestidos y
escribe las paginas. REGISTRO: carpeta donde dejar el catalogo de establecimientos."""
import collections
import math
import pickle
import pathlib
import re
import sys
import time

import numpy as np
import shapely
import shapely.errors
import shapely.ops
import shapely.prepared
from scipy.spatial import cKDTree
from shapely import LineString, Point, Polygon, STRtree

import linea1
import locales
import lugares
from territorios import CLAVE
from comun import CELL, D, E0, GX, GZ, HC, N0, NHX, NHZ, SECTOR, SUB, W, Relief, smooth

T0 = time.time()
say = lambda *a: print(f"[{time.time() - T0:5.1f}]", *a, flush=True)
C = pickle.load(open(sys.argv[1], "rb"))
B, H, nodes, ny, edges, prof, trim, hulls, node_r, signal, arms, zone, hood, casa, axis = (C[k] for k in "B H nodes ny edges prof trim hulls node_r signal arms zone hood casa axis".split())
P = B["P"]
shapely.prepare(P)
G = Relief(H)
G_WILD, G_ROCK, G_ROAD, G_CROSS, G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE, G_WATER, G_BUILDING, G_RURAL, G_SAND, G_FOREST, G_LIMIT, G_PITCH = range(16)
M_STREET, M_AVENUE, M_ASPHALT, M_CROSSWALK, M_SIDEWALK, M_PLAZA, M_PARK, M_YARD, M_CONCRETE, M_RURAL, M_CURB, M_QUAY, M_PARAPET, M_PITCH, M_ONEWAY, M_STEPS = range(16)
STYLES = "Tower Twin Octagon Fins Cross Slab Corner Deco Motel Walkup Row House Bungalow Villa Court Mall Shops Hotel Hospital Civic Warehouse Factory Tanks Garage Office Church Hangar Terminal Control Stilt Gas Lookout Kiosk Boatyard Casa Precaria Colegio Estacion Mercado Muro Templo Casona Republicano Catedral Palacio Acho Galeria Monumento".split()
ST = {n: i for i, n in enumerate(STYLES)}
Z_CENTRO, Z_FINAN, Z_RESID, Z_LADERA, Z_PLAYA, Z_INDUS, Z_BOSQUE, Z_CERRO, Z_AGUA, Z_PARQUE = range(10)
SPEED = {0: 22.0, 1: 15.5, 2: 14.0, 3: 12.0, 4: 9.0, 5: 7.0, 6: 8.0}
E, N = len(edges), len(nodes)
line = np.array([e["l"] for e in edges])
length = shapely.length(line)
hw, sw, K = np.array([e["hw"] for e in edges]), np.array([e["sw"] for e in edges]), np.array([e["k"] for e in edges])
vel = np.array([min(SPEED[k], 4.2 + 7.2 * max(0.0, float(h) - 2.2)) for k, h in zip(K, hw)])   # por un pasaje de 4,6 m se va despacio: el GPS y el trafico lo evitan si hay otra calle
CZ, CX = zone.shape
zone_at = lambda x, z: int(zone[min(CZ - 1, max(0, int(z / SUB))), min(CX - 1, max(0, int(x / SUB)))])
secof = lambda x, z: int(min(GZ - 1, max(0, z // SECTOR))) * GX + int(min(GX - 1, max(0, x // SECTOR)))
pieces = lambda g, least=.05: [p for p in getattr(g, "geoms", [g]) if p.geom_type == "Polygon" and p.area > least]

for k_ in ("bench", "bus_stop", "power_tower", "water_tower"):
    B["infra"][k_] = [(g.centroid, n) for g, n in B["infra"].get(k_, [])]

# ---- 1. Calles: acabado, vereda y duenos -------------------------------------------------------------------------------------
midp = shapely.get_coordinates(shapely.line_interpolate_point(line, .5, normalized=True))
grade = np.array([np.abs(np.gradient(y, s)).max() if len(s) > 1 else 0 for s, y in prof])
ezone = np.array([zone_at(*q) for q in midp])
kerb = (sw >= .85) & (K <= 4) & (ezone != Z_LADERA) & (ezone != Z_CERRO) & (grade < .17)     # con vereda levantada
r = np.random.default_rng(3).random(E)
paved = np.array([e["paved"] or "" for e in edges])
dirt = np.isin(paved, ["unpaved", "dirt", "gravel", "ground"]) | ((paved == "") & (K >= 4) & np.isin(ezone, (Z_LADERA, Z_CERRO)) & (r < .62)) | (K == 6)
def offset(l, s, o):
    L = l.length
    a, b = l.interpolate(max(0, s - .4)), l.interpolate(min(L, s + .4))
    p, k = l.interpolate(s), max(1e-6, math.hypot(b.x - a.x, b.y - a.y))
    return p.x + (b.y - a.y) / k * o, p.y - (b.x - a.x) / k * o


e_tree = STRtree(line)
LK = {"park": (M_PARK, G_PARK), "pitch": (M_PITCH, G_PITCH), "school": (M_CONCRETE, G_CONCRETE), "plaza": (M_PLAZA, G_PLAZA), "cemetery": (M_PARK, G_PARK), "medical": (M_CONCRETE, G_CONCRETE), "retail": (M_CONCRETE, G_CONCRETE)}
land = [(k, g, n) for k, g, n in B["land"] if k in LK and g.area > 25 and not (k == "park" and g.area > 400000)]
# Alrededor de las bocas de cada estacion, la berma es una explanada de losas: por alli se entra y se sale
NUEVAS_DESDE = C["metro"]["corte_sur"] if C["metro"] and "corte_sur" in C["metro"] else -1.0
for q in C["stations"]:
    m_ = q["s"]
    if m_ < NUEVAS_DESDE:
        continue
    land.append(("plaza", shapely.ops.substring(axis, q["anden"] - q["landen"] / 2 - 34, q["anden"] + q["landen"] / 2 + 34).buffer(9, cap_style="flat"), "estacion"))
land.sort(key=lambda q: {"school": 0, "medical": 0, "retail": 0, "cemetery": 1, "park": 2, "plaza": 3, "pitch": 4}[q[0]])
l_tree = STRtree([g for _, g, _ in land])

def estilos_del_este():
    """Lo que distingue al valle del Rimac de San Juan de Lurigancho. Sale de la forma y el sitio de cada planta, que son del dato; el tipo es estimado.

      casa huerta   Huachipa, Carapongo, Nana, Chaclacayo y Chosica: plantas sueltas, con jardin alrededor -> Villa, Bungalow, House
      multifamiliar plantas medianas con cinco pisos o mas en el dato, o `apartments` -> Slab, Walkup
      fabrica       poligonos industriales de Ate, Santa Anita y Cajamarquilla -> Factory, Tanks, Warehouse de varias alturas"""
    global style, fl
    q = np.random.default_rng(150118)
    d1, d2, d3 = q.random(M), q.random(M), q.random(M)
    vecinas = np.array([len(v) for v in cKDTree(np.column_stack([x, z])).query_ball_point(np.column_stack([x, z]), 26, workers=4)])
    casa_ = (style == ST["Casa"]) | (style == ST["Precaria"])
    sl = Relief(np.hypot(*np.gradient(H, HC)))(x, z)
    medidas = (np.minimum(w_, d_) > 6.5) & (area > 62) & (area < 480)
    suelta = casa_ & medidas & (vecinas <= 9) & ~ave & (sl < .22) & (hz != Z_INDUS) & (cls != "roof")
    k = suelta & (d1 < .82)
    style[k] = np.where((area > 130) & (d2 < .5), ST["Villa"], np.where(d2 < .72, ST["House"], ST["Bungalow"]))[k]
    fl[k] = np.where(style == ST["Bungalow"], 1, 2)[k]
    bloque = (casa_ & (fl >= 5) & (area > 110)) | (np.isin(cls, ["apartments", "residential"]) & (area > 130))
    style[bloque] = np.where(np.maximum(w_, d_) > 22, ST["Slab"], ST["Walkup"])[bloque]
    fl[bloque] = np.maximum(fl, np.where(d3 < .5, 5, 4))[bloque]
    fab = (hz == Z_INDUS) & (area > 420) & (style == ST["Warehouse"])
    style[fab & (d2 < .24)] = ST["Factory"]
    style[(cls == "silo") | (fab & (d2 > .97) & (area < 1500))] = ST["Tanks"]
    fl[fab] = np.where(d3 < .3, 1, np.where(d3 < .85, 2, 3))[fab]
    say("propios del este:", dict(collections.Counter(STYLES[i] for i in style[k | bloque | fab])))


HITO = {}                                          # edificio -> nombre: los que tienen un aspecto propio
# Hitos de Lima centro. La planta y el sitio, de OpenStreetMap; la forma, la suya a grandes rasgos (src/fachadas.cpp); alturas, del dato o estimadas.
# nombre en el dato: (estilo, plantas, color)      color: 0 piedra, 1 amarillo ocre, 2 blanco, 3 gris, 4 rosa, 5 azul
HITOS = {"Catedral de Lima": ("Catedral", 5, 0), "Palacio de Gobierno": ("Palacio", 3, 0), "Palacio Municipal de Lima": ("Palacio", 3, 1), "Museo del Palacio Arzobispal de Lima": ("Palacio", 3, 4),
         "Palacio Legislativo del Perú": ("Palacio", 3, 2), "Palacio de Justicia": ("Palacio", 4, 0), "Museo de Arte de Lima": ("Palacio", 2, 2), "Casa de correos y telégrafos": ("Palacio", 2, 1), "Estación de Desamparados": ("Palacio", 2, 1),
         "Gran Hotel Bolivar": ("Republicano", 6, 2), "Teatro Municipal de Lima": ("Palacio", 2, 0), "Palacio de Torre Tagle": ("Casona", 2, 0), "Gran Biblioteca Pública de Lima": ("Palacio", 3, 0), "Edificio Palacio": ("Republicano", 7, 1),
         "Iglesia de San Francisco de Asís": ("Catedral", 4, 1), "Basílica del Santísimo Rosario": ("Catedral", 4, 4), "Basílica de San Pedro": ("Catedral", 4, 2), "Iglesia de la Merced": ("Catedral", 4, 0), "Iglesia y Convento San Agustín": ("Catedral", 4, 3),
         "Iglesia de Las Nazarenas": ("Catedral", 3, 2), "Basílica Santuario Santa Rosa de Lima": ("Catedral", 3, 0), "Iglesia de Nuestra Señora de Copacabana": ("Catedral", 3, 1), "Iglesia de Santa Clara": ("Catedral", 3, 1), "Iglesia de Santa Liberata": ("Catedral", 3, 1),
         "Iglesia Las Trinitarias": ("Catedral", 3, 2), "Iglesia de la Buenamuerte": ("Catedral", 3, 1), "Iglesia de Nuestra Señora de Guadalupe": ("Catedral", 3, 3)}
# Los que el dato trae sin nombre en la planta, con el punto que da el lugar: longitud, latitud, superficie minima
HITOS_EN = [("Plaza de Toros de Acho", -77.02327, -12.04142, 2500, "Acho", 3, 1), ("Convento de los Descalzos", -77.02449, -12.03345, 3000, "Casona", 2, 2), ("Quinta de Presa", -77.0326, -12.0362, 200, "Casona", 2, 4), ("Iglesia de San Lázaro", -77.0287, -12.0406, 250, "Catedral", 3, 1)]
# A que plaza dan la cara (longitud, latitud del centro de la plaza): de sus cuatro lados, el que mas mira hacia ella. Los demas, a la calle mas cercana
MIRA = {**dict.fromkeys(("Catedral de Lima", "Palacio de Gobierno", "Palacio Municipal de Lima", "Museo del Palacio Arzobispal de Lima"), (-77.0305, -12.0459)), "Gran Hotel Bolivar": (-77.0348, -12.0515),
        "Palacio Legislativo del Perú": (-77.0266, -12.0485), "Palacio de Justicia": (-77.0358, -12.0560), "Museo de Arte de Lima": (-77.0370, -12.0590)}


def estilos_del_centro():
    """Lo que distingue a Lima centro. Zonas: dato abierto. Que casa concreta lleva balcon: estimado.

      casona        Cercado antiguo, Barrios Altos y el Rimac viejo: dos plantas altas, portada y balcon de cajon de madera
      republicano   los ejes del 1900 (Nicolas de Pierola, plaza San Martin, Grau, Alfonso Ugarte): cuatro a ocho plantas, cornisas y portales
      galeria       Gamarra (el poligono comercial de OpenStreetMap), Mesa Redonda y Mercado Central: galerias de cuatro a siete plantas
      fabrica       Argentina, Colonial y Materiales -> Factory, Tanks, Warehouse
      multifamiliar plantas medianas con cuatro pisos o mas -> Slab, Walkup"""
    global style, fl, look
    from comun import xz
    q = np.random.default_rng(150101)
    d1, d2, d3, d4 = q.random(M), q.random(M), q.random(M), q.random(M)
    zona = lambda *c: shapely.contains_xy(Polygon(xz(np.array(c))), x, z)
    damero = zona((-77.0432, -12.0455), (-77.0405, -12.0412), (-77.0330, -12.0418), (-77.0240, -12.0446), (-77.0225, -12.0500), (-77.0262, -12.0560), (-77.0345, -12.0575), (-77.0418, -12.0560))
    altos = zona((-77.0240, -12.0446), (-77.0165, -12.0432), (-77.0125, -12.0475), (-77.0135, -12.0530), (-77.0262, -12.0560), (-77.0225, -12.0500))
    viejo = zona((-77.0345, -12.0395), (-77.0335, -12.0345), (-77.0235, -12.0325), (-77.0205, -12.0395), (-77.0225, -12.0425), (-77.0330, -12.0415))
    mesa = zona((-77.0278, -12.0478), (-77.0235, -12.0487), (-77.0232, -12.0535), (-77.0270, -12.0528))
    gamarra = np.zeros(M, bool)
    for k, g, n in C["B"]["land"]:
        if k == "retail" and "Gamarra" in n:
            shapely.prepare(g)
            gamarra |= shapely.contains_xy(g, x, z)
    casa_ = (style == ST["Casa"]) | (style == ST["Precaria"])
    sabe = np.asarray(casa["floors"]) > 0
    anc = np.minimum(w_, d_) > 4.2
    historico = damero | altos | viejo
    grande = casa_ | np.isin(style, [ST[n] for n in ("Corner", "Shops", "Walkup", "Mall", "Office", "Warehouse")])
    k = historico & casa_ & row & anc & (area > 42) & (fl <= 3) & (d1 < np.where(damero, .74, np.where(viejo, .60, .56)))
    style[k] = ST["Casona"]
    fl[k] = np.where(d2 < np.where(damero, .9, .72), 2, 1)[k]
    look[k] = (d3 * 6).astype(int)[k] | np.where(d4 < .62, 2, 3)[k] << 3      # color de la fachada, y comercio o puerta abajo
    r_ = (damero | (historico & ave)) & grande & row & (area > 130) & (np.minimum(w_, d_) > 8) & ~k & ~school & (d1 < .8)
    style[r_] = ST["Republicano"]
    fl[r_] = np.clip(np.where(d2 < .3, 3, np.where(d2 < .65, 4, np.where(d2 < .88, 6, 8))) + ave, 3, 9)[r_]
    look[r_] = (d3 * 6).astype(int)[r_] | 2 << 3
    gal = (gamarra & (area > 55) & grande & (d1 < .86)) | (mesa & (area > 90) & grande & ~k & ~r_ & (d1 < .6))
    style[gal] = ST["Galeria"]
    fl[gal] = np.where(area < 120, 4, np.where(d2 < .3, 4, np.where(d2 < .6, 5, np.where(d2 < .85, 6, 7))))[gal]
    look[gal] = (d3 * 6).astype(int)[gal] | 2 << 3
    bloque = ~k & ~r_ & ~gal & ((casa_ & (fl >= 4) & (area > 110)) | (np.isin(cls, ["apartments", "residential"]) & (area > 130)))
    style[bloque] = np.where(np.maximum(w_, d_) > 22, ST["Slab"], ST["Walkup"])[bloque]
    fl[bloque] = np.maximum(fl, np.where(d3 < .5, 5, 4))[bloque]
    fab = (hz == Z_INDUS) & (area > 420) & (style == ST["Warehouse"])
    style[fab & (d2 < .24)] = ST["Factory"]
    style[(cls == "silo") | (fab & (d2 > .97) & (area < 1500))] = ST["Tanks"]
    fl[fab] = np.where(d3 < .3, 1, np.where(d3 < .85, 2, 3))[fab]
    conocido = sabe & ~k & ~school & (np.asarray(casa["floors"]) >= 7) & (area > 120)      # torres que constan en el dato
    style[conocido] = np.where(np.asarray(casa["floors"]) >= 14, ST["Tower"], ST["Slab"])[conocido]
    fl[conocido] = np.clip(np.asarray(casa["floors"]), 7, 34)[conocido]
    nombres = [n.strip() for n in casa["name"]]
    for i, n in enumerate(nombres):
        if n in HITOS and area[i] > 150:
            st_, f_, c_ = HITOS[n]
            style[i], fl[i], look[i] = ST[st_], f_, c_ | 1 << 3
            HITO[i] = n
    for n, lo, la, am, st_, f_, c_ in HITOS_EN:
        p = xz(np.array([(lo, la)]))[0]
        d = np.hypot(x - p[0], z - p[1]) + 1e4 * (area < am) + 1e4 * np.isin(np.arange(M), list(HITO))
        i = int(np.argmin(d))
        if d[i] > 75:
            say("HITO SIN EDIFICIO:", n, round(float(d[i])))
            continue
        style[i], fl[i], look[i] = ST[st_], f_, c_ | 1 << 3
        HITO[i] = n
        if st_ == "Acho":
            w_[i] = d_[i] = 88.0
    for i, n in HITO.items():
        if n in MIRA:
            p = xz(np.array([MIRA[n]]))[0] - (x[i], z[i])
            f = max(((fx[i], fz[i]), (fz[i], -fx[i]), (-fx[i], -fz[i]), (-fz[i], fx[i])), key=lambda f: f[0] * p[0] + f[1] * p[1])
            if abs(f[0] * fx[i] + f[1] * fz[i]) < .5:
                w_[i], d_[i] = d_[i], w_[i]
            fx[i], fz[i] = f
    say("propios de Lima centro:", dict(collections.Counter(STYLES[i] for i in style[k | r_ | gal | bloque | fab])), "hitos", len(HITO), sorted(set(HITOS) - set(HITO.values())))


def estilos_del_sur():
    """Lo que distingue a los siete distritos por los que la Linea 1 llega a Villa El Salvador. El sitio, la planta y el distrito son del dato; que casa es de cada tipo, estimado.

      San Borja, Surco       chales con jardin delantero y edificios de departamentos de cinco a doce plantas en las avenidas
      Surquillo, San Luis    casa de dos y tres plantas pegada a la vereda, y multifamiliares
      San Juan de Miraflores, Villa Maria del Triunfo    casa de ladrillo en el llano; en los cerros, vivienda precaria
      Villa El Salvador      manzanas regulares de casas bajas, muchas a medio levantar, y el Parque Industrial -> Factory, Warehouse"""
    global style, fl, look
    q = np.random.default_rng(150142)
    d1, d2, d3, d4 = q.random(M), q.random(M), q.random(M), q.random(M)
    en = {}
    for n, g in C["distritos"].items():
        shapely.prepare(g)
        en[n] = shapely.contains_xy(g, x, z)
    casa_ = (style == ST["Casa"]) | (style == ST["Precaria"])
    sabe = np.asarray(casa["floors"]) > 0
    jardin = en["San Borja"] | en["Santiago de Surco"]
    llano_ = en["San Luis"] | en["Surquillo"]
    medidas = (np.minimum(w_, d_) > 6.0) & (area > 62) & (area < 520)
    k = jardin & casa_ & medidas & ~ave & (d1 < .78)
    style[k] = np.where((area > 130) & (d2 < .62), ST["Villa"], ST["House"])[k]
    fl[k] = np.where(d3 < .8, 2, 3)[k]
    torre = (jardin | llano_) & (casa_ | (style == ST["Walkup"])) & ~k & (area > 150) & (np.minimum(w_, d_) > 9) & (ave | sabe | (d1 < .30))
    fl[torre] = np.where(sabe, np.clip(np.asarray(casa["floors"]), 3, 24), np.where(ave, 6, 4) + (d2 * 5).astype(int))[torre]
    style[torre] = np.where(fl >= 12, ST["Tower"], np.where((fl >= 6) | (np.maximum(w_, d_) > 22), ST["Slab"], ST["Walkup"]))[torre]
    pinta = (jardin | llano_) & casa_ & ~k & ~torre          # aqui casi todo esta tarrajeado y pintado
    style[pinta] = ST["Casa"]
    look[pinta] = np.where(d4 < .72, 1, np.where(d4 < .9, 2, 3))[pinta] | look[pinta] & ~7
    bloque = ~k & ~torre & ((casa_ & (fl >= 5) & (area > 110)) | (np.isin(cls, ["apartments", "residential"]) & (area > 130)))
    style[bloque] = np.where(np.maximum(w_, d_) > 22, ST["Slab"], ST["Walkup"])[bloque]
    fl[bloque] = np.maximum(fl, np.where(d3 < .5, 5, 4))[bloque]
    ves = en["Villa El Salvador"] & (style == ST["Casa"])     # lotes de siete por veinte, de una o dos plantas y los fierros esperando
    fl[ves] = np.minimum(fl, np.where(d2 < .55, 2, np.where(d2 < .85, 1, 3)))[ves]
    fab = (hz == Z_INDUS) & (area > 260) & np.isin(style, [ST["Warehouse"], ST["Mall"], ST["Office"]])
    style[fab] = np.where(d2 < .22, ST["Factory"], ST["Warehouse"])[fab]
    style[(cls == "silo") | (fab & (d2 > .97) & (area < 1500))] = ST["Tanks"]
    fl[fab] = np.where(d3 < .45, 1, np.where(d3 < .9, 2, 3))[fab]
    say("propios del sur:", dict(collections.Counter(STYLES[i] for i in style[k | torre | bloque | fab])))


# ---- 2. Edificios: estilo, acabado y locales --------------------------------------------------------------------------------------
M = len(casa["x"])
x, z, w_, d_, fx, fz = (casa[k].copy() for k in ("x", "z", "w", "d", "fx", "fz"))
fl, cons, row, cedge = casa["floors"].astype(int), casa["cons"], casa["row"], casa["edge"]
rng = np.random.default_rng(77)
seed = rng.integers(1, 65536, M)
area = w_ * d_
hz = zone[np.clip((z / SUB).astype(int), 0, CZ - 1), np.clip((x / SUB).astype(int), 0, CX - 1)]
r1, r2 = rng.random(M), rng.random(M)
style = np.full(M, ST["Casa"])
light = (cons < .42) & (r1 < .55 - cons) & (fl == 1)
style[light] = ST["Precaria"]
# Acabado: 0 ladrillo visto, 1 tarrajeado y pintado, 2 fachada pintada y costados de ladrillo, 3 mayolica
fin = np.where(r2 < .10 + .42 * cons, 1, np.where(r2 < .30 + .62 * cons, 2, 0))
fin = np.where((cons > .75) & (r2 > .93), 3, fin)
ground_f = np.where(row & (K[cedge] <= 3) & (rng.random(M) < np.where(K[cedge] <= 2, .62, .30)), 2, np.where(row & (w_ > 5) & (rng.random(M) < .38), 1, np.where(rng.random(M) < .4, 3, 0)))
look = fin | ground_f << 3
cls = np.array([c or "" for c in casa["cls"]])
school = np.isin(cls, ["school", "kindergarten", "college", "university"])
for k, g, n in land:
    if k == "school":
        c = np.nonzero((np.abs(x - g.centroid.x) < 300) & (np.abs(z - g.centroid.y) < 300))[0]
        school[c[shapely.contains_xy(g, x[c], z[c])]] = True
style[school & (area > 40)] = ST["Colegio"]
fl[school] = np.clip(fl[school], 1, 3)
large = (area > 420) & ~school
indus = hz == Z_INDUS
style[large] = np.where(indus | (r1 < .55), ST["Warehouse"], np.where(r1 < .8, ST["Mall"], ST["Office"]))[large]
fl[large] = np.where(style == ST["Warehouse"], np.clip(fl, 1, 2), np.clip(fl, 2, 4))[large]
style[np.isin(cls, ["church", "chapel", "temple"]) & (area > 60)] = ST["Church"]
style[np.isin(cls, ["industrial", "warehouse"])] = ST["Warehouse"]
style[(cls == "hospital")] = ST["Hospital"]
fl[cls == "hospital"] = np.clip(fl, 3, 6)[cls == "hospital"]
ave = row & (K[cedge] <= 2) & (area > 70) & (np.minimum(w_, d_) > 6) & (style == ST["Casa"])
tall = ave & (rng.random(M) < .22)                  # en las avenidas, edificios de mas plantas con negocio abajo
style[tall] = np.where(r1 < .5, ST["Corner"], np.where(r1 < .75, ST["Shops"], ST["Walkup"]))[tall]
fl[tall] = np.clip(fl + 1, 2, 6)[tall]
if CLAVE != "sjl":
    B["places"], lejos_ = lugares.limpia(B["places"])
    say("nombres que dicen ser de otro distrito, fuera:", lejos_)
markets = [p for p in B["places"] if p["conf"] > .55 and "mercado" in p["name"].lower() and not any(q in p["name"].lower() for q in ("negros", "libre", "super"))]
for p in markets:
    d = np.hypot(x - p["x"], z - p["z"])
    c = np.nonzero((d < 60) & (area > 180))[0]
    if len(c):
        i = c[np.argmin(d[c])]
        style[i], fl[i] = ST["Mercado"], 1
if CLAVE == "este":
    estilos_del_este()
elif CLAVE == "centro":
    estilos_del_centro()
elif CLAVE == "sur":
    estilos_del_sur()
sign = np.zeros(M, int)
gone = np.zeros(M, bool)
# Estaciones: cada una con el largo, los andenes y las cubiertas que tiene de verdad (linea1.estaciones)
stations = []
for n_, e_ in enumerate(C["stations"]):
    s = e_["s"]
    a, b = np.array(axis.interpolate(s - 20).coords[0]), np.array(axis.interpolate(s + 20).coords[0])
    u = (b - a) / np.hypot(*(b - a))
    q = np.array(axis.interpolate(s).coords[0])
    y = float(np.interp(s, *C["rail"]))
    k = e_["largo"] / 2 - 9.0                          # pie de la escalera, como Tren::entrada
    d0 = np.array(axis.interpolate(s - k + 1).coords[0]) - np.array(axis.interpolate(s - k - 1).coords[0])
    d0 /= np.hypot(*d0)
    pie = np.array(axis.interpolate(s - k).coords[0]) + np.array([d0[1], -d0[0]]) * 6.3 - d0 * 4.2
    stations.append(dict(name=e_["name"], x=q[0], z=q[1], ux=u[0], uz=u[1], y=y, s=s, ex=float(pie[0]), ez=float(pie[1]), n=n_, largo=e_["largo"], landen=e_["landen"], anden=e_["anden"] - s, der=e_["der"], izq=e_["izq"], tope=e_.get("tope", 7.2), estilo=e_.get("estilo", 0), tipo=e_.get("tipo", 0), corre=e_.get("corre", 0.0)))
add = collections.defaultdict(list)


def extra(px, pz, w, d, f, st, floors, lk=0, sg=0, y=None):
    for k, v in dict(x=px, z=pz, w=w, d=d, fx=f[0], fz=f[1], st=ST[st], fl=floors, look=lk, sign=sg, y=y).items():
        add[k].append(v)


TODAS_EST, stations = stations, [q for q in stations if q["s"] > NUEVAS_DESDE]
for q in stations:
    extra(q["x"], q["z"], round(q["largo"]), 21, (q["uz"], -q["ux"]), "Estacion", 1, lk=q["n"], y=float(G(q["x"], q["z"])))
# Monumentos del centro: sitio, el centro de su plaza o la cima del cerro en el dato; alto en metros, estimado. (longitud, latitud, lado, alto, tipo, hacia donde mira)
MONUMENTOS = [("Pileta de la Plaza Mayor", "Plaza Mayor de Lima", 12, 7, 3, None), ("Monumento a San Martín", "Plaza San Martín", 12, 15, 1, (.49, -.87)), ("Monumento a Bolívar", "Plaza Bolívar", 9, 11, 1, (.91, .42)),
              ("Monumento al Dos de Mayo", "Plaza Dos de Mayo", 14, 22, 0, None), ("Monumento a Bolognesi", "Plaza Francisco Bolognesi", 13, 20, 0, None), ("Cruz del cerro San Cristóbal", (-77.0177, -12.0346), 9, 20, 2, None)]
MONU = []
if CLAVE == "centro":
    from comun import xz as xz_
    for n_, d_0, lado_, alto_, tipo_, mira_ in MONUMENTOS:
        if isinstance(d_0, str):
            a_, b_ = next(g for k, g, t in B["land"] if k == "plaza" and t == d_0).centroid.coords[0]
        else:                                          # el punto mas alto del relieve a menos de 160 m
            a_, b_ = xz_(np.array([d_0]))[0]
            a_, b_ = max(((a_ + i * 9, b_ + j * 9) for i in range(-18, 19) for j in range(-18, 19)), key=lambda q: float(G(*q)))
        s_ = (x - a_) ** 2 + (z - b_) ** 2 < (lado_ * .9) ** 2
        gone |= s_
        extra(a_, b_, lado_, lado_, mira_ or (0.0, 1.0), "Monumento", alto_, lk=tipo_, y=float(G(a_, b_)))
        MONU.append((n_, float(a_), float(b_)))
    say("monumentos", MONU)
if HITO:                                           # de una planta partida o repetida, solo queda el hito, y lo que se monta en el sobra
    for i in HITO:
        d = np.hypot(x - x[i], z - z[i])
        f_, r__ = np.array([fx[i], fz[i]]), np.array([fz[i], -fx[i]])
        u_, v_ = np.abs((x - x[i]) * r__[0] + (z - z[i]) * r__[1]), np.abs((x - x[i]) * f_[0] + (z - z[i]) * f_[1])
        encima = (d < 90) & (u_ < w_[i] / 2 + np.minimum(w_, d_) * .2) & (v_ < d_[i] / 2 + np.minimum(w_, d_) * .2)
        encima[list(HITO)] = False
        gone |= encima
pois, places, texts = locales.elegir(dict(x=x, z=z, w=w_, d=d_, fx=fx, fz=fz, fl=fl, row=row, style=style, area=area, gone=gone, sign=sign, edge=cedge, look=look, seed=seed), ST, B["places"], stations, G, K, cons, hz, CLAVE != "sjl")
suyos = {n for n, *_ in locales.PLACES}
andables = np.nonzero((K <= 4) & (sw >= .75))[0]
a_tree = STRtree(line[andables])


def vereda(nm, a, b):
    """Los sitios de la historia, en la vereda de la calle mas cercana: se puede llegar andando y en coche."""
    if nm not in suyos:
        return nm, a, b
    i = int(andables[int(a_tree.query_nearest(Point(a, b))[0])])
    l = line[i]
    s = float(np.clip(l.project(Point(a, b)), min(3, l.length / 2), max(l.length - 3, l.length / 2)))
    p, q, r = (np.array(l.interpolate(t).coords[0]) for t in (s, max(0, s - .5), min(l.length, s + .5)))
    d = (r - q) / max(1e-6, np.hypot(*(r - q)))
    lado = 1 if (a - p[0]) * d[1] - (b - p[1]) * d[0] > 0 else -1
    p = p + np.array([d[1], -d[0]]) * lado * (hw[i] + sw[i] * .5)
    return nm, float(p[0]), float(p[1])


places = [vereda(*q) for q in places]
# ---- 2b. Establecimientos con su nombre: del dato al edificio, y letreros (lugares.py) ----------------------------------------------------------------
from pyproj import Transformer
_inv = Transformer.from_crs(32718, 4326, always_xy=True)
lonlat = lambda a, b: _inv.transform(E0 + a, N0 - b)
extras_ = []
for k, g, n in B["land"]:                              # colegios con su terreno, de OpenStreetMap
    if k == "school" and n and g.area > 60:
        c = g.representative_point()
        extras_.append(dict(id="osm", name=n, cat="school", tax="", conf=1.0, x=c.x, z=c.y, addr="", src="OpenStreetMap", poly=g))
for n, c_, a, b in C["edificios"]:                      # edificios con nombre propio
    extras_.append(dict(id="osm", name=n, cat=c_ or "", tax="", conf=.99, x=a, z=b, addr="", src="OpenStreetMap"))
nums = lugares.numeracion(B["places"], "Jr. Júpiter", 105) if CLAVE == "sjl" else None
if nums:                                               # lo ha indicado el autor del juego con su direccion; el sitio sale de la numeracion de la calle
    extras_.insert(0, dict(id="autor", name="IASD Los Ángeles", cat="christian_place_of_worship", tax="", conf=1.0, x=nums[0][1], z=nums[0][2], addr="Jr. Júpiter 105", src="direccion indicada por el autor; sitio estimado por la numeracion"))
LUG, tirados = lugares.reune(B["places"], extras_)
ename = [edges[e]["name"] for e in cedge]
solido = ~gone & (sign == 0) & (row | (area > 200))
SITIO, MOTIVO = lugares.coloca(LUG, dict(x=x, z=z, w=w_, d=d_, fx=fx, fz=fz, fl=fl, row=row, area=area), ename, solido, K)
de_local = {}                                          # el establecimiento del dato que ya es un local donde se entra
if CLAVE != "sjl":
    for p in pois:
        if p["real"]:
            n_ = lugares.nucleo(p["name"]) - {"comisaria", "hospital"}
            for j, q in enumerate(LUG):
                if q["clase"] == locales.LETRA[p["kind"]] and math.hypot(q["x"] - x[p["i"]], q["z"] - z[p["i"]]) < 220 and n_ & lugares.nucleo(q["rot"]) and re.search("comisar" if p["kind"] == "police" else "hospital", q["rot"].lower()):
                    de_local[j] = p["i"]
                    SITIO[j], MOTIVO[j] = p["i"], "en su local, donde se entra"
say("lugares con nombre", len(LUG), "con edificio", int((SITIO >= 0).sum()), "descartados", dict(tirados))
for j_, (p, i) in enumerate(zip(LUG, SITIO)):
    if i < 0 or j_ in de_local:
        continue
    if i in HITO:
        sign[i] = 255
        continue
    k, casa_ = p["clase"], style[i] in (ST["Casa"], ST["Precaria"])
    if style[i] == ST["Precaria"]:
        style[i] = ST["Casa"]
    if k == "templo":
        if area[i] > 55 and casa_ and min(w_[i], d_[i]) > 5:
            style[i], fl[i] = ST["Templo"], 1
        look[i] = look[i] & 7
    elif k == "colegio":
        if area[i] > 150 and style[i] in (ST["Casa"], ST["Warehouse"], ST["Mall"], ST["Office"]):
            style[i], fl[i] = ST["Colegio"], int(np.clip(fl[i], 1, 4))
        elif casa_:
            look[i] = (look[i] & 7 or 1) if look[i] & 3 else 1   # pintado; con puerta y sin negocio
    elif k == "super" and area[i] > 260:
        style[i], fl[i] = ST["Mall"], int(np.clip(fl[i], 1, 4))
    elif k == "salud" and area[i] > 420:
        style[i], fl[i] = ST["Hospital"], int(np.clip(fl[i], 2, 6))
    elif k == "grifo" and area[i] > 90:
        style[i], fl[i] = ST["Gas"], 1
    elif k == "mercado" and area[i] > 260:
        style[i], fl[i] = ST["Mercado"], 1
    elif k in ("servicio", "institucion", "salud"):
        look[i] = look[i] & 7 | (2 if k == "salud" else look[i] >> 3 & 3) << 3
    elif casa_:
        look[i] = look[i] & 7 | 2 << 3                 # planta baja de negocio
    sign[i] = 255                                      # lleva letrero propio: no se le pone el de relleno
# Muros: los que trae el dato, el cerco de cada colegio y el del patio de maniobras. Donde ya hay casa, calle o puerta, no
muros = [(g if g.geom_type != "Polygon" else g.exterior, 0) for g, _ in B["infra"]["wall"]]
muros += [(q.exterior, 1) for k, g, n in B["land"] if k == "school" and g.area > 250 for q in pieces(g, 200)]
patio_ = [g for k, g, n in B["land"] if n == "Patio de Maniobras Bayóvar"]
assert patio_ or CLAVE != "sjl", "falta el terreno del patio de maniobras"
muros += [(q.exterior, 2) for g in patio_ for q in pieces(g)]
solidas = STRtree(shapely.polygons([[(x[i] + sx * fz[i] * w_[i] / 2 + sz * fx[i] * d_[i] / 2, z[i] - sx * fx[i] * w_[i] / 2 + sz * fz[i] * d_[i] / 2) for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for i in range(M)]))
vivas = np.nonzero(~gone)[0]
corr = linea1.corredor(C["metro"], C["stations"]) if C["metro"] else Polygon()
nm_, muro_de, portones = 0, {}, 0
puertas = STRtree([q for q, _ in B["infra"]["gate"]])
for g, tipo in muros:
    libre = g.simplify(.6)
    if not shapely.contains(P, libre):
        continue
    cerco, largo_ = libre.is_ring, libre.length
    for i in puertas.query(libre.buffer(2)):               # las puertas que trae el dato
        libre = shapely.difference(libre, puertas.geometries[i].buffer(2.1))
    for i in [i for i in e_tree.query(libre.buffer(9)) if K[i] <= 5]:   # con el remate redondo: una calle que muere en un muro es una entrada
        libre = shapely.difference(libre, line[i].buffer(hw[i] + min(.9, sw[i]) + .2))
    casas_ = [solidas.geometries[i] for i in solidas.query(libre.buffer(1.2)) if not gone[i]]
    if cerco and tipo != 2 and libre.length > largo_ - 2:  # cerrado del todo: el porton, en el punto libre mas cercano a una calle
        q = shapely.line_interpolate_point(g, np.arange(1, largo_, 1.5))
        lejos = shapely.distance(q, line[e_tree.query_nearest(q, all_matches=False)[1]]) + 1e3 * (shapely.distance(q, shapely.union_all(casas_)) < 2.6 if casas_ else 0)
        libre = shapely.difference(libre, q[int(np.argmin(lejos))].buffer(1.9))
        portones += 1
    for h_ in casas_:
        libre = shapely.difference(libre, h_.buffer(.35))
    libre = shapely.difference(libre, corr)
    for l in [q for q in getattr(shapely.line_merge(libre) if libre.geom_type == "MultiLineString" else libre, "geoms", [libre]) if q.geom_type in ("LineString", "LinearRing") and q.length > 2]:
        c = shapely.get_coordinates(l)
        for a, b in zip(c, c[1:]):
            L_ = math.dist(a, b)
            for j in range(max(1, math.ceil(L_ / 14))):
                n_ = max(1, math.ceil(L_ / 14))
                p, q = a + (b - a) * j / n_, a + (b - a) * (j + 1) / n_
                m_, t_ = (p + q) / 2, (b - a) / max(L_, 1e-6)
                if L_ / n_ < 1.0:
                    continue
                f_ = np.array([-t_[1], t_[0]])
                i = int(e_tree.query_nearest(Point(m_))[0])   # la cara pintada, hacia la calle
                w = np.array(line[i].interpolate(line[i].project(Point(m_))).coords[0]) - m_
                if f_ @ w < 0:
                    f_ = -f_
                muro_de.setdefault((id(g), tipo), []).append((float(np.hypot(*w)), len(add["x"]), m_, f_, L_ / n_))
                extra(m_[0], m_[1], L_ / n_, 1.0, f_, "Muro", 1, lk=tipo)
                nm_ += 1
say("muros:", nm_, "tramos; portones estimados:", portones)
keep = ~gone
POI_I = {p["i2"] for p in pois if p["i2"] >= 0}
cols = dict(x=x, z=z, w=w_, d=d_, fx=fx, fz=fz, st=style, fl=fl, look=look, sign=sign, seed=seed)
src_i = np.nonzero(keep)[0]
cols = {k: np.concatenate([v[keep], np.array(add[k]) if k in add else rng.integers(1, 65536, len(add["x"]))]) for k, v in cols.items()}
yset = np.concatenate([np.full(keep.sum(), np.nan), np.array([np.nan if v is None else v for v in add["y"]], float)])
M = len(cols["x"])
front = np.column_stack([cols["x"] + cols["fx"] * cols["d"] / 2, cols["z"] + cols["fz"] * cols["d"] / 2])
sidev = np.column_stack([cols["fz"], -cols["fx"]]) * (cols["w"] * .4)[:, None]
cy = np.max([G(front[:, 0] + sidev[:, 0] * k, front[:, 1] + sidev[:, 1] * k) for k in (-1, 0, 1)], axis=0)
# En ladera, el zocalo que baja hasta el terreno mide nueve metros como mucho (kZocalo, en src/fachadas.cpp): si el desnivel bajo la planta es mayor, la casa se entierra por arriba en vez de quedar en el aire
F0, R0 = np.column_stack([cols["fx"], cols["fz"]]), np.column_stack([cols["fz"], -cols["fx"]])
bajo = np.min([G(cols["x"] + (F0[:, 0] * cols["d"] * a + R0[:, 0] * cols["w"] * b) / 2, cols["z"] + (F0[:, 1] * cols["d"] * a + R0[:, 1] * cols["w"] * b) / 2) for a in (-1, 0, 1) for b in (-1, 0, 1)], axis=0)
hunde = cy > bajo + 8.2
cy = np.minimum(cy, bajo + 8.2)
say("en ladera muy inclinada, apoyadas mas abajo:", int(hunde.sum()))
cy = np.where(np.isnan(yset), cy, yset)
cs = np.array([secof(a, b) for a, b in zip(cols["x"], cols["z"])])
ex = (np.abs(cols["fz"]) * cols["w"] + np.abs(cols["fx"]) * cols["d"]) / 2
ez = (np.abs(cols["fx"]) * cols["w"] + np.abs(cols["fz"]) * cols["d"]) / 2
# Medianeras: un costado pegado a una casa igual de alta o mas no se ve nunca, y no se construye (bits 5, 6 y 7 de `look`)
F_ = np.column_stack([cols["fx"], cols["fz"]])
R_ = np.column_stack([cols["fz"], -cols["fx"]])
top = cy + np.where(cols["st"] == ST["Precaria"], 2.4, cols["fl"] * np.where(cols["st"] == ST["Casa"], 2.75, 3.2))
c_ = np.column_stack([cols["x"], cols["z"]])
hw_, hd_ = cols["w"][:, None] / 2, cols["d"][:, None] / 2
plana = np.isin(cols["st"], [ST[q] for q in ("Casa", "Precaria", "Walkup", "Corner", "Colegio", "Office", "Mall", "Warehouse")])
quads = shapely.polygons(np.stack([c_ + R_ * hw_ + F_ * hd_, c_ - R_ * hw_ + F_ * hd_, c_ - R_ * hw_ - F_ * hd_, c_ + R_ * hw_ - F_ * hd_], axis=1))
b_tree = STRtree(quads)
vivienda = np.nonzero(np.isin(cols["st"], [ST["Casa"], ST["Precaria"]]))[0]
tapado = 0
for bit, (n_, h_, t_, l_) in ((32, (R_, hw_, F_, hd_)), (64, (-F_, hd_, R_, hw_)), (128, (-R_, hw_, F_, hd_))):
    hid = np.ones(len(vivienda), bool)
    for q in (-.8, 0, .8):
        p_ = (c_ + n_ * (h_ + .7) + t_ * l_ * q)[vivienda]
        i, j = b_tree.query(shapely.points(p_), predicate="within")
        good = (j != vivienda[i]) & plana[j] & (top[j] >= top[vivienda[i]] - .1) & (cy[j] <= cy[vivienda[i]] + 1.2)
        ok = np.zeros(len(vivienda), bool)
        ok[i[good]] = True
        hid &= ok
    cols["look"][vivienda[hid]] |= bit
    tapado += int(hid.sum())
say("costados tapados por el vecino:", tapado, "de", 3 * len(vivienda))


def rect(i, grow=0.0):
    a, b = cols["w"][i] / 2 + grow, cols["d"][i] / 2 + grow
    f, r = np.array([cols["fx"][i], cols["fz"][i]]), np.array([cols["fz"][i], -cols["fx"][i]])
    c = np.array([cols["x"][i], cols["z"][i]])
    return [tuple(c + r * a * s + f * b * t) for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))]


rects = shapely.polygons([rect(i) for i in range(M)])
r_tree = STRtree(rects)
kerbed = np.zeros(M, bool)
near_e = np.concatenate([cedge[keep], np.zeros(M - keep.sum(), int)])
kerbed[:keep.sum()] = kerb[cedge[keep]]
say("edificios", M, collections.Counter(STYLES[i] for i in cols["st"]).most_common(14), "locales", len(pois), "lugares", len(places))

# ---- 2c. Letreros: x, z, y (centro del borde de abajo), giro, ancho, alto, clase, senas (1: por las dos caras, 2: con poste), texto ------------------------------
def revuelve(a, b=0):                                   # vi::hash
    h = (a * 2654435761 & 0xFFFFFFFF) ^ ((b + 0x9E3779B9 & 0xFFFFFFFF) * 2246822519 & 0xFFFFFFFF)
    h = (h ^ h >> 15) * 2246822519 & 0xFFFFFFFF
    return h ^ h >> 13


def semilla(i):                                        # la de Mundo::casa: con ella se sabe si el segundo piso vuela sobre la acera
    k = int(cs[i])
    px, pz = (int(np.clip(round((cols[c][i] - o) * 64), -32000, 32000)) for c, o in (("x", k % GX * SECTOR), ("z", k // GX * SECTOR)))
    return revuelve(int(cols["seed"][i]) | (px & 0xFFFF) << 16, pz & 0xFFFF)


LETREROS, nuevo = [], np.cumsum(keep) - 1
letrero = lambda a, b, y, yaw, w, h, k, sg, t: LETREROS.append((a, b, y, yaw, min(w, 15.9), min(h, 3.9), lugares.CL[k], sg, lugares.corto(t)))
inquilinos = collections.defaultdict(list)
en_muro = {}
if CLAVE != "sjl":
    for p in pois:
        inquilinos[int(nuevo[p["i"]])].append(dict(rot=p["name"], clase=locales.LETRA[p["kind"]]))
for j_, (p, i) in enumerate(zip(LUG, SITIO)):
    if j_ in de_local:
        continue
    g = p.get("poly")
    m_ = [q for q in (muro_de.get(j) for j in ((id(r), 1) for r, t in muros if t == 1 and g is not None and r.distance(g) < .01 and shapely.contains(g.buffer(1), r))) if q]
    m_ = sorted(q for l in m_ for q in l if q[4] > 4.5 and q[0] < 30)
    if m_:                                             # el nombre del colegio, pintado en su muro, en el pano mas cercano a la calle
        _, j, c, f, L_ = m_[0]
        w = min(L_ - .5, 8.5, 1.6 + .42 * len(p["rot"]))
        letrero(c[0] + f[0] * .16, c[1] + f[1] * .16, float(G(c[0], c[1])) + 1.35, math.atan2(f[0], f[1]), w, w / 8, p["clase"], 0, p["rot"])
        en_muro[p["rot"]] = 1
    elif i >= 0:
        inquilinos[int(nuevo[i])].append(p)
for i, l in inquilinos.items():
    f, r, W_, D_, y0, st_ = F_[i], R_[i], float(cols["w"][i]), float(cols["d"][i]), float(cy[i]), int(cols["st"][i])
    o, yaw, sd = c_[i] + f * D_ / 2, math.atan2(f[0], f[1]), semilla(i)
    vuela = st_ == ST["Casa"] and cols["fl"][i] > 1 and (sd >> 14 & 3) and W_ > 4 and (int(cols["look"][i]) >> 3 & 3)
    abajo = max(1, min(len(l), int(W_ / 4.2)))
    for n, p in enumerate(l):
        k, big = p["clase"], p["clase"] in ("super", "salud", "colegio", "mercado")
        if n < abajo:
            hueco = W_ / abajo
            u, tope = -W_ / 2 + hueco * (n + .5), hueco - .3
            if st_ == ST["Casa"]:
                y, d, alto = 2.27, .10, .46
                if W_ > 5.5 and abajo == 1 and int(cols["look"][i]) >> 3 & 3 == 2:   # sobre el escaparate
                    a_, b_ = W_ * .06, W_ * (.5 + .3 * (revuelve(sd, 9) >> 8) / 16777216)
                    u, tope = -W_ / 2 + (a_ + b_) / 2, b_ - a_
            elif st_ == ST["Gas"]:
                u, tope, y, d, alto = -W_ / 2 + W_ * .23, W_ * .44, 4.68, .06, .56
            elif st_ in (ST["Mall"], ST["Mercado"]):
                y, d, alto = 3.05, .18, 1.2 if st_ == ST["Mall"] else .8
            elif st_ in (ST["Shops"], ST["Corner"], ST["Office"]):
                y, d, alto = 3.12, .16, .62
            elif st_ == ST["Templo"]:
                y, d, alto = 2.78, .12, .55
            elif st_ == ST["Muro"]:
                continue
            else:
                y, d, alto = 2.85, .16, .8
        elif cols["fl"][i] > 1 and st_ == ST["Casa"]:
            u, tope, y, d, alto = 0, W_ - .4, 2.95 + .62 * (n - abajo), .64 if vuela else .10, .5
        else:
            continue
        w = min(tope, alto * 8, 1.1 + .30 * len(p["rot"]) * (alto / .46))
        if w < 1.1:
            continue
        q = o + r * u + f * d
        letrero(q[0], q[1], y0 + y, yaw, w, min(alto, max(.26, w / 5.2)), k, 0, p["rot"])
n_loc = len(LETREROS)
# Placas de calle en las esquinas: una por calle con nombre y cruce, paralela a la calle
CORTO = (("Avenida", "Av."), ("Jirón", "Jr."), ("Jiron", "Jr."), ("Calle", "Ca."), ("Pasaje", "Psje."), ("Prolongación", "Prol."))
for n in range(N):
    if len(arms[n]) < 3:
        continue
    visto = set()
    for e, end in arms[n]:
        t = edges[e]["name"]
        if not t or t in visto or K[e] > 4 or (sw[e] < .75 and hw[e] < 2.6):
            continue
        visto.add(t)
        l = line[e] if not end else LineString(list(line[e].coords)[::-1])
        s = min(l.length * .4, trim[e][end] + 1.2)
        a, b = offset(l, s, hw[e] + min(.8, sw[e] * .6))
        if (axis is not None and axis.distance(Point(a, b)) < 2) or not shapely.contains_xy(P, a, b):
            continue
        ix, iz = offset(l, s, 0)
        for q, c in CORTO:
            if t.startswith(q + " "):
                t = c + t[len(q):]
        letrero(a, b, float(G(a, b)) + 2.35, math.atan2(ix - a, iz - b), min(2.2, .55 + .085 * len(t)), .27, "calle", 3, t[:42])
n_cal = len(LETREROS) - n_loc
# Estaciones: el nombre en los dos andenes, en las dos bocas y por fuera, hacia cada calzada
def ocupa(q, s, lado):                                  # en ese punto del anden baja una escalera: el cerramiento se corre hacia dentro y no hay donde colgar el nombre
    x = -(s + q["anden"])
    return any(p[0] == q["n"] and p[1] in (2, 3) and p[7] + p[8] > -8 and np.sign(p[5] + p[6]) == lado and p[3] - 2.2 < x < p[4] + 2.2 for p in C["obra"])


for q in stations:
    en = lambda s: np.array(axis.interpolate(s).coords[0])
    for s in np.arange(-q["landen"] / 2 + 9, q["landen"] / 2 - 4, 26.0):
        for lado in (1, -1):
            a, b = en(q["s"] + q["anden"] + s), en(q["s"] + q["anden"] + s + .5)
            d = (b - a) / np.hypot(*(b - a))
            v = np.array([d[1], -d[0]]) * lado               # hacia fuera de la via
            if not C.get("obra") or not ocupa(q, s, lado):
                pass
            else:
                continue
            y = float(np.interp(q["s"] + q["anden"] + s, *C["rail"])) + 1.05
            borde = (q["izq"][1] if lado > 0 else -q["der"][1])
            m_ = a + v * (min(borde, q["tope"]) - .42)
            letrero(m_[0], m_[1], y + 1.75, math.atan2(-v[0], -v[1]), 3.4, .44, "estacion", 0, q["name"])
    for s in (() if q["tipo"] else (-q["largo"] / 2 + 14, q["largo"] / 2 - 14)):
        for lado in (1, -1):
            a, b = en(q["s"] + s), en(q["s"] + s + .5)
            d = (b - a) / np.hypot(*(b - a))
            v = np.array([d[1], -d[0]]) * lado
            m_ = a + v * ((q["izq"][1] if lado > 0 else -q["der"][1]) + .12)
            letrero(m_[0], m_[1], float(np.interp(q["s"] + s, *C["rail"])) + .1, math.atan2(v[0], v[1]), 9.6, 1.2, "estacion", 0, "Estación " + q["name"])
for p in C.get("obra", []):
    q = next((q for q in stations if q["n"] == p[0]), None)
    if q and p[1] == 18 and p[2] & 4 and p[6] - p[5] > 2:   # dinteles de estaciones_sur: se entra de frente, y el nombre se lee por fuera y por dentro
        n_ = np.array([-q["ux"], -q["uz"]])
        for s_ in (1, -1):
            m_ = np.array([q["x"], q["z"]]) + n_ * ((p[4] if s_ > 0 else p[3]) + .05 * s_) + np.array([-n_[1], n_[0]]) * (p[5] + p[6]) / 2
            letrero(m_[0], m_[1], q["y"] + p[7] + .12, math.atan2(n_[0] * s_, n_[1] * s_), min(5.8, p[6] - p[5] - .1), min(.7, p[8] - p[7] - .2), "estacion", 0, "Estación " + q["name"])
    if q is None or p[1] != 15:                         # estaciones.PORTICO
        continue
    lado = 1 if p[5] + p[6] > 0 else -1
    fuera_ = (p[6] if lado > 0 else p[5]) + .06 * lado
    n_ = np.array([-q["ux"], -q["uz"]])                 # hacia el norte por la via: el eje x de la obra
    m_, v = np.array([q["x"], q["z"]]) + n_ * (p[3] + p[4]) / 2 + np.array([-n_[1], n_[0]]) * fuera_, np.array([-n_[1], n_[0]]) * lado
    letrero(m_[0], m_[1], q["y"] + p[8] - .78, math.atan2(v[0], v[1]), 5.6, .7, "estacion", 0, "Estación " + q["name"])
import estaciones_sur
L1 = (set(linea1.NUEVAS) | set(estaciones_sur.NOMBRES) | {"Estacion La Cultura"}) if C.get("obra") else set()
for g, n in ([q for q in B["infra"].get("subway_station", []) if q[1] not in L1] if CLAVE != "sjl" else []):   # Linea 2: la senal de cada boca, junto a su calzada
    i = int(e_tree.query_nearest(g.centroid)[0])
    s = float(np.clip(line[i].project(g.centroid), 2, max(2, line[i].length - 2)))
    (a, b), (ix, iz) = offset(line[i], s, hw[i] + min(1.0, max(.5, sw[i] * .6))), offset(line[i], s, 0)
    letrero(a, b, float(G(a, b)) + 2.5, math.atan2(ix - a, iz - b), 3.4, .44, "estacion", 3, ("Estación " + n + (" L2" if n != "El Ángel" else " L1")))
    places.append(("Estación " + n, a, b))
say("letreros: de locales", n_loc, "placas de calle", n_cal, "de estaciones", len(LETREROS) - n_loc - n_cal)

# ---- 3. Catalogo y salida ---------------------------------------------------------------------------------------------------------
lugar_en = [0 if p["rot"] in en_muro else int(i) for p, i in zip(LUG, SITIO)]
motivo_de = ["en su muro" if p["rot"] in en_muro else m for p, m in zip(LUG, MOTIVO)]
if len(sys.argv) > 3:
    if CLAVE == "sjl":
        lugares.catalogo(pathlib.Path(sys.argv[3]) / "sjl_establecimientos.csv", LUG, lugar_en, motivo_de, tirados, lonlat)
    else:
        for n_, g in C["distritos"].items():
            shapely.prepare(g)
            k = [i for i, p in enumerate(LUG) if shapely.contains_xy(g, p["x"], p["z"])]
            f_ = re.sub(r"[^a-z]+", "_", lugares.llano(n_)).strip("_")
            lugares.catalogo(pathlib.Path(sys.argv[3]) / f"{f_}_establecimientos.csv", [LUG[i] for i in k], [lugar_en[i] for i in k], [motivo_de[i] for i in k], tirados, lonlat, n_)
index = np.cumsum(keep) - 1
hitos_ = [(n, float(x[i]), float(z[i])) for i, n in HITO.items()] if HITO else []
hitos_ += MONU
pickle.dump(dict(territorio=CLAVE, distritos=C.get("distritos") or {"San Juan de Lurigancho": P}, costura=C.get("costura", {}), P=P, H=H, nodes=nodes, edges=edges, trim=trim, hulls=hulls, node_r=node_r, signal=signal, arms=arms, zone=zone, hood=hood,
                 hoods=B["hoods"], infra=B["infra"], foot=B["foot"], water=B["water"], trees=B["trees"], land=land, terrenos=B["land"], places_raw=B["places"], origin=B["origin"], tren=C.get("tren", []), alto=C.get("alto") or {}, nalto=C.get("nalto"), puentes=C.get("puentes", []),
                 kerb=kerb, dirt=dirt, ezone=ezone, vel=vel, cols=cols, cy=cy, kerbed=kerbed, letreros=LETREROS, pois=pois, places=places, lug=LUG, lugar_en=lugar_en,
                 stations=TODAS_EST, axis=axis, mayores=C.get("mayores", []), obra=C.get("obra", []), tipo_via=C.get("tipo_via"), rail=C["rail"], pilar=C["pilar"], patio=C["patio"], metro=C["metro"], patio_g=patio_, hitos=hitos_), open(sys.argv[2], "wb"))
say("listo")
