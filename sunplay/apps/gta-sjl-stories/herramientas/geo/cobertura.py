#!/usr/bin/env python3
"""Registro de cobertura: que hay construido de cada calle, barrio, estacion y clase de lugar, y que falta.   cobertura.py ciudad.pkl CARPETA_DOCS

Sale de los mismos datos con los que se hace el mundo, asi que no puede decir mas de lo que hay. Escribe docs/data/sjl_calles.csv, sjl_barrios.csv y sjl_metro.csv;
los establecimientos, uno a uno, los escribe mundo.py en sjl_establecimientos.csv.

Los siete estados: 1 pendiente de investigacion, 2 identificado, 3 referencia verificada, 4 en construccion, 5 construido, 6 revisado, 7 completado. Nada esta en 7:
para eso haria falta comparar cada fachada con una fotografia."""
import collections
import csv
import pathlib
import pickle
import sys

import numpy as np
import shapely

from comun import SUB

C = pickle.load(open(sys.argv[1], "rb"))
out = pathlib.Path(sys.argv[2]) / "data"
E, B, casa, hood = C["edges"], C["B"], C["casa"], C["hood"]
CLASE = {0: "autopista", 1: "avenida principal", 2: "avenida", 3: "colectora", 4: "calle", 5: "servicio", 6: "trocha"}


def escribe(n, cab, filas):
    with open(out / n, "w", newline="", encoding="utf8") as f:
        w = csv.writer(f)
        w.writerow(cab), w.writerows(filas)
    print(f"{n}: {len(filas)} filas")


v = collections.defaultdict(lambda: [0.0, 0, 9, 0.0, set()])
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
escribe("sjl_calles.csv", ["calle", "clase", "km", "tramos", "ancho_medio_m", "estado", "verificacion"], filas)

nb = [n for n, *_ in B["hoods"]]
en = lambda x, z: hood[np.clip((np.asarray(z) / SUB).astype(int), 0, hood.shape[0] - 1), np.clip((np.asarray(x) / SUB).astype(int), 0, hood.shape[1] - 1)]
nc = np.bincount(en(casa["x"], casa["z"]), minlength=len(nb) + 1)
m = shapely.get_coordinates(shapely.line_interpolate_point(np.array([e["l"] for e in E]), .5, normalized=True))
he = en(m[:, 0], m[:, 1])
km, con = np.bincount(he, [e["l"].length / 1000 for e in E], len(nb) + 1), np.bincount(he, [e["l"].length / 1000 if e["name"] else 0 for e in E], len(nb) + 1)
est = collections.Counter()
import comun
with open(out / "sjl_establecimientos.csv", encoding="utf8") as f:
    L = list(csv.DictReader(f))
p = comun.xz(np.array([(float(q["longitud"]), float(q["latitud"])) for q in L]))
hl = en(p[:, 0], p[:, 1])
puesto = np.array([q["estado"] == "construido" for q in L])
a, b = np.bincount(hl[puesto], minlength=len(nb) + 1), np.bincount(hl[~puesto], minlength=len(nb) + 1)
escribe("sjl_barrios.csv", ["barrio", "km_de_calles", "km_con_nombre", "edificios", "establecimientos_construidos", "establecimientos_pendientes", "calles", "viviendas", "fachadas"],
        [[n or "(sin barrio en los datos)", f"{km[i]:.1f}", f"{con[i]:.1f}", int(nc[i]), int(a[i]), int(b[i]), "5 construido", "5 construido (sitio y tamano del dato)", "2 identificado (aspecto estimado)"] for i, n in enumerate([""] + nb) if nc[i] + km[i] > 0])

T, ss, y = C["metro"], *C["rail"]
f = []
for q in C["stations"]:
    f.append([f"Estación {q['name']}", f"{q['largo']:.0f}", f"{q['landen']:.0f}", f"{q['izq'][1] - q['izq'][0]:.1f} y {q['der'][0] - q['der'][1]:.1f}", "6 revisado", "sitio, largo, andenes y planta de la cubierta: OpenStreetMap; altura, forma de la cubierta y escaleras: estimadas"])
f.append(["Viaducto principal", f"{T['eje'].length:.0f}", "", "9.2", "6 revisado", "trazado: OpenStreetMap; en el mundo, los 10 660 m de dentro del distrito; cabezal de 7,5 x 1,7 x 1,5 m: publicado; altura: estimada"])
f.append(["Pilares", str(int((C['pilar'] >= 0).sum())), "", "", "5 construido", "uno por vano de 24 m; en el mundo, 446 (los otros quedan fuera del distrito) contando los 3 del ramal; el sitio exacto de cada uno no consta en los datos: estimado"])
f.append(["Cola de vía al norte de Bayóvar", f"{T['nudo']:.0f}", "", "9.2", "6 revisado", "trazado: OpenStreetMap"])
f.append(["Ramal de bajada al patio", f"{T['ramal'].length:.0f}", "", "5.0", "6 revisado", "trazado: OpenStreetMap; rasante: estimada, menos del 4 %"])
f += [[f"Patio de Bayóvar, vía {i + 2}", f"{l.length:.0f}", "", "", "6 revisado", "trazado: OpenStreetMap"] for i, l in enumerate(T["patio"])]
f.append(["Tren Alstom Metropolis 9000", "102", "", "2.71", "5 construido", "medidas, seis coches y colores blanco y verde: publicados; forma del frente y puertas: estimadas"])
f.append(["Tren AnsaldoBreda MB-300", "107", "", "2.85", "5 construido", "medidas, seis coches y color rojo: publicados; lo demas, estimado"])
f.append(["Catenaria", "", "", "", "5 construido", "aerea, 1500 V: publicado; postes: estimados"])
f.append(["Edificios e instalaciones del patio", "", "", "", "2 identificado", "hay edificios en los datos, sin decir cual es cual"])
escribe("sjl_metro.csv", ["elemento", "largo_m", "largo_anden_m", "ancho_m", "estado", "verificacion"], f)
print("calles con nombre:", len(v), "; km con nombre", round(sum(q[0] for q in v.values()) / 1000), "sin nombre", round(sin[0] / 1000))
print("establecimientos:", dict(collections.Counter(q["clase"] for q in L)))
