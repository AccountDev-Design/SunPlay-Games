#!/usr/bin/env python3
"""Voces de LUMBRE: sintetiza cada frase con SVOX Pico (Apache-2.0) y la trata para que cada personaje suene distinto.

    voz.py CARPETA_DATOS [CARPETA_WAV]        lee frases.txt y escribe voces.bin
Necesita pico2wave (Debian/Ubuntu: libttspico-utils), numpy y scipy. Las frases ya hechas se guardan en CARPETA_DATOS/voz.

El timbre se cambia alargando la onda (baja tono y resonancias, como una garganta mas grande) y compensando la velocidad."""
import concurrent.futures
import ctypes
import hashlib
import pathlib
import struct
import subprocess
import sys
import tempfile
import wave
import zlib

import numpy as np
from scipy.signal import butter, fftconvolve, istft, resample_poly, sosfilt, stft

D = pathlib.Path(__file__).resolve().parent
R = D.parents[3]
RATE = 12000
VERSION = 3
#            garganta, tono, velocidad, temblor, aspereza
WHO = {"INES": (1.00, 90, 104, 0, 0), "AMPARO": (.92, 80, 100, .02, .02), "ELADIO": (.77, 84, 108, .06, .05), "TASIO": (.80, 92, 124, 0, .03), "BRUNO": (.83, 98, 126, 0, 0), "MARISA": (1.04, 84, 106, 0, 0),
       "MATEO": (1.17, 106, 90, 0, 0), "ABUELA": (.96, 84, 86, .07, .03), "PILAR": (.97, 104, 100, .03, 0), "GOYO": (.75, 88, 116, .02, .06), "JULIAN": (.78, 80, 102, .03, .05), "LOLA": (1.06, 112, 112, 0, 0), "NINA": (1.27, 110, 94, 0, 0)}


def band(x, lo, hi, order=4):
    return sosfilt(butter(order, [lo, hi], "band", fs=16000, output="sos"), x)


def low(x, f, order=2):
    return sosfilt(butter(order, f, "low", fs=16000, output="sos"), x)


def room(x, sec, wet, bright=3000, pre=.0, seed=1):
    g = np.random.default_rng(seed)
    n = int(sec * 16000)
    ir = low(g.normal(size=n), bright) * np.exp(-np.arange(n) / 16000 * 6 / sec)
    y = np.concatenate([x, np.zeros(n)])
    w = np.concatenate([np.zeros(int(pre * 16000)), fftconvolve(y, ir)])[:len(y)]
    return y * (1 - wet * .4) + w / (np.abs(w).max() + 1e-9) * np.abs(x).max() * wet


def effect(x, fx, seed):
    g = np.random.default_rng(seed)
    if fx == "mente":        # pensamiento: cerca y sin aire
        return room(low(x, 5200), .35, .16, 2600)
    if fx == "radio":        # telefono o emisora
        y = np.tanh(band(x, 380, 2900) * 4.5) * .5
        n = band(g.normal(size=len(y) + 5600), 500, 3400) * .012
        n[2800:2800 + len(y)] += y * (1 - .25 * (np.sin(np.arange(len(y)) / 16000 * 2 * np.pi * .7) > .985))
        return n
    if fx == "lejos":
        return room(low(x, 2100), 1.5, .85, 1700, .05) * .8
    if fx == "eco":
        return room(low(x, 3400), 2.1, .75, 2300, .03) * .9
    if fx == "susurro":      # se conserva la forma del sonido y se cambia el tono por soplo
        _, _, s = stft(x, 16000, nperseg=400, noverlap=300)
        m = np.abs(s) * np.exp(2j * np.pi * g.random(s.shape))
        _, y = istft(m, 16000, nperseg=400, noverlap=300)
        return band(y, 500, 7000, 2) * 1.6 + .10 * np.pad(x, (0, max(0, len(y) - len(x))))[:len(y)]
    if fx == "megafono":
        y = np.tanh(band(x, 450, 3200) * 5) * .5
        o = np.concatenate([y, np.zeros(14000)])
        for d, k in ((3400, .5), (7300, .32), (12100, .18)):
            o[d:d + len(y)] += y * k
        return low(o, 2600)
    if fx == "casco":        # dentro de una escafandra
        y = low(x, 1500, 4)
        o = np.concatenate([y, np.zeros(6000)])
        for i in range(1, 7):
            d = int(16000 * .0083 * i)
            o[d:d + len(y)] += y * (.72 ** i) * (-1) ** i
        return room(o, .9, .35, 1200)
    return x


def make(a):
    i, who, fx, text, cache = a
    r, pitch, speed, shake, rough = WHO[who]
    if fx == "susurro":
        speed = speed * .9
    key = hashlib.sha1(f"{VERSION}|{who}|{fx}|{text}|{WHO[who]}".encode()).hexdigest()[:20]
    f = cache / f"{key}.npy"
    if f.exists():
        return i, np.load(f)
    with tempfile.TemporaryDirectory() as t:
        w = pathlib.Path(t) / "a.wav"
        clean = text.replace("...", ", ").replace("«", "").replace("»", "")
        subprocess.run(["pico2wave", "-l", "es-ES", "-w", str(w), f'<pitch level="{pitch}"><speed level="{int(speed / r ** .8)}">{clean}</speed></pitch>'], check=True, stderr=subprocess.DEVNULL)
        with wave.open(str(w)) as q:
            x = np.frombuffer(q.readframes(q.getnframes()), "<i2").astype(float) / 32768
    # Fuera el silencio de los extremos
    e = np.abs(x)
    on = np.flatnonzero(e > .012)
    x = x[max(0, on[0] - 160):on[-1] + 480] if len(on) else x[:1600]
    if r != 1:
        up, down = 100, int(round(100 * r))
        x = resample_poly(x, up, down)
    t = np.arange(len(x)) / 16000
    g = np.random.default_rng(i)
    if shake:                # temblor de la edad, en volumen y en tono
        at = t * 16000 + 16 * shake * 10 * np.sin(2 * np.pi * 5.3 * t)
        x = np.interp(at, np.arange(len(x)), x) * (1 + shake * 2.2 * np.sin(2 * np.pi * 6.1 * t + 1))
    if rough:
        x = x * (1 - rough * 3 * np.abs(low(g.normal(size=len(x)), 70)) * 6)
    x = x / (np.sqrt(np.mean(x[np.abs(x) > .01] ** 2)) + 1e-9) * .16
    x = effect(x, fx, i)
    x = np.tanh(x * 1.25) / 1.25
    x = resample_poly(x, RATE, 16000)
    x[:60] *= np.linspace(0, 1, 60)
    x[-200:] *= np.linspace(1, 0, 200)
    pcm = np.clip(x * 32767 * 1.25, -32000, 32000).astype("<i2")
    np.save(f, pcm)
    return i, pcm


def main():
    out = pathlib.Path(sys.argv[1])
    cache = out / "voz"
    cache.mkdir(exist_ok=True)
    rows = [ln.split("\t") for ln in (out / "frases.txt").read_text("utf-8").splitlines()]
    with concurrent.futures.ProcessPoolExecutor() as ex:
        pcm = dict(ex.map(make, [(int(i), w, fx, t, cache) for i, w, fx, t in rows], chunksize=8))
    so = pathlib.Path(tempfile.mkdtemp()) / "adpcm.so"
    subprocess.run(["cc", "-O2", "-shared", "-fPIC", str(R / "tools/audio/adpcm.c"), "-o", str(so)], check=True)
    enc = ctypes.CDLL(str(so)).encode
    n = len(rows)
    head, body, at, sec = b"", b"", 20 + 12 * n, 0
    chunks = []
    for i in range(n):
        p = pcm[i]
        o = ctypes.create_string_buffer(len(p) // 2 + 2)
        k = enc(p.ctypes.data_as(ctypes.c_void_p), len(p), o, 0, 0)
        head += struct.pack("<IIHH", at, len(p), RATE, 256)
        chunks.append(o.raw[:k])
        at += k
        sec += len(p) / RATE
    body = head + b"".join(chunks)
    (out / "voces.bin").write_bytes(struct.pack("<IIIII", 0x3141424C, 1, n, 20 + len(body), zlib.crc32(body)) + body)
    print(f"voces.bin: {n} frases, {sec / 60:.1f} minutos, {(20 + len(body)) / 1e6:.1f} MB")
    if len(sys.argv) > 2:
        w = pathlib.Path(sys.argv[2])
        w.mkdir(exist_ok=True)
        for i, who, fx, t in rows:
            with wave.open(str(w / f"{int(i):03d}_{who}_{fx}.wav"), "w") as q:
                q.setnchannels(1), q.setsampwidth(2), q.setframerate(RATE), q.writeframes(pcm[int(i)].tobytes())


if __name__ == "__main__":
    main()
