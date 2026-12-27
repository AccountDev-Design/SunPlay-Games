#!/usr/bin/env python3
"""Sintetiza todos los efectos, ambientes y musicas de LUMBRE. Nada grabado: todo original.

    sonido.py CARPETA_DATOS [CARPETA_WAV]        escribe sonido.bin (en memoria) y musica.bin (se lee mientras suena)"""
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
from scipy.signal import butter, resample_poly, sosfilt

D = pathlib.Path(__file__).resolve().parent
R = D.parents[3]
sys.path.insert(0, str(R / "tools/audio"))
from synth import SR, fftconvolve, harm, hz, tm  # noqa: E402

MUSIC_RATE = 16000
src = (D.parent / "src/sfx.h").read_text().split("enum Music")
SFX = [n for n in re.findall(r"\b(?:SFX|AMB)_\w+", src[0]) if n != "SFX_COUNT"]
MUS = [n for n in re.findall(r"\bMUS_\w+", src[1]) if n not in ("MUS_NONE", "MUS_COUNT")]
g = np.random.default_rng(11)
noise = lambda n: g.uniform(-1, 1, int(n))
dec = lambda t, k: np.exp(-t * k)


def flt(x, kind, f, order=2):
    return sosfilt(butter(order, f, kind, fs=SR, output="sos"), x)


lp = lambda x, f, o=2: flt(x, "low", min(f, SR * .45), o)
hp = lambda x, f, o=2: flt(x, "high", f, o)
bp = lambda x, a, b, o=2: flt(x, "band", [a, min(b, SR * .45)], o)


def room(x, sec, wet=.3, bright=2500):
    n = int(sec * SR)
    ir = lp(noise(n), bright) * dec(np.arange(n) / SR, 6 / sec)
    y = np.concatenate([x, np.zeros(n)])
    w = fftconvolve(y, ir)[:len(y)]
    return y + wet * w / (np.abs(w).max() + 1e-9) * np.abs(x).max()


def sweep(f0, f1, d, k=6.0):
    t = tm(d)
    f = f1 + (f0 - f1) * np.exp(-t * k)
    return np.sin(2 * np.pi * np.cumsum(f) / SR)


def env(n, a, r):
    e = np.ones(n)
    a, r = max(1, int(a * SR)), max(1, int(r * SR))
    e[:a] = np.linspace(0, 1, a)[:n]
    e[-r:] *= np.linspace(1, 0, r)
    return e


def loop(d, f):
    """Bucle sin costura: el final se funde con el principio."""
    m = int(.5 * SR)
    x = f(d + .5)
    n = int(d * SR)
    y = x[:n].copy()
    k = np.linspace(0, 1, m)
    y[:m] = y[:m] * np.sqrt(k) + x[n:n + m] * np.sqrt(1 - k)
    return y


def slow(n, f, seed):
    r = np.random.default_rng(seed)
    k = int(n / SR * f) + 4
    return np.interp(np.arange(n) / SR * f, np.arange(k), r.uniform(0, 1, k))


def step(lo, hi, d, thump, grains=0):
    t = tm(d)
    x = bp(noise(len(t)), lo, hi) * dec(t, 26) * .8 + np.sin(2 * np.pi * thump * t) * dec(t, 34) * .7
    for _ in range(grains):
        k = int(g.uniform(0, d * .6) * SR)
        m = min(int(.012 * SR), len(x) - k)
        x[k:k + m] += bp(noise(400), lo, hi)[:m] * dec(np.arange(m) / SR, 260) * g.uniform(.3, .9)
    return x


def whisper(sec, seed, base=1.0):
    """Murmullo sin palabras: soplo filtrado que imita silabas."""
    r = np.random.default_rng(seed)
    n = int(sec * SR)
    out, at = np.zeros(n), int(.05 * SR)
    while at < n - 4000:
        d = int(r.uniform(.08, .2) * SR)
        f1, f2 = r.uniform(320, 850) * base, r.uniform(1000, 2500) * base
        s = r.uniform(-1, 1, d)
        s = bp(s, f1 * .8, f1 * 1.25) * 1.2 + bp(s, f2 * .85, f2 * 1.2) + bp(s, 3000, 5200) * .3
        out[at:at + d] += (s * np.hanning(d))[:n - at]
        at += d + int(r.uniform(0, .07) * SR)
    return out


def groan(f0, f1, d, seed, rough=.4, vowel=(520, 1050)):
    r = np.random.default_rng(seed)
    t = tm(d)
    f = f0 + (f1 - f0) * t / d + 6 * np.sin(2 * np.pi * 4.3 * t + seed) + 5 * (slow(len(t), 9, seed) - .5) * 4
    ph = 2 * np.pi * np.cumsum(f) / SR
    s = sum(np.sin(ph * i + r.uniform(0, 6)) / i for i in range(1, 16)) * (1 - rough + rough * slow(len(t), 34, seed + 1))
    return (bp(s, vowel[0] * .7, vowel[0] * 1.4) + bp(s, vowel[1] * .8, vowel[1] * 1.25) * .7 + lp(s, 300) * .3) * env(len(t), d * .25, d * .45)


def metal(fs, d, k, bright=1.0):
    t = tm(d)
    return sum(np.sin(2 * np.pi * f * t + i) * dec(t, k * (1 + .35 * i)) * bright ** i for i, f in enumerate(fs))


def sfx(n):
    n = n.replace("SFX_", "")
    t1 = tm(1)
    if n[:-1] == "STEP_GRASS": return step(300, 2600, .16, 75, 5 + int(n[-1]))
    if n[:-1] == "STEP_STONE": return step(500, 4200 + 500 * int(n[-1]), .13, 110, 1)
    if n[:-1] == "STEP_WOOD": return step(180, 1300, .17, 95 + 14 * int(n[-1])) + .3 * np.pad(sweep(210, 160, .12), (0, int(.17 * SR) - int(.12 * SR))) * dec(tm(.17), 24)
    if n[:-1] == "STEP_GRAVEL": return step(900, 6500, .2, 80, 16 + 5 * int(n[-1]))
    if n[:-1] == "STEP_MUD": return lp(step(120, 1500, .22, 60, 3), 1600) + .5 * np.pad(sweep(260, 90 + 30 * int(n[-1]), .16, 14) * dec(tm(.16), 16), (int(.05 * SR), int(.22 * SR) - int(.16 * SR) - int(.05 * SR)))
    if n == "CLOTH": return bp(noise(.22 * SR), 800, 5000) * np.hanning(int(.22 * SR)) * .5
    if n in ("TORCH_ON", "TORCH_OFF"):
        x = np.zeros(int(.12 * SR)); a = 1 if n[-1] == "N" else .7
        for k, v in ((0, .8), (.045, 1)): i = int(k * SR); x[i:i + 500] += bp(noise(500), 1600 * a, 6000 * a) * dec(np.arange(500) / SR, 240) * v
        return x + np.sin(2 * np.pi * 420 * a * tm(.12)) * dec(tm(.12), 90) * .3
    if n == "BATTERY":
        x = np.zeros(int(.6 * SR))
        for k, f in ((0, 900), (.16, 1300), (.40, 700)): i = int(k * SR); m = int(.1 * SR); x[i:i + m] += bp(noise(m), f, f * 4) * dec(tm(.1), 60) + np.sin(2 * np.pi * f * 1.7 * tm(.1)) * dec(tm(.1), 55) * .4
        return x
    if n == "FLARE": t = tm(1.4); return hp(noise(len(t)), 900) * (dec(t, 2.2) * .8 + .2) * env(len(t), .01, .4) + bp(noise(len(t)), 100, 500) * dec(t, 6)
    if n == "FLARE_LOOP": return loop(1.6, lambda d: hp(noise(d * SR), 1200) * (.6 + .4 * slow(int(d * SR), 40, 3)) + bp(noise(d * SR), 200, 900) * .5 * slow(int(d * SR), 14, 4))
    if n == "PICK": t = tm(.22); return (np.sin(2 * np.pi * 660 * t) * dec(t, 26) + np.sin(2 * np.pi * 990 * t) * dec(t, 20) * np.minimum(1, t * 40)) * .5 + bp(noise(len(t)), 1500, 5000) * dec(t, 60) * .5
    if n == "PAGE": t = tm(.42); return bp(noise(len(t)), 1300, 7000) * (np.hanning(len(t)) ** 2 + .5 * dec(np.abs(t - .3), 60)) * (.5 + .5 * slow(len(t), 60, 5))
    if n in ("DOOR_OPEN", "DOOR_CLOSE"):
        d = 1.1 if n == "DOOR_OPEN" else .7; t = tm(d); r = slow(len(t), 26, 6)
        x = np.sin(2 * np.pi * np.cumsum(190 + 240 * slow(len(t), 5, 7) + 60 * r) / SR); x = bp(np.sign(x) * np.abs(x) ** .3 * (r > .35), 350, 2600) * .35 * env(len(t), .06, .3)
        k = 0 if n == "DOOR_OPEN" else int(.48 * SR); m = int(.2 * SR); x[k:k + m] += (np.sin(2 * np.pi * 82 * tm(.2)) * dec(tm(.2), 24) * 1.2 + bp(noise(m), 200, 2400) * dec(tm(.2), 44))[:len(x) - k]
        return room(x, .4, .25)
    if n == "DOOR_LOCKED":
        x = np.zeros(int(.5 * SR))
        for k in (0, .13, .24): i = int(k * SR); m = int(.1 * SR); x[i:i + m] += bp(noise(m), 300, 3000) * dec(tm(.1), 60) + np.sin(2 * np.pi * 130 * tm(.1)) * dec(tm(.1), 40)
        return x
    if n == "METAL_DOOR": x = metal([92, 171, 263, 402, 611, 890], 1.6, 4, .8) * .6; x += np.pad(bp(noise(.5 * SR), 300, 2500) * dec(tm(.5), 9), (0, len(x) - int(.5 * SR))); return room(x, 1.0, .4)
    if n == "SWITCH": x = np.zeros(int(.09 * SR)); x[:700] = bp(noise(700), 1200, 7000) * dec(np.arange(700) / SR, 200); x[900:1500] += bp(noise(600), 600, 4000) * dec(np.arange(600) / SR, 260); return x
    if n == "LEVER": return room(np.concatenate([bp(noise(.35 * SR), 300, 1800) * slow(int(.35 * SR), 40, 8) * .5, metal([140, 233, 377, 590], .6, 9) + bp(noise(.6 * SR), 400, 4000) * dec(tm(.6), 22)]), .6, .3)
    if n == "VALVE": t = tm(1.5); return room(bp(noise(len(t)), 600, 2300) * (slow(len(t), 22, 9) ** 2) * env(len(t), .1, .3) + np.sin(2 * np.pi * np.cumsum(330 + 130 * slow(len(t), 4, 10)) / SR) * .22 * (slow(len(t), 30, 12) > .5) * env(len(t), .1, .3), .7, .35)
    if n == "BREAKER": return room(metal([210, 480, 910, 1700], .3, 22) * .5 + bp(noise(.3 * SR), 500, 6000) * dec(tm(.3), 48), .3, .2)
    if n == "SPARK": t = tm(.7); return hp(noise(len(t)), 1500) * (slow(len(t), 70, 13) > .62) * dec(t, 4) + np.sign(np.sin(2 * np.pi * 100 * t)) * bp(noise(len(t)), 800, 5000) * dec(t, 8) * .5
    if n == "GENERATOR": return loop(1.2, lambda d: lp(np.sign(np.sin(2 * np.pi * 31 * tm(d))) * (.6 + .4 * slow(int(d * SR), 18, 14)), 420) + bp(noise(d * SR), 200, 1400) * .4 * (.5 + .5 * np.sin(2 * np.pi * 62 * tm(d))))
    if n == "TURBINE": return loop(2.0, lambda d: harm(98, tm(d), [1, .5, .7, .2, .35, .1, .2]) * .35 + harm(294.7, tm(d), [.4, .1, .2]) * .3 + lp(noise(d * SR), 700) * .7)
    if n == "HUM": return loop(1.0, lambda d: harm(100, tm(d), [1, .6, .35, .25, .15, .1, .08]) * .5 + hp(noise(d * SR), 3000) * .03)
    if n == "CALLADO": return room(whisper(1.4, 21, .8) * .9 + groan(92, 70, 1.4, 22, .6, (380, 820)) * .45, 1.1, .6, 1800)
    if n == "CALLADO_NEAR": return room(groan(128, 88, 1.0, 23, .8, (600, 1200)) + whisper(1.0, 24, 1) * .8, .5, .35)
    if n == "ZAHORI_CLICK": x = np.zeros(int(.16 * SR)); x[:1500] = metal([720, 1180, 1930], 1500 / SR, 60)[:1500] * .7 + bp(noise(1500), 700, 3800) * dec(np.arange(1500) / SR, 120); return room(x, .5, .4)
    if n == "ZAHORI_CRY": return room(groan(210, 520, 1.3, 25, .9, (900, 2100)) + groan(214, 505, 1.3, 26, .9, (700, 1700)) + hp(noise(1.3 * SR), 2500) * .1 * np.hanning(int(1.3 * SR)), 1.6, .6)
    if n == "WASH": t = tm(1.0); return bp(noise(len(t)), 500, 3200) * np.sin(np.pi * t) ** 2 * (.4 + .6 * slow(len(t), 34, 27)) + lp(noise(len(t)), 500) * np.sin(np.pi * t) ** 4 * .5
    if n == "WAIL": return room(groan(330, 262, 2.1, 28, .25, (800, 1300)) + groan(415, 311, 2.1, 29, .25, (760, 1400)) * .6, 2.0, .7)
    if n == "GROWL": return groan(62, 54, 1.5, 30, .95, (260, 640)) + bp(noise(1.5 * SR), 150, 800) * .3 * slow(int(1.5 * SR), 40, 31) * np.hanning(int(1.5 * SR))
    if n == "BARK": return room(np.concatenate([groan(190, 105, .24, 32, .8, (560, 1250)), np.zeros(1800), groan(205, 100, .28, 33, .8, (600, 1350))]), .7, .4)
    if n == "YELP": return room(groan(620, 880, .2, 34, .3, (1000, 2300)).tolist() + groan(840, 470, .4, 35, .3, (900, 2000)), .6, .4) if False else room(np.concatenate([groan(620, 880, .2, 34, .3, (1000, 2300)), groan(840, 470, .4, 35, .3, (900, 2000))]), .6, .4)
    if n == "CAPATAZ_STEP": return room(np.sin(2 * np.pi * 46 * tm(.5)) * dec(tm(.5), 9) * 1.3 + metal([118, 197, 341], .5, 13) * .4 + lp(noise(.5 * SR), 600) * dec(tm(.5), 20), .9, .4)
    if n == "CAPATAZ_BREATH": t = tm(2.6); e = np.maximum(0, np.sin(np.pi * t / 1.3)) * (t < 1.3) + .8 * np.maximum(0, np.sin(np.pi * (t - 1.4) / 1.2)) * (t > 1.4); return room(bp(noise(len(t)), 260, 900) * e + metal([410, 830], 2.6, 1) * e * .04, .5, .5, 1200)
    if n == "CAPATAZ_HIT": return room(np.sin(2 * np.pi * 58 * tm(.8)) * dec(tm(.8), 7) * 1.4 + metal([163, 287, 455, 790, 1210], .8, 6) * .5 + noise(.8 * SR) * dec(tm(.8), 26) * .7, 1.2, .4)
    if n == "BURN": t = tm(.5); return hp(noise(len(t)), 1800) * (slow(len(t), 90, 36) ** 2) * np.hanning(len(t)) * 1.5
    if n == "DISSOLVE": t = tm(1.6); return room(whisper(1.6, 37, 1.25) * .6 + hp(noise(len(t)), 2000) * dec(t, 2.6) * .4 + np.sin(2 * np.pi * np.cumsum(420 + 700 * t) / SR) * .18 * np.hanning(len(t)), 1.6, .6)
    if n == "HURT": return room(groan(260, 170, .4, 38, .5, (820, 1500)) * .7 + np.pad(np.sin(2 * np.pi * 70 * tm(.3)) * dec(tm(.3), 12), (0, int(.4 * SR) - int(.3 * SR))), .3, .25)
    if n == "DODGE": t = tm(.3); return bp(noise(len(t)), 300, 2400) * np.hanning(len(t)) ** 1.5
    if n == "HEART": x = np.zeros(int(.95 * SR)); m = int(.22 * SR); b = np.sin(2 * np.pi * np.cumsum(62 - 22 * tm(.22) / .22) / SR)[:m] * dec(tm(.22), 15); x[:m] += b; k = int(.27 * SR); x[k:k + m] += b * .75; return x
    if n in ("WHISPER0", "WHISPER1"): return room(whisper(2.0, 40 + int(n[-1]), 1.05), 1.4, .6)
    if n == "NAME": t = tm(2.2); return room(sum(np.sin(2 * np.pi * hz(k) * t) * dec(t, 2.2) * np.clip((t - i * .09) * 60, 0, 1) for i, k in enumerate(("D5", "A5", "D6", "F#6"))) * .3, 1.8, .5, 5000)
    if n == "MOTHS": return loop(1.4, lambda d: bp(noise(d * SR), 1200, 6000) * (.3 + .7 * (np.sin(2 * np.pi * (27 * tm(d) + .8 * np.sin(2 * np.pi * 3 * tm(d)))) > .1)) * (.5 + .5 * slow(int(d * SR), 9, 43)))
    if n == "BELL": t = tm(5.5); f = 174; return sum(a * np.sin(2 * np.pi * f * r * t + i) * dec(t, k) for i, (r, a, k) in enumerate(((.5, .7, .55), (1, 1, .8), (1.19, .55, 1.1), (1.5, .35, 1.5), (2.01, .6, 1.4), (2.52, .3, 2.2), (3.0, .22, 3), (4.1, .16, 4.4)))) * np.clip(t * 400, 0, 1)
    if n == "THUNDER": t = tm(4.2); return (lp(noise(len(t)), 260) * (dec(t, .9) + .6 * dec(np.abs(t - 1.1), 2)) * (.4 + .6 * slow(len(t), 11, 44)) * 2.2 + bp(noise(len(t)), 200, 2400) * dec(t, 9) * .9) * env(len(t), .004, 1.2)
    if n == "CRACK": x = np.zeros(int(.4 * SR)); x[:3000] = bp(noise(3000), 500, 5000) * dec(np.arange(3000) / SR, 70); x[3600:5200] += bp(noise(1600), 700, 4000) * dec(np.arange(1600) / SR, 90) * .6; return room(x, .8, .4)
    if n == "KNOCK": m = int(.16 * SR); return room(np.sin(2 * np.pi * 128 * tm(.16)) * dec(tm(.16), 32) + bp(noise(m), 200, 1600) * dec(tm(.16), 60) * .7, .5, .35)
    if n == "PHONE": t = tm(1.7); return room((metal([1180, 1490, 2360, 2980], 1.7, .01, .7) * .3) * (np.sin(2 * np.pi * 21 * t) > 0) * ((t < .72) | ((t > .9) & (t < 1.6))), .5, .3)
    if n == "CLOCK": x = np.zeros(int(1.0 * SR)); 
    if n == "CLOCK":
        for k, f in ((0, 1500), (.5, 1150)): i = int(k * SR); m = int(.09 * SR); x[i:i + m] += bp(noise(m), f, f * 2.4) * dec(tm(.09), 95) + np.sin(2 * np.pi * f * .5 * tm(.09)) * dec(tm(.09), 70) * .4
        return room(x, .4, .3)
    if n == "CROW": return room(np.concatenate([np.concatenate([groan(520, 430, .26, 45 + i, .95, (1250, 2300)), np.zeros(2200)]) for i in range(3)]), 1.0, .35)
    if n == "OWL": t = tm(.6); a = np.sin(2 * np.pi * np.cumsum(390 - 30 * t) / SR) * np.hanning(len(t)); return room(np.concatenate([a[:len(a) // 2], np.zeros(3000), a, np.zeros(2000)]), 2.0, .6)
    if n == "DOG_FAR": return lp(room(np.concatenate([np.concatenate([groan(300, 210, .2, 50 + i, .6, (600, 1300)), np.zeros(int(.24 * SR))]) for i in range(4)]), 2.0, .8), 1500)
    if n == "GLASS": return room(sum(np.pad(metal([g.uniform(2200, 6500)], .5, 14) * g.uniform(.2, .6), (int(k * 900), 0))[:int(.9 * SR)] if False else np.pad(metal([g.uniform(2200, 6500)], .5, 14) * g.uniform(.2, .6), (int(k * 500), int(.9 * SR) - int(.5 * SR) - int(k * 500))) for k in range(14)) + np.pad(hp(noise(.2 * SR), 2500) * dec(tm(.2), 30), (0, int(.9 * SR) - int(.2 * SR))), .6, .3)
    if n == "RUMBLE": t = tm(2.6); return lp(noise(len(t)), 95) * 4 * env(len(t), .3, 1.4) * (.5 + .5 * slow(len(t), 14, 54)) + np.sin(2 * np.pi * 37 * t) * env(len(t), .2, 1.5) * .7
    if n == "WATER_RUSH": t = tm(2.8); return bp(noise(len(t)), 140, 2600) * env(len(t), .35, 1.4) * (.6 + .4 * slow(len(t), 9, 55)) + lp(noise(len(t)), 200) * env(len(t), .3, 1.5) * 1.6
    if n == "CAR": t = tm(2.2); return lp(np.sign(np.sin(2 * np.pi * np.cumsum(34 - 8 * t) / SR)), 300) * env(len(t), .3, 1.2) + lp(noise(len(t)), 500) * .5 * env(len(t), .3, 1.2)
    if n == "STING": t = tm(2.2); return room(sum(harm(hz(k), t, [1 / i for i in range(1, 14)]) for k in ("D4", "Eb4", "A4", "Bb4")) * .12 * dec(t, 1.6) * np.clip(t * 60, 0, 1) + noise(len(t)) * dec(t, 18) * .5, 1.4, .5)
    if n == "DRONE_HIT": t = tm(2.6); return room(np.sin(2 * np.pi * np.cumsum(58 - 20 * t / 2.6) / SR) * dec(t, 1.3) * 1.2 + harm(46.2, t, [1, .6, .5, .3, .3, .2, .2]) * .25 * dec(t, 1.0) + lp(noise(len(t)), 900) * dec(t, 7) * .7, 1.2, .4)
    if n == "CHILD":
        x = np.concatenate([np.concatenate([groan(430 + 60 * (i % 2), 520 - 50 * (i % 3), .11, 60 + i, .1, (950, 2500)), np.zeros(int(.055 * SR))]) for i in range(7)]); return room(x * np.linspace(.6, 1, len(x)), 1.7, .7)
    if n == "UI_MOVE": t = tm(.05); return np.sin(2 * np.pi * 520 * t) * dec(t, 80) * .5
    if n == "UI_OK": t = tm(.16); return (np.sin(2 * np.pi * 392 * t) * dec(t, 26) + np.sin(2 * np.pi * 587 * t) * dec(t, 20) * np.clip(t * 30 - .8, 0, 1)) * .5
    if n == "UI_BACK": t = tm(.12); return np.sin(2 * np.pi * np.cumsum(430 - 900 * t) / SR) * dec(t, 28) * .5
    if n == "GOAL": t = tm(1.2); return room(sum(np.sin(2 * np.pi * hz(k) * t) * dec(t, 4) * np.clip((t - i * .12) * 80, 0, 1) for i, k in enumerate(("D4", "A4"))) * .4, .8, .4)
    if n == "SAVE": t = tm(.7); return room(np.sin(2 * np.pi * hz("A5") * t) * dec(t, 9) * .3 + np.sin(2 * np.pi * hz("D6") * t) * dec(t, 7) * np.clip(t * 20 - 2, 0, 1) * .25, .6, .4)
    if n == "AMB_WIND": return loop(5, lambda d: bp(noise(d * SR), 90, 520) * (.25 + .75 * slow(int(d * SR), 1.2, 70)) + bp(noise(d * SR), 500, 1100) * .3 * slow(int(d * SR), 2.1, 71) ** 2)
    if n == "AMB_FOREST": return loop(6, lambda d: bp(noise(d * SR), 250, 1500) * .5 * slow(int(d * SR), 1.0, 72) + hp(noise(d * SR), 2600) * .12 * slow(int(d * SR), 1.6, 73) + sum(np.roll(np.pad(np.sin(2 * np.pi * np.cumsum(np.linspace(2600 + 300 * k, 3300, int(.12 * SR))) / SR) * np.hanning(int(.12 * SR)) * .10, (0, int(d * SR) - int(.12 * SR))), int((1.1 + k * 1.3) * SR)) for k in range(3)))
    if n == "AMB_RAIN": return loop(4, lambda d: hp(noise(d * SR), 1100) * .5 * (.8 + .2 * slow(int(d * SR), 3, 74)) + bp(noise(d * SR), 200, 900) * .35 + hp(noise(d * SR) * (g.random(int(d * SR)) > .9985), 900) * 2.5)
    if n == "AMB_INDOOR": return loop(4, lambda d: lp(noise(d * SR), 170) * 1.3 * (.6 + .4 * slow(int(d * SR), 1, 75)) + harm(50, tm(d), [.10, .06, .03]))
    if n == "AMB_HALL": return loop(5, lambda d: lp(noise(d * SR), 240) * (.6 + .4 * slow(int(d * SR), .8, 76)) + harm(61, tm(d), [.12, .10, .05, .04]) + sum(np.roll(np.pad(metal([1900 + 200 * k, 3100], .4, 16) * .12, (0, int(d * SR) - int(.4 * SR))), int((.8 + 1.5 * k) * SR)) for k in range(3)))
    if n == "AMB_NIGHT": return loop(6, lambda d: bp(noise(d * SR), 110, 420) * .7 * (.3 + .7 * slow(int(d * SR), .9, 77)) + np.sin(2 * np.pi * 4150 * tm(d)) * .030 * (np.sin(2 * np.pi * 13 * tm(d)) > 0) * (slow(int(d * SR), 1.1, 78) > .45))
    if n == "AMB_SHADE": return loop(6, lambda d: (harm(43.7, tm(d), [1, .7, .3, .4]) * .3 + harm(46.2, tm(d), [1, .5, .3]) * .25) * (.7 + .3 * slow(int(d * SR), 1, 79)) + whisper(d, 80, .7)[:int(d * SR)] * .25 + lp(noise(d * SR), 300) * .4)
    if n == "AMB_FIRE": return loop(3, lambda d: lp(noise(d * SR), 420) * .6 * (.6 + .4 * slow(int(d * SR), 8, 81)) + hp(noise(d * SR) * (g.random(int(d * SR)) > .9990), 700) * 3.2)
    raise SystemExit(f"falta el sonido {n}")


# ---- Musica --------------------------------------------------------------------------------------------------------
class Song:
    """Lienzo circular: lo que pasa del final suena al principio, y el bucle no se nota."""
    def __init__(self, bpm, beats):
        self.b = 60 / bpm
        self.n = int(beats * self.b * SR)
        self.x = np.zeros(self.n)

    def put(self, y, at, v=1.0):
        i = int(at * self.b * SR) % self.n
        y = y * v
        while len(y):
            k = min(len(y), self.n - i)
            self.x[i:i + k] += y[:k]
            y, i = y[k:], 0


def piano(k, d=3.0, soft=1.0):
    f, t = hz(k), tm(d)
    x = sum(np.sin(2 * np.pi * f * i * np.sqrt(1 + .0004 * i * i) * t + i) * dec(t, 1.1 + .55 * i + f / 900) / i ** (1.25 + .5 * soft) for i in range(1, 9) if f * i < SR * .45)
    return (x + lp(noise(len(t)), 1800) * dec(t, 60) * .12) * np.clip(t * 300, 0, 1) * env(len(t), .001, .2)


def box(k, d=2.2):
    f, t = hz(k), tm(d)
    return (np.sin(2 * np.pi * f * t) * dec(t, 2.6) + .5 * np.sin(2 * np.pi * f * 2.76 * t) * dec(t, 6) + .2 * np.sin(2 * np.pi * f * 5.4 * t) * dec(t, 12) + bp(noise(len(t)), 2500, 6000) * dec(t, 150) * .25) * .6


def strings(ks, d, a=.9, r=1.2, bright=6.0, vib=.004):
    t = tm(d)
    x = 0
    for j, k in enumerate(ks):
        for s in (-.0035, .0, .0042):
            ph = 2 * np.pi * hz(k) * np.cumsum(1 + s + vib * np.sin(2 * np.pi * (4.7 + .3 * j) * t + j * 2 + s * 900)) / SR
            x = x + sum(np.sin(ph * i + j + s * 1e4) * np.exp(-i / bright) / i for i in range(1, 12) if hz(k) * i < SR * .45)
    return x / (3 * len(ks)) * env(len(t), a, r)


def choir(ks, d, a=1.2, r=1.6):
    t = tm(d)
    s = strings(ks, d, a, r, 14, .006)
    return bp(s, 420, 900) * 1.4 + bp(s, 950, 1500) * .7 + lp(s, 350) * .6


def drone(f, d, seed):
    t = tm(d)
    return (harm(f, t, [1, .55, .35, .25, .12, .1]) * .5 + harm(f * 1.0065, t, [.8, .4, .3, .1]) * .4) * (.55 + .45 * slow(len(t), .5, seed)) * env(len(t), 1.5, 1.5)


def thump(f=52, d=.5): return np.sin(2 * np.pi * np.cumsum(f * (1 + 1.1 * dec(tm(d), 26))) / SR) * dec(tm(d), 8)
def tick(f=3000, d=.05): return bp(noise(d * SR), f, f * 2) * dec(tm(d), 90)
def hit(d=1.6): return room(metal([97, 153, 251, 389, 640], d, 3.2, .75) * .5 + lp(noise(d * SR), 700) * dec(tm(d), 10), 1.0, .4)


THEME = [("D5", 0, 1.5), ("F5", 1.5, .5), ("E5", 2, 1), ("C5", 3, 1), ("D5", 4, 2.5), ("A4", 7, 1), ("Bb4", 8, 1.5), ("D5", 9.5, .5), ("C5", 10, 1), ("A4", 11, 1), ("G4", 12, 3)]     # la cuenta de las farolas


def theme(s, inst, at, up=0, v=1.0, major=False):
    from synth import hz as _  # noqa: F401
    names = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
    for k, b, _d in THEME:
        m = names[k[0]] + (-1 if "b" in k else 0) + 12 * (int(k[-1]) + 1)
        if major and k[0] in "FB":
            m += 1 if "F" in k else 1
        s.put(inst(m + up), at + b, v)


def song(n):
    n = n.replace("MUS_", "")
    if n == "TITLE":
        s = Song(58, 32)
        for i, c in enumerate((("D3", "A3", "D4", "F4"), ("Bb2", "F3", "D4", "F4"), ("G2", "D3", "Bb3", "D4"), ("A2", "E3", "A3", "C#4"))): s.put(strings(c, 9 * s.b, 1.6, 2.4), i * 8, .55), s.put(piano(c[0], 6), i * 8, .30), s.put(piano(c[1], 5), i * 8 + 4, .18)
        theme(s, lambda m: piano(m, 4), 0, 0, .42), theme(s, lambda m: piano(m, 4), 16, -12, .30), theme(s, lambda m: box(m), 16, 12, .10)
        return s.x
    if n == "VALLEY":
        s = Song(66, 32)
        for i, c in enumerate((("D3", "A3", "E4"), ("C3", "G3", "E4"), ("Bb2", "F3", "D4"), ("G2", "D3", "A3"))): s.put(strings(c, 9 * s.b, 2.0, 2.6, 4), i * 8, .42)
        for i, k in enumerate(("A4", "D5", "E5", "D5", "G4", "C5", "E5", "G5", "F4", "Bb4", "D5", "F5", "D4", "G4", "A4", "D5")): s.put(piano(k, 3), i * 2 + (.5 if i % 4 == 3 else 0), .20 + .06 * (i % 3 == 0))
        return s.x
    if n == "TENSION":
        s = Song(60, 32)
        s.put(drone(36.7, 32 * s.b, 1), 0, .7), s.put(drone(55, 17 * s.b, 2), 12, .3)
        for i, (k, b) in enumerate((("Eb5", 3), ("D5", 11), ("Ab4", 18), ("G4", 26))): s.put(strings((k,), 5 * s.b, 1.8, 2.2, 3, .012), b, .30)
        for b in range(0, 32, 4): s.put(thump(44), b, .55), s.put(thump(44), b + .55, .35)
        for b in (6.5, 14.2, 22.7, 29.3): s.put(hit(), b, .16)
        return s.x
    if n == "CHASE":
        s = Song(132, 64)
        for b in range(64): s.put(thump(56 if b % 4 else 48, .3), b, .8 if b % 2 == 0 else .42), s.put(tick(2600 + 500 * (b % 3)), b + .5, .30)
        for b in range(0, 64, 8):
            c = (("D3", "Eb3", "A3"), ("D3", "F3", "Ab3"), ("C3", "Eb3", "Gb3"), ("D3", "Eb3", "Bb3"))[b // 8 % 4]
            for e in range(16): s.put(strings(c, .5 * s.b, .015, .07, 8), b + e * .5, .52 if e % 4 == 0 else .32)
            s.put(strings(("D5", "Eb5"), 7 * s.b, 2.4, .6, 5, .02), b, .16)
        for b in (0, 16, 32, 48): s.put(hit(), b, .5)
        return s.x
    if n == "HOUSE":
        s = Song(52, 32)
        s.put(drone(41.2, 32 * s.b, 3), 0, .40)
        for i, k in enumerate(("E4", "G4", "B4", "A#4", "E4", "G4", "C5", "B4", "D4", "F4", "A4", "G#4", "E4", "F4", "B4", "E5")): s.put(piano(k, 4, 1.4), i * 2 + .18 * (i % 5 == 2), .28)
        for b in range(0, 32, 2): s.put(tick(1500, .06), b, .16), s.put(tick(1150, .06), b + 1, .12)
        for b in (7, 23): s.put(strings(("B5",), 4 * s.b, 1.5, 1.8, 2, .01), b, .10)
        return s.x
    if n == "MEMORY":
        s = Song(62, 32)
        theme(s, box, 0, 12, .42), theme(s, box, 16, 12, .36)
        for i, c in enumerate((("D3", "A3", "F4"), ("G2", "D3", "Bb3"), ("Bb2", "F3", "D4"), ("A2", "E3", "C4"))): s.put(strings(c, 9 * s.b, 2.2, 2.6, 3.5), i * 8, .40)
        for i, k in enumerate(("D4", "A4", "G4", "Bb4", "F4", "Bb4", "E4", "A4")): s.put(box(k), i * 4 + 2, .12)
        return s.x
    if n == "OLD":
        s = Song(50, 32)
        s.put(drone(36.7, 32 * s.b, 4), 0, .42)
        for i, c in enumerate((("D3", "A3", "D4"), ("C3", "G3", "Eb4"), ("Bb2", "F3", "D4"), ("D3", "F3", "A3"))): s.put(choir(c, 9 * s.b), i * 8, .62)
        theme(s, lambda m: sfx("SFX_BELL")[:int(4 * SR)] * .5 if False else metal([hz(m) * .5, hz(m), hz(m) * 1.19, hz(m) * 2.0], 4, 1.1, .7) * .5, 0, -12, .30)
        return s.x
    if n == "FINAL":
        s = Song(96, 64)
        for b in range(0, 64, 2): s.put(thump(46, .55), b, .85), s.put(thump(60, .3), b + 1.5, .40)
        for i, c in enumerate((("D3", "A3", "D4", "F4"), ("Bb2", "F3", "Bb3", "D4"), ("G2", "D3", "G3", "Bb3"), ("A2", "E3", "A3", "C#4")) * 2): s.put(strings(c, 8.6 * s.b, .5, .9, 9), i * 8, .62), s.put(choir(c[1:], 8.6 * s.b, .8, 1), i * 8, .40)
        for b in range(0, 64, 1): s.put(strings((("D4", "F4", "A4", "F4", "Bb3", "D4", "F4", "D4")[b % 8],), .9 * s.b, .02, .1, 7), b, .22)
        theme(s, lambda m: strings((m,), 1.6, .08, .5, 9), 0, 0, .55), theme(s, lambda m: strings((m,), 1.6, .08, .5, 9), 32, 0, .55), theme(s, lambda m: strings((m,), 1.6, .08, .5, 9), 32, 12, .25)
        for b in (0, 32): s.put(hit(2.2), b, .5)
        return s.x
    s = Song(60, 32)                                              # DAWN: el tema, por fin en mayor
    for i, c in enumerate((("D3", "A3", "D4", "F#4"), ("G2", "D3", "B3", "D4"), ("B2", "F#3", "D4", "F#4"), ("A2", "E3", "A3", "C#4"))): s.put(strings(c, 9 * s.b, 1.8, 2.4, 5), i * 8, .58), s.put(piano(c[0], 6), i * 8, .28), s.put(piano(c[2], 5), i * 8 + 3, .18), s.put(piano(c[3], 5), i * 8 + 5, .18)
    theme(s, lambda m: piano(m, 4), 0, 0, .40, True), theme(s, lambda m: strings((m,), 2.4, .3, .9, 5), 16, 0, .30, True), theme(s, box, 16, 12, .12, True)
    return s.x


# ---- Volcado ------------------------------------------------------------------------------------------------------------
LOUD = {"STEP": .40, "AMB_": .30, "UI_": .30, "HUM": .22, "TURBINE": .35, "FLARE_LOOP": .30, "THUNDER": .95, "HEART": .8, "MOTHS": .30, "CLOTH": .2, "WHISPER": .5, "CLOCK": .5}


def main():
    out = pathlib.Path(sys.argv[1])
    so = pathlib.Path(tempfile.mkdtemp()) / "adpcm.so"
    subprocess.run(["cc", "-O2", "-shared", "-fPIC", str(R / "tools/audio/adpcm.c"), "-o", str(so)], check=True)
    enc = ctypes.CDLL(str(so)).encode
    wav = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else None
    if wav:
        wav.mkdir(exist_ok=True)

    def pack(items, rate):
        head, chunks, at = b"", [], 20 + 12 * len(items)
        for name, x, lp_, peak in items:
            x = np.asarray(x, float) - np.mean(x)
            x = x / (np.abs(x).max() + 1e-9)
            pcm = np.clip(x * peak * 32000, -32000, 32000).astype("<i2")
            o = ctypes.create_string_buffer(len(pcm) // 2 + 2)
            k = enc(pcm.ctypes.data_as(ctypes.c_void_p), len(pcm), o, 0, 0)
            head += struct.pack("<IIHH", at, len(pcm), rate if rate else lp_, 256)
            chunks.append(o.raw[:k])
            at += k
            if wav:
                with wave.open(str(wav / f"{name}.wav"), "w") as q:
                    q.setnchannels(1), q.setsampwidth(2), q.setframerate(rate or SR), q.writeframes(pcm.tobytes())
        body = head + b"".join(chunks)
        return struct.pack("<IIIII", 0x3141424C, 1, len(items), 20 + len(body), zlib.crc32(body)) + body

    fx = []
    for n in SFX:
        x = sfx(n)
        k = next((v for p, v in LOUD.items() if p in n), .85)
        looped = n.startswith("AMB_") or n in ("SFX_FLARE_LOOP", "SFX_GENERATOR", "SFX_TURBINE", "SFX_HUM", "SFX_MOTHS", "SFX_HEART")
        if not looped:
            x = np.asarray(x) * env(len(x), .001, min(.03, len(x) / SR * .3))
        fx.append((n, x, 1 if looped else 0, k))
    b = pack(fx, 0)
    (out / "sonido.bin").write_bytes(b)
    print(f"sonido.bin: {len(fx)} efectos, {len(b) / 1024:.0f} KB")
    mu, sec = [], 0
    for n in MUS:
        x = resample_poly(song(n), MUSIC_RATE, SR)
        x = np.tanh(x / (np.sqrt(np.mean(x ** 2)) + 1e-9) * .20 * 1.4) / 1.4
        mu.append((n, x, 0, min(.95, np.abs(x).max() * 1.6)))
        sec += len(x) / MUSIC_RATE
    b = pack(mu, MUSIC_RATE)
    (out / "musica.bin").write_bytes(b)
    print(f"musica.bin: {len(mu)} piezas, {sec / 60:.1f} minutos, {len(b) / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
