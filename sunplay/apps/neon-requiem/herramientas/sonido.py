#!/usr/bin/env python3
"""Sintetiza audio.bin: 24 disparos distintos, motores, pasos, voces, ambiente y musica. Nada grabado: todo original.

    sonido.py SALIDA/audio.bin [CARPETA_WAV]"""
import ctypes
import pathlib
import re
import struct
import subprocess
import sys
import tempfile
import wave
import zlib
import numpy as np

D = pathlib.Path(__file__).resolve().parent
R = D.parents[3]
sys.path.insert(0, str(R / "tools/audio"))
from synth import SAW, SQR, SR, fftconvolve, harm, hz, lfilter, lp, soft, tm  # noqa: E402

g = np.random.default_rng(5)
names = [n for n in re.findall(r"\bSFX_\w+", (D.parent / "src/sfx.h").read_text().split("enum Music")[0])]
order = [n for n in names if n not in ("SFX_GUN0", "SFX_GUN_LAST", "SFX_COUNT")]
noise = lambda n: g.uniform(-1, 1, int(n))
dec = lambda t, k: np.exp(-t * k)
hp = lambda x, fc: x - lp(x, fc)
bp = lambda x, lo, hi: hp(lp(x, hi, 2), lo)


def tail(x, sec, wet=.25, bright=2500):
    n = int(sec * SR)
    ir = lp(noise(n), bright) * dec(np.arange(n) / SR, 5 / sec)
    y = np.concatenate([x, np.zeros(n)])
    w = fftconvolve(y, ir)[:len(y)]
    return y + wet * w / (np.abs(w).max() + 1e-9) * np.abs(x).max()


def sweep(f0, f1, d, k=1.0):
    t = tm(d)
    f = f1 + (f0 - f1) * np.exp(-t * k)
    return np.sin(2 * np.pi * np.cumsum(f) / SR), t


def gun(body, crack, d, low, click=0.0, ring=0.0, wet=.35, length=.32):
    """body: golpe grave; crack: chasquido; low: caida del tono; click: mecanismo; ring: metal"""
    t = tm(d)
    s, _ = sweep(body * 3.2, body, d, low)
    x = s * dec(t, 9 + low * .25) * .9 + bp(noise(len(t)), 500, crack) * dec(t, 26) * 1.1 + hp(noise(len(t)), 3000) * dec(t, 70) * .7
    if click:
        k = int(.045 * SR)
        x[k:k + 400] += bp(noise(400), 1800, 6000) * dec(np.arange(400) / SR, 90) * click
    if ring:
        x += np.sin(2 * np.pi * ring * t) * dec(t, 24) * .22 + np.sin(2 * np.pi * ring * 2.71 * t) * dec(t, 34) * .12
    return tail(np.tanh(x * 1.6), length, wet, crack * .7)


def laser(f0, f1, d, k, wob=0.0, grit=0.0):
    t = tm(d)
    f = f1 + (f0 - f1) * np.exp(-t * k)
    p = 2 * np.pi * np.cumsum(f * (1 + wob * np.sin(2 * np.pi * 60 * t))) / SR
    x = (np.sin(p) + .45 * np.sin(2 * p) + .25 * np.sign(np.sin(p * .5))) * dec(t, 3.2 / d)
    return tail(x + grit * bp(noise(len(t)), 1000, 6000) * dec(t, 20), .25, .3)


G = [gun(150, 5200, .20, 34, .35), gun(128, 4300, .22, 30, .3, 0, .3), gun(108, 4800, .24, 26, .45, 1450), gun(142, 5600, .20, 36, .4, 1900), gun(92, 5200, .30, 20, .15, 980, .5, .45), gun(72, 5800, .36, 15, .2, 760, .6, .6),
     gun(132, 3300, .17, 30, .5, 640), gun(158, 4600, .15, 40, .45), gun(118, 3600, .17, 30, .4), gun(176, 5400, .12, 48, .3, 2300), gun(166, 6200, .13, 44, .35, 1700),
     gun(88, 4300, .28, 19, .5, 520, .5, .5), gun(112, 6400, .24, 25, .4, 0, .45, .42), gun(102, 5600, .25, 23, .35, 860, .45, .44), gun(124, 6800, .20, 30, .4, 1250, .4, .36), gun(116, 5100, .23, 27, .35, 0, .4, .4),
     gun(52, 6600, .50, 11, 0, 420, .8, 1.0), gun(64, 6000, .42, 14, .2, 610, .7, .8), gun(78, 6900, .34, 18, .3, 1500, .6, .55), gun(58, 3600, .42, 13, 0, 0, .6, .6), gun(48, 3100, .50, 11, 0, 300, .7, .7),
     laser(2100, 240, .28, 14, .05, .3), laser(1500, 520, .13, 22, .10, .15), laser(900, 130, .24, 12, .02, .5)]


def swing():
    t = tm(.22)
    return bp(noise(len(t)), 400, 2600) * np.sin(np.pi * t / .22) ** 2


def thud(f=70, d=.22, n=.5):
    s, t = sweep(f * 2.4, f, d, 28)
    return s * dec(t, 18) + n * lp(noise(len(t)), 900) * dec(t, 34)


def clicks(ts, f, d):
    o = np.zeros(int(d * SR))
    for a, v, fr in ts:
        i = int(a * SR)
        n = int(.05 * SR)
        t = np.arange(n) / SR
        c = (bp(noise(n), fr * .6, fr * 2.4) * dec(t, 85) + .5 * np.sin(2 * np.pi * fr * t) * dec(t, 60)) * v
        o[i:i + n] += c[:len(o) - i]
    return o


def engine(f, amps, d=1.0, rough=.06, nz=.05, cyl=4):
    """Bucle exacto: todas las frecuencias completan ciclos enteros."""
    n = int(d * SR)
    t = np.arange(n) / SR
    f = round(f * d) / d
    x = harm(f, t, amps)
    x = x * (1 + rough * np.sin(2 * np.pi * f / cyl * round(1) * t))
    w = lp(noise(n), 1400)
    w = w * .5 + np.roll(w, n // 2) * .5
    return x + nz * w * (1 + np.sin(2 * np.pi * f * t))


def loopn(d, f):
    """Ruido que empalma consigo mismo."""
    n, m = int(d * SR), int(.25 * SR)
    x = f(noise(n + m))
    k = np.linspace(0, 1, m)
    x[:m] = x[:m] * np.sqrt(k) + x[n:n + m] * np.sqrt(1 - k)
    return x[:n]


def step(lo, hi, d=.10, f=90):
    t = tm(d)
    return bp(noise(len(t)), lo, hi) * dec(t, 42) + .7 * np.sin(2 * np.pi * f * t) * dec(t, 55)


def voice(f0, formants, syl):
    """Balbuceo: silabas con formantes, sin palabras."""
    o = []
    for k, (a, d) in enumerate(syl):
        t = tm(d)
        p = f0 * (1 + .05 * np.sin(2 * np.pi * 5 * t) + a * t / d)
        x = np.zeros(len(t))
        ph = 2 * np.pi * np.cumsum(p) / SR
        F = formants[k % len(formants)]
        for h in range(1, 28):
            fr = f0 * h
            x += np.sin(ph * h) * sum(A * np.exp(-((fr - c) / w) ** 2) for c, w, A in F) / h ** .3
        o += [x * np.sin(np.pi * np.minimum(1, t / d)) ** .6, np.zeros(int(.03 * SR))]
    return np.concatenate(o)


FA = [[(700, 160, 1), (1200, 200, .7), (2500, 300, .3)], [(320, 110, 1), (2200, 260, .6), (2900, 300, .3)], [(480, 130, 1), (900, 180, .8), (2400, 300, .2)], [(400, 120, 1), (1900, 240, .6), (2600, 300, .25)]]
chime = lambda ns, d=.10, amps=(1, .4, .2): np.concatenate([harm(hz(n), tm(d if i < len(ns) - 1 else d * 3), amps) * dec(tm(d if i < len(ns) - 1 else d * 3), 9) for i, n in enumerate(ns)])


def fire():
    x = loopn(1.4, lambda q: bp(q, 200, 2200)) * .5
    for _ in range(26):
        i = g.integers(0, len(x) - 300)
        x[i:i + 300] += noise(300) * dec(np.arange(300) / SR, 160) * g.uniform(.3, 1)
    return x


def blast():
    t = tm(1.7)
    s, _ = sweep(130, 26, 1.7, 9)
    return tail(np.tanh((s * dec(t, 2.6) * 1.3 + lp(noise(len(t)), 1700, 2) * dec(t, 3.4) * 3 + hp(noise(len(t)), 2500) * dec(t, 26) * .6) * 1.5), .8, .5, 900)


def siren():
    t = tm(2.0)
    f = 700 + 330 * np.sin(2 * np.pi * t / 2)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) + .4 * np.sin(4 * np.pi * np.cumsum(f) / SR)


def city():
    x = loopn(5, lambda q: lp(q, 260, 2)) * 2.2
    t = np.arange(len(x)) / SR
    x = x + .10 * np.sin(2 * np.pi * 55 * t) + .05 * np.sin(2 * np.pi * 110.2 * t)
    for a in (.7, 2.9):
        i = int(a * SR)
        q = harm(392 if a < 1 else 311, tm(.5), soft(SQR, 5)) * np.sin(np.pi * tm(.5) / .5) * .05
        x[i:i + len(q)] += lp(q, 900)
    return x


def rain():
    x = loopn(3, lambda q: hp(lp(q, 7000), 900)) * .6
    for _ in range(420):
        i = g.integers(0, len(x) - 80)
        x[i:i + 80] += noise(80) * dec(np.arange(80) / SR, 500) * g.uniform(.1, .7)
    return x


S = {
    "SFX_SWING": swing(), "SFX_THUD": thud(), "SFX_RELOAD_A": clicks([(.02, 1, 1500), (.17, .7, 900)], 0, .36), "SFX_RELOAD_B": clicks([(.0, 1, 1100), (.10, 1.1, 2100)], 0, .26), "SFX_SHELL": clicks([(0, .8, 700), (.11, .9, 1300), (.30, .8, 720), (.41, .9, 1350)], 0, .6),
    "SFX_DRY": clicks([(0, 1, 2600)], 0, .08), "SFX_ZAP_LOAD": np.sin(2 * np.pi * np.cumsum(np.linspace(180, 1500, int(.4 * SR))) / SR) * np.linspace(.2, 1, int(.4 * SR)) * (1 + .5 * np.sign(np.sin(2 * np.pi * 45 * tm(.4)))),
    "SFX_HIT_BODY": thud(95, .13, .9), "SFX_HIT_ARMOR": thud(160, .15, .4) + np.sin(2 * np.pi * 1320 * tm(.15)) * dec(tm(.15), 34) * .7, "SFX_HIT_WALL": bp(noise(.12 * SR), 700, 5200) * dec(tm(.12), 48), "SFX_HIT_METAL": (np.sin(2 * np.pi * 1870 * tm(.3)) + np.sin(2 * np.pi * 2910 * tm(.3)) * .7) * dec(tm(.3), 18) + bp(noise(.3 * SR), 1500, 7000) * dec(tm(.3), 60),
    "SFX_RICOCHET": np.sin(2 * np.pi * np.cumsum(2600 * np.exp(-tm(.35) * 2.2)) / SR) * dec(tm(.35), 9) * .8, "SFX_WHIZ": bp(noise(.16 * SR), 1800, 6500) * np.sin(np.pi * tm(.16) / .16) ** 3, "SFX_FAR_SHOT": tail(lp(gun(70, 1500, .3, 14, 0, 0, .5, .5), 700, 2), .9, .8, 500),
    "SFX_ENGINE_E": engine(150, [.6, .1, .5, .06, .3, 0, .22, 0, .16, .1], 1, .02, .02) + .16 * np.sin(2 * np.pi * 1210 * np.arange(SR) / SR), "SFX_ENGINE_G": engine(84, soft([1, .8, .9, .6, .55, .5, .4, .3, .3, .2, .2, .15, .1], 9), 1, .22, .10, 2), "SFX_ENGINE_H": engine(46, soft([1, 1, .8, .9, .7, .6, .6, .5, .4, .4, .3, .3, .2, .2, .1], 11), 1, .34, .18, 2), "SFX_ENGINE_M": engine(128, soft([1, .5, .9, .4, .7, .3, .5, .2, .3, .1], 12), 1, .28, .08, 2),
    "SFX_SKID": loopn(.9, lambda q: bp(q, 900, 3200)) * .7 + .5 * harm(940, np.arange(int(.9 * SR)) / SR, [1, .5, .3]) * (1 + .6 * np.sin(2 * np.pi * 30 * np.arange(int(.9 * SR)) / SR)), "SFX_HORN": (harm(415, tm(.45), soft(SQR, 7)) + harm(523, tm(.45), soft(SQR, 7))) * np.minimum(1, np.minimum(tm(.45) * 60, (.45 - tm(.45)) * 30)),
    "SFX_HORN_BIG": (harm(208, tm(.8), soft(SAW, 9)) + harm(262, tm(.8), soft(SAW, 9))) * np.minimum(1, np.minimum(tm(.8) * 30, (.8 - tm(.8)) * 16)), "SFX_CRASH": tail(np.tanh((lp(noise(.5 * SR), 3800) * dec(tm(.5), 9) * 2 + thud(48, .5, .5) + sum(np.sin(2 * np.pi * f * tm(.5)) * dec(tm(.5), k) for f, k in ((830, 14), (1390, 18), (2270, 22))) * .4) * 1.5), .4, .4), "SFX_BUMP": thud(62, .24, 1.0) + bp(noise(.24 * SR), 400, 2400) * dec(tm(.24), 30) * .6,
    "SFX_DOOR_CAR": thud(80, .2, .6) + clicks([(.02, .6, 1500)], 0, .2), "SFX_BREAKDOWN": np.concatenate([engine(60, soft(SAW, 6), .2, .5, .3, 2) * dec(tm(.2), 6) for _ in range(5)]), "SFX_FIRE": fire(), "SFX_BLAST": blast(), "SFX_SIREN": siren(),
    "SFX_STEP0": step(250, 2400), "SFX_STEP1": step(300, 3000, .09, 105), "SFX_STEP_METAL": step(600, 3800, .13, 210) + .4 * np.sin(2 * np.pi * 620 * tm(.13)) * dec(tm(.13), 36), "SFX_STEP_GRASS": bp(noise(.14 * SR), 900, 5200) * np.sin(np.pi * tm(.14) / .14) * .8, "SFX_CLOTH": bp(noise(.18 * SR), 600, 3200) * np.sin(np.pi * tm(.18) / .18) ** 2 * .6,
    "SFX_BREATH": np.concatenate([bp(noise(.5 * SR), 500, 2600) * np.sin(np.pi * tm(.5) / .5), np.zeros(int(.3 * SR)), bp(noise(.6 * SR), 300, 1700) * np.sin(np.pi * tm(.6) / .6) * .8, np.zeros(int(.4 * SR))]) * .5, "SFX_JUMP": bp(noise(.16 * SR), 300, 1500) * np.sin(np.pi * tm(.16) / .16),
    "SFX_VOICE0": voice(118, [FA[0], FA[2], FA[1], FA[3]], [(.1, .13), (-.1, .10), (.05, .15), (-.2, .18)]), "SFX_VOICE1": voice(205, [FA[1], FA[0], FA[3], FA[2]], [(.15, .11), (-.05, .12), (.1, .10), (-.2, .17)]), "SFX_VOICE2": voice(96, [FA[2], FA[0], FA[2]], [(0, .17), (.1, .13), (-.25, .22)]), "SFX_VOICE3": voice(178, [FA[3], FA[1], FA[0], FA[1], FA[2]], [(.1, .09), (.1, .08), (-.1, .11), (.2, .09), (-.15, .15)]),
    "SFX_GASP": voice(260, [FA[0], FA[0]], [(.5, .10), (-.3, .28)]), "SFX_PAIN": voice(140, [FA[2], FA[0]], [(.3, .09), (-.5, .24)]), "SFX_FALL": np.concatenate([thud(75, .2, .9), thud(60, .22, .7) * .7]),
    "SFX_RAIN": rain(), "SFX_WIND": loopn(4, lambda q: bp(q, 120, 700)) * (1 + .5 * np.sin(2 * np.pi * np.arange(4 * SR) / SR / 4)), "SFX_CITY": city(), "SFX_ROOM": loopn(2.5, lambda q: lp(q, 180, 2)) * 2 + .25 * np.sin(2 * np.pi * 100 * np.arange(int(2.5 * SR)) / SR), "SFX_HUM": engine(100, [1, .5, .3, .4, .1, .2], 1, .1, .02, 1), "SFX_TUNNEL": loopn(3, lambda q: bp(q, 60, 340)) * 2.4,
    "SFX_THUNDER": tail(lp(noise(2.2 * SR), 420, 2) * dec(tm(2.2), 1.7) * (1 + .7 * np.sin(2 * np.pi * 3.1 * tm(2.2))) * 4, .6, .4, 400),
    "SFX_MOVE": chime([84], .03), "SFX_OK": chime([72, 79], .05), "SFX_BACK": chime([67, 60], .05), "SFX_BUY": chime([76, 83, 88], .06), "SFX_DENY": harm(130, tm(.22), soft(SQR, 6)) * dec(tm(.22), 8), "SFX_PICK": chime([79, 86], .04), "SFX_HEAL": chime([64, 71, 76, 83], .08, (1, .2, .1)), "SFX_ALERT": np.concatenate([harm(880, tm(.12), soft(SQR, 4)), np.zeros(int(.05 * SR)), harm(880, tm(.12), soft(SQR, 4)), np.zeros(int(.05 * SR)), harm(1175, tm(.2), soft(SQR, 4)) * dec(tm(.2), 6)]),
    "SFX_ZONE": tail(harm(73, tm(1.2), soft(SAW, 8)) * np.sin(np.pi * tm(1.2) / 1.2) + .6 * harm(110, tm(1.2), soft(SAW, 6)) * np.sin(np.pi * tm(1.2) / 1.2), .7, .5), "SFX_WIN": tail(chime([60, 64, 67, 72, 76, 79, 84], .13), .8, .4), "SFX_LOSE": tail(chime([60, 56, 53, 48], .26, (1, .6, .4, .2)), .8, .5), "SFX_KILL": chime([91, 96], .035), "SFX_HACK": chime([88, 81, 93], .03)}
LOOP = {"SFX_ENGINE_E", "SFX_ENGINE_G", "SFX_ENGINE_H", "SFX_ENGINE_M", "SFX_SKID", "SFX_FIRE", "SFX_SIREN", "SFX_BREATH", "SFX_RAIN", "SFX_WIND", "SFX_CITY", "SFX_ROOM", "SFX_HUM", "SFX_TUNNEL"}


# ---- Musica: secuencias con bateria, bajo, arpegio y colchon ------------------------------------------
def song(bpm, bars, chords, drums, bass, arp, lead=None, bright=8, pad=.3):
    b = 60 / bpm
    n = int(bars * 4 * b * SR)
    o = np.zeros(n + SR)

    def put(x, at, v=1.0):
        i = int(at * SR)
        k = min(len(x), len(o) - i)
        if k > 0:
            o[i:i + k] += x[:k] * v
    t = tm(.22)
    kick = np.sin(2 * np.pi * np.cumsum(46 + 130 * np.exp(-t * 42)) / SR) * dec(t, 13)
    t2 = tm(.18)
    snare = bp(noise(len(t2)), 900, 6500) * dec(t2, 24) + .5 * np.sin(2 * np.pi * 190 * t2) * dec(t2, 30)
    hat = hp(noise(.05 * SR), 6500) * dec(tm(.05), 90)
    for bar in range(bars):
        c = chords[bar % len(chords)]
        for i in range(16):
            at = (bar * 4 + i / 4) * b
            if drums and drums[0][i] == "x":
                put(kick, at, .95)
            if drums and drums[1][i] == "x":
                put(snare, at, .5)
            if drums and drums[2][i] != ".":
                put(hat, at, .16 if drums[2][i] == "x" else .28)
            if bass and bass[i] != ".":
                d = b / 4 * 1.7
                tt = tm(d)
                put(lp(harm(hz(c[0] - 24 + (12 if bass[i] == "o" else 0)), tt, soft(SAW, bright)) * dec(tt, 5), 900), at, .34)
            if arp and arp[i] != ".":
                k = int(arp[i])
                tt = tm(b / 4 * 1.9)
                put(harm(hz(c[k % len(c)] + 12 * (k // len(c))), tt, soft(SQR, bright * .8)) * dec(tt, 7), at, .10)
        L = 4 * b
        tt = tm(L)
        env = np.minimum(1, np.minimum(tt * 3, (L - tt) * 3))
        put(sum(harm(hz(x) * (1 + e), tt, soft(SAW, 5)) for x in c for e in (-.003, .003)) * env, bar * L, pad * .09)
        if lead and lead[bar % len(lead)]:
            for p, a, d in lead[bar % len(lead)]:
                tt = tm(d * b)
                put(harm(hz(p), tt * (1 + .002 * np.sin(2 * np.pi * 5.5 * tt)), soft(SAW, 7)) * np.minimum(1, np.minimum(tt * 30, (d * b - tt) * 9)), (bar * 4 + a) * b, .13)
    o[:SR] += o[n:n + SR]  # la cola vuelve al principio: el bucle no se nota
    return o[:n]


Am, F, C_, Gm = [57, 60, 64, 67], [53, 57, 60, 64], [48, 55, 60, 64], [55, 58, 62, 65]
Dm, Bb, Em = [50, 57, 62, 65], [46, 53, 58, 62], [52, 55, 59, 64]
MUSIC = [None, song(92, 8, [Am, F, C_, Em], ("x.....x...x.....", "....x.......x...", "x.x.x.x.x.x.x.X."), "x..x..x.x..x..o.", "0123213201232132", [[(76, 0, 1.5), (72, 1.5, .5), (74, 2, 2)], [(72, 0, 3)], [(67, 0, 1), (72, 1, 1), (76, 2, 2)], [(74, 0, 1.5), (71, 1.5, 2.5)]]),
         song(76, 6, [Dm, Bb, F, C_], None, "x.......x.....o.", "0...2...3...1...", None, 5, .55), song(100, 6, [Dm, Dm, Bb, Em], ("x.......x.......", "................", "..x...x...x...x."), "x.x.x.x.x.x.x.x.", "0..0..0.0..0..1.", None, 6, .3),
         song(132, 10, [Dm, Dm, Bb, Gm, Em], ("x...x...x...x...", "....x.......x..x", "x.X.x.X.x.X.x.Xx"), "x.xxx.xox.xxx.xo", "0202313102023131", [[(74, 0, .5), (77, .5, .5), (81, 1, 1), (77, 3, 1)], None, [(74, 0, 2), (72, 2, 2)], None, [(71, 0, 1), (74, 1, 1), (76, 2, 2)]], 10, .25),
         song(84, 8, [F, C_, Dm, Am, Bb, F, Gm, C_], ("x.......x.......", "....x.......x...", "..x...x...x...x."), "x...x...x...x.o.", "0123012301230123", [[(72, 0, 2), (76, 2, 2)], [(79, 0, 3)], [(77, 0, 2), (74, 2, 2)], [(76, 0, 3)], [(74, 0, 2), (77, 2, 2)], [(81, 0, 3)], [(79, 0, 2), (77, 2, 2)], [(76, 0, 4)]], 7, .4)]
# ---- Codificar ---------------------------------------------------------------------------------------------
so = pathlib.Path(tempfile.mkdtemp()) / "adpcm.so"
subprocess.run(["cc", "-O2", "-shared", "-fPIC", str(R / "tools/audio/adpcm.c"), "-o", str(so)], check=True)
lib = ctypes.CDLL(str(so))
clips = [(f"gun{i}", x, 0) for i, x in enumerate(G)] + [(n, S[n], int(n in LOOP)) for n in order] + [(f"music{i}", x, 1) for i, x in enumerate(MUSIC)]
assert len(clips) == 24 + len(order) + 6, "sfx.h y sonido.py no coinciden"
head = 24 + 12 * len(clips)
blob, table = bytearray(), b""
LEVEL = {"SFX_CITY": .5, "SFX_WIND": .5, "SFX_ROOM": .5, "SFX_BREATH": .4, "SFX_MOVE": .35, "SFX_BLAST": 1.25}
for n, x, loop in clips:
    if x is None:
        table += struct.pack("<IIHH", 0, 0, 0, 0)
        continue
    x = np.asarray(x, float)
    x = x / (np.abs(x).max() + 1e-9)
    if not loop:
        k = min(len(x), 300)
        x[-k:] *= np.linspace(1, 0, k)
        while len(x) > 400 and np.abs(x[-200:]).max() < .004:
            x = x[:-200]
    pcm = np.clip(np.round(x * 29000), -32768, 32767).astype("<i2")
    out = ctypes.create_string_buffer(len(pcm) // 2 + 2)
    k = lib.encode(pcm.ctypes.data_as(ctypes.c_void_p), len(pcm), out, 0, 0)
    table += struct.pack("<IIHH", head + len(blob), len(pcm), loop, int(256 * (.55 if n.startswith("music") else LEVEL.get(n, .85))))
    blob += out.raw[:k]
    if len(sys.argv) > 2:
        pathlib.Path(sys.argv[2]).mkdir(exist_ok=True)
        with wave.open(f"{sys.argv[2]}/{n}.wav", "wb") as w:
            w.setnchannels(1), w.setsampwidth(2), w.setframerate(SR), w.writeframes(pcm.tobytes())
body = table + bytes(blob)
open(sys.argv[1], "wb").write(struct.pack("<IIIIII", 0x3141524E, 1, 24 + len(body), zlib.crc32(body), len(clips) - 6, 6) + body)
def band(x):  # huella espectral: para comprobar que ningun disparo suena igual que otro
    f = np.abs(np.fft.rfft(np.asarray(x, float)[:4096], 4096))
    b = np.array([f[int(2 ** k):int(2 ** (k + .5))].sum() for k in np.arange(2, 10.5, .5)])
    return b / b.sum()
B = [band(x) for x in G]
near = min(np.abs(B[i] - B[j]).sum() for i in range(24) for j in range(i))
print(f"audio.bin: {(24 + len(body)) / 1024:.0f} KB, {len(clips) - 6} efectos, {sum(len(x) for _, x, _ in clips[-5:]) / SR:.0f} s de musica; diferencia minima entre dos disparos: {near:.3f}")
