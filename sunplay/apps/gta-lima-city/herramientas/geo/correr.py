"""Lleva un territorio ya hecho a la esquina de otro que nace mas al oeste: todo lo que es una posicion se corre un numero entero de sectores, y nada mas cambia.

Como el corrimiento es multiplo de 468 m, lo es de la casilla de altura (9 m), de la celda (2,25), del trozo (117) y del cuadro lejano (39): lo que hay dentro de cada
sector sale identico, y sus paginas ya publicadas siguen valiendo byte a byte."""
import numpy as np
import shapely

from comun import CORRE, SECTOR
from territorios import TERRITORIOS


def carga(ruta):
    import pickle
    with open(ruta, "rb") as f:
        v = pickle.load(f)
    return corre(v, CORRE - TERRITORIOS[v["territorio"]]["corre"])


def _geo(g, d):
    return shapely.transform(g, lambda c: c + (d, 0.0))


def _lista(l, d):
    """Una lista de figuras, o de tuplas y diccionarios que llevan alguna dentro. De golpe: son cientos de miles."""
    if not l:
        return l
    q = l[0]
    if isinstance(q, shapely.Geometry) or q is None:
        a = np.array(l, dtype=object)
        m = np.array([isinstance(g, shapely.Geometry) for g in l])
        a[m] = _geo(a[m], d)
        return list(a)
    if isinstance(q, tuple):
        k = [i for i, e in enumerate(q) if isinstance(e, shapely.Geometry)]
        assert len(k) == 1, q
        n = _geo(np.array([t[k[0]] for t in l], dtype=object), d)
        return [t[:k[0]] + (g,) + t[k[0] + 1:] for t, g in zip(l, n)]
    raise TypeError(type(q))


def _base(B, d):
    """Lo que ciudad.pkl guarda en B y vestida.pkl en su raiz."""
    for k in ("land", "terrenos", "water", "foot", "tren", "puentes", "patio_g", "hulls"):
        if B.get(k):
            B[k] = _lista(list(B[k]), d)
    if "infra" in B:
        B["infra"] = {k: _lista(list(v), d) for k, v in B["infra"].items()}
    if B.get("trees"):
        B["trees"] = [(x + d, z) for x, z in B["trees"]]
    for k in ("peaks", "hoods"):
        if B.get(k):
            B[k] = [(n, x + d, z) for n, x, z in B[k]]
    for k in ("places", "places_raw", "lug"):
        if B.get(k):
            B[k] = [(q[0], q[1] + d, q[2]) if isinstance(q, tuple) else {**q, "x": q["x"] + d, **({"poly": _geo(q["poly"], d)} if "poly" in q else {})} for q in B[k]]
    if B.get("P") is not None:
        B["P"] = _geo(B["P"], d)


def corre(v, sectores):
    if not sectores:
        return v
    assert sectores > 0 and sectores % 8 == 0
    d = float(sectores * SECTOR)
    _base(v, d)
    if "B" in v:
        _base(v["B"], d)
    v["distritos"] = {n: _geo(g, d) for n, g in (v["distritos"] or {}).items()}
    v["nodes"] = np.asarray(v["nodes"], float) + (d, 0.0)
    l = _geo(np.array([e["l"] for e in v["edges"]], dtype=object), d)
    for e, g in zip(v["edges"], l):
        e["l"] = g
    for k in ("casa", "cols"):
        if k in v:
            v[k]["x"] = np.asarray(v[k]["x"], float) + d
    if v.get("letreros"):
        v["letreros"] = [(q[0] + d,) + tuple(q[1:]) for q in v["letreros"]]
    for p in v.get("pois", []):
        p["door"] = (p["door"][0] + d,) + tuple(p["door"][1:])
    if v.get("edificios"):
        v["edificios"] = [(n, c, x + d, z) for n, c, x, z in v["edificios"]]
    # Relieve, zonas y barrios: columnas vacias por delante. Solo se miran dentro de su limite
    v["H"] = np.pad(v["H"], ((0, 0), (sectores * 52, 0)))
    v["zone"], v["hood"] = np.pad(v["zone"], ((0, 0), (sectores * 4, 0)), constant_values=7), np.pad(v["hood"], ((0, 0), (sectores * 4, 0)))
    if v.get("axis") is not None:
        v["axis"] = _geo(v["axis"], d)
        v["patio"] = [(np.asarray(p) + (d, 0.0, 0.0), *r) for p, *r in v["patio"]]
        for q in v["stations"]:
            if "x" in q:
                q["x"] = q["x"] + d
    if v.get("metro"):
        M = v["metro"]
        M["eje"], M["ramal"] = _geo(M["eje"], d), _geo(M["ramal"], d)
        M["vias"], M["patio"] = _lista(list(M["vias"]), d), _lista(list(M["patio"]), d)
    return v
