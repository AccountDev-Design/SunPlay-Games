#!/usr/bin/env python3
"""Genera audio.gp4: efectos sintetizados y musica original. Uso: make_audio.py SALIDA.gp4 [CARPETA_WAV]

No usa muestras ni melodias de terceros: todo sale de las formulas de este archivo.
Formato: cabecera (game/audio/audio.h), tabla, banco de efectos y pistas en ADPCM."""
import ctypes
import os
import struct
import subprocess
import sys
import tempfile
import wave
from concurrent.futures import ProcessPoolExecutor

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from synth import *  # noqa: E402,F403

HERE = os.path.dirname(os.path.abspath(__file__))


# ---- Efectos ------------------------------------------------------------------------------
def engine(f0, cyl, rough, k, d=.6):
    """Motor en bucle: explosiones a f0*cyl con ruido acoplado; numero entero de ciclos."""
    n = int(d * SR) & ~1
    cyc = round(f0 * n / SR)
    t = np.arange(n) / n
    x = np.zeros(n)
    r = np.random.default_rng(int(f0 * 10 + cyl))
    for h in range(1, 60):
        f = cyc * h * SR / n
        if f > 5200:
            break
        a = (1.0 if h % cyl == 0 else rough) / (1 + (f / k) ** 1.35)
        x += a * np.sin(2 * np.pi * (cyc * h * t + r.random()))
    nz = loop_noise(d, lambda f: 1 / (1 + (f / 900) ** 1.6))
    beat = .5 + .5 * np.sin(2 * np.pi * cyc * cyl * t)
    x = x / np.abs(x).max() + .35 * nz * beat
    return np.tanh(x * 1.3) * .8


def skid():
    x = loop_noise(1.2, lambda f: np.exp(-((f - 1150) / 210) ** 2) + .7 * np.exp(-((f - 1720) / 260) ** 2) + .12 * np.exp(-((f - 3200) / 900) ** 2))
    return x * .7


def rain():
    n = int(1.6 * SR) & ~1
    x = loop_noise(1.6, lambda f: (f / 2500) ** .5 / (1 + (f / 5200) ** 3)) * .5
    r = np.random.default_rng(3)
    for _ in range(170):  # gotas cercanas
        i, f, g = r.integers(n), r.uniform(1400, 5200), r.uniform(.1, .5)
        t = np.arange(260) / SR
        x[(i + np.arange(260)) % n] += g * np.sin(2 * np.pi * f * t) * np.exp(-t * 700)
    return x * .7


def city():
    n = int(2.6 * SR) & ~1
    x = loop_noise(2.6, lambda f: 1 / (1 + (f / 190) ** 1.5))
    t = np.arange(n) / n
    x *= .75 + .25 * np.sin(2 * np.pi * t) * np.sin(2 * np.pi * 3 * t + 1)
    return x * .8


def sea():
    n = int(3.2 * SR) & ~1
    t = np.arange(n) / n
    w = np.clip(np.sin(2 * np.pi * t), 0, 1) ** 1.5
    return (loop_noise(3.2, lambda f: 1 / (1 + (f / 480) ** 1.1)) * (.25 + .75 * w) + loop_noise(3.2, lambda f: (f / 3000) / (1 + (f / 4200) ** 3)) * .4 * np.roll(w, n // 14) ** 2) * .8


def night():
    n = int(2.0 * SR) & ~1
    x = np.zeros(n)
    for f, reps, o in ((4100, 3, 0), (4550, 2, .4), (3700, 5, .15)):  # grillos
        for k in range(reps):
            for p in range(3):
                i = int((o + k / reps + p * .035) * n) % n
                t = np.arange(int(.028 * SR)) / SR
                x[(i + np.arange(len(t))) % n] += np.sin(2 * np.pi * f * t) * np.sin(np.pi * t / .028) ** 2 * .4
    return x + loop_noise(2.0, lambda f: 1 / (1 + (f / 300) ** 1.4)) * .08


def siren():
    n = int(1.6 * SR) & ~1
    t = np.arange(n) / n
    p = np.cumsum(np.where(t < .5, 660, 880)) / SR
    p *= round(p[-1]) / p[-1]
    x = sum(np.sin(2 * np.pi * p * h) / h ** 1.3 for h in (1, 2, 3, 5))
    return x / np.abs(x).max() * .7


def horn(fs, d, k=9):
    t = tm(d)
    x = sum(harm(f, t, soft(SQR, k)) + harm(f, t, soft(SAW, k)) * .5 for f in fs)
    return x / np.abs(x).max() * adsr(len(t), .012, .05, .9, .06) * .85


def crash():
    t = tm(1.0)
    x = lp(noise(len(t)), 2600) * np.exp(-t * 11) + .8 * np.sin(2 * np.pi * (70 + 50 * np.exp(-t * 25)) * t) * np.exp(-t * 10)
    r = np.random.default_rng(5)
    for _ in range(34):  # cristales y chapa
        o, f = r.uniform(0, .55), r.uniform(900, 7500)
        u = np.clip(t - o, 0, None)
        x += np.where(t > o, np.sin(2 * np.pi * f * u) * np.exp(-u * r.uniform(18, 60)), 0) * r.uniform(.04, .2)
    return np.tanh(x * 1.6) * .95


def bump():
    t = tm(.3)
    return np.tanh((np.sin(2 * np.pi * (85 + 40 * np.exp(-t * 40)) * t) * np.exp(-t * 18) + .5 * lp(noise(len(t)), 1500) * np.exp(-t * 30)) * 1.4) * .9


def step(softly):
    t = tm(.12)
    if softly:
        return lp(noise(len(t)), 1500) * np.exp(-t * 38) * np.clip(t * 120, 0, 1) * 1.6
    return (lp(noise(len(t)), 3200) * np.exp(-t * 75) + .6 * np.sin(2 * np.pi * 140 * t) * np.exp(-t * 60)) * .9


def cardoor():
    t = tm(.42)
    a = lp(noise(len(t)), 900) * np.exp(-t * 22) + np.sin(2 * np.pi * 78 * t) * np.exp(-t * 20)
    u = np.clip(t - .045, 0, None)
    return (a * np.clip(t * 200, 0, 1) + np.where(t > .045, .35 * np.sin(2 * np.pi * 1900 * u) * np.exp(-u * 90), 0)) * .8


def shopdoor():
    x = np.zeros(int(1.0 * SR))
    for o, f in ((.02, 1318.5), (.16, 1046.5)):  # campanilla
        w = bell(f, .8)
        i = int(o * SR)
        x[i:i + len(w)] += w[:len(x) - i] * .5
    t = tm(1.0)
    return x + lp(noise(len(t)), 700) * np.exp(-((t - .1) / .07) ** 2) * .5


def thunder():
    t = tm(2.6)
    x = lp(noise(len(t)), 260, 2) * 5 * np.exp(-t * 1.5) * (.6 + .4 * np.sin(2 * np.pi * 2.3 * t) * np.sin(2 * np.pi * 5.1 * t + 1))
    return np.tanh(x + lp(noise(len(t)), 2400) * np.exp(-t * 9) * .7) * adsr(len(t), .01, .1, 1, .8) * .9


def splash():
    t = tm(.8)
    return hp(lp(noise(len(t)), 3000), 300) * np.exp(-t * 6) * np.clip(t * 40, 0, 1) * 1.5


def tone(seq, d=.09, fn=pluck, tail=.25):
    x = np.zeros(int((len(seq) * d + tail) * SR))
    for i, n in enumerate(seq):
        w = fn(hz(n), d + tail)
        o = int(i * d * SR)
        x[o:o + len(w)] += w[:len(x) - o]
    return x / np.abs(x).max() * .75


def photo():
    t = tm(.3)
    return (hp(noise(len(t)), 1800) * (np.exp(-t * 160) + .8 * np.where(t > .09, np.exp(-(t - .09) * 120), 0))) * .9


def voice(f0, seed):
    """Murmullo sin palabras: silabas con dos formantes."""
    r = np.random.default_rng(seed)
    o = []
    for i in range(4):
        d = r.uniform(.09, .16)
        t = tm(d)
        f = f0 * r.uniform(.9, 1.18) * (1 + .06 * np.sin(np.pi * t / d))
        p = np.cumsum(f) / SR
        F1, F2 = r.choice([300, 480, 650, 740]), r.choice([900, 1250, 1750, 2150])
        x = np.zeros_like(t)
        for h in range(1, 34):
            q = f0 * h
            if q > 4200:
                break
            a = np.exp(-((q - F1) / 130) ** 2) + .55 * np.exp(-((q - F2) / 190) ** 2) + .1 * np.exp(-q / 900)
            x += a * np.sin(2 * np.pi * p * h)
        o += [x * np.sin(np.pi * t / d) ** .6, np.zeros(int(r.uniform(.01, .05) * SR))]
    x = np.concatenate(o)
    return x / np.abs(x).max() * .7


def effects():
    """(onda, en_bucle) en el orden de `enum class Sfx`."""
    t = tm(.26)
    return [
        (engine(34, 2, .35, 420), 1), (engine(20, 3, .5, 260, .8), 1), (engine(44, 1, .7, 900), 1), (skid(), 1), (loop_noise(1.6, lambda f: 1 / (1 + (f / 420) ** 1.7)) * .8, 1), (rain(), 1), (city(), 1), (sea(), 1),
        (night(), 1), (siren(), 1),
        (horn((392, 494), .42), 0), (horn((155, 196, 233), .7, 7), 0), (crash(), 0), (bump(), 0), (step(False), 0), (step(True), 0),
        (lp(noise(len(t)), 1800) * np.sin(np.pi * t / .26) ** 2 * .6, 0), (cardoor(), 0), (shopdoor(), 0), (thunder(), 0), (splash(), 0),
        (tone(["E6"], .03, marimba, .07) * .7, 0), (tone(["B5", "E6"], .05, marimba, .12), 0), (tone(["E6", "A5"], .05, marimba, .1) * .8, 0), (tone(["B6", "E7", "G#7"], .045, bell, .25) * .8, 0), (tone(["A6"], .06, pluck, .05), 0),
        (tone(["D5", "F#5", "A5", "D6", "F#6"], .11, lead, .7), 0), (tone(["A4", "G4", "Eb4", "D4"], .2, lead, .5), 0), (photo(), 0),
        (voice(118, 1), 0), (voice(205, 2), 0), (voice(150, 3), 0), (voice(240, 4), 0), (step(False) * .5, 0)]


# ---- Combate y policia ---------------------------------------------------------------------
def whoosh():
    t = tm(.2)
    return lp(hp(noise(len(t)), 500), 2600) * np.sin(np.pi * np.clip(t / .2, 0, 1)) ** 2 * 1.5


def smack():
    """Golpe de dibujos animados: aire, cuerpo grave que cae de tono y chasquido."""
    t = tm(.26)
    return np.tanh((np.sin(2 * np.pi * (95 * t + 6 * (1 - np.exp(-t * 28)))) * np.exp(-t * 17) + .7 * lp(noise(len(t)), 2200) * np.exp(-t * 48)) * 1.7) * .9


def clink():
    t = tm(.22)
    return sum(a * np.sin(2 * np.pi * f * t) * np.exp(-t * q) for f, a, q in ((1450, .5, 26), (2310, .35, 34), (3920, .2, 48))) + .3 * hp(noise(len(t)), 3000) * np.exp(-t * 160)


def pulse():
    """Disparo de fantasia: barrido de sintetizador, nada que recuerde a un arma real."""
    t = tm(.24)
    p = 2 * np.pi * np.cumsum(260 + 1500 * np.exp(-t * 16)) / SR
    return np.tanh((np.sin(p) + .5 * np.sin(2 * p + 1.5 * np.sin(p * .5))) * 1.3) * np.exp(-t * 11) * .75


def pulse_hit():
    t = tm(.3)
    p = 2 * np.pi * np.cumsum(180 + 700 * np.exp(-t * 22) + 60 * np.sin(2 * np.pi * 38 * t)) / SR
    return (np.sin(p) * .8 + .4 * lp(noise(len(t)), 3500) * np.exp(-t * 30)) * np.exp(-t * 10) * .85


def cuffs():
    x = np.zeros(int(.62 * SR))
    for o in (0, .03, .055, .30, .33, .355):  # dos cierres de trinquete
        w = clink() * (.9 if o in (.055, .355) else .5)
        i = int(o * SR)
        x[i:i + len(w)] += w[:len(x) - i]
    return x * .9


def whistle():
    t = tm(.62)
    f = 2350 + 130 * np.sign(np.sin(2 * np.pi * 27 * t))
    e = np.clip(t * 60, 0, 1) * np.where((t > .2) & (t < .25), .1, 1) * np.clip((.62 - t) * 25, 0, 1)
    return (np.sin(2 * np.pi * np.cumsum(f) / SR) * .7 + .18 * hp(noise(len(t)), 2000)) * e * .7


def police_radio():
    v = voice(135, 21)
    v = np.tanh(hp(lp(v, 2300, 2), 500) * 5) * .5
    n = np.zeros(int(.09 * SR) * 2 + len(v))
    k = int(.09 * SR)
    b = tm(.07)
    n[:len(b)] += np.sin(2 * np.pi * 1250 * b) * .5
    n[k:k + len(v)] += v
    n[-len(b):] += np.sin(2 * np.pi * 980 * b) * .5
    return n + lp(hp(noise(len(n)), 900), 3000) * .10


def gasp(f0, up, seed):
    """Exclamacion sin palabras: una vocal que sube o baja."""
    r = np.random.default_rng(seed)
    d = r.uniform(.30, .40)
    t = tm(d)
    f = f0 * (1 + up * np.sin(np.pi * np.clip(t / d, 0, 1) ** .7)) * (1 + .02 * np.sin(2 * np.pi * 7 * t))
    p = 2 * np.pi * np.cumsum(f) / SR
    x = np.zeros_like(t)
    for h in range(1, 26):
        q = f0 * (1 + up * .5) * h
        if q > 5000:
            break
        x += (np.exp(-((q - 780) / 190) ** 2) + .6 * np.exp(-((q - 1350) / 260) ** 2) + .15 * np.exp(-((q - 2700) / 400) ** 2)) * np.sin(p * h)
    return x / np.abs(x).max() * np.sin(np.pi * t / d) ** .5 * .75


def car_alarm():
    n = int(1.2 * SR) & ~1
    t = np.arange(n) / SR
    f = np.where((t % .3) < .15, 1180, 880)
    p = np.cumsum(f) / SR
    p *= round(p[-1]) / p[-1]
    return (np.sin(2 * np.pi * p) + .3 * np.sin(2 * np.pi * 3 * p)) * .55


def yelp():
    """Segunda sirena, mas urgente: barridos cortos."""
    n = int(1.0 * SR) & ~1
    u = (np.arange(n) / n * 4) % 1
    p = np.cumsum(620 + 760 * np.where(u < .7, u / .7, (1 - u) / .3)) / SR
    p *= round(p[-1]) / p[-1]
    x = sum(np.sin(2 * np.pi * p * h) / h ** 1.4 for h in (1, 2, 3))
    return x / np.abs(x).max() * .7


def effects2():
    """Segunda parte de `enum class Sfx`: se calcula despues de la musica para no alterar lo anterior."""
    return [(whoosh(), 0), (smack(), 0), (clink(), 0), (pulse(), 0), (pulse_hit(), 0), (cuffs(), 0), (whistle(), 0), (police_radio(), 0), (gasp(290, .55, 5), 0), (gasp(170, .35, 6), 0), (gasp(125, -.25, 7), 0),
            (car_alarm(), 1), (yelp(), 1), (tone(["E5", "B5", "E6"], .05, bell, .2) * .8, 0), (tone(["A4", "C5", "Eb5"], .06, lead, .18), 0), (tone(["E5", "C5"], .09, marimba, .2), 0)]


# ---- Musica -------------------------------------------------------------------------------
def chord(names):
    return names.split()


def intro():
    """Amanecer en la bahia: bordon, arpegio que crece, tema y golpe final para el titulo."""
    s = Song(92, 88)
    # El logotipo dura 5,6 s (8,6 pulsos): solo aire, un golpe y la primera nota del faro.
    s.put(0, pad(hz("D2"), 9 * s.q, 3), .5, "colchon")
    s.put(3.2, bell(hz("A5"), 3), .30, "eco")
    s.put(3.2, kick(.7), .9)
    s.put(5.2, bell(hz("E6"), 3), .16, "eco")
    prog = ["D3 A3 E4 F#4", "B2 F#3 D4 A4", "G2 D3 B3 F#4", "A2 E3 C#4 E4"]
    for b in range(20):
        c = chord(prog[b % 4])
        at = 8 + b * 4
        if at >= 86:
            break
        g = min(1, .35 + b * .06)
        for n in c[1:]:
            s.put(at, pad(hz(n), 4.3 * s.q, 4 + b * .3), .22 * g, "colchon")
        s.put(at, sub(hz(c[0]), 3.8 * s.q), .42 * min(1, .3 + b * .1), "bajo")
        for k in range(16):  # arpegio de semicorcheas
            n = c[[0, 2, 1, 3, 2, 3, 1, 2][k % 8]]
            s.put(at + k * .25, pluck(hz(n) * 2, .3, 4 + b * .7), .20 * g * (1 if k % 4 == 0 else .7), "arpegio")
        if b >= 4:
            for k in range(4):
                s.put(at + k, kick(), .85)
                s.put(at + k + .5, hat(), .22)
        if b >= 6:
            s.put(at + 1, clap(), .4, "eco"), s.put(at + 3, clap(), .4, "eco")
            for k in range(16):
                s.put(at + k * .25, shaker(), .10 + .06 * (k % 4 == 2))
    tema = [("F#5", 1.5), ("E5", .5), ("D5", 1), ("A4", 1), ("B4", 1.5), ("D5", .5), ("A5", 2), ("G5", 1.5), ("F#5", .5), ("E5", 1), ("D5", 1), ("E5", 3), (None, 1)]
    for rep, g in ((32, .24), (48, .30), (64, .34)):
        at = rep
        for n, d in tema:
            if n:
                s.put(at, lead(hz(n), d * s.q, 7), g, "eco")
                if rep == 64:
                    s.put(at, lead(hz(n) * .5, d * s.q, 6), g * .6, "eco")
            at += d
    for n in ("D3", "A3", "D4", "F#4", "A4", "D5"):
        s.put(84, pad(hz(n), 5 * s.q, 7), .26, "colchon")
    s.put(84, crash()[:SR // 2] * .4 + 0, .5, "eco")
    s.duck("colchon", [8 + 16 + i for i in range(60)], .4)
    return s.mix({"colchon": (2.4, .35), "eco": (2.2, .4), "arpegio": (1.4, .22)})


def menu():
    s = Song(84, 64)
    prog = ["F2 C4 E4 A4", "G2 B3 D4 A4", "E2 B3 D4 G4", "A2 C4 E4 B4"]
    for b in range(16):
        c = chord(prog[b % 4])
        at = b * 4
        for n in c[1:]:
            s.put(at, pad(hz(n), 4.4 * s.q, 4), .24, "colchon")
            s.put(at + .02, epiano(hz(n), 2.5), .10, "eco")
        for k, d in ((0, 1.5), (1.5, .5), (2.5, 1)):
            s.put(at + k, sub(hz(c[0]), d * s.q), .42, "bajo")
        s.put(at, kick(), .7), s.put(at + 2.5, kick(), .5)
        s.put(at + 1, rim(), .25, "eco"), s.put(at + 3, rim(), .3, "eco")
        for k in range(8):
            s.put(at + k * .5 + (.06 if k & 1 else 0), hat(), .13 if k & 1 else .08)
    mel = [(0, "E5", 1.5), (1.5, "G5", .5), (2, "A5", 2), (5, "B5", 1), (6, "A5", 1), (7, "G5", 1), (8, "E5", 2.5), (11, "D5", 1), (12, "C5", 1), (13, "D5", 1), (14, "E5", 2)]
    for rep in (16, 48):
        for o, n, d in mel:
            s.put(rep + o, bell(hz(n), d * s.q + .8), .17, "eco")
    for rep in (32,):
        for o, n, d in mel:
            s.put(rep + o, lead(hz(n) / 2, d * s.q, 5), .20, "eco")
    s.duck("colchon", [i * 4 for i in range(16)], .3)
    return s.mix({"colchon": (2.2, .3), "eco": (2.0, .38)}, .8)


def radio1():
    """Onda Aurora: electronica brillante, 116 pulsos por minuto."""
    s = Song(116, 128)
    A = ["A2 E4 A4 C#5", "F#2 C#4 F#4 A4", "D2 D4 F#4 A4", "E2 B3 E4 G#4"]
    B = ["D2 D4 F#4 A4", "E2 E4 G#4 B4", "C#2 C#4 E4 G#4", "F#2 C#4 F#4 A4"]
    kicks = []
    for b in range(32):
        c = chord((B if 16 <= b < 24 else A)[b % 4])
        at = b * 4
        brk = 16 <= b < 20
        for n in c[1:]:
            s.put(at, pad(hz(n), 4.1 * s.q, 7), .17, "colchon")
            for k in (0, .75, 1.5, 2.5, 3.25):
                s.put(at + k, pluck(hz(n), .22, 10), .13, "arpegio")
        for k in range(8):
            s.put(at + k * .5, bass(hz(c[0]) * (2 if k & 1 else 1), .45 * s.q), .36, "bajo")
        if not brk:
            for k in range(4):
                s.put(at + k, kick(), .95), kicks.append(at + k)
                s.put(at + k + .5, hat(True), .17)
            s.put(at + 1, clap(), .5, "eco"), s.put(at + 3, clap(), .5, "eco")
        for k in range(16):
            s.put(at + k * .25, shaker(), .1 if k % 4 else .05)
    m1 = [(0, "C#5", .75), (.75, "E5", .75), (1.5, "A5", 1.5), (3, "G#5", 1), (4, "F#5", .75), (4.75, "E5", .75), (5.5, "C#5", 2.5), (8, "D5", .75), (8.75, "F#5", .75), (9.5, "A5", 1.5), (11, "B5", 1), (12, "G#5", 1.5), (13.5, "E5", 2)]
    m2 = [(0, "A5", 1), (1, "F#5", 1), (2, "A5", .5), (2.5, "B5", 1.5), (4, "G#5", 1), (5, "E5", 1), (6, "G#5", .5), (6.5, "B5", 1.5), (8, "C#6", 1.5), (9.5, "B5", .5), (10, "G#5", 2), (12, "A5", 1), (13, "G#5", 1), (14, "F#5", 2)]
    for rep in (16, 32, 48, 96, 112):
        for o, n, d in m1:
            s.put(rep + o, lead(hz(n), d * s.q, 9), .22, "eco")
            if rep >= 96:
                s.put(rep + o, lead(hz(n) * 2, d * s.q, 5), .08, "eco")
    for rep in (64, 80):
        for o, n, d in m2:
            s.put(rep + o, lead(hz(n), d * s.q, 8), .22, "eco")
    s.duck("colchon", kicks, .65), s.duck("bajo", kicks, .4, .12)
    return s.mix({"colchon": (1.6, .2), "eco": (1.4, .28), "arpegio": (.9, .15)})


def radio2():
    """Marea FM: ritmo tropical con marimba, 98 pulsos por minuto."""
    s = Song(98, 96)
    A = ["D2 D4 F4 A4", "Bb1 D4 F4 Bb4", "F2 C4 F4 A4", "C2 C4 E4 G4"]
    for b in range(24):
        c = chord(A[b % 4])
        at = b * 4
        half = 8 <= b < 10
        for k in (0, 2):  # patron 3+3+2
            if not half:
                s.put(at + k, kick(1.05), .95)
            s.put(at + k + .75, snare(1.3), .42, "eco"), s.put(at + k + 1.5, snare(1.3), .5, "eco")
        for k in range(8):
            s.put(at + k * .5, hat(), .14)
            s.put(at + k * .5 + .25, shaker(), .12)
        for k, f in ((.5, 260), (1.25, 210), (2.5, 260), (3, 320), (3.5, 210)):
            s.put(at + k, conga(f), .20, "eco")
        for k, d in ((0, .7), (.75, .7), (1.5, .45), (2, .7), (2.75, .7), (3.5, .45)):
            s.put(at + k, sub(hz(c[0]), d * s.q), .46, "bajo")
        for k in (.5, 1.5, 2.5, 3.5):
            for n in c[1:]:
                s.put(at + k, pluck(hz(n), .16, 6), .16, "arpegio")
    m1 = [(0, "A5", .5), (.75, "A5", .5), (1.5, "F5", .5), (2, "G5", .5), (2.75, "A5", 1), (4, "Bb5", .5), (4.75, "A5", .5), (5.5, "G5", .5), (6, "F5", 1.5), (8, "C6", .5), (8.75, "A5", .5), (9.5, "F5", .5), (10, "G5", .5), (10.75, "A5", 1),
          (12, "G5", .5), (12.75, "E5", .5), (13.5, "C5", .5), (14, "D5", 1.5)]
    for rep in (16, 32, 48, 64, 80):
        for o, n, d in m1:
            fn = marimba if rep != 64 else lead
            s.put(rep + o, fn(hz(n), d * s.q + .15), .42 if fn is marimba else .2, "eco")
            if rep in (48, 80):
                s.put(rep + o, marimba(hz(n) * 2 ** (-5 / 12), d * s.q + .15), .2, "eco")
    return s.mix({"eco": (1.1, .22), "arpegio": (.8, .12)})


def radio3():
    """Radio Monte: tranquila, piano electrico y contratiempo, 78 pulsos por minuto."""
    s = Song(78, 80)
    A = ["C2 E3 B3 D4 G4", "A1 G3 C4 E4 B4", "D2 F3 C4 E4 A4", "G1 F3 B3 E4 A4", "E2 G3 D4 F#4 B4", "A1 G3 C#4 E4 B4", "D2 F3 A3 C4 E4", "G1 F3 A3 B3 E4"]
    for b in range(20):
        c = chord(A[b % 8])
        at = b * 4
        for k, d, g in ((0, 1.6, .16), (1.66, .5, .10), (2.5, 1.2, .13)):
            for i, n in enumerate(c[1:]):
                s.put(at + k + i * .02, epiano(hz(n), d * s.q + .2), g, "eco")
        for k, n, d in ((0, 0, 1.4), (1.66, 12, .3), (2, 7, .9), (3, 0, .6), (3.66, 11, .3)):
            s.put(at + k, bass(hz(c[0]) * 2 ** (n / 12), d * s.q, 2.2), .40, "bajo")
        s.put(at, kick(.9), .75), s.put(at + 2.66, kick(.9), .45)
        s.put(at + 1, snare(.8), .28, "eco"), s.put(at + 3, snare(.8), .3, "eco")
        for k in range(4):
            s.put(at + k, hat(), .12), s.put(at + k + .66, hat(), .08)
    m = [(0.66, "G5", .6), (1.33, "E5", .6), (2, "D5", 1.4), (4, "E5", .6), (4.66, "G5", .3), (5, "A5", 1), (6.66, "G5", 1), (8.66, "F5", .3), (9, "E5", .6), (9.66, "C5", 1.6), (12, "B4", .6), (12.66, "D5", .3), (13, "E5", 2)]
    for rep in (16, 48, 64):
        for o, n, d in m:
            s.put(rep + o, (lead if rep == 48 else bell)(hz(n), d * s.q + .2), .15, "eco")
    crackle = np.zeros_like(s.x)  # aguja de vinilo
    r = np.random.default_rng(1)
    for i in r.integers(0, len(crackle) - 40, 700):
        crackle[i:i + 12] += r.uniform(-.06, .06)
    s.put(0, crackle, 1)
    return s.mix({"eco": (1.5, .26)}, .8)


def tension():
    s = Song(124, 64)
    for b in range(16):
        at = b * 4
        root = ["E2", "E2", "F2", "D#2"][b // 2 % 4]
        for k in range(16):
            s.put(at + k * .25, bass(hz(root) * (2 if k in (3, 11) else 1), .2 * s.q, 3 + 3 * np.sin(b * .8 + k * .2) ** 2), .34 if k % 4 == 0 else .22, "bajo")
        s.put(at, kick(), .9), s.put(at + 2.5, kick(), .6)
        for k in range(8):
            s.put(at + k * .5, hat(), .10 + .06 * (k & 1))
        s.put(at + 3, rim(), .3, "eco")
        for n in ("B3", "C4") if b % 4 == 3 else ("E4", "B4"):
            s.put(at, pad(hz(n), 4.2 * s.q, 3), .13, "colchon")
        if b % 2:
            s.put(at + 1.5, bell(hz("F5" if b % 4 == 3 else "E5"), 1.5), .12, "eco")
    return s.mix({"eco": (2.0, .4), "colchon": (2, .3)}, .8)


def chase1():
    """Persecucion: bajo en octavas y bateria insistente, 132 pulsos por minuto."""
    s = Song(132, 64)
    for b in range(16):
        at = b * 4
        root = ["D2", "D2", "F2", "G2", "D2", "D2", "Bb1", "C2"][b % 8]
        for k in range(8):
            s.put(at + k * .5, bass(hz(root) * (2 if k & 1 else 1), .4 * s.q, 5), .34, "bajo")
        for k in (0, 1, 2, 3):
            s.put(at + k, kick(), .85)
            s.put(at + k + .5, hat(True), .15)
        s.put(at + 1, snare(), .45, "eco"), s.put(at + 3, snare(), .5, "eco")
        for k in range(16):
            s.put(at + k * .25, shaker(), .10 if k % 2 else .05)
        if b >= 4:
            for k, n in ((0, "D4"), (.75, "F4"), (1.5, "A4"), (2.25, "G4"), (3, "F4")):
                s.put(at + k, pluck(hz(n) * (1.189 if b % 8 in (2, 6) else 1), .22, 9), .17, "arpegio")
        if b >= 8 and b % 2 == 0:
            for k, n, d in ((0, "D5", 1), (1, "F5", .5), (1.5, "E5", .5), (2, "D5", 1), (3, "C5", 1), (4, "A4", 3)):
                s.put(at + k, lead(hz(n), d * s.q, 8), .17, "eco")
    return s.mix({"eco": (1.2, .25), "arpegio": (1, .2)}, .82)


def chase2():
    """Busqueda maxima: mas rapida, con sirena de sintetizador, 152 pulsos por minuto."""
    s = Song(152, 80)
    for b in range(20):
        at = b * 4
        root = ["E2", "E2", "G2", "F#2", "E2", "E2", "C2", "B1"][b % 8]
        for k in range(16):
            s.put(at + k * .25, bass(hz(root) * (2 if k % 8 in (3, 6) else 1), .18 * s.q, 4 + 3 * np.sin(b * .7 + k * .3) ** 2), .32 if k % 4 == 0 else .22, "bajo")
        for k in (0, .75, 1.5, 2, 2.75, 3.5) if b % 4 == 3 else (0, 1, 2, 3):
            s.put(at + k, kick(1.1), .9)
        for k in (1, 3):
            s.put(at + k, snare(1.2), .5, "eco"), s.put(at + k, clap(), .25, "eco")
        for k in range(8):
            s.put(at + k * .5 + .25, hat(), .15)
        for n in (("E4", "B4") if b % 8 < 6 else ("C4", "G4")):
            s.put(at, pad(hz(n), 4.1 * s.q, 6), .13, "colchon")
        if b % 4 >= 2:
            for k in range(4):
                s.put(at + k, lead(hz("B5" if k & 1 else "E5"), .9 * s.q, 5), .10, "eco")
        if b >= 8:
            for k, n in ((0, "E5"), (.5, "G5"), (1, "F#5"), (1.75, "E5"), (2.5, "D5"), (3, "B4")):
                s.put(at + k, pluck(hz(n), .25, 11), .17, "arpegio")
    s.duck("colchon", [i for i in range(80)], .5, .15)
    return s.mix({"eco": (1.1, .22), "arpegio": (.9, .16), "colchon": (1.4, .2)}, .82)


def pcm(x):
    return np.clip(np.round(np.asarray(x) * 32767 * .92), -32767, 32767).astype("<i2")


def run(name):
    return name, pcm(globals()[name]())


def main():
    out = sys.argv[1]
    wav = sys.argv[2] if len(sys.argv) > 2 else None
    lib = os.path.join(tempfile.mkdtemp(), "adpcm.so")
    subprocess.check_call(["cc", "-O2", "-shared", "-fPIC", os.path.join(HERE, "adpcm.c"), "-o", lib])
    enc = ctypes.CDLL(lib).encode

    def adpcm(x, val=0, idx=0):
        b = ctypes.create_string_buffer(len(x) // 2 + 2)
        n = enc(x.ctypes.data_as(ctypes.POINTER(ctypes.c_int16)), len(x), b, int(val), int(idx))
        return b.raw[:n]

    entries, bank = [], b""
    fx = effects()
    names = ["intro", "menu", "radio1", "radio2", "radio3", "tension", "chase1", "chase2"]
    with ProcessPoolExecutor() as ex:
        songs = dict(ex.map(run, names))
    fx += effects2()
    for x, lp_ in fx:
        x = pcm(x)
        if lp_:
            data, fmt = x.tobytes(), 0
        else:
            x = np.append(x, np.zeros(len(x) & 1, "<i2"))
            data, fmt = struct.pack("<hBB", int(x[0]), 8, 0) + adpcm(x, x[0], 8), 1
        data += b"\0" * (-len(data) & 3)
        entries.append([len(bank), len(data), len(x), fmt, lp_])
        bank += data
    head = 32 + 16 * (len(fx) + len(names) + 1)
    pos = head + len(bank)
    body = b""
    entries.append([0, 0, 0, 1, 0])  # pista 0: silencio
    for n in names:
        x = np.concatenate([songs[n], np.zeros(2048 + (len(songs[n]) & 1), "<i2")])  # termina en silencio para poder repetir
        d = adpcm(x)
        d += b"\0" * (-len(d) & 3)
        entries.append([pos + len(body), len(d), len(x), 1, 1])
        body += d
    with open(out, "wb") as f:
        f.write(struct.pack("<8I", 0x31415047, 1, len(fx), len(names) + 1, len(bank), 0, 0, 0))
        for e in entries:
            f.write(struct.pack("<3I2H", *e))
        f.write(bank + body)
    print(f"{out}: {os.path.getsize(out) / 1e6:.2f} MB, efectos {len(bank) / 1024:.0f} KB, musica {sum(len(v) for v in songs.values()) / SR:.0f} s")
    if wav:
        os.makedirs(wav, exist_ok=True)
        for n, x in list(songs.items()) + [(f"fx{i:02d}", pcm(x)) for i, (x, _) in enumerate(fx)]:
            with wave.open(f"{wav}/{n}.wav", "wb") as w:
                w.setnchannels(1), w.setsampwidth(2), w.setframerate(SR)
                w.writeframes(x.tobytes())


if __name__ == "__main__":
    main()
