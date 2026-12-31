"""Locales donde se entra, lugares con nombre y textos del mapa.

Las comisarias, los hospitales, las estaciones, los parques y los mercados estan donde estan en la realidad (Overture Maps). Los comercios de
la historia son inventados: se ponen en una vivienda real de la calle que toca, y ninguno lleva el nombre de un negocio que exista."""
import math

import numpy as np

from comun import xz

# El orden es el numero de interior (herramientas/interiores.cpp): el mismo que en GTA VI TSE, y al final los propios
KINDS = ["casa", "depto", "market", "gas", "clothes", "cafe", "food", "garage", "dealer", "hospital", "police", "bank", "gym", "bar", "taxi", "motel", "oficina", "varadero", "casa2", "casa3", "armeria", "penal"]
# nombre, clase, longitud, latitud, estilo, plantas, rotulo
L = [
    ("Casa de los Salazar", "casa", -77.0022, -11.9570, "Casa", 2, ""),
    ("Cuarto de Mateo", "depto", -77.0060, -11.9836, "Walkup", 3, "Se alquila"),
    ("Bodega Doña Julia", "market", -77.0012, -11.9585, "Shops", 2, "Bodega Doña Julia"),
    ("Bodega El Progreso", "market", -76.9880, -11.9455, "Shops", 2, "Bodega El Progreso"),
    ("Minimarket San Carlos", "market", -77.0062, -11.9860, "Shops", 3, "Minimarket San Carlos"),
    ("Bodega Los Sauces", "market", -76.9950, -12.0060, "Shops", 2, "Bodega Los Sauces"),
    ("Minimarket Zárate", "market", -76.9975, -12.0240, "Shops", 3, "Minimarket Zárate"),
    ("Bodega Campoy", "market", -76.9680, -12.0215, "Shops", 2, "Bodega Campoy"),
    ("Galería Canto Grande", "clothes", -76.9945, -11.9690, "Mall", 3, "Galería Canto Grande"),
    ("Galería Los Jardines", "clothes", -77.0050, -12.0080, "Mall", 3, "Galería Los Jardines"),
    ("Juguería La Selvática", "cafe", -76.9985, -11.9745, "Shops", 2, "Juguería La Selvática"),
    ("Cafetín El Paradero", "cafe", -76.9885, -11.9600, "Shops", 2, "Cafetín El Paradero"),
    ("Pollería El Buen Sabor", "food", -77.0072, -11.9842, "Shops", 3, "Pollería El Buen Sabor"),
    ("Chifa Dragón Feliz", "food", -77.0000, -12.0225, "Shops", 3, "Chifa Dragón Feliz"),
    ("Cevichería El Puerto", "food", -77.0085, -12.0035, "Shops", 2, "Cevichería El Puerto"),
    ("Picantería La Tía Rosa", "food", -76.9830, -11.9500, "Shops", 2, "Picantería La Tía Rosa"),
    ("Taller Hermanos Quispe", "garage", -76.9922, -11.9700, "Warehouse", 1, "Taller Quispe Hnos"),
    ("Mecánica Zárate", "garage", -77.0040, -12.0265, "Warehouse", 1, "Mecánica Zárate"),
    ("Autos Canto Grande", "dealer", -77.0090, -11.9950, "Mall", 2, "Autos Canto Grande"),
    ("Hospital San Juan de Lurigancho", "hospital", -76.9998, -11.9665, "Hospital", 4, "Hospital S J L"),
    ("Hospital Aurelio Díaz Ufano", "hospital", -76.9850, -11.9665, "Hospital", 3, "Hospital Díaz Ufano"),
    ("Centro de Salud Campoy", "hospital", -76.9600, -12.0215, "Hospital", 3, "C S Campoy"),
    ("Comisaría Bayóvar", "police", -76.9917, -11.9524, "Civic", 2, "Comisaría Bayóvar"),
    ("Comisaría 10 de Octubre", "police", -76.9885, -11.9447, "Civic", 2, "Comisaría 10 de Octubre"),
    ("Comisaría Mariscal Cáceres", "police", -76.9812, -11.9493, "Civic", 2, "Comisaría M Cáceres"),
    ("Comisaría Canto Rey", "police", -76.9956, -11.9760, "Civic", 2, "Comisaría Canto Rey"),
    ("Comisaría Santa Elizabeth", "police", -77.0150, -11.9870, "Civic", 2, "Comisaría Sta Elizabeth"),
    ("Comisaría La Huayrona", "police", -77.0068, -11.9942, "Civic", 2, "Comisaría La Huayrona"),
    ("Comisaría Zárate", "police", -77.0013, -12.0271, "Civic", 3, "Comisaría Zárate"),
    ("Comisaría Caja de Agua", "police", -77.0157, -12.0259, "Civic", 2, "Comisaría Caja de Agua"),
    ("Comisaría Campoy", "police", -76.9664, -12.0222, "Civic", 2, "Comisaría Campoy"),
    ("Banco del Valle", "bank", -77.0052, -12.0052, "Office", 4, "Banco del Valle"),
    ("Caja Canto Grande", "bank", -76.9938, -11.9680, "Office", 3, "Caja Canto Grande"),
    ("Gimnasio Titán", "gym", -77.0020, -11.9770, "Shops", 3, "Gimnasio Titán"),
    ("Bar El Rinconcito", "bar", -76.9900, -11.9560, "Shops", 2, "Bar El Rinconcito"),
    ("Peña La Jarana", "bar", -77.0030, -12.0165, "Shops", 2, "Peña La Jarana"),
    ("Paradero Los Halcones", "taxi", -76.9870, -11.9565, "Shops", 1, "Asoc Los Halcones"),
    ("Hostal Las Palmeras", "motel", -77.0085, -12.0190, "Walkup", 4, "Hostal Las Palmeras"),
    ("Estudio Jurídico Paredes", "oficina", -77.0045, -12.0095, "Office", 3, "Estudio Jurídico"),
    ("Almacén La Esperanza", "oficina", -76.9905, -12.0265, "Warehouse", 2, "Almacén La Esperanza"),
    ("Cochera Los Halcones", "varadero", -76.9860, -11.9540, "Warehouse", 1, "Cochera Los Halcones"),
    ("Caza y Pesca El Cóndor", "armeria", -77.0075, -12.0125, "Shops", 2, "Caza y Pesca El Cóndor"),
    ("Grifo Bayóvar", "gas", -76.9868, -11.9612, "Gas", 1, "Grifo Bayóvar"),
    ("Grifo San Carlos", "gas", -77.0090, -11.9870, "Gas", 1, "Grifo San Carlos"),
    ("Grifo Las Flores", "gas", -77.0100, -12.0060, "Gas", 1, "Grifo Las Flores"),
    ("Grifo Zárate", "gas", -76.9925, -12.0235, "Gas", 1, "Grifo Zárate"),
    ("Grifo Campoy", "gas", -76.9720, -12.0245, "Gas", 1, "Grifo Campoy"),
]
# Lugares de la historia: longitud y latitud, o metros en el mundo. mundo.py los lleva a la vereda mas cercana
PLACES = [("Mirador de Huáscar", 2798, 10884), ("Losa del barrio", -77.0030, -11.9590), ("Óvalo de Bayóvar", -76.9876, -11.9590), ("Escalera del cerro", -77.0040, -11.9550), ("Puente nuevo", -77.0085, -12.0330), ("Malecón Checa", -76.9900, -12.0300),
          ("Subida a Mariátegui", -76.9860, -11.9345), ("Quebrada de Canto Grande", -76.9740, -11.9370), ("Fin de la pista", -76.9640, -11.9190), ("Cruz de Motupe alta", -76.9720, -11.9400)]


TILDES = {"Jesus": "Jesús", "Tupac": "Túpac", "Corazon": "Corazón", "Caceres": "Cáceres", "Zarate": "Zárate", "Fe Y": "Fe y", "Hilarion": "Hilarión", "Benigno Ballon": "Benigno Ballón", "chavin": "Chavín", "Americas": "Américas", "Gabiel": "Gabriel", "vencedores": "Vencedores", "el trébol": "El Trébol", "Parque N 1": "Parque Nº 1"}
FUERA = ("plaza vea", "cumbia", "nacional lima", "en huaraz", "minimarket", "plaza de la")   # marcas comerciales y nombres que no son de lugares


def pulido(n):
    """Los datos abiertos los escribe mucha gente: mayusculas, tildes y coletillas, a una sola forma."""
    for c in (", SJL", " SJL", "- San Juan de Lurigancho", ", Zárate", " Farfan"):
        n = n.replace(c, "")
    w = [q.capitalize() if q.isupper() and len(q) > 2 else q for q in n.split()]
    w = [q.lower() if k and q in ("De", "Del", "En", "Y", "El", "Las") and w[k - 1] != "Mercado" else q for k, q in enumerate(w)]
    n = " ".join(w)
    for a, b in TILDES.items():
        n = n.replace(a, b)
    return n[:1].upper() + n[1:]


class Texts:
    def __init__(self):
        self.b = bytearray(b"\0")

    def add(self, t):
        k = t.encode() + b"\0"
        at = self.b.find(b"\0" + k)
        if at >= 0:
            return at + 1
        self.b.extend(k)
        return len(self.b) - len(k)

    def bytes(self):
        return bytes(self.b) + b"\0" * (-len(self.b) % 4)


def elegir(c, ST, lugares, stations, G, K, cons, hz):
    """Pone cada local en el edificio que mejor le va cerca de su sitio y prepara su puerta. Cambia estilo, plantas y rotulo en `c`."""
    pois, used = [], set()
    solid = c["row"] & ~c["gone"]
    keep_id = np.cumsum(~c["gone"]) - 1
    q = xz(np.array([(l[2], l[3]) for l in L]))
    for k, (name, kind, _, _, st, fl, rot) in enumerate(L):
        w0, d0, wmax, dmax = {"Warehouse": (9, 9, 30, 30), "Hospital": (22, 16, 60, 45), "Mall": (14, 12, 34, 30), "Gas": (15, 13, 24, 22), "Civic": (10, 9, 26, 24), "Office": (8, 9, 18, 20)}.get(st, (6.5, 8, 12, 16))
        d = np.hypot(c["x"] - q[k, 0], c["z"] - q[k, 1])
        ok = np.nonzero(solid & (d < 420) & (c["w"] > 5) & (c["style"] != ST["Colegio"]))[0]
        ok = np.array([i for i in ok if i not in used])
        lack = np.maximum(0, w0 - c["w"][ok]) + np.maximum(0, d0 - c["d"][ok])
        i = int(ok[np.argmin(d[ok] + 14 * lack + 25 * (K[c["edge"][ok]] > 4))])
        used.add(i)
        # Si el lote es pequeno para lo que va dentro, ocupa tambien los de al lado y los de detras
        W, D = float(np.clip(max(c["w"][i], w0), 0, wmax)), float(np.clip(max(c["d"][i], d0), 0, dmax))
        f = np.array([c["fx"][i], c["fz"][i]])
        front = np.array([c["x"][i], c["z"][i]]) + f * c["d"][i] / 2
        c["w"][i], c["d"][i] = W, D
        c["x"][i], c["z"][i] = front - f * D / 2
        r = np.array([f[1], -f[0]])
        dx, dz = c["x"] - c["x"][i], c["z"] - c["z"][i]
        hit = (np.abs(dx * r[0] + dz * r[1]) < W / 2 + c["w"] * .42) & (np.abs(dx * f[0] + dz * f[1]) < D / 2 + c["d"] * .42)
        hit[i] = False
        for j in used - {i}:
            hit[j] = False
        c["gone"][hit] = True
        solid &= ~hit
        c["style"][i], c["fl"][i], c["sign"][i] = ST[st], fl, k + 1 if rot else 0
        c["area"][i] = W * D
        if kind == "casa":
            c["look"][i], c["seed"][i] = 1 | 3 << 3, 0x4A25   # pintada, con reja y sin negocio abajo
        door = front + f * 1.2
        pois.append(dict(name=name, kind=kind, rotulo=(rot or name), i=i, door=(float(door[0]), float(G(*door)), float(door[1])), yaw=math.atan2(-f[0], -f[1])))
    # Decorado del capitulo 4: no esta en ningun sitio del distrito (ficticio); solo se llega por la historia
    pois.append(dict(name="Centro de reinserción", kind="penal", rotulo="", i=-1, door=(40.0, 200.0, 40.0), yaw=0.0))
    index = np.cumsum(~c["gone"]) - 1                 # numero que tendra al quitar los que sobran
    for p in pois:
        p["i2"] = int(index[p["i"]]) if p["i"] >= 0 else -2
    t = Texts()
    places = []
    for s in stations:
        places.append(("Estación " + s["name"], s["ex"], s["ez"]))
    for n, lo, la in PLACES:
        a, b = (lo, la) if lo > 0 else xz(np.array([(lo, la)]))[0]
        places.append((n, float(a), float(b)))
    seen = {n for n, *_ in places}
    bad = ("negros", "libre", "super", "mercado de ", "|", "whatsapp")
    for p in sorted(lugares, key=lambda p: -p["conf"]):
        n = pulido(p["name"])
        low = n.lower()
        good = ("mercado " in low and p["conf"] > .6 and not any(b in low for b in bad)) or (low.startswith(("parque ", "plaza ", "estadio ", "complejo deportivo", "universidad ")) and p["conf"] > .7)
        if good and not any(f in low for f in FUERA) and len(n) < 40 and n not in seen and all(math.hypot(p["x"] - a, p["z"] - b) > 70 for _, a, b in places) and len(places) < 110:
            seen.add(n)
            places.append((n, p["x"], p["z"]))
    return pois, places, t
