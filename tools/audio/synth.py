"""Sintetizador minimo con numpy: osciladores, envolventes, filtros, bateria y reverberacion."""
import numpy as np
from scipy.signal import fftconvolve, lfilter

SR = 22050
_rng = np.random.default_rng(7)


def hz(n):
    """Frecuencia de una nota: 'A4', 'C#3', 'Bb2' o numero MIDI."""
    if isinstance(n, str):
        k = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}[n[0]]
        i = 1
        while n[i] in "#b":
            k += 1 if n[i] == "#" else -1
            i += 1
        n = k + 12 * (int(n[i:]) + 1)
    return 440.0 * 2 ** ((n - 69) / 12)


def tm(d):
    return np.arange(int(d * SR)) / SR


def adsr(n, a=.01, d=.1, s=.7, r=.1):
    a, d, r = (max(1, int(x * SR)) for x in (a, d, r))
    e = np.full(n, s, float)
    k = min(a, n)
    e[:k] = np.linspace(0, 1, a)[:k]
    if n > a:
        k = min(d, n - a)
        e[a:a + k] = np.linspace(1, s, d)[:k]
    k = min(r, n)
    e[-k:] *= np.linspace(1, 0, k)
    return e


def harm(f, t, amps, det=0.0, ph=0.0):
    """Suma de armonicos por debajo de Nyquist (sin aliasing)."""
    o = np.zeros_like(t)
    for i, a in enumerate(amps, 1):
        if a and f * i < SR * .47:
            o += a * np.sin(2 * np.pi * f * i * (1 + det) * t + ph * i)
    return o


SAW = [1 / i for i in range(1, 40)]
SQR = [1 / i if i & 1 else 0 for i in range(1, 40)]


def soft(amps, k):
    """Atenua los armonicos altos, como un filtro paso bajo."""
    return [a * np.exp(-i / k) for i, a in enumerate(amps)]


def lp(x, fc, order=1):
    a = np.exp(-2 * np.pi * fc / SR)
    for _ in range(order):
        x = lfilter([1 - a], [1, -a], x)
    return x


def hp(x, fc):
    return x - lp(x, fc)


def noise(n):
    return _rng.uniform(-1, 1, n)


def loop_noise(d, shape):
    """Ruido periodico (sin costura al repetir). shape(f) = amplitud por frecuencia."""
    n = int(d * SR) & ~1
    f = np.fft.rfftfreq(n, 1 / SR)
    s = shape(np.maximum(f, 1)) * np.exp(2j * np.pi * _rng.random(len(f)))
    s[0] = 0
    x = np.fft.irfft(s, n)
    return x / np.abs(x).max()


def room(x, d=1.6, wet=.25, damp=3500):
    t = tm(d)
    ir = lp(noise(len(t)) * np.exp(-t * 5.5 / d), damp)
    ir /= np.sqrt((ir ** 2).sum())
    return x * (1 - wet * .5) + fftconvolve(x, ir)[:len(x)] * wet


# ---- Instrumentos: (frecuencia, duracion) -> onda -----------------------------------------
def pad(f, d, k=5):
    t = tm(d)
    x = sum(harm(f, t, soft(SAW, k), det, ph) for det, ph in ((-.0035, 0), (.003, 1.3), (0, 2.1)))
    return x / 3 * adsr(len(t), min(.5, d * .3), .3, .8, min(.6, d * .35))


def lead(f, d, k=9):
    t = tm(d)
    v = 1 + .004 * np.sin(2 * np.pi * 5.2 * t) * np.clip(t * 3 - .5, 0, 1)
    x = np.zeros_like(t)
    p = 2 * np.pi * np.cumsum(f * v) / SR
    for i, a in enumerate(soft(SAW, k), 1):
        if f * i < SR * .45:
            x += a * np.sin(p * i)
    return x * .6 * adsr(len(t), .015, .12, .7, .08)


def pluck(f, d, k=8):
    t = tm(d)
    x = np.zeros_like(t)
    for i, a in enumerate(SAW[:24], 1):
        if f * i < SR * .45:
            x += a * np.sin(2 * np.pi * f * i * t) * np.exp(-t * (3 + i * 24 / k))
    return x * .8 * adsr(len(t), .002, .01, 1, .02)


def marimba(f, d):
    t = tm(d)
    return (np.sin(2 * np.pi * f * t) * np.exp(-t * 7) + .35 * np.sin(2 * np.pi * f * 3.93 * t) * np.exp(-t * 18) + .1 * np.sin(2 * np.pi * f * 9.2 * t) * np.exp(-t * 40)) * adsr(len(t), .001, .01, 1, .02)


def epiano(f, d):
    t = tm(d)
    m = np.sin(2 * np.pi * f * t) * 1.3 * np.exp(-t * 3)
    return (np.sin(2 * np.pi * f * t + m) * .8 + .15 * np.sin(2 * np.pi * f * 7 * t) * np.exp(-t * 14)) * np.exp(-t * 1.6) * adsr(len(t), .003, .01, 1, .06)


def bass(f, d, k=4):
    t = tm(d)
    return (harm(f, t, soft(SAW, k)) * .7 + np.sin(2 * np.pi * f * t) * .5) * adsr(len(t), .005, .12, .72, .04)


def sub(f, d):
    t = tm(d)
    return np.tanh(1.6 * np.sin(2 * np.pi * f * t)) * .8 * adsr(len(t), .006, .1, .85, .05)


def bell(f, d):
    t = tm(d)
    return sum(a * np.sin(2 * np.pi * f * r * t) * np.exp(-t * q) for r, a, q in ((1, .6, 2.2), (2.76, .3, 3.5), (5.4, .15, 6), (8.9, .06, 9)))


# ---- Bateria ------------------------------------------------------------------------------
def kick(p=1.0):
    t = tm(.32)
    f = 48 * p + 120 * np.exp(-t * 34)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t * 9) + .3 * hp(noise(len(t)), 2000) * np.exp(-t * 200)


def snare(br=1.0):
    t = tm(.24)
    return .55 * np.sin(2 * np.pi * (185 + 60 * np.exp(-t * 40)) * t) * np.exp(-t * 22) + .75 * hp(noise(len(t)), 1300 * br) * np.exp(-t * 17)


def clap():
    t = tm(.22)
    e = sum(np.where(t > o, np.exp(-(t - o) * 90), 0) for o in (0, .012, .024)) + .8 * np.where(t > .03, np.exp(-(t - .03) * 20), 0)
    return lp(hp(noise(len(t)), 900), 4500) * e


def hat(o=False):
    t = tm(.22 if o else .05)
    return hp(noise(len(t)), 6500) * np.exp(-t * (15 if o else 75)) * .8


def rim():
    t = tm(.07)
    return (np.sin(2 * np.pi * 1700 * t) + .6 * np.sin(2 * np.pi * 820 * t)) * np.exp(-t * 85)


def shaker():
    t = tm(.08)
    return hp(noise(len(t)), 5200) * np.sin(np.pi * np.clip(t / .08, 0, 1)) ** 2 * .6


def conga(f=210):
    t = tm(.24)
    return np.sin(2 * np.pi * (f * t - f * .02 * np.exp(-t * 30))) * np.exp(-t * 17)


class Song:
    """Pista mono: se colocan sonidos en pulsos y se mezcla."""

    def __init__(self, bpm, beats, tail=2.5):
        self.q = 60 / bpm
        self.beats = beats
        self.x = np.zeros(int((beats * self.q + tail) * SR))
        self.buses = {}

    def put(self, beat, w, g=1.0, bus="seco"):
        b = self.buses.setdefault(bus, np.zeros_like(self.x))
        i = int(beat * self.q * SR)
        n = min(len(w), len(b) - i)
        if n > 0:
            b[i:i + n] += w[:n] * g

    def duck(self, bus, beats, amt=.55, rel=.22):
        """El bombo aparta a los acordes: respiracion tipica de la musica electronica."""
        e = np.ones_like(self.x)
        t = tm(rel)
        s = 1 - amt * (1 - t / rel) ** 2
        for b in beats:
            i = int(b * self.q * SR)
            n = min(len(s), len(e) - i)
            if n > 0:
                e[i:i + n] = np.minimum(e[i:i + n], s[:n])
        self.buses[bus] *= e

    def mix(self, wet=None, peak=.86):
        o = np.zeros_like(self.x)
        for k, b in self.buses.items():
            o += room(b, *(wet or {}).get(k, (1.2, 0)))
        o = np.tanh(o / np.percentile(np.abs(o), 99.7) * .9)
        return hp(o / np.abs(o).max() * peak, 28)
