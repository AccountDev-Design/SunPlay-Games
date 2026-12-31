#!/usr/bin/env python3
"""Padron de San Juan de Lurigancho: 6.000 vecinos con familia, amigos, trabajo y horario, y 3.500 vehiculos con dueno.   poblacion.py SALIDA/poblacion.bin

En la realidad son mas de un millon. Aqui viven en un cuadro de 3,7 km de lado (8 x 8 sectores) que se repite por el distrito: al cambiar de barrio, el vecino
numero n es otra persona, con otra casa y otros recuerdos (include/gp4/world_format.h). Por eso las posiciones son puntos del cuadro y no edificios: la consola
los ajusta a la calle mas cercana.

Todos los vecinos del mundo abierto son mayores de edad, como en GTA VI TSE: es un juego con atropellos y peleas. Los ninos y adolescentes salen en la
historia, en escenas y misiones sin violencia."""
import importlib.util
import math
import os
import struct
import sys
import zlib

import numpy as np

import catalogo as cat
from catalogo import AMBULANCE, BUS, HATCH, MOTO, PICKUP, POLICE, SPORT, SUV, TAXI, TRUCK, VAN

AQUI = os.path.dirname(os.path.abspath(__file__))
_mio = sys.modules["catalogo"]
sys.modules["catalogo"] = cat.vi                      # el poblacion.py de GTA VI TSE usa su catalogo
_s = importlib.util.spec_from_file_location("poblacion_vi", os.path.join(AQUI, "../../gta-vi-single/herramientas/poblacion.py"))
vi = importlib.util.module_from_spec(_s)
_s.loader.exec_module(vi)
sys.modules["catalogo"] = _mio

N_CARS, N_FOLK, NONE = 3500, 6000, 0xFFFF
J, look = vi.J, vi.look
FAMILY, KIN, FRIENDS, WORK, STUDY, NEIGHBOURS, REGULARS = range(7)
ALONE, PARENT, CHILD, PARTNER, SIBLING, GRANDPARENT, FLATMATE = range(7)
EARLY, SPORTY, READER, CHATTY, HOMEBODY, NIGHTOWL, PHONE, WINDOW = (1 << i for i in range(8))
r = np.random.default_rng(15427)
C = 3744 / 256                                         # metros por punto del cuadro
code = lambda p: int(p[0]) % 256 | (int(p[1]) % 256) << 8


def lejos(p, m):
    """Un punto a unos m metros."""
    a, d = r.random() * 2 * math.pi, abs(r.normal(m, m * .4)) / C
    return (p[0] + math.cos(a) * d) % 256, (p[1] + math.sin(a) * d) % 256


def dist(a, b):
    dx, dz = abs(a[0] - b[0]), abs(a[1] - b[1])
    return math.hypot(min(dx, 256 - dx), min(dz, 256 - dz)) * C


# ---- 1. Hogares ------------------------------------------------------------------------------------------------------------------------------
# Zona de trabajo (game/npc/folk.h y FOLK_ZONES): 0 comercio, 1 urbanizacion, 2 ejes, 4 laderas, 5 industrial, 7 parques
ZW = [.22, .30, .10, 0, .26, .09, 0, .03, 0, 0]
folk, groups, used = [], [], set()


def person(home, age, female=None, last=None, last2=None, kin=()):
    z = int(r.choice(10, p=ZW))
    job = J["Retired"] if age >= 66 else J["Student"] if age <= 25 and r.random() < .42 else int(r.choice([J["Shop"], J["Office"], J["Industry"], J["Split"], J["Leisure"], J["Hotel"]], p=[.40, .13, .14, .20, .08, .05]))
    for t in range(3000):
        s = int(r.integers(1, 2 ** 32))
        l = look(s, job == J["Retired"])
        if l in used or (female is not None and (l[0] & 1) != female) or (kin and t < 400 and not min(k["look"][4] for k in kin) - 1 <= l[4] <= max(k["look"][4] for k in kin) + 1):
            continue
        break
    used.add(l)
    h = 0
    t = r.random(8)
    for bit, v in ((EARLY, .34 + (age > 60) * .3), (SPORTY, .26 if age < 45 else .10 if age < 66 else .03), (READER, .10 + (age > 55) * .16), (CHATTY, .40), (HOMEBODY, .14), (NIGHTOWL, .22 if age < 35 else .06), (PHONE, .46 if age < 40 else .18), (WINDOW, .22)):
        h |= bit * bool(t[int(math.log2(bit))] < v)
    if h & EARLY:
        h &= ~NIGHTOWL
    p = dict(id=len(folk), seed=s, look=l, female=l[0] & 1, home=home, work=lejos(home, 620 if r.random() < .75 else 1700) if job not in (J["Retired"], J["Leisure"]) else None, fun=lejos(home, 330), zone=z, job=job, age=age, first=int(r.integers(80)),
             last=int(r.integers(80)) if last is None else last, last2=int(r.integers(80)) if last2 is None else last2, role=ALONE, flat=0, house=-1, car=NONE, groups=[], habits=h)
    folk.append(p)
    return p


def group(kind, who, spot=(0, 0), tipo=0, days=0, hour=0.0, length=1.0, elders=0):
    g = dict(kind=kind, who=[p["id"] for p in who][:12], spot=spot, type=tipo, days=days, hour=int(round(hour * 2)) % 48, len=int(length * 2), elders=elders)
    for p in who[:12]:
        p["groups"].append(len(groups))
    groups.append(g)
    return g


def days(n):
    return int(sum(1 << int(d) for d in r.choice(7, n, replace=False)))


casas, pisos = [], {}
while len(folk) < N_FOLK:
    room = N_FOLK - len(folk)
    if casas and r.random() < .30:                     # segundo piso: otra familia en la misma casa
        home = casas[int(r.integers(len(casas)))]
    else:
        home = (float(r.random() * 256), float(r.random() * 256))
        casas.append(home)
    k, who, roles = r.random(), [], []
    if k < .10 or room < 3:
        who, roles = [person(home, int(r.integers(22, 80)))], [ALONE]
    elif k < .22:
        a = person(home, int(r.integers(22, 74)))
        who, roles = [a, person(home, int(np.clip(a["age"] + r.integers(-6, 7), 20, 78)), female=1 - a["female"])], [PARTNER] * 2
    elif k < .30:
        a = person(home, int(r.integers(19, 60)))
        who, roles = [a, person(home, int(np.clip(a["age"] + r.integers(-7, 8), 18, 66)), last=a["last"], last2=a["last2"], kin=[a])], [SIBLING] * 2
    elif k < .36:
        who = [person(home, int(r.integers(19, 38))) for _ in range(2 + (r.random() < .4))]
        roles = [FLATMATE] * len(who)
    else:                                              # familia: uno o dos padres, hijos mayores y a menudo un abuelo
        a = person(home, int(r.integers(40, 63)), female=int(r.random() < .5))
        who, roles = [a], [PARENT]
        if r.random() < .74:
            who.append(person(home, int(np.clip(a["age"] + r.integers(-6, 7), 39, 65)), female=1 - a["female"])), roles.append(PARENT)
        l1, l2 = who[0]["last"], who[-1]["last"]
        for _ in range(int(r.choice([1, 2, 3, 4], p=[.30, .38, .22, .10]))):
            if len(folk) < N_FOLK:
                who.append(person(home, int(np.clip(min(p["age"] for p in who[:2]) - r.integers(19, 30), 18, 36)), last=l1, last2=l2, kin=who[:2])), roles.append(CHILD)
        if len(folk) < N_FOLK and r.random() < .30:
            who.append(person(home, int(np.clip(a["age"] + r.integers(21, 30), 66, 88)), last=l1, kin=[a])), roles.append(GRANDPARENT)
    pisos[home] = pisos.get(home, 0) + 1
    g = group(FAMILY, who, lejos(home, 300), 0, days(2 if r.random() < .6 else 1), float(r.choice([11, 12, 17, 18, 19])), float(r.choice([1.5, 2, 2.5])))
    for p, ro in zip(who, roles):
        p["role"], p["house"], p["flat"] = ro, len(groups) - 1, min(pisos[home], 255)
folk = folk[:N_FOLK]
nfam = len(groups)
P = np.array([p["home"] for p in folk])
age = np.array([p["age"] for p in folk])


def dists(p):
    d = np.abs(P - np.array(p))
    d = np.minimum(d, 256 - d)
    return np.hypot(d[:, 0], d[:, 1]) * C


# ---- 2. Vehiculos ----------------------------------------------------------------------------------------------------------------------------
modelos = cat.build()
clase = np.array([m["kind"] for m in modelos])
es = lambda *k: np.nonzero(np.isin(clase, k))[0]
fam = lambda *n: np.array([i for i, m in enumerate(modelos) if m["body"] in n])
# Cuantos de cada: el distrito se mueve en mototaxi, combi y bus
REPARTO = [(es(cat.MOTOTAXI), 520), (es(MOTO), 210), (es(TAXI), 190), (fam("combi", "microbus"), 210), (es(BUS), 110), (es(POLICE), 44), (es(AMBULANCE), 14), (es(TRUCK), 130), (fam("furgoneta", "furgoneta_corta", "caja", "furgon_alto", "reparto"), 210), (es(PICKUP), 230), (es(SPORT), 40), (es(SUV), 420), (es(HATCH), 580)]
REPARTO.append((es(cat.SEDAN), N_CARS - sum(n for _, n in REPARTO)))
fleet, plates = [], set()
for ids, n in REPARTO:
    for i in range(n):
        m = int(ids[i % len(ids)]) if i < len(ids) else int(r.choice(ids))
        kd = modelos[m]["kind"]
        taxi = kd == cat.MOTOTAXI
        while (pl := int(r.integers(1, 2 ** 31))) in plates:
            pass
        plates.add(pl)
        prof = kd in (TAXI, BUS, TRUCK, POLICE, AMBULANCE) or taxi or modelos[m]["body"] in ("combi", "microbus", "reparto") or (kd == VAN and r.random() < .5)
        z = 4 if kd in (BUS, TRUCK) or modelos[m]["body"] in ("combi", "microbus") else int(r.choice([0, 1, 2, 3, 6], p=[.24, .30, .30, .10, .06]))
        fleet.append(dict(model=m, paint=int(r.integers(16)), zone=z, moving=1 if prof else 2, dir=int(r.integers(2)), s=int(r.integers(0, 65000)), plate=pl, prof=prof, kind=kd, at=(float(r.random() * 256), float(r.random() * 256))))
assert len(fleet) == N_CARS
orden = r.permutation(N_CARS)
fleet = [fleet[int(i)] for i in orden]
# Unos 900 particulares duermen en la calle, cada uno en su plaza. Una casilla del cuadro tiene hasta 14: los sectores con menos plazas dejan al resto en su garaje
plaza = {(c, s) for c in range(64) for s in range(14)}
plaza = [q for q in plaza]
plaza.sort()
plaza = [plaza[int(i)] for i in r.permutation(len(plaza))]
for f in fleet:
    if not f["prof"] and plaza and r.random() < .45:
        c, s = plaza.pop()
        f["moving"], f["spot"] = 0, c << 10 | s * 3    # de tres en tres: no se amontonan en la primera cuadra
        f["at"] = (c % 8 * 32 + 16, c // 8 * 32 + 16)
libre = np.array([p["age"] < 80 for p in folk])
gente = list(r.permutation([p["id"] for p in folk if 21 <= p["age"] <= 63 and p["job"] != J["Student"]]))
for i, f in enumerate(fleet):
    if f["prof"]:
        p = folk[int(gente.pop())]
        p["job"] = J["Police"] if f["kind"] == POLICE else J["Medic"] if f["kind"] == AMBULANCE else J["Driver"]
        p["car"], f["driver"], libre[p["id"]] = i, p["id"], False
for i, f in enumerate(fleet):
    if "driver" not in f:
        d = np.where(libre, dists(f["at"]) * r.uniform(.7, 1.3, N_FOLK), 1e9)
        p = folk[int(d.argmin())]
        libre[p["id"]], p["car"], f["driver"] = False, i, p["id"]
        if f["moving"] == 2:
            f["at"] = p["home"] if r.random() < .75 or not p["work"] else p["work"]

# ---- 3. A quien conoce cada uno ----------------------------------------------------------------------------------------------------------------
fams = groups[:nfam]
padres = [g for g in fams if max(folk[i]["age"] for i in g["who"]) > 56]
solos = [g for g in fams if len(g["who"]) <= 3 and max(folk[i]["age"] for i in g["who"]) < 48]
for g, h in list(zip([padres[int(i)] for i in r.permutation(len(padres))], [solos[int(i)] for i in r.permutation(len(solos))]))[:420]:
    who = [folk[i] for i in g["who"] + h["who"]]
    group(KIN, who, folk[g["who"][0]]["home"], 2, days(1), float(r.choice([12.5, 13, 18])), 2.5, elders=len(g["who"]))
quiere = np.where(r.random(N_FOLK) < .05, 0, 1 + (r.random(N_FOLK) < .4))
for i in r.permutation(N_FOLK):
    if quiere[i] <= 0:
        continue
    n = int(r.choice([2, 3, 4, 5, 6], p=[.22, .30, .25, .15, .08]))
    d = dists(folk[i]["home"]) + np.abs(age - age[i]) * 70 + r.uniform(0, 500, N_FOLK)
    d[quiere <= 0] = 1e9
    d[groups[folk[i]["house"]]["who"]] = 1e9
    sel = [int(q) for q in np.argpartition(d, n)[:n] if d[q] < 1e8 and q != i][:n - 1]
    if sel:
        quiere[[int(i)] + sel] -= 1
        group(FRIENDS, [folk[q] for q in [int(i)] + sel], folk[i]["fun"], 0, days(int(r.integers(1, 4))), float(r.choice([10, 11, 16.5, 17, 18, 19, 20])), float(r.choice([1, 1.5, 2])))
trab = sorted([p for p in folk if p["work"] and p["job"] not in (J["Student"], J["Driver"], J["Police"], J["Medic"])], key=lambda p: (int(p["work"][0] / 6), int(p["work"][1] / 6), p["job"]))
for k in range(0, len(trab), 5):
    q = trab[k:k + 5]
    if len(q) > 1:
        for p in q[1:]:
            p["work"] = q[0]["work"]
        group(WORK, q, lejos(q[0]["work"], 90), 0, 0b1111111, float(r.choice([13, 13.5, 14])), 1)
est = sorted([p for p in folk if p["job"] == J["Student"]], key=lambda p: (int(p["home"][0] / 32), int(p["home"][1] / 32)))
for k in range(0, len(est), 5):
    if len(est[k:k + 5]) > 1:
        group(STUDY, est[k:k + 5], lejos(est[k]["home"], 250), 0, days(4), float(r.choice([13.5, 15.5, 16])), 1.5)
cab = sorted([folk[g["who"][0]] for g in fams], key=lambda p: (int(p["home"][0] / 10), int(p["home"][1] / 10)))
for k in range(0, len(cab), 5):
    if len(cab[k:k + 5]) > 1:
        group(NEIGHBOURS, cab[k:k + 5], lejos(cab[k]["home"], 60), 0, days(3), float(r.choice([7.5, 11, 18.5, 19, 19.5])), 1)
for _ in range(150):                                    # los de siempre: la loza, el puesto de emoliente, la esquina
    c = (float(r.random() * 256), float(r.random() * 256))
    sel = np.argsort(dists(c) + r.uniform(0, 260, N_FOLK))[:8]
    group(REGULARS, [folk[int(q)] for q in sel], c, 0, days(3), float(r.choice([6.5, 7, 17, 18, 20])), 1)

# ---- 4. A disco ----------------------------------------------------------------------------------------------------------------------------------
members, mine = [], []
for g in groups:
    g["first"] = len(members)
    members += g["who"]
for p in folk:
    p["bond"] = len(mine)
    p["groups"].sort(key=lambda q: (groups[q]["kind"], q))
    mine += p["groups"]
assert len(mine) < 65536 and len(mine) == len(members) and len(groups) < 65535 and all(p["house"] >= 0 for p in folk)
out = bytearray()


def put(rows, f):
    global out
    for q in rows:
        out += struct.pack(f, *q)
    out += b"\0" * (-len(out) % 4)


put([(f["model"], f["paint"], f["zone"], f["spot"] if f["moving"] == 0 else code(f["at"]), f["moving"], f["dir"], f["s"], f["driver"], f["plate"]) for f in fleet], "<HBBHBBHHI")
put([(p["seed"], code(p["home"]), code(p["work"]) if p["work"] else NONE, code(p["fun"]), p["zone"], p["job"], p["first"], p["last"]) for p in folk], "<IHHHBBHH")
put([(p["car"], p["house"], p["bond"], p["age"], p["role"], p["flat"], p["last2"], len(p["groups"]), p["habits"]) for p in folk], "<HHHBBBBBB")
put([(g["kind"], len(g["who"]), g["first"], code(g["spot"]), g["type"], g["days"], g["hour"], g["len"], g["elders"]) for g in groups], "<BBHHBBBBH")
put([(q,) for q in members], "<H")
put([(q,) for q in mine], "<H")
cab = struct.pack("<6I", len(fleet), len(folk), len(groups), len(members), len(mine), 0)
with open(sys.argv[1], "wb") as f:
    f.write(struct.pack("<II", 0x504C4A53, zlib.crc32(cab + out)) + cab + out)
print(f"padron: {len(folk)} vecinos en {nfam} hogares y {len(casas)} casas, edades {age.min()} a {age.max()}; {len(groups)} grupos, {len(mine) / len(folk):.1f} por vecino; {len(fleet)} vehiculos de {len({f['model'] for f in fleet})} modelos, {sum(f['moving'] == 0 for f in fleet)} con plaza en la calle, {sum(f['prof'] for f in fleet)} de trabajo; {len(out) // 1024} KB")
