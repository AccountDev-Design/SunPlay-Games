#!/usr/bin/env python3
"""Todas las voces del juego: la historia (gp4/voces.bin) y la calle (gp4/voces_N.voz). Se graban aqui, en el PC; la consola solo las reproduce.

    voces.py historia GUION.tsv SALIDA MODELOS CACHE [VIEJAS.bin]   GUION.tsv lo escribe sim/volcar_guion ("voz<TAB>texto"). De VIEJAS se toma tal cual lo que ya este grabado
    voces.py calle SALIDA MODELOS CACHE [banco...]           lee herramientas/guion

Los textos son nuevos y las voces, sinteticas: Supertonic 2 (codigo MIT, modelo OpenRAIL-M), Kokoro 1.0 (Apache 2.0) y Piper (MIT). Ninguna imita a una persona real.
Cada personaje tiene hablante, altura y ritmo propios, y cada frase, un tono (calma, enojo, miedo...). Lo grabado se escucha con un reconocedor de voz y, si no se
entiende, se repite. El formato y casi todo el proceso son los de voces.py y voces2.py de GTA VI TSE, que se usan desde aqui sin tocarlos."""
import importlib.util
import os
import re
import struct
import subprocess
import sys
import zlib
from concurrent.futures import ProcessPoolExecutor

AQUI = os.path.dirname(os.path.abspath(__file__))
VI = os.path.join(AQUI, "../../gta-vi-single/herramientas")


def carga(nombre, archivo):
    s = importlib.util.spec_from_file_location(nombre, os.path.join(VI, archivo))
    m = importlib.util.module_from_spec(s)
    sys.modules[nombre] = m
    s.loader.exec_module(m)
    return m


mia = sys.modules.pop("voces", None)
sys.path.insert(0, VI)
base = carga("voces", "voces.py")
v2 = carga("voces2", "voces2.py")
sys.path.remove(VI)
base.HERE = VI

# ---- Historia: un perfil por personaje. nombre, sexo, edad, motor (s Supertonic, k Kokoro, p Piper), hablante, altura, ritmo
HISTORIA = {0: ("Mateo", 0, 1, "s", 5, .95, 1.00), 1: ("Mateo joven", 0, 0, "s", 5, 1.045, 1.06), 2: ("Mateo niño", 0, 0, "s", 1, 1.17, 1.04), 3: ("Carmen", 1, 1, "s", 3, .96, 1.0), 4: ("Julio", 0, 2, "s", 7, .97, .95), 5: ("Lucero", 1, 0, "s", 1, 1.0, 1.05),
            6: ("Lucero niña", 1, 0, "k", 28, 1.24, 1.02), 7: ("Chato", 0, 1, "s", 9, 1.05, 1.10), 8: ("Chato joven", 0, 0, "s", 9, 1.13, 1.12), 9: ("Chato niño", 0, 0, "s", 3, 1.21, 1.08), 10: ("Kike", 0, 1, "s", 8, .96, 1.02), 11: ("Doña Julia", 1, 2, "s", 2, .95, .92),
            12: ("Don Hilario", 0, 2, "k", 29, .86, .93), 13: ("Rojas", 0, 1, "s", 6, .98, 1.0), 14: ("Capitana Medina", 1, 1, "s", 4, .97, 1.02), 15: ("Doctora Paredes", 1, 1, "s", 0, 1.0, 1.05), 16: ("Valeria", 1, 0, "k", 28, 1.02, 1.06), 17: ("Profesor Ramírez", 0, 1, "k", 29, .95, .99),
            18: ("Nico", 0, 2, "p", "ald", .84, .95), 19: ("Beto", 0, 1, "p", "ald", .97, 1.04),
            20: ("Megafonía de la Línea 1", 1, 1, "k", 28, .97, .98)}   # con su filtro (megafono) y, con # delante, sonidos: puertas, timbre, bocina
# La calle: otras alturas y otros ritmos que los de GTA VI TSE
CALLE = {0: ("joven", 1, 0, "s", 1, 1.05, 1.08), 1: ("adulta", 1, 1, "s", 0, .97, 1.05), 2: ("serena", 1, 1, "s", 3, 1.02, 1.0), 3: ("grave", 1, 1, "s", 4, .96, 1.05), 4: ("mayor", 1, 2, "s", 2, .91, .94), 5: ("muchacha", 1, 0, "k", 28, 1.06, 1.10),
         6: ("joven", 0, 0, "s", 5, 1.05, 1.09), 7: ("adulto", 0, 1, "s", 8, 1.03, 1.05), 8: ("grave", 0, 1, "s", 9, .95, 1.04), 9: ("robusto", 0, 1, "s", 6, 1.01, 1.04), 10: ("mayor", 0, 2, "s", 7, .92, .94), 11: ("muchacho", 0, 0, "k", 29, 1.13, 1.10),
         12: ("agente", 0, 1, "k", 29, .98, 1.06), 13: ("agente", 1, 1, "k", 28, .98, 1.06), 14: ("veterano", 0, 1, "s", 6, .91, 1.02), 15: ("central", 1, 1, "s", 0, .94, 1.10)}
# Tono de las frases de la historia que no se deduce de como estan escritas
TONO = {"¡Es mi hijo! ¡Es mi hijo!": "miedo", "Es todo lo que hay. Mis hijos están atrás. Llévate la plata y déjanos pasar.": "nervioso", "Tranquilos. Nadie se baja. Nadie habla.": "preocupado", "Julio... ¿por qué están esos muchachos parados en medio de la pista?": "preocupado",
        "Porque tiene frío, mi amor. Ya nos vamos. Ya pasó.": "preocupado", "Mamá, ¿por qué papá está temblando?": "miedo", "Buenas noches, familia. Hoy se colabora con el barrio.": "orden", "Doña Julia... váyase por atrás. Por favor. Váyase ahora.": "nervioso", "Ay, Mateo. Tú no. Cualquiera menos tú.": "preocupado",
        "¿Te estoy preguntando? Sé dónde vive tu hermana, a qué hora sale del instituto y por dónde camina.": "enojo", "Tu hermana sopló las velas mirando la puerta.": "enojo", "Tú tampoco estabas nunca. ¿O ya te olvidaste?": "enojo", "¿Qué esperas? ¡Muévete, que ya llamaron!": "grito",
        "¡Por fin! Papá no se puede levantar. Le duele el pecho y no quiere que llamemos a nadie.": "nervioso", "Desde la mañana. Te llamé siete veces, Mateo. Siete.": "enojo", "Mateo Salazar. Policía Nacional. Tenemos una orden. Despacio, por favor.": "orden", "Nadie entiende nada en esta casa.": "enojo",
        "Dejé el puesto solo, Mateo. Cerré todo y vine corriendo. Pensé que te habían atropellado.": "preocupado", "Díganle a Kike que se acabó.": "enojo", "Cuidado, Mateo. La gente no cambia.": "orden", "¡Mateo! Baja de ahí, que se te enfría la avena.": "aviso"}


def tono(t):
    if t in TONO:
        return TONO[t]
    if t.count("¡") >= 1 and t[-1] in "!¡":
        return "alegre"
    if t.startswith("¿") and t.endswith("?") and t.count("?") == 1:
        return "duda"
    return "alegre" if "¡" in t else "calma"


_piper = {}
_toma2 = v2.toma


def toma(perfil, tn, texto, models, k):
    """Los dos motores de voces2.py, y Piper para los personajes que lo usan."""
    n, _, _, kind, sid, tone, pace = v2.PERFIL[perfil]
    if kind != "p":
        return _toma2(perfil, tn, texto, models, k)
    import numpy as np
    import sherpa_onnx as so
    from scipy.signal import resample_poly
    up, fast, vol, hard, shake = v2.GESTO[tn]
    pitch, speed = tone * up, pace * fast
    if sid not in _piper:
        m = os.path.join(models, base.MODEL[sid])
        r = os.path.dirname(m)
        _piper[sid] = so.OfflineTts(so.OfflineTtsConfig(model=so.OfflineTtsModelConfig(vits=so.OfflineTtsVitsModelConfig(model=m + ".onnx", lexicon="", data_dir=r + "/espeak-ng-data", tokens=r + "/tokens.txt", noise_scale=.5 + .06 * k, noise_scale_w=.7), num_threads=1)))
    a = _piper[sid].generate(texto, sid=0, speed=speed / pitch * (1, .95, 1.03, .9, .92)[k % 5])
    x = np.asarray(a.samples, np.float64)
    x = np.interp(np.arange(0, len(x), pitch * a.sample_rate / 48000), np.arange(len(x)), x)
    x = resample_poly(x, 1, 3)
    lvl = np.abs(x) > .02 * max(1e-6, np.abs(x).max()) + .004
    if lvl.any():
        x = x[max(0, np.argmax(lvl) - 240):min(len(x), len(x) - np.argmax(lvl[::-1]) + 640)]
    loud = np.abs(x) > .02
    x = np.tanh(x * (vol / (np.sqrt(np.mean(x[loud] ** 2)) if loud.any() else 1)) * 1.05)
    f = min(120, len(x) // 4)
    x[:f] *= np.linspace(0, 1, f)
    x[-f:] *= np.linspace(1, 0, f)
    r = v2.motor("oido", models)
    s = r.create_stream()
    s.accept_waveform(v2.RATE, np.concatenate([np.zeros(3200), x, np.zeros(4800)]).astype(np.float32))
    r.decode_stream(s)
    return x, v2.fallo(texto, s.result.text), s.result.text


v2.toma_ = toma


def pito(notas, seg, cae=5.0, arm=(1, .35, .12)):
    """Notas seguidas: (frecuencia, cuando, fuerza)."""
    import numpy as np
    x = np.zeros(int(seg * v2.RATE))
    for f, t0, a in notas:
        t = np.arange(len(x) - int(t0 * v2.RATE)) / v2.RATE
        x[int(t0 * v2.RATE):] += a * np.exp(-cae * t) * np.minimum(1, t * 200) * sum(k * np.sin(2 * np.pi * f * (n + 1) * t) for n, k in enumerate(arm))
    return x


def sonido(n):
    """Los del tren, hechos con formulas: ninguno esta grabado de un tren de verdad."""
    import numpy as np
    from scipy.signal import butter, sosfilt
    R, rng = v2.RATE, np.random.default_rng(1)
    def soplo(seg, lo, hi):
        return sosfilt(butter(2, [lo, hi], "band", fs=R, output="sos"), rng.standard_normal(int(seg * R)))
    def golpe(x, t0, f, a):
        t = np.arange(int(.16 * R)) / R
        i = int(t0 * R)
        k = a * np.exp(-34 * t) * (np.sin(2 * np.pi * f * t) + .5 * rng.standard_normal(len(t)) * np.exp(-60 * t))
        x[i:i + len(k)] += k[:len(x) - i]
    if n in ("abre", "cierra"):                     # aire, la hoja que corre por su guia y el tope
        seg = 1.45 if n == "abre" else 1.6
        t = np.arange(int(seg * R)) / R
        x = soplo(seg, 1800, 6500) * .30 * np.exp(-7 * t) * np.minimum(1, t * 120)
        u = np.clip((t - .12) / (seg - .35), 0, 1)
        v = np.sin(np.pi * u) ** .6
        x += v * (.10 * np.sin(2 * np.pi * np.cumsum(70 + 110 * v) / R) + .05 * np.sin(2 * np.pi * np.cumsum(210 + 330 * v) / R) + soplo(seg, 300, 1600) * .05)
        golpe(x, seg - .24, 95, .55)
        if n == "cierra":
            golpe(x, seg - .17, 130, .4)
        return x * .8
    if n == "timbre":                               # cierre: seis pitidos de dos notas
        return pito([(988 if k % 2 == 0 else 784, .17 * k, .34) for k in range(8)], 1.5, 9.0)
    if n == "bocina":
        t = np.arange(int(1.3 * R)) / R
        e = np.minimum(1, t * 18) * np.minimum(1, (1.3 - t) * 7)
        return .3 * np.tanh(1.4 * e * sum(a * np.sin(2 * np.pi * f * t + .3 * np.sin(2 * np.pi * 5 * t)) for f, a in ((311, .8), (370, .7), (466, .6), (622, .25), (933, .12))))
    assert n == "torno", n
    x = pito([(1760, 0, .28)], .55, 16.0, (1,))
    golpe(x, .16, 210, .5), golpe(x, .30, 160, .35)
    return x


def megafono(texto, models, k):
    """La voz de la estacion: la misma locutora, con el tono aplanado por un peine y una portadora, y pasada por un altavoz de trompeta."""
    import numpy as np
    from scipy.signal import butter, lfilter, sosfilt
    if texto[0] == "#":
        return sonido(texto[1:]), 0, texto
    dicho = texto.replace("54", "cincuenta y cuatro").replace("Línea 1", "Línea uno")
    x, _, _ = v2.toma_(20, "calma", dicho, models, k)
    t = np.arange(len(x)) / v2.RATE
    d = int(.0083 * v2.RATE)
    b = np.zeros(d + 1)
    b[0], b[d] = 1, .55
    a = np.zeros(d + 1)
    a[0], a[d] = 1, -.28
    y = .62 * lfilter(b, a, x) + .38 * x * np.sign(np.sin(2 * np.pi * 120 * t)) * .8
    y = sosfilt(butter(3, [330, 4600], "band", fs=v2.RATE, output="sos"), y)
    y = np.tanh(y * 3.2) * .36
    eco = int(.055 * v2.RATE)
    z = np.zeros(len(y) + 2 * eco)
    z[:len(y)] += y
    z[eco:eco + len(y)] += .16 * y
    if texto.startswith(("Próxima", "Atención. Tren", "Línea 1 les")):
        z = np.concatenate([pito([(659, 0, .2), (523, .20, .2)], .62, 5.5), z])
    r = v2.motor("oido", models)
    s = r.create_stream()
    s.accept_waveform(v2.RATE, np.concatenate([np.zeros(3200), z, np.zeros(4800)]).astype(np.float32))
    r.decode_stream(s)
    return z, v2.fallo(dicho, s.result.text), s.result.text


v2.toma = lambda perfil, tn, texto, models, k: megafono(texto, models, k) if perfil == 20 and v2.PERFIL is HISTORIA else toma(perfil, tn, texto, models, k)


def grabar(job):
    v2.PERFIL = HISTORIA
    return v2.grabar(job)


def leidas(path):
    """Las grabaciones de un voces.bin ya hecho, por su clave."""
    b = open(path, "rb").read()
    m, n, rate, _ = struct.unpack_from("<4I", b)
    assert m == 0x315A4F56 and rate == v2.RATE
    return {k: (ms, nv, b[o:o + l]) for k, o, l, ms, nv in (struct.unpack_from("<IIIHH", b, 16 + 16 * i) for i in range(n))}


def historia(tsv, salida, models, cache, viejas=None):
    os.makedirs(cache, exist_ok=True)
    c, so_ = os.path.join(cache, "adpcm.c"), os.path.join(cache, "adpcm.so")
    open(c, "w").write(base.C_ADPCM)
    subprocess.check_call(["gcc", "-O2", "-shared", "-fPIC", c, "-o", so_])
    todo = sorted({(int(v), t) for v, t in (l.rstrip("\n").split("\t", 1) for l in open(tsv, encoding="utf8")) if int(v) >= 0})
    v2.PERFIL = HISTORIA
    import hashlib
    name = lambda p, t: os.path.join(cache, hashlib.sha1(f"h|{HISTORIA[p]}|{v2.GESTO[tono(t)]}|{t}".encode()).hexdigest() + ".voz2")
    clave = lambda p, t: (zlib.crc32(t.encode()) ^ (p + 1) * 2654435761) & 0xFFFFFFFF
    ya = leidas(viejas) if viejas else {}
    jobs = sorted([(p, tono(t), t, models, so_) for p, t in todo if clave(p, t) not in ya and not os.path.exists(name(p, t))], key=lambda j: str(HISTORIA[j[0]][3]))
    if jobs:
        print(f"{len(jobs)} frases nuevas de {len(todo)}", flush=True)
        with ProcessPoolExecutor(os.cpu_count()) as ex:
            for i, (j, (b, e, oye)) in enumerate(zip(jobs, ex.map(grabar, jobs, chunksize=2))):
                f = name(j[0], j[2])
                open(f + ".tmp", "wb").write(b), os.replace(f + ".tmp", f)
                if e > .25:
                    print(f"   dudosa ({e:.2f}) {HISTORIA[j[0]][0]}: «{j[2]}» se oye «{oye}»", flush=True)
                if i % 50 == 49:
                    print(f"   {i + 1} de {len(jobs)}", flush=True)
    items, H = [], struct.calcsize("<HHfH")
    for p, t in todo:
        if clave(p, t) in ya:
            items.append((clave(p, t), *ya[clave(p, t)]))
            continue
        b = open(name(p, t), "rb").read()
        ms, nv, _, _ = struct.unpack_from("<HHfH", b)
        items.append((clave(p, t), ms, nv, b[H:]))
    items.sort()
    assert len({i[0] for i in items}) == len(items), "dos frases con la misma clave"
    ofs, table, data, most = 16 + 16 * len(items), b"", bytearray(), 0
    for key, ms, nv, b in items:
        while (ofs + len(data)) % 16:
            data.append(0)
        table += struct.pack("<IIIHH", key, ofs + len(data), len(b), ms, nv)
        data += b
        most = max(most, len(b))
    assert most <= 68 << 10, f"una frase ocupa {most} bytes: el juego reserva 69632 (unos ocho segundos y medio). Hay que acortarla"
    open(salida, "wb").write(struct.pack("<4I", 0x315A4F56, len(items), v2.RATE, most) + table + data)
    print(f"voces.bin: {len(items)} frases, {sum(i[1] for i in items) / 60000:.1f} min, {(ofs + len(data)) / 1048576:.1f} MB, la mayor {most // 1024} KB")


def calle(salida, models, cache, bancos):
    v2.PERFIL = CALLE
    v2.CALLE, v2.POLI = list(range(12)), [12, 13, 14]
    leer = v2.leer

    def corto(path):                                    # cada frase, en dos voces: con todas no cabria en el paquete
        num, titulo, L = leer(path)
        for i, l in enumerate(L):
            w = l["who"]
            if len(w) > 2:
                f, m = [p for p in w if CALLE[p][1]], [p for p in w if not CALLE[p][1]]
                h = l["dlg"] if l["dlg"] else i
                l["who"] = sorted([f[h % len(f)], m[(h // 2) % len(m)]]) if f and m else sorted({w[h % len(w)], w[(h + 1) % len(w)]})
        return num, titulo, L
    v2.leer = corto
    sys.argv = ["voces2.py", os.path.join(AQUI, "guion"), salida, models, cache, *bancos]
    v2.main()


if __name__ == "__main__":
    if sys.argv[1] == "historia":
        historia(*sys.argv[2:7])
    else:
        calle(*sys.argv[2:5], sys.argv[5:])
