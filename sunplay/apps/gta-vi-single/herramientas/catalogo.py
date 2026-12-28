"""Catalogo de 3.500 vehiculos de marcas inventadas. Cada modelo tiene medidas y rasgos propios: cambiar el color no cuenta.

    catalogo.py SALIDA/coches.txt        lo lee recursos.cpp, que modela las mallas
poblacion.py lo importa para repartir los 3.500 vehiculos del mundo: uno de cada modelo.

Los modelos 0 a 473 son los de la 1.0 y no se tocan: hay partidas guardadas con su numero. Lo nuevo va siempre detras. Un modelo solo
entra si se distingue de todos los de su clase: ver distancia()."""
import sys
import numpy as np

SEDAN, HATCH, SUV, PICKUP, TAXI, SPORT, POLICE, VAN, AMBULANCE, BUS, TRUCK, MOTO = range(12)
#            L     W    rueda  zf     zr    hoodF hoodR  belt  deck  sill  wsBase wsTop roofR rwBase roofH roofW bed glass win opaco
BASE = {
    "berlina": [4.72, 1.83, .33, 1.43, -1.38, .72, .93, .95, 1.02, .21, 1.00, .24, -.98, -1.72, 1.43, .57, 0, 1, 0, 0],
    "limusina": [5.30, 1.90, .34, 1.66, -1.62, .76, .97, .98, 1.04, .21, 1.16, .42, -1.20, -1.92, 1.47, .59, 0, 1, 0, 0],
    "compacto": [4.05, 1.76, .31, 1.28, -1.27, .74, .92, .94, .98, .22, .98, .22, -1.42, -1.88, 1.50, .57, 0, 1, 0, 0],
    "urbano": [3.55, 1.64, .28, 1.14, -1.12, .78, .94, .96, .98, .20, 1.00, .40, -1.30, -1.62, 1.52, .56, 0, 1, 0, 0],
    "familiar": [4.75, 1.82, .33, 1.42, -1.38, .74, .94, .96, 1.00, .21, 1.02, .28, -1.90, -2.22, 1.48, .58, 0, 1, 0, 0],
    "todoterreno": [4.65, 1.90, .37, 1.42, -1.40, .90, 1.06, 1.08, 1.12, .30, .98, .34, -1.78, -2.12, 1.74, .64, 0, 1, 0, 0],
    "cruce": [4.35, 1.82, .34, 1.34, -1.32, .84, 1.00, 1.02, 1.06, .27, .98, .30, -1.52, -2.00, 1.60, .60, 0, 1, 0, 0],
    "gigante": [5.25, 2.02, .40, 1.62, -1.58, .98, 1.14, 1.16, 1.18, .33, 1.16, .60, -2.20, -2.46, 1.90, .68, 0, 1, 0, 0],
    "camioneta": [5.40, 1.96, .39, 1.72, -1.62, .98, 1.12, 1.12, 1.10, .36, 1.22, .62, -.62, -.86, 1.80, .65, 1, 1, 0, 0],
    "camioneta2": [5.75, 2.00, .40, 1.84, -1.74, 1.00, 1.14, 1.14, 1.12, .37, 1.40, .84, -.98, -1.20, 1.84, .66, 1, 1, 0, 0],
    "cupe": [4.40, 1.90, .34, 1.32, -1.30, .62, .82, .84, .92, .16, .72, -.10, -.95, -1.75, 1.20, .56, 0, 1, 0, 0],
    "musculo": [4.85, 1.92, .35, 1.48, -1.42, .80, .93, .95, .98, .20, .70, .06, -.92, -1.62, 1.34, .57, 0, 1, 0, 0],
    "descapotable": [4.30, 1.84, .33, 1.32, -1.28, .68, .86, .88, .92, .17, .74, .02, -.86, -1.44, 1.24, .56, 0, 1, 0, 0],
    "furgoneta": [5.30, 1.98, .35, 1.72, -1.66, .96, 1.16, 1.20, 1.22, .28, 1.90, 1.05, -2.46, -2.56, 2.24, .84, 0, .72, 1, 1],
    "monovolumen": [4.85, 1.90, .33, 1.50, -1.46, .82, 1.02, 1.06, 1.08, .23, 1.44, .62, -2.06, -2.32, 1.76, .66, 0, 1, 0, 0],
}
KIND = {"berlina": SEDAN, "limusina": SEDAN, "compacto": HATCH, "urbano": HATCH, "familiar": SEDAN, "todoterreno": SUV, "cruce": SUV, "gigante": SUV, "camioneta": PICKUP, "camioneta2": PICKUP, "cupe": SPORT, "musculo": SPORT,
        "descapotable": SPORT, "furgoneta": VAN, "monovolumen": SUV}
COUNT = {"berlina": 84, "limusina": 16, "compacto": 58, "urbano": 26, "familiar": 24, "todoterreno": 46, "cruce": 44, "gigante": 18, "camioneta": 32, "camioneta2": 20, "cupe": 26, "musculo": 20, "descapotable": 18, "furgoneta": 26, "monovolumen": 16}
BRANDS = ["Bravanti", "Calder", "Dorado", "Estrela", "Ferrol", "Galán", "Hidalgo", "Ibarra", "Jarana", "Korbel", "Lucero", "Mirlo", "Nordal", "Orbea-Sur", "Palisandro", "Quetzal", "Ribera", "Solano", "Tramontana", "Ulises", "Valdoro", "Westfall", "Yunque", "Zafiro"]
MODELS = ["Alba", "Brisa", "Cobra", "Duna", "Eco", "Faro", "Gavilán", "Halcón", "Isla", "Jade", "Kilo", "Lince", "Marea", "Nube", "Ónix", "Prado", "Quimera", "Rayo", "Sierra", "Tango", "Umbral", "Vela", "Xeno", "Yate", "Zorro", "Atlas", "Boreal", "Cénit", "Delta", "Eclipse", "Fénix", "Gala", "Hércules", "Índigo",
          "Junco", "Lira", "Mistral", "Niebla", "Oasis", "Pampa"]


def build():
    rng = np.random.default_rng(500)
    out, used = [], set()
    brand = {}
    for i, b in enumerate(BRANDS):   # cada marca tiene su cara
        brand[b] = dict(lamp=float(rng.choice([.3, .4, .5, .62])), tail=float(rng.choice([.3, .4, .5, .62])), grille=int(rng.integers(0, 5)), bar=int(rng.random() < .25), seat=int(rng.choice([0x4A49, 0x6B2D + 0, 0x9C8F, 0x39C7, 0x8A47])), line=float(rng.normal(0, .02)))
    def name():
        while True:
            n = f"{rng.choice(BRANDS)} {rng.choice(MODELS)}"
            if n not in used:
                used.add(n)
                return n
    for body, n in COUNT.items():
        for k in range(n):
            b = list(BASE[body])
            old = rng.random()                       # 0 moderno, 1 clasico: mas anguloso, capo alto y techo plano
            sc, wide = rng.normal(1, .028), rng.normal(1, .018)
            for j in (0, 3, 4, 10, 11, 12, 13):
                b[j] *= sc
            b[1] *= wide
            b[2] *= rng.uniform(.95, 1.07)
            dh = rng.normal(0, .035) + (.03 if old > .7 else 0)
            b[5] += .10 * (old - .4) + rng.normal(0, .02)
            b[6] += .03 * (old - .4)
            b[7] += rng.normal(0, .02)
            b[8] = max(b[7] + .01, b[8] + rng.normal(0, .025))
            b[9] += rng.normal(0, .015)
            b[10] += rng.normal(0, .06)
            b[11] += rng.normal(0, .07) - .10 * (old - .5)   # parabrisas mas recto en los clasicos
            b[12] += rng.normal(0, .08) * (0 if body in ("furgoneta",) else 1)
            b[13] = min(b[12] - (.06 if body == "furgoneta" else .20), b[13] + rng.normal(0, .08))
            b[13] = max(b[13], -b[0] / 2 + .10)
            b[14] += dh
            b[15] += rng.normal(0, .015)
            nm = name()
            br = brand[nm.split()[0]]
            t = dict(lamp=br["lamp"], tail=br["tail"], grille=br["grille"] if rng.random() < .75 else int(rng.integers(0, 5)), bar=int(old < .45 and (br["bar"] or rng.random() < .3)), spoiler=0, rack=0, spare=0, scoop=0, steps=0, stripe=0, ladder=0, roof=0, open=0, seat=br["seat"])
            kd = KIND[body]
            if kd == SPORT:
                t["spoiler"] = int(rng.choice([0, 0, 1, 2, 3])) if body != "descapotable" else 0
                t["scoop"] = int(rng.choice([0, 0, 1, 2]))
                t["stripe"] = int(rng.choice([0, 0, 0, 1, 2, 4]))
                t["open"] = int(body == "descapotable")
            if kd in (SUV,):
                t["rack"], t["spare"], t["steps"] = int(rng.choice([0, 1, 1, 2])), int(body == "todoterreno" and rng.random() < .35) * int(rng.integers(1, 3)), int(rng.choice([0, 1, 2]))
                t["stripe"] = 3 if body == "familiar" and rng.random() < .5 else 0
            if body == "familiar":
                t["rack"], t["stripe"] = int(rng.choice([0, 1, 2])), int(rng.choice([0, 0, 3]))
            if kd == PICKUP:
                t["steps"], t["scoop"], t["stripe"] = int(rng.choice([0, 1, 2])), int(rng.choice([0, 0, 1])), int(rng.choice([0, 0, 1, 4]))
            if kd == VAN:
                t["ladder"], t["stripe"] = int(rng.random() < .35), int(rng.choice([0, 0, 1, 2, 4]))
            if kd in (HATCH, SUV, SEDAN) and rng.random() < .16:
                t["roof"] = int(rng.choice([0xFFDF, 0x18E3, 0x8C51]))
            if kd == HATCH and rng.random() < .2:
                t["spoiler"] = 3
            out.append(dict(name=nm, body=body, kind=kd, prof=b, trait=t, old=old))
    return out + ampliar(len(out), used)


# ---- Desde la 1.4: 3.026 modelos mas ----------------------------------------------------------------------------------------------
TOTAL = 3500
RASGOS = ("lamp", "tail", "grille", "bar", "spoiler", "rack", "spare", "scoop", "steps", "stripe", "ladder", "roof", "open", "seat", "nose", "stern", "noseL", "sternL", "drop", "tailDrop", "hoodPow", "hip", "edge", "low", "side", "belt", "flare",
          "bulgeF", "bulgeR", "cutB", "cutC", "third", "two", "lampKind", "tailKind", "bumper", "sides", "kit", "exhaust", "cargo", "load", "fit", "sx", "sy", "sz")
NEUTRO = dict(lamp=.4, tail=.4, grille=0, bar=0, spoiler=0, rack=0, spare=0, scoop=0, steps=0, stripe=0, ladder=0, roof=0, open=0, seat=0x4A49, nose=.8, stern=.8, noseL=.62, sternL=.62, drop=.16, tailDrop=.10, hoodPow=1.6, hip=.56, edge=.075, low=.955, side=.955, belt=.83,
              flare=0, bulgeF=.06, bulgeR=.05, cutB=.43, cutC=.83, third=0, two=0, lampKind=0, tailKind=0, bumper=0, sides=0, kit=0, exhaust=0, cargo=0, load=0, fit=0, sx=0, sy=0, sz=0)
# Lo que de verdad cambia la forma. Ni el color, ni la tapiceria, ni el dibujo de una franja
FORMA = ("exhaust", "spoiler", "rack", "spare", "scoop", "steps", "ladder", "open", "third", "two", "lampKind", "tailKind", "bumper", "sides", "kit", "cargo")
L_, W_, R_, ZF, ZR, HF, HR, BE, DK, SI, WB, WT, RR, RB, RH, RW, BED, GL, WIN, OPQ = range(20)
V = [0, 1, 0, 0]                      # sin caja, todo cristal, turismo, con interior
F1 = [0, .72, 1, 1]                   # furgoneta: caja cerrada, solo las puertas delanteras acristaladas
C1 = [1, .80, 1, 1]                   # cabina con caja aparte
# familia: clase, peso en el reparto, medidas, rasgos fijos, y rasgos entre los que se elige
FAMILIAS = {
    "berlina": (SEDAN, 150, BASE["berlina"], {}, dict(kit=(0, 0, 0, 3, 4), sides=(0, 0, 2))),
    "fastback": (SEDAN, 130, [4.86, 1.87, .34, 1.46, -1.42, .70, .92, .94, .98, .19, 1.02, .18, -.72, -2.02, 1.41, .56] + V, {}, dict(spoiler=(0, 0, 3), kit=(0, 0, 3, 4), exhaust=(0, 2))),
    "clasica": (SEDAN, 100, [4.90, 1.84, .34, 1.45, -1.45, .90, 1.00, 1.00, .95, .27, .80, .56, -.86, -1.26, 1.52, .60] + V, dict(old=.92, drop=.10, edge=.10), dict(bumper=(1, 1, 3), sides=(0, 2, 2), scoop=(0, 5), kit=(0, 0, 4, 7), two=(0, 0, 1))),
    "barco": (SEDAN, 70, [5.60, 2.02, .35, 1.68, -1.62, .86, .94, .95, .95, .24, .74, .32, -1.02, -1.50, 1.41, .62] + V, dict(old=.85, edge=.06), dict(bumper=(1, 3), sides=(0, 2), two=(0, 1), scoop=(0, 5), exhaust=(0, 2))),
    "ejecutiva": (SEDAN, 110, [4.98, 1.89, .34, 1.52, -1.46, .76, .97, .98, 1.06, .20, 1.10, .34, -1.06, -1.86, 1.46, .57] + V, {}, dict(sides=(0, 2), kit=(0, 3, 4), exhaust=(0, 2, 4))),
    "sedan_corto": (SEDAN, 100, [4.25, 1.72, .31, 1.30, -1.28, .74, .92, .94, 1.02, .22, .92, .24, -.92, -1.50, 1.47, .56] + V, {}, dict(spoiler=(0, 0, 1, 3), kit=(0, 0, 4))),
    "ranchera": (SEDAN, 80, [4.92, 1.86, .34, 1.46, -1.46, .76, .95, .97, 1.00, .21, 1.02, .28, -1.98, -2.28, 1.50, .58] + V, dict(third=1, cutB=.33, cutC=.62), dict(rack=(0, 1, 2), kit=(0, 0, 1, 5, 8), stripe=(0, 0, 3), sides=(0, 1, 2))),
    "familiar": (SEDAN, 50, BASE["familiar"], {}, dict(rack=(0, 1, 2), kit=(0, 0, 1, 5), stripe=(0, 0, 3))),
    "limusina": (SEDAN, 30, BASE["limusina"], {}, dict(sides=(0, 2), kit=(0, 3, 4))),
    "limusina_larga": (SEDAN, 14, [6.70, 1.92, .34, 2.36, -2.26, .78, .98, 1.00, 1.05, .21, 1.86, 1.10, -1.90, -2.50, 1.50, .59, 0, 1, 5, 1], {}, dict(sides=(0, 2), kit=(0, 3, 4), bumper=(0, 1))),
    "compacto": (HATCH, 120, BASE["compacto"], {}, dict(spoiler=(0, 0, 3, 5), two=(0, 0, 1), kit=(0, 0, 3, 4))),
    "urbano": (HATCH, 60, BASE["urbano"], {}, dict(two=(0, 1), kit=(0, 0, 3, 4), sides=(0, 1))),
    "micro": (HATCH, 50, [2.80, 1.56, .27, .94, -.94, .80, .92, .95, 1.02, .22, .96, .52, -.92, -1.16, 1.54, .57] + V, dict(two=1, cutB=.60, cutC=.90), dict(kit=(0, 3, 4), sides=(0, 1), spoiler=(0, 5))),
    "cubo": (HATCH, 60, [3.42, 1.50, .27, 1.22, -1.20, .92, 1.02, 1.03, 1.05, .20, 1.18, .78, -1.50, -1.60, 1.76, .65] + V, dict(drop=.08, edge=.10), dict(rack=(0, 0, 1), kit=(0, 0, 1, 3, 4), sides=(0, 1, 5))),
    "tres_puertas": (HATCH, 80, [3.98, 1.77, .33, 1.28, -1.25, .70, .90, .93, .99, .18, .98, .20, -1.22, -1.82, 1.42, .56] + V, dict(two=1, cutB=.50), dict(spoiler=(3, 5, 5), scoop=(0, 1, 3), sides=(0, 1, 5), exhaust=(1, 2, 3), kit=(0, 0, 3))),
    "redondo": (HATCH, 40, [4.05, 1.58, .33, 1.20, -1.22, .66, .92, .94, .86, .24, .66, .40, -.62, -1.50, 1.50, .52] + V, dict(old=.9, nose=.56, stern=.56, noseL=1.1, sternL=1.1, two=1, cutB=.52, flare=.05, drop=.20), dict(bumper=(1, 1, 3), kit=(0, 0, 3, 5, 8), exhaust=(0, 2), sides=(0, 2))),
    "clasico_corto": (HATCH, 60, [3.30, 1.46, .26, 1.06, -1.06, .78, .88, .90, .94, .20, .78, .46, -.92, -1.36, 1.36, .54] + V, dict(old=.9, two=1, cutB=.54, edge=.09), dict(bumper=(0, 1, 3), kit=(0, 2, 5), sides=(0, 2, 5))),
    "todoterreno": (SUV, 90, BASE["todoterreno"], {}, dict(rack=(0, 1, 2), spare=(0, 0, 1, 2), steps=(0, 1, 2), bumper=(0, 2, 4), kit=(0, 0, 1, 2))),
    "cruce": (SUV, 140, BASE["cruce"], {}, dict(rack=(0, 1, 2), sides=(0, 1, 5), kit=(0, 0, 1, 3), spoiler=(0, 5))),
    "gigante": (SUV, 60, BASE["gigante"], {}, dict(rack=(0, 1, 2), steps=(1, 2), sides=(0, 2), kit=(0, 1, 3), bumper=(0, 1))),
    "monovolumen": (SUV, 50, BASE["monovolumen"], {}, dict(rack=(0, 1, 2), kit=(0, 0, 1, 3), sides=(0, 1))),
    "suv_cupe": (SUV, 80, [4.72, 1.95, .38, 1.46, -1.42, .92, 1.08, 1.10, 1.17, .28, 1.02, .30, -.98, -2.10, 1.65, .60] + V, dict(flare=.02), dict(sides=(0, 1, 5), spoiler=(0, 3, 5), exhaust=(2, 4), kit=(0, 0, 3))),
    "cuadrado": (SUV, 90, [4.30, 1.84, .41, 1.32, -1.30, 1.05, 1.12, 1.14, 1.15, .40, .72, .56, -1.84, -1.96, 1.90, .74] + V, dict(drop=.03, edge=.05, nose=.92, stern=.95, noseL=.3, sternL=.2, bulgeF=.01, bulgeR=.01, belt=.87), dict(spare=(0, 1, 1, 2), steps=(0, 1, 2), bumper=(1, 2, 4), rack=(0, 1), kit=(0, 0, 2, 5), sides=(0, 5))),
    "corto": (SUV, 50, [3.75, 1.76, .38, 1.16, -1.12, .98, 1.06, 1.08, 1.10, .36, .72, .46, -1.42, -1.60, 1.76, .68] + V, dict(two=1, cutB=.52, nose=.88, belt=.86), dict(spare=(0, 1, 2), bumper=(0, 2, 4), rack=(0, 1), kit=(0, 2), sides=(0, 1, 5))),
    "playero": (SUV, 40, [3.80, 1.80, .41, 1.22, -1.22, .94, 1.02, 1.02, 1.04, .40, .62, .44, -1.00, -1.50, 1.74, .68] + V, dict(open=1, nose=.90, belt=.86, drop=.05), dict(spare=(0, 1, 2), bumper=(2, 4), steps=(0, 1), kit=(9, 10, 10), sides=(0, 5))),
    "expedicion": (SUV, 50, [5.05, 1.96, .41, 1.54, -1.52, 1.00, 1.14, 1.16, 1.18, .36, 1.06, .66, -2.20, -2.40, 1.92, .70] + V, dict(third=1, cutB=.33, cutC=.62), dict(rack=(0, 1, 2), spare=(0, 1), steps=(1, 2), bumper=(0, 2, 4), kit=(0, 1, 2, 5))),
    "mono_corto": (SUV, 60, [4.30, 1.78, .32, 1.36, -1.34, .84, 1.00, 1.03, 1.06, .22, 1.34, .62, -1.72, -1.98, 1.64, .62] + V, dict(third=1, cutB=.36, cutC=.68), dict(rack=(0, 1, 2), kit=(0, 0, 1, 3), sides=(0, 1))),
    "camioneta": (PICKUP, 70, BASE["camioneta"], {}, dict(cargo=(0, 0, 1, 2, 3, 4, 7, 8, 9), steps=(0, 1, 2), bumper=(0, 1, 2, 4), kit=(0, 0, 2, 7))),
    "camioneta2": (PICKUP, 60, BASE["camioneta2"], {}, dict(cargo=(0, 0, 1, 2, 3, 4, 7, 8), steps=(0, 1, 2), bumper=(0, 1, 4), kit=(0, 0, 2, 3))),
    "carga_clasica": (PICKUP, 60, [4.95, 1.86, .38, 1.56, -1.50, 1.02, 1.12, 1.12, 1.02, .36, .92, .62, -.42, -.62, 1.76, .62, 1, 1, 0, 0], dict(old=.95, nose=.72, noseL=.9, flare=.06, drop=.12), dict(cargo=(0, 0, 5, 5, 8, 9), bumper=(1, 3), scoop=(0, 5), steps=(0, 1), kit=(0, 7))),
    "trabajo": (PICKUP, 60, [5.85, 2.04, .42, 1.92, -1.82, 1.06, 1.20, 1.20, 1.16, .42, 1.40, .94, -.22, -.42, 1.92, .68, 1, 1, 0, 0], {}, dict(cargo=(0, 3, 4, 5, 6, 8, 10), bumper=(0, 2, 4), steps=(0, 1), kit=(0, 2, 7), sides=(0, 1))),
    "ligera": (PICKUP, 50, [4.35, 1.66, .32, 1.38, -1.30, .84, .98, 1.00, .94, .28, .92, .46, -.50, -.72, 1.56, .58, 1, 1, 0, 0], {}, dict(cargo=(0, 0, 1, 2, 3, 5, 8), bumper=(0, 1, 2), stripe=(0, 1, 4), kit=(0, 0, 2))),
    "doble_larga": (PICKUP, 40, [6.20, 2.04, .42, 2.06, -1.94, 1.06, 1.20, 1.20, 1.18, .42, 1.66, 1.16, -.96, -1.16, 1.94, .68, 1, 1, 0, 0], {}, dict(cargo=(0, 1, 2, 4, 7), steps=(1, 2), bumper=(0, 1, 4), kit=(0, 2, 3), flare=(0, .06))),
    "cupe": (SPORT, 70, BASE["cupe"], {}, dict(spoiler=(0, 0, 1, 2, 3), scoop=(0, 1, 2, 3), sides=(0, 0, 3, 4), exhaust=(2, 4), kit=(0, 0, 3))),
    "musculo": (SPORT, 60, BASE["musculo"], {}, dict(spoiler=(0, 1, 3), scoop=(0, 1, 2, 4), stripe=(0, 0, 1, 2), sides=(0, 3), exhaust=(2, 4), bumper=(0, 0, 1))),
    "descapotable": (SPORT, 40, BASE["descapotable"], dict(open=1), dict(kit=(9, 9, 10), scoop=(0, 1), sides=(0, 2, 3), exhaust=(1, 2))),
    "gt": (SPORT, 60, [4.72, 1.94, .35, 1.50, -1.36, .66, .84, .86, .92, .15, .58, -.06, -.98, -1.86, 1.24, .55] + V, dict(flare=.03, hoodPow=1.2), dict(spoiler=(0, 0, 3), scoop=(0, 3, 4), sides=(0, 3), exhaust=(2, 4))),
    "central": (SPORT, 36, [4.42, 1.97, .35, 1.30, -1.30, .54, .80, .82, .97, .13, 1.04, .20, -.56, -1.72, 1.15, .54] + V, dict(flare=.03, two=1), dict(spoiler=(0, 1, 2), scoop=(0, 3), sides=(0, 3), exhaust=(2, 3, 4))),
    "cupe_clasico": (SPORT, 60, [4.35, 1.70, .32, 1.30, -1.26, .74, .86, .88, .90, .20, .66, .18, -.74, -1.52, 1.30, .53] + V, dict(old=.9), dict(bumper=(0, 1, 3), scoop=(0, 1, 5), stripe=(0, 0, 1), sides=(0, 2, 3), exhaust=(1, 2))),
    "biplaza": (SPORT, 50, [3.95, 1.70, .30, 1.20, -1.16, .66, .82, .84, .86, .17, .56, .12, -.46, -.92, 1.22, .54] + V, dict(open=1), dict(kit=(9, 10, 10), bumper=(0, 0, 1), scoop=(0, 1), sides=(0, 2, 3), exhaust=(1, 2, 3))),
    "cupe_grande": (SPORT, 50, [5.05, 1.96, .36, 1.56, -1.50, .76, .93, .94, .98, .19, .88, .20, -.92, -1.86, 1.36, .58] + V, {}, dict(sides=(0, 2, 3), spoiler=(0, 0, 3), exhaust=(2, 4), kit=(0, 3, 4), scoop=(0, 4))),
    "descapotable_clasico": (SPORT, 40, [5.10, 1.96, .34, 1.54, -1.52, .82, .92, .93, .92, .24, .66, .30, -.60, -1.30, 1.36, .60] + V, dict(open=1, old=.95), dict(kit=(9,), bumper=(1, 3), sides=(0, 2), scoop=(0, 5), exhaust=(0, 2))),
    "furgoneta": (VAN, 50, BASE["furgoneta"], {}, dict(ladder=(0, 1), kit=(0, 0, 4, 6), sides=(0, 1), bumper=(0, 2), stripe=(0, 1, 2, 4))),
    "furgon_alto": (VAN, 40, [5.95, 2.04, .36, 1.98, -1.86, 1.00, 1.22, 1.26, 1.28, .30, 2.36, 1.50, -2.84, -2.92, 2.66, .90, 0, .70, 1, 1], {}, dict(kit=(0, 0, 6), sides=(0, 1), bumper=(0, 2), stripe=(0, 1, 2, 4))),
    "furgoneta_corta": (VAN, 60, [4.35, 1.80, .32, 1.40, -1.36, .86, 1.04, 1.07, 1.09, .24, 1.42, .66, -2.04, -2.10, 1.84, .76, 0, .74, 1, 1], {}, dict(ladder=(0, 0, 1), kit=(0, 0, 4), sides=(0, 1), bumper=(0, 2), stripe=(0, 1, 2, 4))),
    "microbus": (VAN, 40, [5.30, 1.98, .35, 1.74, -1.66, .96, 1.16, 1.20, 1.22, .28, 1.94, 1.12, -2.46, -2.56, 2.20, .82, 0, 1, 4, 1], {}, dict(rack=(0, 1, 2), kit=(0, 1, 5, 6), sides=(0, 1, 2), bumper=(0, 1, 2))),
    "combi": (VAN, 40, [4.40, 1.74, .33, 1.30, -1.24, 1.02, 1.10, 1.12, 1.14, .28, 1.98, 1.66, -1.98, -2.10, 1.94, .74, 0, 1, 4, 1], dict(old=.95, drop=.02, nose=.86, stern=.86, noseL=.35, sternL=.35, bulgeF=.10, belt=.88, edge=.05), dict(bumper=(1, 3), rack=(0, 1), kit=(0, 5, 8, 3), spare=(0, 0, 2), sides=(0, 2))),
    "caja": (VAN, 70, [5.90, 2.00, .36, 2.06, -1.80, 1.00, 1.20, 1.24, .86, .32, 2.30, 1.50, .62, .50, 2.14, .84] + C1, {}, dict(cargo=(1, 1, 9, 11, 14, 15), bumper=(0, 2), sides=(0, 1), kit=(0, 0, 7))),
    "autocaravana": (VAN, 26, [6.10, 2.04, .36, 2.12, -1.84, 1.00, 1.20, 1.24, .86, .32, 2.38, 1.58, .70, .58, 2.10, .84] + C1, dict(cargo=13), dict(bumper=(0, 1, 2), sides=(0, 1, 2), spare=(0, 0))),
    "reparto": (VAN, 40, [6.10, 2.06, .36, 2.00, -1.90, 1.10, 1.20, 1.22, 1.24, .34, 2.86, 2.66, -2.90, -2.98, 2.60, .96, 0, .66, 1, 1], dict(drop=.03, nose=.92, stern=.95, noseL=.25, sternL=.2, belt=.90, bulgeF=.02), dict(bumper=(1, 2), kit=(0, 6), sides=(0, 1), stripe=(0, 1, 2, 4))),
}
CAMION = [7.80, 2.35, .48, 2.65, -2.25, 1.20, 1.34, 1.36, 1.02, .50, 3.78, 3.45, 2.05, 1.92, 2.62, .98] + C1
AUTOBUS = [11.6, 2.50, .50, 3.55, -3.20, 1.12, 1.16, 1.18, 1.18, .34, 5.68, 5.46, -5.60, -5.70, 3.10, 1.12, 0, .66, 8, 1]
MOTOP = [2.10, .76, .31, .72, -.70, .98, .86, .8, .8, .3, .4, .3, -.3, -.4, 1.18, .3] + V
CARGAS = (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 15)
SERVICIO = {
    "camion": (TRUCK, 40, CAMION, {}, dict(cargo=CARGAS, kit=(0, 1, 2, 7), sides=(0, 4), bumper=(0, 1, 2))),
    "camion_capo": (TRUCK, 26, [8.60, 2.35, .50, 3.30, -2.60, 1.34, 1.52, 1.56, 1.04, .52, 2.95, 2.66, 1.22, 1.08, 2.66, .98] + C1, dict(nose=.86, noseL=1.2), dict(cargo=CARGAS, kit=(0, 1, 2, 7), sides=(0, 4), bumper=(1, 2))),
    "camion_ligero": (TRUCK, 40, [6.30, 2.08, .40, 2.20, -1.80, 1.04, 1.22, 1.26, .92, .42, 2.96, 2.62, 1.30, 1.18, 2.26, .88] + C1, {}, dict(cargo=(1, 3, 4, 7, 8, 9, 11, 12, 15), kit=(0, 0, 1, 7), bumper=(0, 2))),
    "camion_pesado": (TRUCK, 30, [9.00, 2.42, .52, 3.15, -2.60, 1.32, 1.46, 1.50, 1.08, .54, 4.36, 4.10, 2.28, 2.16, 2.96, 1.02] + C1, {}, dict(cargo=CARGAS, kit=(0, 1, 2, 7), sides=(0, 4), bumper=(1, 2))),
    "bus_urbano": (BUS, 16, AUTOBUS, dict(cargo=1), dict(bumper=(0, 2), stripe=(0, 1, 2, 3))),
    "bus_largo": (BUS, 10, [12.0, 2.52, .52, 3.60, -3.40, 1.20, 1.36, 1.40, 1.40, .40, 5.88, 5.50, -5.80, -5.90, 3.35, 1.14, 0, .72, 7, 1], dict(cargo=2), dict(bumper=(0, 1), stripe=(0, 1, 2, 3))),
    "bus_escolar": (BUS, 8, [9.20, 2.36, .48, 3.10, -2.45, 1.22, 1.40, 1.42, 1.42, .50, 2.75, 2.55, -4.42, -4.52, 2.95, 1.06, 0, .70, 7, 1], dict(cargo=3, nose=.84, noseL=1.0), dict(bumper=(1, 2), stripe=(2,))),
    "minibus": (BUS, 14, [7.20, 2.16, .42, 2.20, -1.95, 1.06, 1.22, 1.26, 1.26, .36, 3.12, 2.62, -3.42, -3.52, 2.78, .98, 0, .72, 5, 1], {}, dict(cargo=(1, 6, 6), bumper=(0, 1, 2), stripe=(0, 1, 2, 3))),
    "bus_dos_pisos": (BUS, 6, [10.8, 2.50, .50, 3.30, -3.00, 1.10, 1.16, 1.18, 1.18, .34, 5.30, 5.12, -5.20, -5.30, 2.52, 1.14, 0, .74, 7, 1], dict(cargo=4), dict(bumper=(0, 2), stripe=(0, 1, 2))),
    "bus_turistico": (BUS, 4, [10.4, 2.48, .50, 3.20, -2.90, 1.10, 1.16, 1.18, 1.18, .34, 5.10, 4.92, -5.00, -5.10, 2.50, 1.13, 0, .74, 7, 1], dict(cargo=5), dict(bumper=(0, 2), stripe=(0, 1, 2))),
    # En las motos, cargo es la clase; kit, el equipaje; sides, el motor; scoop, el asiento; exhaust, el escape
    "moto": (MOTO, 110, MOTOP, {}, dict(cargo=(1, 1, 2, 2, 3, 3, 4, 4, 5, 6, 7, 8), kit=(0, 0, 1, 2, 3, 4), sides=(0, 1, 2, 3), scoop=(0, 1, 2), exhaust=(1, 2, 3), lampKind=(0, 1, 2), stripe=(0, 1))),
    "taxi_berlina": (TAXI, 34, BASE["berlina"], {}, dict(cargo=(1, 2, 3, 4), sides=(0, 2), bumper=(0, 2))),
    "taxi_ejecutivo": (TAXI, 14, [4.98, 1.89, .34, 1.52, -1.46, .76, .97, .98, 1.06, .20, 1.10, .34, -1.06, -1.86, 1.46, .57] + V, {}, dict(cargo=(1, 2, 3, 4), sides=(0, 2))),
    "taxi_familiar": (TAXI, 12, BASE["familiar"], {}, dict(cargo=(1, 3, 4), rack=(0, 1))),
    "taxi_mono": (TAXI, 14, BASE["monovolumen"], {}, dict(cargo=(1, 2, 3, 4), sides=(0, 1))),
    "taxi_clasico": (TAXI, 10, [4.90, 1.84, .34, 1.45, -1.45, .90, 1.00, 1.00, .95, .27, .80, .56, -.86, -1.26, 1.52, .60] + V, dict(old=.9), dict(cargo=(1, 2, 3), bumper=(1, 3))),
    "patrulla": (POLICE, 14, BASE["berlina"], {}, dict(bumper=(0, 2, 4), kit=(0, 4))),
    "patrulla_alta": (POLICE, 8, BASE["todoterreno"], {}, dict(bumper=(0, 2, 4), rack=(0, 1), kit=(0, 4))),
    "patrulla_larga": (POLICE, 4, [4.98, 1.89, .34, 1.52, -1.46, .76, .97, .98, 1.06, .20, 1.10, .34, -1.06, -1.86, 1.46, .57] + V, {}, dict(bumper=(0, 2, 4), kit=(0, 4))),
    "ambulancia": (AMBULANCE, 7, [5.70, 2.02, .36, 1.85, -1.75, .98, 1.18, 1.22, 1.24, .30, 2.05, 1.15, -2.66, -2.74, 2.42, .86, 0, .72, 1, 1], {}, dict(bumper=(0, 2), kit=(0, 6), sides=(0, 1))),
    "ambulancia_modulo": (AMBULANCE, 5, [5.90, 2.00, .36, 2.06, -1.80, 1.00, 1.20, 1.24, .86, .32, 2.30, 1.50, .62, .50, 2.14, .84] + C1, dict(cargo=16), dict(bumper=(0, 1, 2), sides=(0, 1))),
}
MARCAS = BRANDS + ["Alcázar", "Brañas", "Caribdis", "Draga", "Ensenada", "Farallón", "Guarda", "Huracán", "Islote", "Jarcia", "Laguna", "Malecón", "Naveta", "Oriel", "Peñasco", "Quilla", "Rompeolas", "Sotavento", "Tajamar", "Urca", "Vendaval", "Yarda", "Zarpa", "Altamar", "Barlovento", "Cabotaje", "Espigón", "Fondeo", "Goleta",
                   "Marejada", "Pleamar", "Resaca", "Sextante", "Timonel", "Vigía", "Bajío"]
NOMBRES = MODELS + ["Aurora", "Bruma", "Coral", "Dársena", "Estela", "Fragua", "Gaviota", "Hito", "Imán", "Jábega", "Karma", "Lumbre", "Mangle", "Nácar", "Olivo", "Palma", "Quebracho", "Ráfaga", "Selva", "Tormenta", "Ubre", "Viento", "Yuca", "Zafra", "Ágata", "Bambú", "Ceiba", "Dalia", "Edén", "Flecha", "Granito", "Helecho",
                    "Iris", "Jacaranda", "Laurel", "Mármol", "Nogal", "Orquídea", "Pimienta", "Roble", "Sauce", "Trébol", "Valle", "Colina", "Pradera", "Cumbre", "Barranco", "Arrecife", "Cantera", "Meseta", "Volcán", "Glaciar", "Tundra", "Estepa", "Delfín", "Marlín", "Pelícano", "Garza", "Búho", "Tejón", "Puma", "Jaguar-Sur",
                    "Ocelote", "Tapir", "Colibrí", "Cóndor", "Mapache", "Nutria", "Iguana", "Manatí"]
NOMBRES.remove("Ubre"), NOMBRES.remove("Jaguar-Sur"), NOMBRES.remove("Colibrí")
OFICIO = {TAXI: ("Taxi", ["Colibrí", "Bahía", "Litoral", "Rada", "Nocturno", "Puente", "Muelle", "Centro"]), POLICE: ("Patrulla", ["Aurora", "Costa", "Norte", "Sur", "Ronda"]), AMBULANCE: ("Ambulancia", ["Aurora", "Santa Clara", "Rescate"]),
          BUS: ("Autobús", ["Marea", "Litoral", "Colegial", "Ribera", "Expreso", "Excursión"]), TRUCK: ("Yunque", ["Carga", "Titán", "Estibador", "Coloso", "Percherón", "Buey", "Grúa", "Estiba"]), MOTO: ("Moto", ["Libélula", "Avispa", "Cigarra", "Gamo", "Liebre", "Golondrina", "Vencejo", "Grillo"])}


def estilo(b, t):
    """Medidas de la silueta: altura del perfil cada 20 cm, ruedas, anchos. En metros."""
    H, z = b[L_] / 2, np.linspace(-3.2, 3.2, 33) if b[L_] < 7.2 else np.linspace(-6.4, 6.4, 33)
    u = np.clip((z - b[WB]) / max(H - b[WB], .05), 0, 1)
    hood = b[HR] + (b[HF] - b[HR]) * u ** t["hoodPow"]
    top = np.where(z > b[WB], hood, np.where(z > b[RB], b[RH], b[DK]))
    ws = (z <= b[WB]) & (z > b[WT])
    top = np.where(ws, b[BE] + (b[RH] - b[BE]) * (b[WB] - z) / max(b[WB] - b[WT], .05), top)
    rw = (z < b[RR]) & (z > b[RB])
    top = np.where(rw, b[DK] + (b[RH] - b[DK]) * (z - b[RB]) / max(b[RR] - b[RB], .05), top)
    top = np.where(np.abs(z) > H, 0, top)
    return np.concatenate([top, [b[W_] * 2, b[RW] * 2, b[ZF] * 1.5, b[ZR] * 1.5, b[R_] * 4, b[BE], b[SI], t["nose"] * b[W_], t["stern"] * b[W_], t["flare"] * 3, t["cutB"], t["cutC"]]])


def rasgos(t, b):
    return np.array([float(t[k]) if k not in ("steps", "exhaust") else float(t[k] > 0) if k == "steps" else float(t[k]) * (t["fit"] and t["sx"] == 0) for k in FORMA] + [t["grille"], b[WIN], b[BED]])


def distancia(e, r, E, R):
    """Centimetros de diferencia media en la silueta, mas tres por cada pieza que tiene uno y el otro no."""
    return 100 * np.sqrt(((E - e) ** 2).mean(1)) + 3 * (R != r).sum(1)


MINIMO = 6.0
c565 = lambda r, g, b: (r >> 3) << 11 | (g >> 2) << 5 | b >> 3
PINTURA = [c565(238, 238, 236), c565(190, 40, 44), c565(40, 104, 160), c565(52, 80, 66), c565(226, 122, 48), c565(236, 200, 80)]      # de las que ya tiene recursos.cpp: un color nuevo gasta memoria
CONTENEDOR = [c565(214, 96, 70), c565(74, 122, 160), c565(90, 140, 96), c565(222, 180, 90)]


def ampliar(first, used):
    rng = np.random.default_rng(1400)
    face = {}
    for b in MARCAS:                                 # cada marca tiene su cara, y otra en los modelos antiguos
        face[b] = [dict(lampKind=int(rng.choice([0, 0, 2, 3, 4, 5]) if not o else rng.choice([1, 1, 2, 5])), tailKind=int(rng.choice([0, 0, 2, 3, 4]) if not o else rng.choice([0, 1, 1, 4])), grille=int(rng.choice([0, 1, 2, 5, 6, 7, 8, 9]) if not o else rng.choice([1, 3, 4, 5, 6, 8])), lamp=float(rng.choice([.3, .4, .5, .62])), tail=float(rng.choice([.3, .4, .5, .62])),
                        nose=float(rng.normal(0, .03)), hip=float(rng.normal(.56, .04)), edge=float(rng.normal(0, .012)), side=float(np.clip(rng.normal(.955, .012), .925, .985)), hoodPow=float(rng.uniform(1.2, 2.2)), bulgeF=float(rng.uniform(.03, .11)), bar=int(rng.random() < .25), seat=int(rng.choice([0x4A49, 0x6B2D, 0x9C8F, 0x39C7, 0x8A47]))) for o in (0, 1)]
    out, E, R = [], {}, {}
    count = {}

    def name(kd):
        if kd in OFICIO:
            a, l = OFICIO[kd]
            q = str(rng.choice(l))
            count[q, kd] = count.get((q, kd), 0) + 1
            return f"{a} {q} {count[q, kd]}" if kd != MOTO else f"{q} {[50, 125, 150, 200, 250, 300, 400, 500, 650, 750, 900][(count[q, kd] * 7) % 11]} {chr(64 + (count[q, kd] - 1) % 26 + 1)}"
        while True:
            n = f"{rng.choice(MARCAS)} {rng.choice(NOMBRES)}"
            if n not in used:
                used.add(n)
                return n

    def make(fam, kd, base, fixed, pick):
        for tries in range(400):
            b, t = list(base), dict(NEUTRO)
            brand = str(rng.choice(MARCAS))
            old = fixed.get("old", float(np.clip(rng.normal(.4, .28), 0, 1)))
            w = 1 + tries / 200                      # si cuesta encontrar sitio, se busca mas lejos
            small = kd == MOTO
            sc, wide = float(np.clip(rng.normal(1, .030 * w), .91, 1.10)), float(np.clip(rng.normal(1, .020 * w), .94, 1.06))
            for j in (L_, ZF, ZR, WB, WT, RR, RB):
                b[j] *= sc
            b[W_] *= wide
            b[R_] *= rng.uniform(.93, 1.10)
            if not small:
                rear = float(rng.normal(0, .07 * w))     # voladizos y batalla, cada uno por su lado
                b[ZR] += rear if b[L_] < 7 else 0
                b[RH] += float(rng.normal(0, .035 * w)) + (.02 if old > .7 else 0)
                b[HF] += .08 * (old - .4) + float(rng.normal(0, .025 * w))
                b[HR] += float(rng.normal(0, .015))
                b[BE] += float(rng.normal(0, .020))
                if not b[BED]:
                    b[DK] += float(rng.normal(0, .03))
                b[SI] += float(rng.normal(0, .015))
                if b[WIN] == 0:
                    b[WB] += float(rng.normal(0, .06 * w))
                    b[WT] += float(rng.normal(0, .08 * w)) - .10 * (old - .5)
                    if not b[BED]:
                        b[RR] += float(rng.normal(0, .10 * w))
                        b[RB] += float(rng.normal(0, .09 * w))
                b[RW] += float(rng.normal(0, .018))
            f = face[brand][int(old > .72)]
            for k in ("lampKind", "tailKind", "grille", "lamp", "tail", "hip", "side", "hoodPow", "bulgeF", "seat"):
                t[k] = f[k]
            if rng.random() < .30:
                t["grille"] = int(rng.integers(0, 10))
            if rng.random() < .22:
                t["lampKind"] = int(rng.integers(0, 6))
            if rng.random() < .22:
                t["tailKind"] = int(rng.integers(0, 5))
            t["nose"], t["stern"] = float(np.clip(.80 + f["nose"] + rng.normal(0, .03), .66, .93)), float(np.clip(.82 + rng.normal(0, .04), .68, .95))
            t["noseL"], t["sternL"] = float(rng.uniform(.4, .95)), float(rng.uniform(.4, .85))
            t["edge"] = float(np.clip(.075 + f["edge"], .045, .11))
            t["low"], t["belt"] = float(rng.uniform(.935, .98)), float(rng.uniform(.83, .87))
            t["drop"], t["tailDrop"] = float(rng.uniform(.08, .19)), float(rng.uniform(.05, .14))
            t["cutB"], t["cutC"] = .43 + float(rng.normal(0, .015)), .83 + float(rng.normal(0, .02))
            t["bar"] = int(old < .45 and (f["bar"] or rng.random() < .25))
            if kd in (HATCH, SUV, SEDAN, SPORT) and rng.random() < .14:
                t["roof"] = int(rng.choice([0xFFDF, 0x18E3, 0x8C51]))
            for k, v in fixed.items():
                if k == "old":
                    continue
                t[k] = float(np.clip(v + rng.normal(0, .02), .5, .97)) if k in ("nose", "stern") else v + float(rng.normal(0, .012)) if k in ("cutB", "cutC") else v
            for k, v in pick.items():
                t[k] = v[int(rng.integers(len(v)))]
            if kd in (VAN, TRUCK, PICKUP) and t["cargo"]:
                t["load"] = int(rng.choice(CONTENEDOR)) if t["cargo"] == 9 else int(rng.choice([0] + PINTURA)) if t["cargo"] in (4, 5, 6, 7, 10, 11, 13, 14, 15) else 0
                if kd != PICKUP:
                    t["stripe"] = int(rng.integers(0, 4))
            # Encajes: que todo siga siendo un coche
            H = b[L_] / 2
            if small:
                b[HF], b[HR], b[ZF], b[ZR] = float(rng.uniform(.95, 1.02)), float(rng.uniform(.82, .92)), b[ZF] + float(rng.uniform(-.06, .12)), b[ZR] - float(rng.uniform(-.05, .10))
                b[R_] = .31 * float(rng.uniform(.93, 1.08)) if t["cargo"] != 4 else float(rng.uniform(.22, .26))
                b[L_] = b[ZF] - b[ZR] + 2 * b[R_] + .06
                t["grille"] = 0
                t["tailKind"] = 0
                t.update(fit=1, sx=0, sy=.06, sz=-.2)
            else:
                ar = b[R_] + .075
                b[ZF] = min(b[ZF], H - ar - .14)
                b[ZR] = max(b[ZR], -H + ar + .10)
                b[DK] = max(b[BE] + .01, b[DK]) if not b[BED] and fam not in ("redondo", "clasica", "barco", "descapotable_clasico") else b[DK]
                if b[WIN] == 0:
                    b[WT] = min(b[WT], b[WB] - (.14 if old > .7 or fam in ("cuadrado", "cubo") else .30))
                    b[RB] = max(min(b[RB], b[RR] - (.10 if b[BED] or fam in ("cuadrado", "cubo") else .20)), -H + .10)
                    b[RR] = max(b[RR], -H + (.16 if not b[BED] else 2.0))
                b[HF] = min(b[HF], b[HR] - .01)
                b[HR] = min(b[HR], b[BE] - .005)
                b[RW] = min(b[RW], b[W_] * .5 * t["belt"] - (.02 if kd in (VAN, BUS, TRUCK, AMBULANCE) else .10)) if kd != BUS else b[RW]
                if t["cargo"] and kd in (VAN, TRUCK) and t["kit"] == 1 and t["cargo"] in (2, 3, 7, 10, 12):
                    t["kit"] = 0
                W = b[W_] / 2
                if kd == BUS:
                    seat = (.28 * b[W_], b[BE] - .43, b[WT] - 1.0 if fam not in ("bus_escolar", "minibus") else b[WT] - .82)
                elif kd == TRUCK:
                    seat = (.47 * W, b[BE] - .51, b[WT] - .84)
                elif b[WIN] == 1 or kd in (VAN, AMBULANCE):
                    seat = (min(.48, W * .48), b[BE] - .77, min(b[WT] + .15, b[WB] - .74))
                else:
                    z = b[WT] + (b[RR] - b[WT]) * (.42 if b[BED] else .30 if t["two"] or t["open"] else .20)
                    seat = (min(.42, W * .42), min(.10 + (b[SI] - .21) * 1.9, b[RH] - 1.36 if not t["open"] else .30), min(z, b[WB] - .86))
                t.update(fit=1, sx=round(seat[0], 3), sy=round(seat[1], 3), sz=round(seat[2], 3))
            e, r = estilo(b, t), rasgos(t, b)
            if kd in E and distancia(e, r, np.array(E[kd]), np.array(R[kd])).min() < MINIMO:
                continue
            E.setdefault(kd, []).append(e), R.setdefault(kd, []).append(r)
            nm = name(kd)
            if kd not in OFICIO:                     # el nombre lleva la marca cuya cara tiene
                n2 = brand + nm[len(next(m for m in sorted(MARCAS, key=len, reverse=True) if nm.startswith(m + " "))):]
                if n2 not in used:
                    used.discard(nm), used.add(n2)
                    nm = n2
            return dict(name=nm, body=fam, kind=kd, prof=b, trait=t, old=old)
        raise ValueError(f"no cabe otro modelo distinto en {fam}")

    # Los 26 siguientes conservan clase y numero: antes eran seis tamanos del mismo taxi, cuatro de la misma patrulla...
    for kd, n in ((TAXI, 6), (POLICE, 4), (AMBULANCE, 2), (BUS, 4), (TRUCK, 6), (MOTO, 4)):
        fams = [f for f, v in SERVICIO.items() if v[0] == kd]
        for i in range(n):
            f = fams[i % len(fams)]
            out.append(make(f, *[SERVICIO[f][k] for k in (0, 2, 3, 4)]))
    fams = {**SERVICIO, **FAMILIAS}
    left = TOTAL - first - len(out)
    serv = sum(v[1] for v in SERVICIO.values()) - 26
    want = {f: v[1] - (sum(m["body"] == f for m in out)) for f, v in SERVICIO.items()}
    tot = sum(v[1] for v in FAMILIAS.values())
    want.update({f: int(v[1] * (left - serv) / tot) for f, v in FAMILIAS.items()})
    for f in list(FAMILIAS)[:left - sum(want.values())]:
        want[f] += 1
    order = [f for f, n in want.items() for _ in range(n)]
    for f in rng.permutation(order):
        out.append(make(str(f), *[fams[f][k] for k in (0, 2, 3, 4)]))
    assert first + len(out) == TOTAL, first + len(out)
    return out


if __name__ == "__main__":
    with open(sys.argv[1], "w", encoding="utf8") as f:
        for m in build():
            t = {**NEUTRO, **m["trait"]}
            f.write(m["name"] + "\n")
            f.write(f"{m['kind']} " + " ".join(f"{v:.4f}" for v in m["prof"]) + " " + " ".join(f"{t[k]:.4f}" if isinstance(t[k], float) else str(int(t[k])) for k in RASGOS) + "\n")
