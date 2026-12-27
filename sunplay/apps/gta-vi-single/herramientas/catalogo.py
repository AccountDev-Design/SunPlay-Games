"""Catalogo de 500 vehiculos de marcas inventadas. Cada modelo tiene medidas y rasgos propios: cambiar el color no cuenta.

    catalogo.py SALIDA/coches.txt        lo lee coches.cpp, que modela las mallas
gen_mundo.py lo importa para repartir los 1000 vehiculos del mundo: dos de cada modelo."""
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
    def fixed(nm, kd, n):                            # servicio: usan el modelo base del motor, con medidas ligeramente distintas
        for i in range(n):
            out.append(dict(name=f"{nm} {('I', 'II', 'III', 'IV', 'V', 'VI')[i]}", body="base", kind=kd, prof=None, trait=None, old=.5, scale=1 + .02 * (i - n / 2)))
    fixed("Colibrí Taxi", TAXI, 6), fixed("Patrulla", POLICE, 4), fixed("Ambulancia Aurora", AMBULANCE, 2), fixed("Autobús Marea", BUS, 4), fixed("Yunque Carga", TRUCK, 6), fixed("Libélula", MOTO, 4)
    assert len(out) == 500, len(out)
    return out


if __name__ == "__main__":
    with open(sys.argv[1], "w", encoding="utf8") as f:
        for m in build():
            f.write(m["name"] + "\n")
            t = m["trait"]
            if m["prof"] is None:
                f.write(f"{m['kind']} 0 {m['scale']:.3f}\n")
            else:
                f.write(f"{m['kind']} 1 " + " ".join(f"{v:.4f}" for v in m["prof"]) + " " + " ".join(str(t[k]) for k in ("lamp", "tail", "grille", "bar", "spoiler", "rack", "spare", "scoop", "steps", "stripe", "ladder", "roof", "open", "seat")) + "\n")
