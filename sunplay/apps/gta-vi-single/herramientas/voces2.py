#!/usr/bin/env python3
"""Graba las voces de la calle: vecinos, conductores, dependientes, pandillas, policias y central de radio.

    voces2.py CARPETA_DEL_GUION SALIDA CARPETA_DE_MODELOS CARPETA_CACHE [banco...]

Cada archivo de herramientas/guion da un banco, SALIDA/voces_N.voz, que el juego abre solo: anadir frases o voces no toca el motor. Los
modelos (Supertonic 2, codigo MIT y modelo OpenRAIL-M; Kokoro 1.0, Apache 2.0) se ejecutan aqui, en el PC; en la consola solo se reproduce el resultado. Ninguna voz
imita a nadie. Cada toma se escucha con un reconocedor de voz y, si no se entiende, se repite.

Banco: cabecera "VOZ2" (64 bytes), perfiles (24 bytes), frases (32 bytes) ordenadas por caso y perfil, textos y sonido. Cada pieza de
sonido es una fila de posturas de la boca (una cada 40 ms) y ADPCM de 4 bits a 16 kHz."""
import glob
import hashlib
import os
import re
import struct
import subprocess
import sys
import unicodedata
import zlib
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from scipy.signal import lfilter, resample_poly

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import voces as base

RATE = base.RATE
SUP, KOK = "sherpa-onnx-supertonic-tts-int8-2026-03-06/", "kokoro-multi-lang-v1_0/"
# perfil: nombre, sexo (0 hombre, 1 mujer), edad (0 joven, 1 adulto, 2 mayor), motor, hablante, tono, ritmo
PERFIL = {0: ("joven", 1, 0, "s", 1, 1.00, 1.05), 1: ("adulta", 1, 1, "s", 0, 1.00, 1.03), 2: ("serena", 1, 1, "s", 3, .97, .98), 3: ("grave", 1, 1, "s", 4, 1.00, 1.03), 4: ("mayor", 1, 2, "s", 2, .94, .92), 5: ("muchacha", 1, 0, "k", 28, 1.09, 1.08),
          6: ("joven", 0, 0, "s", 5, 1.00, 1.06), 7: ("adulto", 0, 1, "s", 8, 1.00, 1.03), 8: ("grave", 0, 1, "s", 9, 1.00, 1.05), 9: ("robusto", 0, 1, "s", 6, 1.05, 1.03), 10: ("mayor", 0, 2, "s", 7, .95, .92), 11: ("muchacho", 0, 0, "k", 29, 1.09, 1.08),
          12: ("agente", 0, 1, "k", 29, .93, 1.05), 13: ("agente", 1, 1, "k", 28, .95, 1.06), 14: ("veterano", 0, 1, "s", 6, .94, 1.02), 15: ("central", 1, 1, "s", 0, .98, 1.10)}
CALLE, POLI = list(range(12)), [12, 13, 14]
MITAD = [0, 6, 1, 7, 2, 8, 3, 9, 4, 10, 5, 11]                  # cada frase la graban seis: tres mujeres y tres hombres, por turnos
TONO = ["calma", "alegre", "sorpresa", "duda", "preocupado", "nervioso", "enojo", "miedo", "grito", "aviso", "orden", "radio"]
# tono: altura, ritmo, volumen, dureza (saturacion y brillo), temblor
GESTO = {"calma": (1, 1, .150, 0, 0), "alegre": (1.035, 1.04, .175, .1, 0), "sorpresa": (1.07, 1.05, .190, .2, 0), "duda": (1.01, .97, .155, 0, 0), "preocupado": (1.02, 1.03, .155, 0, .03), "nervioso": (1.05, 1.13, .165, 0, .07),
         "enojo": (1.03, 1.08, .215, .5, 0), "miedo": (1.085, 1.15, .195, .2, .12), "grito": (1.10, 1.07, .260, 1, 0), "aviso": (1.06, 1.09, .235, .7, 0), "orden": (.99, 1.05, .220, .5, 0), "radio": (1, 1.06, .200, .3, 0)}
QUIEN = ["todos", "familia", "pareja", "amigos", "trabajo"]
DONDE = ["calle", "playa", "noche", "lluvia", "parque", "tienda"]


def leer(path):
    """Del guion a la lista de frases de un banco."""
    bank, name, case, out, dlg, turn = 0, "", "", [], 0, 0
    fresh = True
    for raw in open(path, encoding="utf8"):
        t = raw.strip()
        if t.startswith("@banco"):
            _, bank, name = t.split(None, 2)
        elif t.startswith("["):
            case, fresh = t[1:-1], True
            n = 0
        elif not t:
            fresh = True
        else:
            m = re.match(r"(?:([AB]) )?(\w+)(?:\(([\d,]+)\))?: (.+)$", t)
            assert m and m[2] in TONO, f"{path}: no se entiende «{t}»"
            who, talk = [int(x) for x in m[3].split(",")] if m[3] else None, case.startswith("charla")
            if talk:
                if fresh: dlg, turn, fresh = dlg + 1, 0, False
                q, d = case.split(".")[1:]
                side = "AB".index(m[1])
                # Cuatro repartos: cada pareja de voces tiene su cuarta parte de las conversaciones, y al cambiar quien empieza, otra
                par = dlg >> side & 1
                who = [p for p in CALLE if (p + p // 6) % 2 == par]
                out.append(dict(case="charla", who=who, tone=m[2], text=m[4], dlg=dlg, turn=turn, side=side, q=QUIEN.index(q), d=DONDE.index(d)))
                turn += 1
            else:
                if who is None: who = POLI if case.startswith(("poli", "radio")) else sorted(MITAD[(n * 5 + k) % 12] for k in range(6))
                out.append(dict(case=case, who=who, tone=m[2], text=m[4], dlg=0, turn=0, side=0, q=0, d=0))
                n += 1
    return int(bank), name, out


def seseo(t):
    """Para que el modelo sesee: c y z suaves, escritas como s."""
    t = re.sub(r"c(?=[eiéí])", "s", re.sub(r"C(?=[eiéí])", "S", t))
    return t.replace("z", "s").replace("Z", "S")


_m = {}


def motor(kind, models):
    import sherpa_onnx as so
    if kind not in _m:
        if kind == "s":
            d = os.path.join(models, SUP)
            c = so.OfflineTtsModelConfig(supertonic=so.OfflineTtsSupertonicModelConfig(duration_predictor=d + "duration_predictor.int8.onnx", text_encoder=d + "text_encoder.int8.onnx", vector_estimator=d + "vector_estimator.int8.onnx",
                                         vocoder=d + "vocoder.int8.onnx", tts_json=d + "tts.json", unicode_indexer=d + "unicode_indexer.bin", voice_style=d + "voice.bin"), num_threads=1)
            _m[kind] = so.OfflineTts(so.OfflineTtsConfig(model=c))
        elif kind == "k":
            d = os.path.join(models, KOK)
            c = so.OfflineTtsModelConfig(kokoro=so.OfflineTtsKokoroModelConfig(model=d + "model.onnx", voices=d + "voices.bin", tokens=d + "tokens.txt", data_dir=d + "espeak-ng-data", lang="es-419"), num_threads=1)
            _m[kind] = so.OfflineTts(so.OfflineTtsConfig(model=c))
        else:
            d = os.path.join(models, "sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8/")
            _m[kind] = so.OfflineRecognizer.from_transducer(encoder=d + "encoder.int8.onnx", decoder=d + "decoder.int8.onnx", joiner=d + "joiner.int8.onnx", tokens=d + "tokens.txt", num_threads=1, model_type="nemo_transducer")
    return _m[kind]


def letras(t):
    t = "".join(c for c in unicodedata.normalize("NFD", t.lower()) if unicodedata.category(c) != "Mn")
    for a, b in (("z", "s"), ("ce", "se"), ("ci", "si"), ("ll", "y"), ("v", "b"), ("h", ""), ("qu", "k"), ("c", "k"), ("x", "s")): t = t.replace(a, b)
    return re.sub(r"[^a-z]", "", t)


def fallo(a, b):
    """Parte de las letras que el reconocedor no ha oido igual."""
    a, b = letras(a), letras(b)
    d = list(range(len(b) + 1))
    for i, x in enumerate(a, 1):
        p, d[0] = d[0], i
        for j, y in enumerate(b, 1): p, d[j] = d[j], min(d[j] + 1, d[j - 1] + 1, p + (x != y))
    return d[-1] / max(1, len(a))


def toma(perfil, tono, texto, models, k):
    import sherpa_onnx as so
    _, _, _, kind, sid, tone, pace = PERFIL[perfil]
    up, fast, vol, hard, shake = GESTO[tono]
    pitch, speed = tone * up, pace * fast
    t = motor(kind, models)
    if kind == "s":
        g = so.GenerationConfig()
        g.sid, g.num_steps, g.speed, g.extra = sid, (12, 20, 8, 16, 10)[k % 5], speed / pitch * (1, 1, .95, .92, .9)[k % 5], {"lang": "es"}
        a = t.generate(seseo(texto) if k != 3 else texto, g)
    else:
        a = t.generate(texto, sid=sid, speed=speed / pitch * (1, .95, 1.04, .9, .92)[k % 5])
    x = np.asarray(a.samples, np.float64)
    x = np.interp(np.arange(0, len(x), pitch * a.sample_rate / 48000), np.arange(len(x)), x)
    x = resample_poly(x, 1, 3)                                    # 48 kHz -> 16 kHz, con su filtro
    lvl = np.abs(x) > .02 * max(1e-6, np.abs(x).max()) + .004
    if lvl.any():
        i, j = np.argmax(lvl), len(x) - np.argmax(lvl[::-1])
        x = x[max(0, i - 240):min(len(x), j + 640)]
    if hard: x = x + hard * .8 * lfilter([1, -.92], [1], x)       # al alzar la voz suben los agudos
    if shake: x = x * (1 - shake * (.5 + .5 * np.sin(2 * np.pi * 6.3 * np.arange(len(x)) / RATE)))
    loud = np.abs(x) > .02
    rms = np.sqrt(np.mean(x[loud] ** 2)) if loud.any() else 1
    d = 1.05 + .55 * hard
    x = np.tanh(x * (vol / rms) * d) / (d ** .55)
    f = min(120, len(x) // 4)
    x[:f] *= np.linspace(0, 1, f)
    x[-f:] *= np.linspace(1, 0, f)
    r = motor("oido", models)
    s = r.create_stream()
    s.accept_waveform(RATE, np.concatenate([np.zeros(3200), x, np.zeros(4800)]).astype(np.float32))
    r.decode_stream(s)
    return x, fallo(texto, s.result.text), s.result.text


def grabar(job):
    perfil, tono, texto, models, so_ = job
    best = None
    for k in range(5):
        x, e, oye = toma(perfil, tono, texto, models, k)
        if best is None or e < best[1] - .02: best = (x, e, oye, k)
        if e < .10: break
    x, e, oye, k = best
    if base._lib is None:
        import ctypes
        base._lib = ctypes.CDLL(so_)
    import ctypes
    vis = base.mouth(texto, x)
    pcm = (np.clip(x, -1, 1) * 30000).astype(np.int16)
    if len(pcm) % 2: pcm = np.append(pcm, 0).astype(np.int16)
    out = np.zeros(4 + len(pcm) // 2, np.uint8)
    base._lib.encode(pcm.ctypes.data_as(ctypes.c_void_p), len(pcm), out.ctypes.data_as(ctypes.c_void_p))
    return struct.pack("<HHfH", int(len(pcm) * 1000 / RATE), len(vis), e, k) + vis.tobytes() + out.tobytes(), e, oye


def clave(t): return zlib.crc32(t.encode()) & 0xFFFFFFFF


def main():
    guion, salida, models, cache = sys.argv[1:5]
    solo = {int(x) for x in sys.argv[5:]}
    os.makedirs(cache, exist_ok=True), os.makedirs(salida, exist_ok=True)
    so_, c = os.path.join(cache, "adpcm.so"), os.path.join(cache, "adpcm.c")
    open(c, "w").write(base.C_ADPCM)
    subprocess.check_call(["gcc", "-O2", "-shared", "-fPIC", c, "-o", so_])
    name = lambda p, tono, t: os.path.join(cache, hashlib.sha1(f"2|{PERFIL[p]}|{GESTO[tono]}|{t}".encode()).hexdigest() + ".voz2")
    banks = [b for b in (leer(p) for p in sorted(glob.glob(guion + "/*.txt")) if "@banco" in open(p, encoding="utf8").readline()) if not solo or b[0] in solo]
    jobs = sorted({(p, l["tone"], l["text"]) for _, _, L in banks for l in L for p in l["who"]}, key=lambda j: (PERFIL[j[0]][3], j[2]))
    todo = [(p, t, x, models, so_) for p, t, x in jobs if not os.path.exists(name(p, t, x))]
    if todo:
        print(f"{len(todo)} tomas nuevas de {len(jobs)}", flush=True)
        n = os.cpu_count()
        with ProcessPoolExecutor(n) as ex:
            for i, (j, (b, e, oye)) in enumerate(zip(todo, ex.map(grabar, todo, chunksize=4))):
                f = name(*j[:3])
                open(f + ".tmp", "wb").write(b), os.replace(f + ".tmp", f)
                if e > .25: print(f"   dudosa ({e:.2f}) perfil {j[0]}: «{j[2]}» se oye «{oye}»", flush=True)
                if i % 200 == 199: print(f"   {i + 1} de {len(todo)}", flush=True)
    for num, title, L in banks:
        texts, where, rows, data = bytearray(b"\0"), {}, [], bytearray()
        most, ms_all, errs, used = 0, 0, [], sorted({p for l in L for p in l["who"]})
        items = sorted(((clave(l["case"]), p, i, l) for i, l in enumerate(L) for p in l["who"]), key=lambda q: q[:3])
        head = 64 + 24 * len(used) + 32 * len(items)
        for l in L:
            if l["text"] not in where: where[l["text"]] = len(texts); texts += l["text"].encode() + b"\0"
        while len(texts) % 16: texts.append(0)
        for case, p, i, l in items:
            b = open(name(p, l["tone"], l["text"]), "rb").read()
            ms, nv, e, _ = struct.unpack_from("<HHfH", b)
            b = b[struct.calcsize("<HHfH"):]
            while len(data) % 16: data.append(0)
            rows.append(struct.pack("<IIIIHHBBBBBBHI", case, head + len(texts) + len(data), len(b), where[l["text"]], ms, nv, p, TONO.index(l["tone"]), l["turn"], l["side"], l["q"], l["d"], l["dlg"], clave(l["text"]) ^ ((p + 33) * 2654435761 & 0xFFFFFFFF)))
            data += b
            most, ms_all = max(most, len(b)), ms_all + ms
            errs.append(e)
        out = struct.pack("<8I32s", 0x325A4F56, 1, len(items), len(used), RATE, most, len(texts), num, title.encode()[:31])
        out += b"".join(struct.pack("<4B20s", p, PERFIL[p][1], PERFIL[p][2], 0, PERFIL[p][0].encode()) for p in used) + b"".join(rows) + texts + data
        open(os.path.join(salida, f"voces_{num}.voz"), "wb").write(out)
        print(f"voces_{num}.voz ({title}): {len(L)} frases, {len(items)} grabaciones, {len(used)} voces, {ms_all / 60000:.1f} min, {len(out) / 1048576:.1f} MB; se entienden con {100 * np.mean(errs):.1f} % de letras distintas de media, {sum(e > .25 for e in errs)} dudosas")


if __name__ == "__main__":
    main()
