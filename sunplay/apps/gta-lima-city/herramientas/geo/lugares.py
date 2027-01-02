"""Establecimientos reales: del dato abierto (Overture Maps, lugares) al edificio que les toca, con su letrero.

Entran los que traen nombre legible y una confianza de 0,4 o mas. Cada uno va al edificio que contiene su punto o al mas cercano de la calle que dice su direccion.
No se inventa ninguno: el que no encuentra edificio queda en el catalogo como pendiente, con el motivo. La fachada es ESTIMADA salvo el nombre, el sitio y el
tamano: no hay fotografias con licencia de cada local.

El catalogo (docs/data/sjl_establecimientos.csv) lleva el estado de cada uno, con los siete de siempre: pendiente de investigacion, identificado, referencia
verificada, en construccion, construido, revisado y completado."""
import collections
import csv
import math
import re
import unicodedata

import numpy as np
import shapely
from shapely import STRtree

from territorios import CLAVE

# Clase de letrero: es tambien el color (herramientas/recursos.cpp, LETRERO) y el icono del mapa
CLASES = "tienda comida mercado farmacia banco salud colegio templo hotel grifo taller belleza ocio institucion servicio super calle estacion".split()
CL = {n: i for i, n in enumerate(CLASES)}
REGLAS = [   # la primera que acierta; se mira la categoria del dato y, si no aclara, el nombre
    ("farmacia", r"pharmacy|drug_store", r"\b(botica|farmacia|inkafarma|mifarma)"),
    ("banco", r"^bank|credit_union|^atm|financial_service", r"\b(bcp|interbank|bbva|scotiabank|mibanco|caja (arequipa|huancayo|piura|cusco|trujillo)|banco de la naci)"),
    ("grifo", r"gas_station|fuel", r"\b(grifo|primax|repsol|petroper|pecsa)\b"),
    ("mercado", r"farmers_market|market_stall", r"\b(mercado|mercadillo|feria|campo ferial)\b"),
    ("super", r"supermarket|shopping_mall|department_store|warehouse_club", r"\b(plaza vea|tottus|metro$|wong|makro|mall|centro comercial|c\.c\.|promart|maestro|sodimac|oechsle|ripley|saga falabella|mega ?plaza)\b"),
    ("colegio", r"school|education|college|university|place_of_learning|campus|tutoring|day_care", r"\b(i\.?e\.?p?\.?|colegio|instituci[oó]n educativa|academia|cetpro|instituto|jard[ií]n|nido|senati|universidad|trilce|innova)\b"),
    ("templo", r"place_of_worship|religious|church|mosque|temple", r"\b(iglesia|parroquia|capilla|templo|iasd|adventista|asambleas? de dios|sal[oó]n del reino)\b"),
    ("salud", r"hospital|clinic|health|medical|dental|doctor|diagnostic|care_facility|rehabilitation|optic|eye_care|womens_care|medicine", r"\b(hospital|cl[ií]nica|policl[ií]nic|posta|centro de salud|dental|odontol|[oó]ptica)\b"),
    ("institucion", r"police|fire_station|government|courthouse|library|community|civic|public_|post_office|embassy|jail", r"\b(comisar[ií]a|bomberos|municipalidad|reniec|serenazgo)\b"),
    ("hotel", r"hotel|lodging|motel|hostel", r"\b(hostal|hotel|hospedaje)\b"),
    ("comida", r"restaurant|eatery|food|cafe|coffee|bakery|bar$|juice|ice_cream|pizz|diner|winery|bistro", r"\b(poller[ií]a|chifa|cevicher[ií]a|restaurante?|jugueria|panader[ií]a|pasteler[ií]a|broaster|pizz)"),
    ("taller", r"automotive|vehicle|auto_|motorcycle|car_wash|tire", r"\b(taller|lubricentro|llanter[ií]a|repuestos|car ?wash)\b"),
    ("belleza", r"beauty|hair|barber|spa|wellness|nail|tattoo", r"\b(barber|sal[oó]n|spa|peluquer)"),
    ("ocio", r"gym|fitness|sport|dance|music|theat|cinema|movie|arcade|casino|entertainment|recreation|pool|lounge|club|venue|stadium", r"\b(gym|gimnasio|discoteca|karaoke|losa|complejo deportivo)\b"),
    ("tienda", r"store|shop|dealer|retail|supplier|wholesal|florist|convenience|boutique|clothing", r"\b(bodega|ferreter|librer|minimarket|tienda|boutique|zapater|bazar)"),
    ("servicio", r".", r"."),
]
# Cosas que no son un local con puerta a la calle: ni letrero ni edificio
SIN_LOCAL = re.compile(r"^(park|playground|sport_field|historic_site|landmark|bus_stop|train_station|public_transit|neighborhood|natural|river|mountain|beach|farm|plaza|street|bridge|sport_league|media_service|aquarium)")
VIAS = {"avenida": "av", "av": "av", "jiron": "jr", "jr": "jr", "calle": "ca", "ca": "ca", "cal": "ca", "pasaje": "pj", "psje": "pj", "pj": "pj", "prolongacion": "prol", "prol": "prol"}
GENERICAS = set("ie iep iei institucion educativa educativo publica publico privada privado particular colegio academia iglesia templo parroquia capilla restaurante restaurant bodega tienda botica farmacia centro comercial san juan lurigancho sjl peru lima sede oficial eirl sac".split())
# Fichas que son el nombre y los apellidos de alguien (salen del registro de contribuyentes): no se pinta a un particular en una fachada
PILA = set("""rodriguez garcia flores sanchez quispe huaman mamani rojas diaz torres lopez gonzales gonzalez perez chavez vasquez ramos ramirez mendoza espinoza castillo gutierrez romero vargas
fernandez ruiz cruz silva martinez castro condori ccori herrera reyes salazar cordova huaynate morales alvarez medina aguilar guerrero salinas campos rivera delgado leon ortiz paredes cardenas soto vega valverde
palomino carrasco cabrera contreras peralta guzman zamora chuquillanqui poma ventura tello bautista navarro acosta suarez miranda villanueva nunez pena ayala bravo caceres cespedes huamani inga juarez luna maldonado
montes ochoa pacheco quiroz robles sandoval solis trujillo valencia velasquez zapata luz alida maria jose juan luis carlos jorge ana rosa carmen julia elena miguel angel pedro cesar victor manuel walter edgar percy
wilfredo gladys norma nelly elizabeth patricia sonia marleny yolanda teodoro felix hugo raul oscar ruben david daniel roberto alberto enrique fernando javier martha silvia veronica jessica karina milagros""".split())


def particular(n):
    w = [q for q in llano(n).split() if q not in MENOR]
    return 3 <= len(w) <= 5 and all(q.isalpha() for q in w) and sum(q in PILA for q in w) >= max(2, len(w) - 1)


MENOR = {"de", "del", "la", "las", "los", "el", "y", "e", "en", "s", "n", "sn", "no", "nro"}


def llano(t):
    t = unicodedata.normalize("NFD", t.lower())
    return re.sub(r"[^a-z0-9 ]+", " ", "".join(c for c in t if unicodedata.category(c) != "Mn"))


def nucleo(t):
    """Palabras que distinguen una calle: 'Av. Próceres de la Independencia 2701' -> {proceres, independencia}"""
    return {w for w in llano(t).split() if w not in VIAS and w not in MENOR and not w.isdigit() and len(w) > 2}


def clase(cat, tax, nm):
    c, n = f"{cat} {tax}".strip(), nm.lower()
    for k, rc, rn in REGLAS[:-1]:
        if re.search(rn, n) and not (k in ("super", "mercado") and re.search(r"restaurant|dental|gym|clinic|service|dealer", c)):
            return k
    for k, rc, rn in REGLAS[:-1]:
        if c and re.search(rc, c):
            return k
    return "servicio"


def legible(n):
    """El nombre, como cabe en un letrero. None: no es un nombre (telefonos, direcciones web, numeros de RUC)."""
    n = re.sub(r"\s+", " ", re.sub(r"[\U0001F000-\U0010FFFF\u2600-\u27BF\uFE0F]", "", n)).strip(" .-|,'\"")
    n = re.split(r"\s[|·•]\s|\s-\s(?=San Juan|SJL|Lima|Sede)|, S\.?J\.?L", n)[0].strip(" .-|,")
    entero = n
    n = re.sub(r"\s*[-,(]?\s*\b(SJL|San Juan de Lurigancho|S\.J\.L\.?|Lima(?:[ -]Per[uú])?)\b\)?\.?$", "", n, flags=re.I).strip(" .-|,(")
    if CLAVE == "centro" and re.search(r"\b(de|del|la|el|en|y)$", n):   # «Catedral de Lima» no es «Catedral de»
        n = entero
    n = "".join(c for c in n if c.isascii() and c.isprintable() or c in "áéíóúüñÁÉÍÓÚÜÑ°ªº¡¿’")
    n = n.replace("’", "'").replace("º", "°").replace("ª", "°")
    letras = sum(c.isalpha() for c in n)
    if letras < 3 or letras < .5 * len(n.replace(" ", "")) or re.search(r"www|http|\.com|@|\d{6,}", n.lower()):
        return None
    if len(n) > 42:
        n = corto(n)
    if len(n) > 42:                                    # se corta en una palabra entera
        n = n[:42].rsplit(" ", 1)[0].rstrip(" .-,")
    return n


ABREVIA = ((r"Instituci[oó]n Educativa (Privada|Particular)|\bI\.?E\.?P\.?\b", "I.E.P."), (r"Instituci[oó]n Educativa( P[uú]blica)?", "I.E."), (r"Iglesia Adventista del S[eé]ptimo D[ií]a", "Iglesia Adventista"), (r"^Iglesia ", "Igl. "), (r"Restaurante? ", "Rest. "),
           (r"Parroquia ", "Pquia. "), (r"Centro Comercial", "C.C."), (r"Municipalidad", "Munic."), (r"Centro de Salud", "C.S."), (r"Consultorio", "Cons."), (r"Servicios?\b", "Serv."), (r"Asociaci[oó]n", "Asoc."), (r"Universidad", "Univ."), (r"Avenida|\bAv ", "Av. "), (r"Supermercados?", "Super"))


def corto(t):
    """Lo que se pinta: si no cabe en una linea de 28 letras, con las abreviaturas de los letreros de verdad. El catalogo guarda el nombre entero."""
    for a, b in ABREVIA:
        if len(t) <= 28:
            break
        t = re.sub(r"\s+", " ", re.sub(a, b, t)).strip()
    return t


LEJANO = re.compile(r"\b(Lur[ií]n|Los Olivos|Comas|Callao|Miraflores|San Borja|Surco|Chorrillos|Puente Piedra|Ventanilla|Villa El Salvador|Carabayllo)\b|Plaza de Armas de Cuzco", re.I)


def limpia(places):
    """De los territorios nuevos: fuera caritas, rayas bajas y etiquetas del propio mapa; y fuera lo que dice ser de un distrito que no esta aqui. Casi siempre es un punto mal
    puesto, y no hay con que comprobarlo."""
    out, lejos = [], 0
    for p in places:
        n = re.sub(r"\\n|[_~]|\^_\^|\s[:;]-?[D)(]+(?=\s|$)|\|\|.*$|!{2,}|\.{3,}", " ", p["name"])
        n = re.sub(r"\s*-?\s*P[aá]gina Oficial\s*$|\s*-?\s*Oficial\s*$", "", re.sub(r"\s+", " ", n)).strip(" -,#")
        if n.count('"') == 1:
            n = n.replace('"', "").strip()
        if re.match(r"\w+=\w+", n) or "=" in p["name"]:
            continue
        if LEJANO.search(n):
            lejos += 1
            continue
        out.append({**p, "name": n})
    return out, lejos


def reune(places, extras):
    """Lista limpia y sin repetidos, de mas a menos fiable."""
    out, visto, tirados = [], collections.defaultdict(list), collections.Counter()
    for p in extras + sorted(places, key=lambda q: (-q["conf"], q["id"])):
        n = legible(p["name"])
        if p["conf"] < .4:
            tirados["confianza menor de 0,4"] += 1
            continue
        if n is None:
            tirados["sin nombre legible"] += 1
            continue
        if SIN_LOCAL.match(p["cat"] or ""):
            tirados["no es un local"] += 1
            continue
        if particular(p["name"]):
            tirados["nombre de un particular"] += 1
            continue
        # Repetido: la misma clase de local a menos de 130 m y casi las mismas palabras, sin contar las que lleva cualquiera ("IE 142" e "Institucion Educativa 0142")
        k, cl = {w.lstrip("0") for w in llano(p["name"]).split() if w not in MENOR and w not in GENERICAS and w not in VIAS and (len(w) > 2 or w.isdigit())} or {llano(n).strip()}, clase(p["cat"] or "", p["tax"] or "", n)
        cx, cz = int(p["x"] // 130), int(p["z"] // 130)
        if any(c == cl and math.hypot(p["x"] - a, p["z"] - b) < 130 and len(k & q) >= .7 * min(len(k), len(q)) for i in (-1, 0, 1) for j in (-1, 0, 1) for q, c, a, b in visto[cx + i, cz + j]):
            tirados["repetido"] += 1
            continue
        visto[cx, cz].append((k, cl, p["x"], p["z"]))
        out.append({**p, "rot": n, "clase": cl})
    return out, tirados


def numeracion(places, calle, numero):
    """Donde cae el numero de una calle, por los locales vecinos que si traen direccion. Para lo que solo se conoce por su direccion."""
    q = nucleo(calle)
    v = []
    for p in places:
        m = re.search(r"^\D*?([A-Za-zÁÉÍÓÚáéíóúñÑ. ]+?)\s*(?:N[°.ro]*\s*)?#?(\d{2,4})\b", p["addr"] or "")
        if m and nucleo(m[1]) == q and p["conf"] > .4:
            v.append((int(m[2]), p["x"], p["z"]))
    v.sort(key=lambda t: abs(t[0] - numero))
    return v


def coloca(L, c, calle_de, solido, K):
    """A cada lugar, su edificio. `c`: columnas de los edificios (x, z, w, d, fx, fz, fl, row, area). Devuelve el indice o -1, y el motivo."""
    n = len(c["x"])
    o, f = np.column_stack([c["x"], c["z"]]), np.column_stack([c["fx"], c["fz"]])
    r = np.column_stack([f[:, 1], -f[:, 0]])
    a, b = r * (c["w"] / 2)[:, None], f * (c["d"] / 2)[:, None]
    poly = shapely.polygons(np.stack([o + a + b, o - a + b, o - a - b, o + a - b], axis=1))
    T = STRtree(poly)
    nombres = [nucleo(s) if s else frozenset() for s in calle_de]
    tiene = collections.Counter()
    sitio, motivo = [], []
    for p in L:
        q = shapely.Point(p["x"], p["z"])
        k = [i for i in T.query(q.buffer(48)) if solido[i] and c["w"][i] > 2.4 and c["area"][i] > 14]
        if not k:
            sitio.append(-1), motivo.append("sin edificio a menos de 48 m")
            continue
        dice = nucleo((p["addr"] or "").split(",")[0])
        k = np.array(k)
        d = shapely.distance(poly[k], q)
        suya = np.array([bool(dice & nombres[i]) for i in k])
        cabe = np.maximum(1, np.floor(c["w"][k] / 4.2)) + np.where(c["fl"][k] > 1, 1, 0)
        lleno = np.array([tiene[i] for i in k]) >= cabe
        grande = p["clase"] in ("super", "colegio", "templo", "mercado") or p["tax"] in ("hospital", "shopping_mall")
        coste = d + np.where(c["row"][k], 0, 9) + (np.where(suya, 0, 16) if suya.any() else 0) + np.where(lleno, 60, 0) + 5 * np.array([tiene[i] for i in k])
        if grande:
            coste = coste - np.minimum(18, np.sqrt(c["area"][k]) * .55)
        i = int(k[np.argmin(coste)])
        if tiene[i] >= cabe[np.argmin(coste)] + 1:
            sitio.append(-1), motivo.append("las fachadas de alrededor ya estan llenas")
            continue
        tiene[i] += 1
        sitio.append(i), motivo.append("en su calle" if dice & nombres[i] else "por cercania")
    return np.array(sitio), motivo


def catalogo(path, L, sitio, motivo, tirados, lonlat, distrito=None):
    """Una fila por establecimiento. Con `distrito`, ademas su identificador (el de Overture Maps: no cambia de una version a otra), el distrito y la fecha del dato."""
    mas = distrito is not None
    with open(path, "w", newline="", encoding="utf8") as f:
        w = csv.writer(f)
        w.writerow((["id", "distrito"] if mas else []) + ["nombre", "clase", "categoria_del_dato", "direccion", "latitud", "longitud", "confianza_del_dato", "fuente", "referencia_visual", "estado", "verificacion"])
        for p, i, m in sorted(zip(L, sitio, motivo), key=lambda t: (t[0]["clase"], t[0]["rot"])):
            lo, la = lonlat(p["x"], p["z"])
            w.writerow(([p["id"], distrito] if mas else []) + [p["rot"], p["clase"], p["cat"] or "", re.sub(r"\s*https?://\S+", "", p["addr"] or "").strip(), f"{la:.6f}", f"{lo:.6f}", f"{p['conf']:.2f}", p["src"], "no hay", "construido" if i >= 0 else "identificado",
                        ("nombre y sitio, del dato; letrero " + m + "; fachada estimada") if i >= 0 else m])
    return tirados
