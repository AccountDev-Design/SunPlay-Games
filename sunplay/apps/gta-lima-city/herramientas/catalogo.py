"""Parque de vehiculos de San Juan de Lurigancho.

Se reutiliza el catalogo de GTA VI TSE (3.500 modelos de marcas inventadas): de ahi salen los que encajan en el distrito -compactos, sedanes, camionetas,
combis, microbuses, camiones ligeros, motos- y se quedan fuera limusinas, descapotables, autocaravanas y buses de turistas. Se anaden dos familias que no
existian: mototaxis y camionetas de la Policia Nacional.

    catalogo.py SALIDA/coches.txt        lo lee recursos.cpp. Las clases 101 (mototaxi) tienen su propio modelado en vehiculos.h"""
import importlib.util
import os
import sys

import numpy as np

_ruta = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../gta-vi-single/herramientas/catalogo.py")
_spec = importlib.util.spec_from_file_location("catalogo_vi", _ruta)
vi = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(vi)
SEDAN, HATCH, SUV, PICKUP, TAXI, SPORT, POLICE, VAN, AMBULANCE, BUS, TRUCK, MOTO = range(12)
MOTOTAXI = 101
# Cuantos se toman de cada familia, como mucho
CUPO = {"berlina": 150, "sedan_corto": 82, "clasica": 60, "fastback": 60, "ejecutiva": 40, "ranchera": 66, "familiar": 65, "barco": 20, "limusina": 0, "limusina_larga": 0,
        "compacto": 156, "urbano": 75, "micro": 41, "cubo": 49, "tres_puertas": 40, "clasico_corto": 49, "redondo": 33,
        "cruce": 90, "todoterreno": 70, "cuadrado": 40, "gigante": 12, "suv_cupe": 16, "monovolumen": 57, "mono_corto": 49, "expedicion": 10, "corto": 30, "playero": 0,
        "camioneta": 50, "camioneta2": 24, "carga_clasica": 40, "trabajo": 49, "ligera": 41, "doble_larga": 32, "cupe": 14, "musculo": 8, "gt": 4, "cupe_clasico": 12, "cupe_grande": 6, "central": 3, "biplaza": 0, "descapotable": 0, "descapotable_clasico": 0,
        "furgoneta": 40, "furgoneta_corta": 48, "caja": 40, "furgon_alto": 24, "reparto": 32, "microbus": 32, "combi": 32, "autocaravana": 0, "bus_escolar": 0, "bus_dos_pisos": 0, "bus_turistico": 0}
MOTOTAXIS, PICKUPS_PNP = 120, 6
TOTAL = 2100
NOMBRES = ["Halcón", "Cóndor", "Puma", "Chasqui", "Tigre", "Rayo", "Inti", "Sinchi", "Huáscar", "Amaru", "Killa", "Wayra", "Otorongo", "Vicuña", "Colibrí", "Zorro"]


def build():
    todo = vi.build()
    cupo = dict(CUPO)
    out = []
    for m in todo:
        n = cupo.get(m["body"], 10 ** 9)
        if n <= 0 or (m["kind"] == MOTO and sum(q["kind"] == MOTO for q in out) >= 90):
            continue
        cupo[m["body"]] = n - 1
        out.append(m)
    rng = np.random.default_rng(1967)
    # Camionetas de la Policia Nacional: la pickup de doble cabina, con barra de luces
    dobles = [m for m in out if m["body"] == "doble_larga"][:PICKUPS_PNP]
    for i, m in enumerate(dobles):
        q = dict(m, kind=POLICE, body="patrulla_pickup", name=f"{m['name'].split()[0]} Serrana PNP {i + 1}")
        q["trait"] = dict(m["trait"], stripe=0, cargo=0, load=0, scoop=0)
        out.append(q)
    sobran = len(out) + MOTOTAXIS - TOTAL
    quita = [i for i, m in enumerate(out) if m["body"] in ("berlina", "cruce", "compacto", "todoterreno", "fastback", "suv_cupe", "ejecutiva")]
    fuera = set(int(i) for i in rng.choice(quita, sobran, replace=False)) if sobran > 0 else set()
    out = [m for i, m in enumerate(out) if i not in fuera]
    for i in range(MOTOTAXIS):
        L, W, H = 2.62 + rng.normal(0, .05), 1.28 + rng.normal(0, .025), 1.74 + rng.normal(0, .035)
        prof = [L, W, .235, L / 2 - .30, -L / 2 + .55, .62, .84, .86, .86, .24, .62, .42, -L / 2 + .22, -L / 2 + .10, H, .58, 0, 1, 0, 0]
        t = dict(lamp=.4, tail=.4, open=1, seat=int(rng.choice([0x4A49, 0x9000, 0x0010, 0x39C7])), fit=1, sx=0.0, sy=.06, sz=round(L / 2 - 1.18, 3), cargo=int(rng.integers(0, 4)), kit=int(rng.integers(0, 4)), stripe=int(rng.integers(0, 5)), grille=int(rng.integers(0, 5)), two=1)
        out.append(dict(name=f"Mototaxi {NOMBRES[i % len(NOMBRES)]} {i + 1}", body="mototaxi", kind=MOTOTAXI, prof=prof, trait=t, old=0))
    assert len(out) == TOTAL, len(out)
    return out


if __name__ == "__main__":
    with open(sys.argv[1], "w", encoding="utf8") as f:
        for m in build():
            t = {**vi.NEUTRO, **m["trait"]}
            f.write(m["name"] + "\n")
            f.write(f"{m['kind']} " + " ".join(f"{v:.4f}" for v in m["prof"]) + " " + " ".join(f"{t[k]:.4f}" if isinstance(t[k], float) else str(int(t[k])) for k in vi.RASGOS) + "\n")
