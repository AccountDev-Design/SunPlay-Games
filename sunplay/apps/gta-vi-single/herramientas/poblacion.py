"""La gente y los coches de la bahia: 6.000 vecinos con familia, amigos, trabajo y horario, y 3.500 vehiculos con dueno.

    gen_mundo.py llama a poblar() al final, cuando ya hay calles, edificios, plazas y locales. Escribe el recuento en poblacion.json.

Quien ya existia no cambia de numero: los vehiculos 0 a 999 conservan sitio, color y matricula, y los vecinos 0 a 2499, aspecto, casa y
trabajo. Asi las partidas guardadas siguen hablando de los mismos. Lo nuevo va detras.

Todos los vecinos son mayores de edad: es un juego con atropellos y peleas. Los hijos que aparecen son hijos adultos."""
import json
import math
import os
import re
import numpy as np
import catalogo
from catalogo import AMBULANCE, BUS, HATCH, MOTO, PICKUP, POLICE, SPORT, SUV, TAXI, TRUCK, VAN

N_CARS, N_FOLK, OLD_CARS, OLD_FOLK = 3500, 6000, 1000, 2500
U32 = 0xFFFFFFFF
NONE = 0xFFFF
JOBS = ["Office", "Shop", "Industry", "Hotel", "Leisure", "Retired", "Student", "Country", "Airport", "Split", "Driver", "Police", "Medic"]
J = {n: i for i, n in enumerate(JOBS)}
# Grupos y papeles, en el orden de game/npc/folk.h
FAMILY, KIN, FRIENDS, WORK, STUDY, NEIGHBOURS, REGULARS = range(7)
KINDS = ["familias", "parentelas", "amigos", "trabajo", "estudio", "vecinos de escalera", "parroquianos"]
ALONE, PARENT, CHILD, PARTNER, SIBLING, GRANDPARENT, FLATMATE = range(7)
ROLES = ["vive solo", "padre o madre", "hijo o hija", "pareja", "hermano o hermana", "abuelo o abuela", "companero de piso"]
EARLY, SPORTY, READER, CHATTY, HOMEBODY, NIGHTOWL, PHONE, WINDOW = (1 << i for i in range(8))
STORY = 90                                                             # metros alrededor de cada sitio que nombran las misiones
CAR_ZONES = ["Downtown", "Residential City", "Suburban City", "Financial District", "Autopistas", "Vice Beach", "Industrial District", "Aeropuerto", "Bosques y montañas", "Carreteras rurales"]
FOLK_ZONES = ["Downtown", "Residential City", "Financial District", "Vice Beach", "Suburban City", "Industrial District", "Aeropuerto", "Parques", "Bosques y montañas", "Carreteras rurales"]
CAR_GOAL = [780, 560, 320, 390, 420, 400, 230, 130, 140, 130]          # mas en el centro, las avenidas y la playa; el campo, tranquilo pero no vacio
FOLK_GOAL = [1260, 1500, 720, 780, 780, 330, 200, 240, 110, 80]
assert sum(CAR_GOAL) == N_CARS and sum(FOLK_GOAL) == N_FOLK


class Rng:
    """El mismo azar que gp4::Rng: el aspecto se decide aqui y sale igual en la consola."""
    def __init__(self, seed):
        self.s = ((seed * 2654435761) ^ 0x9E3779B9) & U32 or 1

    def u(self):
        s = self.s
        s ^= s << 13 & U32
        s ^= s >> 17
        s ^= s << 5 & U32
        self.s = s
        return s

    def i(self, n):
        return self.u() % n


HAIR = [1, 2, 3, 7, 11, 1, 2, 11, 4, 6, 12, 8]


def look(seed, elder=False):
    """Como folkLook(): cuerpo, camisa, pantalon, pelo, piel y calzado."""
    r = Rng((seed * 7 + 3) & U32)
    body, top, bottom, h, skin, shoe = r.i(24), 1 + r.i(24), 1 + r.i(12), r.u(), 1 + r.i(8), 1 + r.i(6)
    hair = (9 if (h >> 8) / 16777216 < .6 else 5) if elder else HAIR[h % 12]
    if top in (10, 11, 23):
        top -= 5
    if bottom in (12, 3):
        bottom -= 1
    return body, top, bottom, hair, skin, shoe


def before(c):
    """Los 1.000 vehiculos y 2.500 vecinos de la 1.0, con el mismo reparto y el mismo azar."""
    FLEET = [180, 160, 100, 90, 140, 100, 70, 50, 60, 50]
    MOVING = [.5, .42, .36, .5, 1, .46, .4, .16, .8, 1]
    CARS = c.cars[:500]
    left = [2] * 500
    frng = np.random.default_rng(1000)
    fleet, busy_edge = [], {}
    like = {4: {TRUCK: 3, VAN: 1.5, SPORT: 1.5}, 5: {SPORT: 3, MOTO: 3}, 6: {TRUCK: 9, VAN: 6, PICKUP: 3, SPORT: .1}, 7: {TAXI: 9, VAN: 2}, 8: {PICKUP: 5, SUV: 3, SPORT: .2, BUS: 0},
            9: {PICKUP: 5, VAN: 2, TRUCK: 2, BUS: 0}, 0: {TAXI: 4, BUS: 3, POLICE: 3}, 3: {TAXI: 3, TRUCK: .1}, 2: {SUV: 2, TRUCK: .05, BUS: .2}, 1: {HATCH: 2, TRUCK: .1, BUS: 1}}
    c.like = like
    for z, (n, moving) in enumerate(zip(FLEET, MOVING)):
        free_spots = list(frng.permutation(c.spot_by[z])) if c.spot_by[z] else []
        for k in range(n):
            mov = frng.random() < moving or not free_spots
            w = np.array([0 if not left[m] else like.get(z, {}).get(q["kind"], 1.0) * (1.6 if left[m] == 2 else 1) for m, q in enumerate(CARS)], float)
            if not mov:
                w *= [0 if q["kind"] in (BUS, TRUCK) else 1 for q in CARS]
            if w.sum() == 0:
                w = np.array(left, float)
                mov = True
            m = int(frng.choice(len(CARS), p=w / w.sum()))
            left[m] -= 1
            d = s = 0
            if mov:
                e, d, s = c.lane(frng, z, busy_edge)
                where = e
            else:
                where = int(free_spots.pop())
            fleet.append([m, int(frng.integers(16)), z, where, int(mov), d, s, int(frng.integers(1, 2 ** 31))])
    FOLK = [520, 600, 320, 300, 300, 140, 100, 120, 60, 40]
    folk = []
    for z, n in enumerate(FOLK):
        for k in range(n):
            folk.append(c.person(frng, z))
    return fleet, folk, busy_edge


class City:
    """Lo que hace falta de gen_mundo.py."""
    def __init__(s, **k):
        s.__dict__.update(k)
        s.cars = catalogo.build()
        said = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../game/gameplay/missions_data.cpp"), encoding="utf8").read()
        s.story = [(b["x"], b["z"]) for n, _, b in s.pois if f'"{n}"' in said] + [(x, z) for n, x, z in s.places if f'"#{n}"' in said] + [tuple(map(float, q.split(","))) for q in re.findall(r'"@([-\d.]+,[-\d.]+)"', said)]
        H = {s.ST[k] for k in ("Walkup", "Slab", "Corner", "Row", "House", "Bungalow", "Villa", "Court", "Deco", "Motel")}
        W = {s.ST[k] for k in ("Tower", "Twin", "Octagon", "Fins", "Cross", "Office", "Mall", "Shops", "Hotel", "Hospital", "Civic", "Warehouse", "Factory", "Garage", "Corner", "Gas", "Terminal", "Hangar", "Deco")}
        b = s.buildings
        s.bz = [7 if s.airport(q["x"], q["z"]) else q["zone"] for q in b]
        s.homes = [i for i, q in enumerate(b) if q["style"] in H and s.bz[i] in (s.RESIDENTIAL, s.SUBURB, s.DOWNTOWN, s.BEACH)]
        s.hx = np.array([[b[i]["x"], b[i]["z"]] for i in s.homes])
        s.hw = np.array([b[i]["floors"] ** .8 for i in s.homes])
        place_id = {n: i for i, (n, _, _) in enumerate(s.places)}
        s.parks = [i for i, (n, _, _) in enumerate(s.places) if n.startswith(("Parque", "Plaza", "Jardín"))]
        s.wild = [place_id[n] for n in ("Mirador Centella", "Mirador del Viento", "Mirador del Halcón", "Laguna del Monte", "Laguna Escondida", "Bosque Alto")]
        s.rural = [place_id[n] for n in ("Humedal del Sur", "Laguna del Monte", "Bosque Alto")]
        s.beach = [place_id[n] for n in ("Playa del Lido", "Paseo de la Bahía", "Faro del Cayo", "Muelle del Cayo")]
        ZK = [s.DOWNTOWN, s.RESIDENTIAL, s.FINANCIAL, s.BEACH, s.SUBURB, s.INDUSTRIAL]
        s.works = [[i for i, q in enumerate(b) if s.bz[i] == ZK[z] and q["style"] in (W if z != 1 and z != 4 else W | H)] for z in range(6)] + [[i for i in range(len(b)) if s.bz[i] == 7]] + [[], [], []]
        s.workw = [np.array([min(b[i]["floors"], 14) ** .7 for i in l], float) for l in s.works]
        s.zone_car = {s.DOWNTOWN: 0, s.RESIDENTIAL: 1, s.SUBURB: 2, s.FINANCIAL: 3, s.BEACH: 5, s.INDUSTRIAL: 6, 7: 7}

    def lane(s, rng, z, busy):
        ids = s.edge_by[z]
        w = np.array([s.edges[i][2].length for i in ids])
        for _ in range(60):
            e = int(rng.choice(ids, p=w / w.sum()))
            d = 0 if e in s.one_way else int(rng.integers(2))
            L = s.edges[e][2].length
            q = float(rng.uniform(s.trim[e][0] + 4, L - s.trim[e][1] - 4)) if L - sum(s.trim[e]) > 10 else L / 2
            if all(abs(q - o) > 13 for o in busy.get((e, d), [])):
                break
        busy.setdefault((e, d), []).append(q)
        return e, d, q

    def person(s, rng, z):
        fun = int(rng.choice(s.parks + s.beach)) if z < 7 else int(rng.choice(s.parks if z == 7 else s.wild if z == 8 else s.rural))
        cand, wt = s.works[z], s.workw[z]
        w = int(rng.choice(cand, p=wt / wt.sum())) if cand else NONE
        cx, cz = (s.buildings[w]["x"], s.buildings[w]["z"]) if cand else s.places[fun][1:]
        q = s.hw * np.exp(-np.hypot(s.hx[:, 0] - cx, s.hx[:, 1] - cz) / 520) + 1e-9
        h = s.homes[int(rng.choice(len(s.homes), p=q / q.sum()))]
        job = int(rng.choice([0, 1, 1, 3, 5, 6], p=[.44, .2, .1, .08, .08, .1])) if z in (0, 2) else int(rng.choice([1, 3, 6, 4, 5], p=[.36, .16, .26, .12, .1])) if z == 3 else 8 if z == 6 else 2 if z == 5 else 7 if z in (8, 9) else int(rng.choice([4, 5, 6], p=[.4, .4, .2])) if z == 7 else int(rng.choice([0, 1, 4, 5, 9], p=[.24, .26, .18, .22, .1]))
        return dict(seed=int(rng.integers(1, 2 ** 32)), home=h, work=w, fun=fun, zone=z, job=job, first=int(rng.integers(80)), last=int(rng.integers(80)))


def poblar(out_json=None, **k):
    c = City(**k)
    fleet, folk, busy = before(c)
    r = np.random.default_rng(6000)
    b = c.buildings

    # ---- 1. Edades de los que ya estaban ------------------------------------------------------------------------------------------
    used_look, used_name = set(), set()

    def finish(p, i):
        p["look"] = look(p["seed"], p["job"] == J["Retired"])
        p["female"] = p["look"][0] & 1
        if "age" not in p:
            p["age"] = int(r.integers(67, 85)) if p["job"] == J["Retired"] else int(r.integers(18, 26)) if p["job"] == J["Student"] else int(np.clip(r.normal(40, 11), 22, 64))
        p.update(role=ALONE, flat=0, house=-1, car=NONE, groups=[], id=i, habits=0, last2=int(r.integers(80)))
        return p

    for i, p in enumerate(folk):
        finish(p, i)
        while p["look"] in used_look:                 # dos con la misma cara y la misma ropa: el segundo se cambia
            p["seed"] = int(r.integers(1, 2 ** 32))
            p["look"] = look(p["seed"], p["job"] == J["Retired"])
            p["female"] = p["look"][0] & 1
        used_look.add(p["look"])
        while (p["female"], p["first"] % 40, p["last"], p["last2"]) in used_name:
            p["last2"] = int(r.integers(80))
        used_name.add((p["female"], p["first"] % 40, p["last"], p["last2"]))

    zone_left = [g - n for g, n in zip(FOLK_GOAL, np.bincount([p["zone"] for p in folk], minlength=10))]

    def newcomer(home, age, female=None, last=None, last2=None, kin=()):
        """Alguien nuevo en esa casa. Con parientes, se les parece en la piel y el pelo."""
        w = np.maximum(np.array(zone_left, float), .01)
        hb = b[home]
        for z in range(7):                           # se trabaja, si se puede, en el propio barrio o en los de al lado
            if c.works[z]:
                w[z] *= 1.6 if c.bz[home] == [c.DOWNTOWN, c.RESIDENTIAL, c.FINANCIAL, c.BEACH, c.SUBURB, c.INDUSTRIAL, 7][z] else 1
        z = int(r.choice(10, p=w / w.sum()))
        zone_left[z] -= 1
        p = c.person(r, z)
        p["home"], p["age"] = home, age
        if p["work"] != NONE:                        # el trabajo, cerca de casa las mas de las veces
            cand = c.works[z]
            d = np.array([math.hypot(b[i]["x"] - hb["x"], b[i]["z"] - hb["z"]) for i in cand])
            q = c.workw[z] * np.exp(-d / 900) + 1e-9
            p["work"] = int(r.choice(cand, p=q / q.sum()))
        if age >= 66:
            p["job"] = J["Retired"]
        elif age <= 25 and r.random() < .55:
            p["job"] = J["Student"]
        elif p["job"] in (J["Retired"], J["Student"]) and age > 25:
            p["job"] = int(r.choice([J["Office"], J["Shop"], J["Hotel"], J["Split"]]))
        old = p["job"] == J["Retired"]
        for t in range(4000):
            s = int(r.integers(1, 2 ** 32))
            l = look(s, old)
            if l in used_look or (female is not None and (l[0] & 1) != female):
                continue
            if kin and t < 600 and not (min(k["look"][4] for k in kin) - 1 <= l[4] <= max(k["look"][4] for k in kin) + 1):
                continue
            break
        p["seed"] = s
        used_look.add(l)
        finish(p, len(folk))
        for _ in range(400):
            f, a1, a2 = int(r.integers(40)), last if last is not None else int(r.integers(80)), last2 if last2 is not None else int(r.integers(80))
            if (p["female"], f, a1, a2) not in used_name and all(f != q["first"] % 40 or p["female"] != q["female"] for q in kin):
                break
        p["first"], p["last"], p["last2"] = f, a1, a2
        used_name.add((p["female"], f, a1, a2))
        folk.append(p)
        return p

    # ---- 2. Casas y familias -------------------------------------------------------------------------------------------------------
    groups = []

    def group(kind, who, **q):
        g = dict(kind=kind, who=[p["id"] for p in who], spot=(0, 0), days=0, hour=0, len=0, **q)
        for p in who:
            p["groups"].append(len(groups))
        groups.append(g)
        return g

    flats = {}

    def household(who, roles):
        h = who[0]["home"]
        flats[h] = flats.get(h, 0) + 1
        for p, ro in zip(who, roles):
            p["home"], p["flat"], p["role"], p["house"] = h, min(flats[h], 255), ro, len(groups)
        group(FAMILY, who)

    shares = lambda p: r.random() < .5
    old = list(r.permutation(OLD_FOLK))
    by_home = {}
    for i in old:
        by_home.setdefault(folk[i]["home"], []).append(int(i))
    done = set()
    for i in old:
        i = int(i)
        if i in done:
            continue
        s = folk[i]
        done.add(i)
        room = N_FOLK - len(folk)
        others = [folk[q] for q in by_home[s["home"]] if q not in done]
        k = r.random()
        if room <= 0 or k < .17:
            mate = next((o for o in others if abs(o["age"] - s["age"]) < 12), None)
            if mate and r.random() < .5:              # comparten piso
                done.add(mate["id"])
                household([s, mate], [FLATMATE, FLATMATE])
            else:
                household([s], [ALONE])
            continue
        if s["age"] <= 30 and k < .62:                # vive con sus padres, y quiza con hermanos y un abuelo
            who, roles = [s], [CHILD]
            pa = newcomer(s["home"], int(np.clip(s["age"] + r.integers(23, 36), 42, 65)), female=0, last=s["last"], kin=[s]) if room > 0 and r.random() < .86 else None
            ma = newcomer(s["home"], int(np.clip(s["age"] + r.integers(21, 34), 41, 65)), female=1, last=s["last2"] if pa else s["last"], kin=[s]) if N_FOLK > len(folk) and (r.random() < .9 or not pa) else None
            for p in (pa, ma):
                if p:
                    who.append(p), roles.append(PARENT)
            for _ in range(int(r.choice([0, 1, 2], p=[.45, .42, .13]))):
                if N_FOLK > len(folk):
                    who.append(newcomer(s["home"], int(np.clip(s["age"] + r.integers(-6, 7), 18, 32)), last=s["last"], last2=s["last2"], kin=[p for p in (s, pa, ma) if p])), roles.append(CHILD)
            if N_FOLK > len(folk) and r.random() < .16 and (pa or ma):
                q = pa or ma
                who.append(newcomer(s["home"], int(np.clip(q["age"] + r.integers(22, 32), 67, 87)), last=q["last"], kin=[q])), roles.append(GRANDPARENT)
            household(who, roles)
        elif s["age"] >= 41 and k < .66 and s["age"] < 70:   # con hijos ya mayores
            who, roles = [s], [PARENT]
            two = r.random() < .8
            if two:
                m = next((o for o in others if abs(o["age"] - s["age"]) < 9 and o["female"] != s["female"]), None)
                if m:
                    done.add(m["id"])
                elif N_FOLK > len(folk):
                    m = newcomer(s["home"], int(np.clip(s["age"] + r.integers(-6, 7), 40, 68)), female=1 - s["female"] if r.random() < .94 else s["female"])
                if m:
                    who.append(m), roles.append(PARENT)
            a, bb = (who + [None])[:2]
            for _ in range(int(r.choice([1, 2, 3], p=[.5, .38, .12]))):
                if N_FOLK > len(folk):
                    who.append(newcomer(s["home"], int(np.clip(min(p["age"] for p in who[:2]) - r.integers(21, 31), 18, 34)), last=a["last"], last2=(bb or a)["last"] if bb else a["last2"], kin=[p for p in (a, bb) if p])), roles.append(CHILD)
            if N_FOLK > len(folk) and s["age"] < 62 and r.random() < .13:
                who.append(newcomer(s["home"], int(np.clip(s["age"] + r.integers(22, 30), 67, 87)), last=s["last"], kin=[s])), roles.append(GRANDPARENT)
            household(who, roles if len(who) > 1 else [ALONE])
        elif k < .80:                                  # pareja
            m = next((o for o in others if abs(o["age"] - s["age"]) < 9), None)
            if m:
                done.add(m["id"])
            else:
                m = newcomer(s["home"], int(np.clip(s["age"] + r.integers(-7, 8), 20, 86)), female=1 - s["female"] if r.random() < .93 else s["female"])
            household([s, m], [PARTNER, PARTNER])
        elif k < .90:                                  # hermanos
            who = [s] + [newcomer(s["home"], int(np.clip(s["age"] + r.integers(-7, 8), 18, 84)), last=s["last"], last2=s["last2"], kin=[s]) for _ in range(1 + (r.random() < .3)) if N_FOLK > len(folk)]
            household(who, [SIBLING] * len(who) if len(who) > 1 else [ALONE])
        else:                                          # piso compartido
            who = [s]
            for o in others[:1]:
                done.add(o["id"]), who.append(o)
            who += [newcomer(s["home"], int(np.clip(s["age"] + r.integers(-6, 7), 19, 70))) for _ in range(int(r.integers(1, 3))) if N_FOLK > len(folk)]
            household(who, [FLATMATE] * len(who) if len(who) > 1 else [ALONE])
    while len(folk) < N_FOLK:                          # los que falten, casas nuevas
        h = c.homes[int(r.choice(len(c.homes), p=c.hw / c.hw.sum()))]
        s = newcomer(h, int(r.integers(24, 74)))
        k, room = r.random(), N_FOLK - len(folk)
        if room < 1 or k < .22:
            household([s], [ALONE])
        elif room < 2 or k < .55 or s["age"] < 44:
            household([s, newcomer(h, int(np.clip(s["age"] + r.integers(-6, 7), 22, 76)), female=1 - s["female"])], [PARTNER, PARTNER])
        else:
            m = newcomer(h, int(np.clip(s["age"] + r.integers(-6, 7), 42, 68)), female=1 - s["female"])
            kids = [newcomer(h, int(np.clip(min(s["age"], m["age"]) - r.integers(22, 31), 18, 32)), last=s["last"], last2=m["last"], kin=[s, m]) for _ in range(int(r.integers(1, 3))) if len(folk) < N_FOLK]
            household([s, m] + kids, [PARENT if kids else PARTNER] * 2 + [CHILD] * len(kids))
    assert len(folk) == N_FOLK and all(p["house"] >= 0 for p in folk)
    nfam = len(groups)

    # ---- 3. Oficios de volante ----------------------------------------------------------------------------------------------------
    fleet, prof = coches(c, r, fleet, busy)
    free = [p for p in folk[OLD_FOLK:] if 22 <= p["age"] <= 62 and p["job"] not in (J["Country"], J["Airport"])]
    r.shuffle(free)
    hx = np.array([[b[p["home"]]["x"], b[p["home"]]["z"]] for p in folk])

    def give(i, p):
        fleet[i]["driver"], p["car"] = p["id"], i

    for i in prof:                                     # quien vive de conducir: cada uno, su vehiculo de trabajo
        p = free.pop()
        kd = c.cars[fleet[i]["model"]]["kind"]
        p["job"] = J["Police"] if kd == POLICE else J["Medic"] if kd == AMBULANCE else J["Driver"]
        give(i, p)

    # ---- 4. Dueno de cada coche ----------------------------------------------------------------------------------------------------
    can = np.array([p["car"] == NONE and p["age"] < 82 for p in folk])
    wx = np.array([[b[p["work"]]["x"], b[p["work"]]["z"]] if p["work"] != NONE else hx[i] for i, p in enumerate(folk)])
    for i in r.permutation([i for i, f in enumerate(fleet) if "driver" not in f]):
        f = fleet[int(i)]
        x, z = c.at(f)
        d = np.minimum(np.hypot(hx[:, 0] - x, hx[:, 1] - z), np.hypot(wx[:, 0] - x, wx[:, 1] - z) * 1.25)
        if f["zone"] in (4, 8, 9):                      # por la autopista y el campo pasa gente de todas partes
            d = d * .2 + r.uniform(0, 900, len(folk))
        d = np.where(can, d * r.uniform(.8, 1.25, len(folk)), 1e9)
        p = folk[int(d.argmin())]
        can[p["id"]] = False
        give(int(i), p)
    # Los de garaje salen a la calle por delante de la casa de su dueno
    for f in fleet:
        if f["moving"] == 2 and f.get("garage") and f["zone"] not in (4, 8, 9):
            p = folk[f["driver"]]
            q = c.street(*(hx[p["id"]] if r.random() < .75 else wx[p["id"]]))
            if q:
                f["at"], f["dir"], f["s"] = q

    # ---- 5. Costumbres ---------------------------------------------------------------------------------------------------------------
    for p in folk:
        t = r.random(8)
        a = p["age"]
        h = 0
        for bit, v in ((EARLY, .22 + (a > 60) * .3), (SPORTY, .24 if a < 45 else .10 if a < 66 else .03), (READER, .16 + (a > 55) * .22), (CHATTY, .30), (HOMEBODY, .18), (NIGHTOWL, .28 if a < 35 else .08), (PHONE, .42 if a < 40 else .15), (WINDOW, .25)):
            h |= bit * (t[int(math.log2(bit))] < v)
        if h & EARLY:
            h &= ~NIGHTOWL
        p["habits"] = int(h)

    # ---- 6. Parentelas, amigos, trabajo, estudios, escalera y locales de siempre ----------------------------------------------------------
    poi = {}
    for i, (n, kind, bd) in enumerate(c.pois):
        poi.setdefault(kind, []).append((i, bd["x"], bd["z"]))
    near = lambda l, x, z: min(l, key=lambda q: (q[1] - x) ** 2 + (q[2] - z) ** 2)
    parks = [(i, *c.places[i][1:]) for i in c.parks + c.beach]

    def meet(g, spot, hours, days, length):            # spot: (0 lugar, 1 local, 2 casa; numero)
        g["spot"], g["hour"], g["len"], g["days"] = spot, int(round(hours * 2)) % 48, int(length * 2), int(days)
        return g

    def days(n):
        return int(sum(1 << int(d) for d in r.choice(7, n, replace=False)))

    def centre(ids):
        return hx[ids].mean(0)

    fam = groups[:nfam]
    for g in fam:                                       # las familias salen juntas una o dos veces por semana
        if len(g["who"]) < 2:
            continue
        x, z = centre(g["who"])
        u = r.random()
        spot = (0, near(parks, x, z)[0]) if u < .55 else (1, near(poi["food"] + poi["cafe"], x, z)[0]) if u < .85 else (0, int(r.choice(c.beach)))
        meet(g, spot, r.choice([11, 12, 17, 18, 19, 20]), days(2 if r.random() < .6 else 1), r.choice([1.5, 2, 2.5]))
    lonely = [g for g in fam if len(g["who"]) <= 3]
    r.shuffle(lonely)
    parents = [g for g in fam if any(folk[i]["role"] in (PARENT, PARTNER, ALONE) and folk[i]["age"] > 56 for i in g["who"])]
    r.shuffle(parents)
    taken = set()
    for g in parents[:620]:                             # hijos y hermanos que ya viven por su cuenta: se ven una vez por semana
        if id(g) in taken:
            continue
        top = max(folk[i]["age"] for i in g["who"])
        x, z = centre(g["who"])
        cand = [q for q in lonely if id(q) not in taken and q is not g and all(18 < top - folk[i]["age"] < 42 for i in q["who"][:1])][:80]
        if not cand:
            continue
        cand.sort(key=lambda q: np.hypot(*(centre(q["who"]) - (x, z))) * r.uniform(.6, 1.6))
        q = cand[:1 + (r.random() < .35)]
        taken.add(id(g))
        for o in q:
            taken.add(id(o))
            ch = folk[o["who"][0]]                       # el hijo o la hija lleva el apellido de sus padres
            key = (ch["female"], ch["first"] % 40, folk[g["who"][0]]["last"], ch["last2"])
            if ch["id"] >= OLD_FOLK and ch["role"] in (ALONE, PARTNER, FLATMATE) and key not in used_name:
                used_name.discard((ch["female"], ch["first"] % 40, ch["last"], ch["last2"])), used_name.add(key)
                ch["last"] = key[2]
        who = [folk[i] for h in [g] + q for i in h["who"]][:12]
        u = r.random()
        meet(group(KIN, who, elders=len(g["who"])), (2, folk[g["who"][0]]["home"]) if u < .4 else (1, near(poi["food"], x, z)[0]) if u < .7 else (0, near(parks, x, z)[0]), r.choice([12.5, 13, 18, 19]), days(1), r.choice([2, 3]))

    social = np.array([p["habits"] for p in folk])
    age = np.array([p["age"] for p in folk])
    want = np.where(r.random(N_FOLK) < .05, 0, 1 + (r.random(N_FOLK) < .33 + .25 * ((social & CHATTY) > 0)))
    for i in r.permutation(N_FOLK):                    # amigos: edad parecida; la mitad de las veces, del barrio
        if want[i] <= 0:
            continue
        n = int(r.choice([2, 3, 4, 5, 6], p=[.22, .30, .25, .15, .08]))
        d = np.hypot(*(hx - hx[i]).T) * (1 if r.random() < .55 else .12) + np.abs(age - age[i]) * 70 + r.uniform(0, 500, N_FOLK)
        house = {q for q in groups[folk[i]["house"]]["who"]}
        d = np.where(want > 0, d, 1e9)
        d[list(house)] = 1e9
        sel = [int(q) for q in np.argpartition(d, n)[:n] if d[q] < 1e8 and q != i][:n - 1]
        if not sel:
            continue
        who = [int(i)] + sel
        want[who] -= 1
        x, z = centre(who)
        a = age[who].mean()
        u = r.random()
        if a < 34 and u < .35:
            spot, hr = (1, near(poi["bar"], x, z)[0]), r.choice([20, 21, 22, 22.5])
        elif u < .55:
            spot, hr = (1, near(poi["cafe"] + poi["food"], x, z)[0]), r.choice([10.5, 16.5, 17, 18, 19.5, 20])
        elif u < .62 and a < 50:
            spot, hr = (1, near(poi["gym"], x, z)[0]), r.choice([7.5, 18, 19])
        elif u < .75:
            spot, hr = (0, int(r.choice(c.beach))), r.choice([10, 11, 16, 17])
        else:
            spot, hr = (0, near(parks, x, z)[0]), r.choice([10, 11, 17, 18, 19])
        meet(group(FRIENDS, [folk[q] for q in who]), spot, hr, days(int(r.integers(1, 4))), r.choice([1, 1.5, 2, 2.5]))

    by = {}
    for p in folk:
        if p["job"] not in (J["Retired"], J["Student"], J["Leisure"], J["Driver"], J["Police"], J["Medic"]) and p["work"] != NONE:
            by.setdefault(p["work"], []).append(p)
    eat = poi["food"] + poi["cafe"]
    for w, l in by.items():                             # companeros: comen juntos y a veces salen despues
        l.sort(key=lambda p: (p["job"], p["id"]))
        for k in range(0, len(l), 7):
            q = l[k:k + 7]
            if len(q) > 1:
                x, z = b[w]["x"], b[w]["z"]
                e = near(eat, x, z)
                g = near(parks, x, z)
                far = math.hypot(e[1] - x, e[2] - z) > 420
                meet(group(WORK, q), (0, g[0]) if far else (1, e[0]), r.choice([13, 13.5, 14]), 0b1111111, 1)
    st = [p for p in folk if p["job"] == J["Student"]]
    st.sort(key=lambda p: (int(hx[p["id"]][0] / 500), int(hx[p["id"]][1] / 500), p["id"]))
    for k in range(0, len(st), 5):
        if len(st[k:k + 5]) > 1:
            x, z = centre([p["id"] for p in st[k:k + 5]])
            meet(group(STUDY, st[k:k + 5]), (0, near(parks, x, z)[0]) if r.random() < .5 else (1, near(poi["cafe"], x, z)[0]), r.choice([15, 15.5, 16]), days(4), 1.5)
    same = {}
    for g in fam:
        same.setdefault(folk[g["who"][0]]["home"], []).append(g)
    lone = []
    for h, l in same.items():                          # escalera: uno o dos de cada casa
        who = [folk[i] for g in l for i in g["who"][:2]]
        if len(l) > 1:
            for k in range(0, len(who), 8):
                if len(who[k:k + 8]) > 1:
                    x, z = b[h]["x"], b[h]["z"]
                    meet(group(NEIGHBOURS, who[k:k + 8]), (0, near(parks, x, z)[0]), r.choice([18.5, 19, 19.5, 20]), days(2), 1)
        else:
            lone.append(folk[l[0]["who"][0]])
    lone.sort(key=lambda p: (int(hx[p["id"]][0] / 160), int(hx[p["id"]][1] / 160), p["id"]))
    for k in range(0, len(lone), 5):                   # en las casas sueltas, los de la misma manzana
        if len(lone[k:k + 5]) > 1:
            x, z = centre([p["id"] for p in lone[k:k + 5]])
            meet(group(NEIGHBOURS, lone[k:k + 5]), (0, near(parks, x, z)[0]), r.choice([11, 18.5, 19]), days(2), 1)
    hour = dict(cafe=(8, 9, 10.5, 16.5), bar=(20, 21, 22, 23), food=(13, 14, 20, 21), gym=(7, 8, 18, 19), market=(10, 12, 18), clothes=(12, 17, 18))
    for kind, l in poi.items():
        if kind not in hour:
            continue
        for i, x, z in l:
            d = np.hypot(hx[:, 0] - x, hx[:, 1] - z) + r.uniform(0, 260, N_FOLK) + (age > 58) * (500 if kind in ("bar", "gym") else 0)
            sel = np.argsort(d)[:54]
            r.shuffle(sel)
            for k in range(0, 54, 9):
                meet(group(REGULARS, [folk[int(q)] for q in sel[k:k + 9]]), (1, i), r.choice(hour[kind]), days(3), 1)

    # ---- 7. Listas para la consola y recuento ------------------------------------------------------------------------------------------
    members, mine = [], []
    for g in groups:
        g["first"] = len(members)
        members += g["who"]
    for p in folk:
        p["bond"] = len(mine)
        p["groups"].sort(key=lambda q: (groups[q]["kind"], q))
        mine += p["groups"]
    assert len(mine) < 65536 and len(members) == len(mine) and max(len(g["who"]) for g in groups) <= 12
    recuento(c, fleet, folk, groups, nfam, out_json)
    return ([(f["model"], f["paint"], f["zone"], f["at"], f["moving"], f["dir"], int(round(f["s"] * 10)), f["driver"], f["plate"]) for f in fleet],
            [(p["seed"], p["home"], p["work"], p["fun"], p["zone"], p["job"], p["first"], p["last"]) for p in folk],
            [(p["car"], p["house"], p["bond"], p["age"], p["role"], p["flat"], p["last2"], len(p["groups"]), p["habits"]) for p in folk],
            [(g["kind"], len(g["who"]), g["first"], g["spot"][1], g["spot"][0], g["days"], g["hour"], g["len"], g.get("elders", 0)) for g in groups], members, mine)


def coches(c, r, old, busy):
    """Los 1.000 de antes, sin modelos repetidos, y 2.500 mas. Devuelve tambien los que lleva alguien que vive de conducir."""
    kind = [m["kind"] for m in c.cars]
    pool = {}
    for m in r.permutation(np.arange(500, N_CARS)):
        pool.setdefault(kind[m], []).append(int(m))
    fleet, seen = [], set()
    for m, paint, z, at, mov, d, s, plate in old:
        if m in seen:                                    # la segunda copia estrena modelo, de su misma clase
            m = pool[kind[m]].pop()
        seen.add(m)
        fleet.append(dict(model=m, paint=paint, zone=z, at=at, moving=mov, dir=d, s=s, plate=plate))
    room = [g - n for g, n in zip(CAR_GOAL, np.bincount([f["zone"] for f in fleet], minlength=10))]
    taken = {f["at"] for f in fleet if not f["moving"]}
    # Donde ocurre la historia no aparca nadie nuevo: esas calles se quedan con los coches que ya tenian
    calm = lambda q: all(math.hypot(c.spots[q][0] - x, c.spots[q][1] - z) > STORY for x, z in c.story)
    spots = {z: [int(q) for q in r.permutation(l) if q not in taken and calm(q)] for z, l in c.spot_by.items()}
    street = {0: 130, 1: 150, 2: 90, 3: 50, 5: 90, 6: 40, 7: 20}    # con plaza en la calle; los demas duermen en un garaje
    plates = {f["plate"] for f in fleet}
    prefer = {"limusina": {3: 6, 5: 4}, "limusina_larga": {3: 8, 5: 6}, "descapotable": {5: 5}, "descapotable_clasico": {5: 6}, "biplaza": {5: 4}, "playero": {5: 7, 8: 3}, "cuadrado": {8: 5, 9: 5}, "expedicion": {8: 5, 9: 4}, "trabajo": {6: 6, 9: 5}, "carga_clasica": {9: 6, 8: 3},
              "ejecutiva": {3: 4, 0: 2}, "micro": {0: 3, 3: 2}, "urbano": {0: 2.5}, "ranchera": {2: 4}, "familiar": {2: 4}, "monovolumen": {2: 4}, "mono_corto": {2: 4}, "combi": {5: 6}, "bus_turistico": {5: 9, 0: 4}, "bus_escolar": {2: 8, 1: 4}, "autocaravana": {8: 5, 4: 3}}
    rare = [TRUCK, BUS, TAXI, POLICE, AMBULANCE, MOTO, VAN, PICKUP]
    order = [m for k in rare for m in pool.get(k, [])] + [int(m) for m in r.permutation([m for k, l in pool.items() if k not in rare for m in l])]
    for m in order:
        w = np.array([max(n, 0) * c.like.get(z, {}).get(kind[m], 1.0) * prefer.get(c.cars[m]["body"], {}).get(z, 1) for z, n in enumerate(room)], float)
        if kind[m] == TRUCK:
            w *= [.05, .1, .05, .1, 3, .1, 4, 1, .6, 1.5]
        if w.sum() == 0:
            w = np.maximum(np.array(room, float), 0)
        z = int(r.choice(10, p=w / w.sum()))
        room[z] -= 1
        f = dict(model=m, paint=int(r.integers(16)), zone=z, dir=0, s=0)
        while (p := int(r.integers(1, 2 ** 31))) in plates:
            pass
        plates.add(p)
        f["plate"] = p
        if kind[m] not in (TRUCK, BUS, TAXI, POLICE, AMBULANCE) and street.get(z, 0) > 0 and spots[z] and r.random() < .45:
            street[z] -= 1
            f.update(moving=0, at=spots[z].pop())
        else:
            e, d, s = c.lane(r, z, busy)
            f.update(moving=2, at=e, dir=d, s=s, garage=True)
        fleet.append(f)
    prof = []
    for i, f in enumerate(fleet):                       # moving: 0 plaza en la calle, 1 trabaja en la calle, 2 sale de un garaje
        k = kind[f["model"]]
        if k in (TRUCK, BUS, TAXI, POLICE, AMBULANCE) or (k == VAN and f["moving"] and r.random() < .5):
            if f["moving"] == 0:                         # taxis y ambulancias que tenian plaza: la conservan como base
                pass
            else:
                f["moving"] = 1
            prof.append(i)
        elif f["moving"] == 1:
            f["moving"] = 2
    c.at = lambda f: c.spots[f["at"]][:2] if f["moving"] == 0 else (lambda q: (q.x, q.y))(c.edges[f["at"]][2].interpolate(f["s"]))
    pts, ids = [], []
    for z in (0, 1, 2, 3, 5, 6, 7):
        for e in c.edge_by[z]:
            L = c.edges[e][2].length
            for q in np.arange(c.trim[e][0] + 6, L - c.trim[e][1] - 6, 14):
                p = c.edges[e][2].interpolate(q)
                pts.append((p.x, p.y)), ids.append((e, float(q)))
    pts = np.array(pts)

    def near(x, z):
        k = int(((pts[:, 0] - x) ** 2 + (pts[:, 1] - z) ** 2).argmin())
        e, q = ids[k]
        return e, 0 if e in c.one_way else int(r.integers(2)), q
    c.street = near
    assert len(fleet) == N_CARS and len({f["model"] for f in fleet}) == N_CARS
    return fleet, prof


def recuento(c, fleet, folk, groups, nfam, path):
    q = lambda l, names: {n: int(v) for n, v in zip(names, np.bincount(l, minlength=len(names)))}
    R = dict(vehiculos=len(fleet), modelos=len({f["model"] for f in fleet}), repetidos=len(fleet) - len({f["model"] for f in fleet}), matriculas=len({f["plate"] for f in fleet}), conductores=len({f["driver"] for f in fleet}),
             vehiculos_por_zona=q([f["zone"] for f in fleet], CAR_ZONES), base=q([f["moving"] for f in fleet], ["plaza en la calle", "trabaja en la calle", "garaje"]),
             vecinos=len(folk), aspectos=len({p["look"] for p in folk}), nombres=len({(p["female"], p["first"] % 40, p["last"], p["last2"]) for p in folk}), vecinos_por_zona=q([p["zone"] for p in folk], FOLK_ZONES), oficios=q([p["job"] for p in folk], JOBS),
             papeles=q([p["role"] for p in folk], ROLES), grupos=q([g["kind"] for g in groups], KINDS), familias_de_dos_o_mas=sum(len(g["who"]) > 1 for g in groups[:nfam]), casas=nfam, edad=[min(p["age"] for p in folk), float(np.mean([p["age"] for p in folk])), max(p["age"] for p in folk)],
             sin_nadie=sum(all(len(groups[g]["who"]) < 2 for g in p["groups"]) for p in folk), grupos_por_vecino=float(np.mean([len(p["groups"]) for p in folk])))
    for n, v in R.items():
        print(f"{n}: {v}")
    if path:
        json.dump(R, open(path, "w", encoding="utf8"), ensure_ascii=False, indent=1)
