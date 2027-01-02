#!/usr/bin/env python3
"""Registro de cobertura: que hay construido de cada distrito, calle, barrio, estacion y clase de lugar, y que falta.   cobertura.py build/lima CARPETA_DOCS

Sale de los mismos datos con los que se hace el mundo, asi que no puede decir mas de lo que hay. Escribe en docs/data, por distrito, calles y barrios; ademas,
lima_distritos.csv (los 50, hechos y pendientes), lima_puentes.csv y lima_metro.csv. Los establecimientos, uno a uno, los escribe vestir.py.

Los siete estados: 1 pendiente de investigacion, 2 identificado, 3 referencia verificada, 4 en construccion, 5 construido, 6 revisado, 7 completado. Nada esta en 7:
para eso haria falta comparar cada fachada con una fotografia."""
import collections
import csv
import hashlib
import pathlib
import pickle
import re
import sys

import numpy as np
import shapely

import comun
import correr
import estaciones
from comun import SUB
from territorios import DISTRITOS

L = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2]) / "data"
CLASE = {0: "autopista", 1: "avenida principal", 2: "avenida", 3: "colectora", 4: "calle", 5: "servicio", 6: "trocha"}
ARCHIVO = {"San Juan de Lurigancho": "sjl", "El Agustino": "el_agustino", "Santa Anita": "santa_anita", "Ate": "ate", "Lurigancho": "lurigancho", "Chaclacayo": "chaclacayo",
           "Lima": "lima", "Rímac": "rimac", "San Martín de Porres": "san_martin_de_porres", "La Victoria": "la_victoria"}


def escribe(n, cab, filas):
    with open(out / n, "w", newline="", encoding="utf8") as f:
        w = csv.writer(f)
        w.writerow(cab), w.writerows(filas)
    print(f"{n}: {len(filas)} filas")


def registro(clave, E, casa, hood, hoods, dist, resumen):
    """Calles y barrios de un distrito; `dist`: su poligono, o None si el territorio es ese distrito entero. Una calle que cruza la raya cuenta donde tiene su mitad."""
    m = shapely.get_coordinates(shapely.line_interpolate_point(np.array([e["l"] for e in E]), .5, normalized=True))
    casa = {k: np.asarray(casa[k]) for k in ("x", "z")}
    if dist is not None:
        shapely.prepare(dist)
        si = shapely.contains_xy(dist, m[:, 0], m[:, 1])
        E, m = [e for e, q in zip(E, si) if q], m[si]
        q = shapely.contains_xy(dist, casa["x"], casa["z"])
        casa = {k: v[q] for k, v in casa.items()}
    v = collections.defaultdict(lambda: [0.0, 0, 9, 0.0])
    sin = [0.0, 0]
    for e in E:
        l = e["l"].length
        if not e["name"]:
            sin[0] += l
            sin[1] += 1
            continue
        q = v[e["name"]]
        q[0] += l
        q[1] += 1
        q[2] = min(q[2], e["k"])
        q[3] += e["hw"] * 2 * l
    filas = [[n, CLASE[q[2]], f"{q[0] / 1000:.2f}", q[1], f"{q[3] / q[0]:.1f}", "5 construido", "trazado y nombre: OpenStreetMap; ancho: estimado entre fachadas y berma"] for n, q in sorted(v.items())]
    filas.append(["(sin nombre en los datos)", "todas", f"{sin[0] / 1000:.2f}", sin[1], "", "2 identificado", "se construyen, sin rotular: no se inventa un nombre"])
    escribe(f"{clave}_calles.csv", ["calle", "clase", "km", "tramos", "ancho_medio_m", "estado", "verificacion"], filas)
    nb = [n for n, *_ in hoods]
    en = lambda x, z: hood[np.clip((np.asarray(z) / SUB).astype(int), 0, hood.shape[0] - 1), np.clip((np.asarray(x) / SUB).astype(int), 0, hood.shape[1] - 1)]
    nc = np.bincount(en(casa["x"], casa["z"]), minlength=len(nb) + 1)
    he = en(m[:, 0], m[:, 1])
    km, con = np.bincount(he, [e["l"].length / 1000 for e in E], len(nb) + 1), np.bincount(he, [e["l"].length / 1000 if e["name"] else 0 for e in E], len(nb) + 1)
    with open(out / f"{clave}_establecimientos.csv", encoding="utf8") as f:
        L_ = list(csv.DictReader(f))
    p = comun.xz(np.array([(float(q["longitud"]), float(q["latitud"])) for q in L_]))
    hl = en(p[:, 0], p[:, 1])
    puesto = np.array([q["estado"] == "construido" for q in L_])
    a, b = np.bincount(hl[puesto], minlength=len(nb) + 1), np.bincount(hl[~puesto], minlength=len(nb) + 1)
    hay = [i for i in range(len(nb) + 1) if nc[i] + km[i] > 0]
    escribe(f"{clave}_barrios.csv", ["barrio", "km_de_calles", "km_con_nombre", "edificios", "establecimientos_construidos", "establecimientos_pendientes", "calles", "viviendas", "fachadas"],
            [[([""] + nb)[i] or "(sin barrio en los datos)", f"{km[i]:.1f}", f"{con[i]:.1f}", int(nc[i]), int(a[i]), int(b[i]), "5 construido", "5 construido (sitio y tamano del dato)", "2 identificado (aspecto estimado)"] for i in hay])
    resumen[clave] = dict(km=sum(q[0] for q in v.values()) / 1000 + sin[0] / 1000, nombre=sum(q[0] for q in v.values()) / 1000, calles=len(v), casas=int(nc.sum()), puestos=int(a.sum()), faltan=int(b.sum()), barrios=sum(i > 0 for i in hay),
                          clases=collections.Counter(q["clase"] for q in L_ if q["estado"] == "construido"))


STYLES = re.search(r'^STYLES = "([^"]+)"', (pathlib.Path(__file__).parent / "mundo.py").read_text(encoding="utf8"), re.M).group(1).split()
MODELO = {"Casa": "casa de ladrillo", "Precaria": "vivienda precaria", "House": "casa", "Bungalow": "casa con jardin", "Villa": "chale", "Warehouse": "nave", "Colegio": "colegio", "Mall": "galeria comercial", "Walkup": "multifamiliar", "Office": "edificio de oficinas",
          "Slab": "bloque de viviendas", "Corner": "edificio de esquina", "Hospital": "centro de salud", "Shops": "tiendas", "Templo": "templo", "Church": "iglesia", "Mercado": "mercado", "Hotel": "hotel", "Gas": "grifo", "Garage": "taller", "Factory": "fabrica", "Civic": "institucion"}
PEND = "pendiente de investigacion"


def completa(clave, V, origen):
    """Anade a la lista de un distrito lo que pide la ficha de cada lugar: identificador unico tambien a los de OpenStreetMap, modelo con el que se ve y fecha del dato. Lo
    que el dato no trae se dice, no se deja en blanco."""
    donde = {}
    for q, i in zip(V["lug"], V["lugar_en"]):
        lo, la = comun._T.transform(comun.E0 + q["x"], comun.N0 - q["z"], direction="INVERSE")
        donde[q["rot"], f"{la:.6f}", f"{lo:.6f}"] = int(i)
    f = out / f"{clave}_establecimientos.csv"
    with open(f, encoding="utf8") as o:
        L_ = list(csv.DictReader(o))
    cab = ["id", "distrito", "nombre", "clase", "categoria_del_dato", "direccion", "latitud", "longitud", "modelo_visual", "confianza_del_dato", "fuente", "fecha_del_dato", "referencia_visual", "estado", "verificacion"]
    ids = set()
    for q in L_:
        i = donde.get((q["nombre"], q["latitud"], q["longitud"]), -1)
        if not q["id"] or q["id"].startswith("osm"):
            q["id"] = "osm-" + hashlib.sha1(f"{q['nombre']}|{q['latitud']}|{q['longitud']}".encode()).hexdigest()[:12]
        assert q["id"] not in ids, q["id"]
        ids.add(q["id"])
        st = STYLES[V["cols"]["st"][i]] if i >= 0 else ""
        q["modelo_visual"] = MODELO.get(st, st.lower()) + ", con su letrero" if i >= 0 else PEND
        q["fecha_del_dato"] = f"Overture Maps {origen['overture']}, bajado el {origen['bajado']}"
        for c in ("direccion", "categoria_del_dato"):
            q[c] = q[c] or PEND
    with open(f, "w", newline="", encoding="utf8") as o:
        w = csv.DictWriter(o, cab)
        w.writeheader(), w.writerows(L_)
    print(f"{f.name}: {len(L_)} fichas, {sum(q['direccion'] == PEND for q in L_)} sin direccion en el dato")


R = {}
C = correr.carga(L / "sjl" / "ciudad.pkl")          # todo, contado desde la esquina de ahora
registro("sjl", C["edges"], C["casa"], C["hood"], C["B"]["hoods"], None, R)
area = {"San Juan de Lurigancho": C["B"]["P"].area / 1e6}
VV = [correr.carga(L / t / "vestida.pkl") for t in ("este", "centro")]
for V in VV:
    for n, poli in V["distritos"].items():
        completa(ARCHIVO[n], V, V["origin"])
        registro(ARCHIVO[n], V["edges"], V["cols"], V["hood"], V["hoods"], poli, R)
        area[n] = poli.area / 1e6
filas = []
for dato, oficial, ubigeo, prov, etapa, inei in sorted(DISTRITOS, key=lambda q: (q[4], q[2])):
    q = R.get(ARCHIVO.get(dato))
    cab = [ubigeo, oficial, prov, etapa, "construido" if q else "pendiente"]
    filas.append(cab + ([f"{area[dato]:.2f}", inei or "", f"{q['km']:.0f}", f"{q['nombre']:.0f}", q["calles"], q["barrios"], q["casas"], q["puestos"], q["faltan"]] if q else ["", inei or ""] + [""] * 7))
escribe("lima_distritos.csv", ["ubigeo", "distrito", "provincia", "etapa", "estado", "km2_construidos", "km2_oficiales_inei", "km_de_calles", "km_con_nombre", "calles_con_nombre", "barrios", "edificios", "establecimientos_construidos", "establecimientos_pendientes"], filas)
filas = []
for V, i, (s_, y_, m_) in ((V, i, q) for V in VV for i, q in sorted(V["alto"].items())):
    e = V["edges"][i]
    if not m_.any():
        continue
    c = e["l"].interpolate(float(s_[len(s_) // 2]))
    lon, lat = comun._T.transform(comun.E0 + c.x, comun.N0 - c.y, direction="INVERSE")
    filas.append([e["name"] or "(sin nombre)", CLASE[e["k"]], next((DISTRITOS[[d[0] for d in DISTRITOS].index(n)][1] for n, p in V["distritos"].items() if p.contains(c)), ""), f"{lat:.6f}", f"{lon:.6f}", f"{e['l'].length:.0f}", f"{float(np.max(np.abs(np.diff(y_) / np.maximum(np.diff(s_), .5)))) * 100:.0f}", "5 construido", "que es un puente y donde: OpenStreetMap; altura y rampas: estimadas"])
escribe("lima_puentes.csv", ["calle", "clase", "distrito", "latitud", "longitud", "largo_m", "pendiente_mayor_pct", "estado", "verificacion"], sorted(filas))

V = VV[-1]                                         # la Linea 1 entera, hasta Arriola
T, ss, y = V["metro"], *V["rail"]
f = []
PZ = V["obra"]
MEC = "escaleras mecanicas y ascensores: Wikipedia"
NIVELES = {"Caja de Agua": "dos niveles, acceso a nivel de calle, boleteria y torniquetes abajo, " + MEC, "Presbítero Maestro": "dos niveles, acceso a nivel de calle, boleteria y torniquetes abajo, " + MEC,
           "El Ángel": "dos niveles, un solo acceso al sur, " + MEC, "Miguel Grau": "tres niveles, acceso sur y otro nuevo, " + MEC + "; andenes en el nivel 3 y escaleras por nivel: OpenStreetMap",
           "Gamarra": "dos niveles, accesos norte y sur (2019): Wikipedia; cual es mecanica y los ascensores: estimados", "Arriola": "dos niveles, un solo acceso al sur, escaleras y ascensores: Wikipedia; cual es mecanica: estimado"}
for i, q in enumerate(V["stations"]):
    n = collections.Counter(p[1] for p in PZ if p[0] == i)
    f.append([f"Estación {q['name']}", f"{q['largo']:.0f}", f"{q['landen']:.0f}", f"{abs(q['izq'][1] - q['izq'][0]):.1f} y {abs(q['der'][0] - q['der'][1]):.1f}", n[estaciones.ENTRADA], n[estaciones.ESCALERA], n[estaciones.MECANICA], n[estaciones.ASCENSOR], n[estaciones.TORNO], "6 revisado",
              "sitio, largo, andenes, cubierta y escaleras: OpenStreetMap; " + NIVELES.get(q["name"], "entrada, ascensor y cual es mecanica: estimados") + "; medidas interiores y altura de la cubierta: estimadas"])
def fila(n, l, a, e, v):
    f.append([n, l, "", a, "", "", "", "", "", e, v])
fila("Viaducto principal, de Bayóvar a Arriola", f"{V['axis'].length:.0f}", "9.2", "6 revisado", "trazado: OpenStreetMap; cabezal de 7,5 x 1,7 x 1,5 m: publicado; altura: de plano en los puentes, gálibo de OpenStreetMap en Grau, Gamarra y Arriola, y estimada en lo demas")
for q in V["mayores"]:
    d = [q["s"][k + 1] - q["s"][k] for k in range(3)]
    fila(q["nombre"], f"{sum(d):.0f}", "8.6", "6 revisado", f"vanos de {d[0]:.0f}, {d[1]:.0f} y {d[2]:.0f} m y canto de la viga: publicados (ULMA Construction; Pfleiderer, UPC 2014)")
fila("Pilares", str(int((V['pilar'] >= 0).sum())), "", "5 construido", "uno por vano de 24 m, y los dobles de los dos puentes; el sitio exacto de cada uno no consta en los datos: estimado")
fila("Cola de vía al norte de Bayóvar", f"{T['nudo']:.0f}", "9.2", "6 revisado", "trazado: OpenStreetMap")
fila("Ramal de bajada al patio", f"{T['ramal'].length:.0f}", "5.0", "6 revisado", "trazado: OpenStreetMap; rasante: estimada, menos del 4 %")
for i, l in enumerate(T["patio"]):
    fila(f"Patio de Bayóvar, vía {i + 2}", f"{l.length:.0f}", "", "6 revisado", "trazado: OpenStreetMap")
fila("Tren Alstom Metropolis 9000", "102", "2.71", "5 construido", "medidas, seis coches y colores blanco y verde: publicados; forma del frente y puertas: estimadas")
fila("Tren AnsaldoBreda MB-300", "107", "2.85", "5 construido", "medidas, seis coches y color rojo: publicados; lo demas, estimado")
fila("Catenaria", "", "", "5 construido", "aerea, 1500 V: publicado; postes: estimados")
fila("Edificios e instalaciones del patio", "", "", "2 identificado", "hay edificios en los datos, sin decir cual es cual")
escribe("lima_metro.csv", ["elemento", "largo_m", "largo_anden_m", "ancho_m", "entradas", "escaleras", "mecanicas", "ascensores", "torniquetes", "estado", "verificacion"], f)
for n, q in R.items():
    print(f"{n}: {q['km']:.0f} km, {q['nombre']:.0f} con nombre, {q['calles']} calles; {q['casas']} edificios; {q['barrios']} barrios; lugares {q['puestos']} puestos, {q['faltan']} sin sitio", dict(q["clases"]))
