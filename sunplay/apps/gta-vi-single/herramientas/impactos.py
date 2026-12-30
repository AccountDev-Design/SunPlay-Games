#!/usr/bin/env python3
"""Anade a audio.gp4 los sonidos de los accidentes y los del helicoptero y la sirena de dos tonos. Uso: impactos.py BASE.gp4 SALIDA.gp4 [CARPETA_WAV]

BASE es lo que genera tools/audio/make_audio.py, que comparte GTA Retro P4 y aqui no se toca. Nueve categorias con tres variantes cada una y
el roce de la chapa contra el suelo, en el orden de `enum class Sfx` (game/audio/audio.h). Todo sale de formulas: no hay muestras de terceros.

El altavoz de la placa no da nada por debajo de unos 200 Hz: los golpes sordos llevan ademas cuerpo entre 220 y 800 Hz, o no se oirian."""
import ctypes
import os
import pathlib
import struct
import subprocess
import sys
import tempfile
import wave

import numpy as np

AUDIO = pathlib.Path(__file__).resolve().parents[4] / "tools/audio"
sys.path.insert(0, str(AUDIO))
from synth import SR, hp, loop_noise, lp, tm  # noqa: E402

R = np.random.default_rng(6101)


def noise(n):
    return R.uniform(-1, 1, n)


def modes(t, f0, f1, n, d0, d1):
    """Chapa que resuena: modos que no guardan proporcion entre si, y los agudos se apagan antes."""
    x = np.zeros_like(t)
    for _ in range(n):
        f = f0 * (f1 / f0) ** R.random()
        x += R.uniform(.3, 1) * (f0 / f) ** .35 * np.sin(2 * np.pi * f * t * (1 - .02 * t) + R.uniform(0, 6.3)) * np.exp(-t * (d0 + (d1 - d0) * R.random()) * (f / f0) ** .25)
    return x / np.sqrt(n)


def thump(t, f, drop, decay):
    return np.sin(2 * np.pi * (f * t + drop / 30 * (1 - np.exp(-t * 30)))) * np.exp(-t * decay)


def crunch(t, n, until, fc, decay):
    """Pliegues de la chapa: muchos crujidos cortos, cada vez mas separados y mas flojos."""
    x = np.zeros_like(t)
    for k in range(n):
        o = until * (k / n) ** 1.5 * R.uniform(.8, 1.2)
        u = np.clip(t - o, 0, None)
        x += np.where(t > o, np.exp(-u * decay * R.uniform(.7, 1.4)), 0) * noise(len(t)) * R.uniform(.35, 1) * (1 - .7 * k / n)
    return lp(hp(x, 250), fc)


def bits(t, n, until, f0, f1, decay, amp):
    x = np.zeros_like(t)
    for _ in range(n):
        o, f = until * R.random() ** 1.6, R.uniform(f0, f1)
        u = np.clip(t - o, 0, None)
        x += np.where(t > o, np.sin(2 * np.pi * f * u) * np.exp(-u * decay * R.uniform(.6, 1.6)), 0) * R.uniform(.2, 1) * amp * (1 - .6 * o / until)
    return x


def metal(k):
    t = tm(.42)
    return modes(t, 190 + 40 * k, 2600, 14, 10, 26) * .9 + crunch(t, 7 + 2 * k, .12, 4200, 60) * .8 + thump(t, 95, 60, 24) * .5


def body(k):
    t = tm(.24)
    return thump(t, 62 + 9 * k, 70, 19) * .55 + thump(t, 230 + 28 * k, 60, 30) * .7 + hp(lp(noise(len(t)), 760 + 140 * k, 2), 190) * np.exp(-t * 30) * 4.6 + lp(noise(len(t)), 1700) * np.exp(-t * 95) * .5


def glass(k):
    t = tm(.66)
    return hp(noise(len(t)), 2600) * np.exp(-t * 46) * .9 + bits(t, 34 + 6 * k, .46, 2300, 8600, 34, .34) + bits(t, 8, .10, 1500, 3200, 40, .3)


def concrete(k):
    t = tm(.36)
    return thump(t, 74 + 8 * k, 50, 26) * .55 + thump(t, 260 + 20 * k, 50, 40) * .5 + lp(noise(len(t)), 1700 + 250 * k) * np.exp(-t * 38) * 1.5 + crunch(t, 6 + k, .2, 2600, 85) * .5


def asphalt(k):
    t = tm(.30)
    return lp(hp(noise(len(t)), 330), 2400 + 300 * k) * np.exp(-t * (26 + 4 * k)) * 1.5 + thump(t, 88, 40, 34) * .5 + crunch(t, 9, .2, 3600, 120) * .4


def vehicle(k):
    t = tm(.78)
    return thump(t, 44 + 5 * k, 90, 9) * .6 + modes(t, 210 + 24 * k, 1900, 16, 7, 20) * 1.1 + crunch(t, 13 + 2 * k, .30, 3400, 42) * 1.1 + bits(t, 10, .5, 900, 5200, 40, .16)


def rollover(k):
    t = tm(.62)   # el techo es un tambor: golpe hueco y chapa que se comba
    return thump(t, 66 + 7 * k, 34, 10) * .5 + modes(t, 215 + 24 * k, 780, 9, 8, 15) * 1.5 + crunch(t, 8 + k, .32, 2300, 48) * .9


def landing(k):
    t = tm(.46)   # muelles a tope y todo lo suelto que traquetea
    s = np.sin(2 * np.pi * (310 + 60 * k + 140 * np.exp(-t * 14)) * t) * np.exp(-t * 22) * .18
    return thump(t, 48 + 5 * k, 46, 15) * .55 + thump(t, 225 + 20 * k, 40, 24) * .6 + hp(lp(noise(len(t)), 900), 200) * np.exp(-t * 26) * 2.4 + s + bits(t, 9 + 2 * k, .26, 700, 2600, 55, .26)


def debris(k):
    t = tm(.68)
    x = np.zeros_like(t)
    o, gap = .0, .15 - .02 * k
    while o < .58 and gap > .012:   # botes cada vez mas seguidos
        u = np.clip(t - o, 0, None)
        w = np.where(t > o, 1, 0)
        f = R.uniform(700, 2400)
        x += w * (np.sin(2 * np.pi * f * u) * np.exp(-u * 70) * .6 + lp(noise(len(t)), 4200) * np.exp(-u * 150) * .8) * (1 - o)
        o, gap = o + gap * R.uniform(.8, 1.2), gap * .80
    return x


def scrape():
    n = int(.8 * SR) & ~1
    p = np.arange(n) / n
    x = loop_noise(.8, lambda f: np.exp(-((f - 1500) / 700) ** 2) + .7 * np.exp(-((f - 3100) / 900) ** 2) + .25 / (1 + (f / 300) ** 2))
    return x * (.72 + .28 * np.sin(2 * np.pi * 7 * p) * np.sin(2 * np.pi * 3 * p + 1)) * .8


def rotor():
    """Cuatro palas a 5 vueltas por segundo: veinte golpes de aire por segundo, uno de cada cuatro algo distinto. Exactamente cinco vueltas: el bucle no se nota."""
    n = SR & ~1
    p = np.arange(n) / n
    air = loop_noise(1.0, lambda f: np.exp(-((f - 260) / 240) ** 2) + .5 * np.exp(-((f - 700) / 420) ** 2) + .10 * np.exp(-((f - 2300) / 1500) ** 2))[:n]
    q = (p * 20) % 1
    chop = np.exp(-((q - .22) / .13) ** 2) + .16
    lop = 1 + .16 * np.cos(2 * np.pi * 5 * p) + .07 * np.cos(2 * np.pi * 10 * p + 1)
    body = sum(np.sin(2 * np.pi * 20 * k * p + .7 * k) / k ** .8 for k in range(8, 17)) * .20
    x = (air / np.abs(air).max() * 1.1 + body) * chop * lop
    return np.tanh(x * 1.5) * .85


def turbina():
    n = int(.4 * SR) & ~1
    p = np.arange(n) / n
    k = [round(f * .4) for f in (1180, 2360, 3170, 4720)]
    x = sum(a * np.sin(2 * np.pi * c * p + .02 * a * np.sin(2 * np.pi * 4 * p)) for c, a in zip(k, (.30, .16, .20, .08)))
    return x + loop_noise(.4, lambda f: np.exp(-((f - 2600) / 1500) ** 2) * .6 + .2 / (1 + (f / 500) ** 2))[:n] * .22


def sirena():
    """Dos tonos alternos, cuatro decimas cada uno, con la fase seguida para que el cambio no chasquee."""
    n = int(.84 * SR) & ~1
    f = np.where(np.arange(n) < n // 2, 660., 880.)
    f = np.convolve(np.concatenate([f[-300:], f, f[:300]]), np.ones(301) / 301, "same")[300:-300]
    ph = np.cumsum(f) / SR
    ph *= round(ph[-1]) / ph[-1]
    x = np.sin(2 * np.pi * ph) + .42 * np.sin(6 * np.pi * ph + .4) + .20 * np.sin(10 * np.pi * ph)
    return np.tanh(x * 1.2) * .62


def cuerda():
    t = tm(.42)
    return hp(lp(noise(len(t)), 4200), 700) * np.sin(np.pi * np.clip(t / .42, 0, 1)) ** 1.3 * (1 + .5 * np.sin(2 * np.pi * (38 * t + 40 * t * t))) * 1.4


def funda():
    t = tm(.26)   # roce del cuero y chasquido del cierre
    return hp(noise(len(t)), 1500) * np.exp(-((t - .06) / .035) ** 2) * .5 + bits(t, 5, .16, 1700, 4200, 90, .5) + thump(np.clip(t - .15, 0, None), 420, 40, 60) * (t > .15) * .5


LOOPS = (4, 5, 6, 7)                                              # Wind, Rain, City, Sea: el orden de Sfx. Los grillos de la noche se quedan como estan: ahi si se notaria
KINDS = [metal, body, glass, concrete, asphalt, vehicle, rollover, landing, debris]


def pcm(x, peak=.88):
    x = np.tanh(np.asarray(x) * 1.25)
    x = x / np.abs(x).max() * peak
    k = min(len(x), int(.012 * SR))
    x[-k:] *= np.linspace(1, 0, k)
    return np.round(x * 32767).astype("<i2")


def main():
    base, out = pathlib.Path(sys.argv[1]).read_bytes(), sys.argv[2]
    lib = os.path.join(tempfile.mkdtemp(), "adpcm.so")
    subprocess.check_call(["cc", "-O2", "-shared", "-fPIC", str(AUDIO / "adpcm.c"), "-o", lib])
    enc = ctypes.CDLL(lib).encode
    head = list(struct.unpack_from("<8I", base))
    assert head[0] == 0x31415047 and head[1] == 1, "no es audio.gp4"
    nsfx, ntrack, size = head[2], head[3], head[4]
    entries = [list(struct.unpack_from("<3I2H", base, 32 + 16 * i)) for i in range(nsfx + ntrack)]
    start = 32 + 16 * (nsfx + ntrack)
    bank, music = base[start:start + size], base[start + size:]
    def pack(x):                                                  # ADPCM de 4 bits: la cuarta parte de memoria
        x = np.append(x, np.zeros(len(x) & 1, "<i2")).astype("<i2")
        b = ctypes.create_string_buffer(len(x) // 2 + 2)
        n = enc(x.ctypes.data_as(ctypes.POINTER(ctypes.c_int16)), len(x), b, int(x[0]), 8)
        data = struct.pack("<hBB", int(x[0]), 8, 0) + b.raw[:n]
        return data + b"\0" * (-len(data) & 3), len(x)

    # Los fondos continuos (viento, lluvia, ciudad y mar) ocupaban medio mega sin comprimir
    packed = b""
    for i, e in enumerate(entries[:nsfx]):
        x = bank[e[0]:e[0] + e[1]]
        if i in LOOPS and e[3] == 0: x, e[2] = pack(np.frombuffer(x, "<i2")); e[3] = 1
        e[0], e[1] = len(packed), len(x)
        packed += x + b"\0" * (-len(x) & 3)
    bank = packed
    waves = [(f.__name__ + str(k), pcm(f(k)), 0) for f in KINDS for k in range(3)] + [("scrape", np.round(scrape() * 32767).astype("<i2"), 1)]
    waves += [(f.__name__, np.round(f() * 32767).astype("<i2"), 1) for f in (rotor, turbina, sirena)] + [(f.__name__, pcm(f()), 0) for f in (cuerda, funda)]
    new = []
    for _, x, loop in waves:
        data, n = pack(x)
        new.append([len(bank), len(data), n, 1, loop])
        bank += data
    move = 16 * len(new) + len(bank) - size
    tracks = [[o + move if n else 0, n, s, f, l] for o, n, s, f, l in entries[nsfx:]]
    head[2], head[4] = nsfx + len(new), len(bank)
    with open(out, "wb") as f:
        f.write(struct.pack("<8I", *head))
        for e in entries[:nsfx] + new + tracks:
            f.write(struct.pack("<3I2H", *e))
        f.write(bank + music)
    print(f"{out}: {len(new)} sonidos de accidentes y de la policia, {(len(bank) - size) / 1024:.0f} KB mas")
    if len(sys.argv) > 3:
        os.makedirs(sys.argv[3], exist_ok=True)
        for n, x, _ in waves:
            with wave.open(f"{sys.argv[3]}/{n}.wav", "wb") as w:
                w.setnchannels(1), w.setsampwidth(2), w.setframerate(SR), w.writeframes(x.tobytes())


if __name__ == "__main__":
    main()
