#!/usr/bin/env python3
"""Graba las voces de la historia, en espanol latino, y sus posturas de boca: voces.bin. Las de la calle van aparte: voces2.py.

    voces.py GUION.tsv SALIDA.bin CARPETA_DE_MODELOS [CARPETA_CACHE]

GUION.tsv lo escribe sim/volcar_guion ("voz<TAB>texto"). Los modelos son de Piper (voces.sh los descarga) y se ejecutan aqui, en el
PC: en la consola solo se reproduce el resultado. Ninguna voz imita a un actor. Cada perfil cambia tono y ritmo de una voz base.

Formato: "VOZ1", numero, muestras por segundo, mayor; tabla ordenada por clave (crc del texto y la voz); cada pieza es una fila de
posturas (una cada 40 ms) y el sonido en ADPCM de 4 bits."""
import ctypes
import hashlib
import os
import re
import struct
import subprocess
import sys
import tempfile
import zlib
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from scipy.signal import resample_poly

RATE = 16000
HERE = os.path.dirname(os.path.abspath(__file__))
MODEL = {"mx": "vits-piper-es_MX-claude-high/es_MX-claude-high", "ald": "vits-piper-es_MX-ald-medium/es_MX-ald-medium", "ar": "vits-piper-es_AR-daniela-high/es_AR-daniela-high"}
# voz: base, tono (1 = tal cual), ritmo. 0-5 vecinos; 6 Jason, 7 Lucia, 8 Teo, 9 Nadia, 10 Aurelio, 11 Marisol, 12 Chispa, 13 Salgado
VOICE = {0: ("ald", .96, 1.02), 1: ("ald", .87, .98), 2: ("ald", 1.07, 1.05), 3: ("mx", 1.0, 1.03), 4: ("ar", 1.0, 1.0), 5: ("mx", .92, .98),
         6: ("ald", .92, 1.0), 7: ("mx", 1.04, 1.04), 8: ("ald", .80, .93), 9: ("ar", 1.05, 1.05), 10: ("ald", .84, .90), 11: ("mx", .87, .92), 12: ("ald", 1.14, 1.12), 13: ("ar", .90, .97)}
CRIME = {"heist.cpp": ()}                                       # lo que dicen vecinos, conductores y policias esta en herramientas/guion
HERO = ("Está bien. Me rindo", "¡La caja! ¡Rápido!", "Abra la caja", "Llene la bolsa", "Tranquilo todo el mundo")   # las dicen los protagonistas

C_ADPCM = r"""
static const int S[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int I[8]={-1,-1,-1,-1,2,4,6,8};
void encode(const short*x,int n,unsigned char*o){int v=x[0],k=20;o[0]=v&255;o[1]=v>>8&255;o[2]=k;o[3]=0;
 for(int i=0;i<n;i++){int d=x[i]-v,s=S[k],c=0;if(d<0)c=8,d=-d;if(d>=s)c|=4,d-=s;if(d>=s>>1)c|=2,d-=s>>1;if(d>=s>>2)c|=1;
  int q=s>>3;if(c&1)q+=s>>2;if(c&2)q+=s>>1;if(c&4)q+=s;v+=c&8?-q:q;v=v<-32768?-32768:v>32767?32767:v;k+=I[c&7];k=k<0?0:k>88?88:k;
  if(i&1)o[4+(i>>1)]|=c<<4;else o[4+(i>>1)]=c;}}
"""


def shapes(text):
    """Posturas de la boca a partir de la escritura: en espanol casi cada letra es un sonido."""
    t = text.lower().replace("qu", "k").replace("gue", "ge").replace("gui", "gi").replace("ch", "s").replace("ll", "y").replace("h", "")
    M = {"a": (1, 1.5), "á": (1, 1.8), "e": (2, 1.4), "é": (2, 1.7), "i": (2, 1.1), "í": (2, 1.6), "y": (2, .8), "o": (3, 1.5), "ó": (3, 1.8), "u": (3, 1.2), "ú": (3, 1.6), "ü": (3, 1), "w": (3, .8),
         "m": (4, .9), "b": (4, .7), "p": (4, .8), "v": (4, .7), "f": (7, 1)}
    parts, cur = [], []
    for c in t:
        if c in ".,;:!?…—": parts.append(cur); cur = []
        elif c in M: cur.append(M[c])
        elif c.isalpha(): cur.append((0 if c in "sztdnlr" else 2, .6))
        elif c.isdigit(): cur += [(2, 1), (3, 1), (1, 1)]
    parts.append(cur)
    return [p for p in parts if p]


def mouth(text, x):
    w = int(RATE * .04)
    n = max(1, (len(x) + w - 1) // w)
    e = np.array([np.sqrt(np.mean(x[i * w:(i + 1) * w] ** 2) + 1e-12) for i in range(n)])
    on = e > max(.018, .10 * np.percentile(e, 95))
    runs, i = [], 0                                              # tramos hablados; los huecos de menos de 3 cuadros no separan
    while i < n:
        if not on[i]: i += 1; continue
        j = i
        while j < n and (on[j] or on[j:j + 4].any()): j += 1
        runs.append((i, j))
        i = j
    seg = shapes(text)
    out = np.zeros(n, np.uint8)
    if not runs or not seg: return out
    if len(runs) != len(seg): runs, seg = [(runs[0][0], runs[-1][1])], [[q for s in seg for q in s]]
    for (a, b), s in zip(runs, seg):
        c = np.cumsum([0] + [d for _, d in s])
        for k in range(a, b):
            m = s[min(len(s) - 1, int(np.searchsorted(c, (k - a + .5) / (b - a) * c[-1]) - 1))][0]
            out[k] = m if on[k] else 0
    return out


_tts, _lib = {}, None


def work(job):
    global _lib
    voice, text, models, so = job
    import sherpa_onnx
    base, pitch, pace = VOICE[voice]
    if base not in _tts:
        m = os.path.join(models, MODEL[base])
        r = os.path.dirname(m)
        _tts[base] = sherpa_onnx.OfflineTts(sherpa_onnx.OfflineTtsConfig(model=sherpa_onnx.OfflineTtsModelConfig(vits=sherpa_onnx.OfflineTtsVitsModelConfig(
            model=m + ".onnx", lexicon="", data_dir=r + "/espeak-ng-data", tokens=r + "/tokens.txt", noise_scale=.55, noise_scale_w=.7), num_threads=1)))
    if _lib is None: _lib = ctypes.CDLL(so)
    a = _tts[base].generate(text, sid=0, speed=pace / pitch)
    x = np.asarray(a.samples, np.float64)
    up, down = RATE * 1000, int(a.sample_rate * pitch * 1000)     # reproducir mas deprisa sube el tono; el ritmo ya va compensado
    g = np.gcd(up, down)
    x = resample_poly(x, up // g, down // g) if max(up, down) // g < 4000 else np.interp(np.arange(0, len(x), down / up), np.arange(len(x)), x)
    lvl = np.abs(x) > .012
    if lvl.any():
        i, j = np.argmax(lvl), len(x) - np.argmax(lvl[::-1])
        x = x[max(0, i - 320):min(len(x), j + 960)]
    rms = np.sqrt(np.mean(x[np.abs(x) > .02] ** 2)) if (np.abs(x) > .02).any() else 1
    x = np.tanh(x * (.17 / rms) * 1.05)
    f = min(160, len(x) // 4)
    x[:f] *= np.linspace(0, 1, f)
    x[-f:] *= np.linspace(1, 0, f)
    vis = mouth(text, x)
    pcm = (np.clip(x, -1, 1) * 30000).astype(np.int16)
    if len(pcm) % 2: pcm = np.append(pcm, 0).astype(np.int16)
    out = np.zeros(4 + len(pcm) // 2, np.uint8)
    _lib.encode(pcm.ctypes.data_as(ctypes.c_void_p), len(pcm), out.ctypes.data_as(ctypes.c_void_p))
    return voice, text, len(vis), int(len(pcm) * 1000 / RATE), vis.tobytes() + out.tobytes()


def crime_lines():
    """Frases de los choques con la policia y los conductores: estan en el propio codigo."""
    out = []
    for f, voices in CRIME.items():
        s = open(os.path.join(HERE, "../game/crime", f), encoding="utf8").read()
        s = re.sub(r'tell\((?:[^()]|\([^()]*\))*\)', "", s)
        s = re.sub(r'#include.*', "", s)
        for t in re.findall(r'"((?:[^"\\]|\\.)*)"', s):
            if " " not in t.strip() and "¡" not in t and "¿" not in t or "%" in t or t[-1:] not in ".!?": continue
            out += [(6, t), (7, t)] if t.startswith(HERO) else [(v, t) for v in voices]
    return out


def main():
    lines = [l.rstrip("\n").split("\t", 1) for l in open(sys.argv[1], encoding="utf8")]
    todo = sorted(set([(int(v), t) for v, t in lines if int(v) >= 0] + crime_lines()))
    cache = sys.argv[4] if len(sys.argv) > 4 else tempfile.mkdtemp()
    os.makedirs(cache, exist_ok=True)
    so = os.path.join(cache, "adpcm.so")
    c = os.path.join(cache, "adpcm.c")
    open(c, "w").write(C_ADPCM)
    subprocess.check_call(["gcc", "-O2", "-shared", "-fPIC", c, "-o", so])
    version = hashlib.sha1(open(__file__, "rb").read()).hexdigest()[:8]
    name = lambda v, t: os.path.join(cache, hashlib.sha1(f"{version}|{VOICE[v]}|{t}".encode()).hexdigest() + ".voz")
    jobs = [(v, t, sys.argv[3], so) for v, t in todo if not os.path.exists(name(v, t))]
    jobs.sort(key=lambda j: VOICE[j[0]][0])                       # cada proceso carga el menor numero de modelos
    if jobs:
        with ProcessPoolExecutor(os.cpu_count()) as ex:
            for v, t, nv, ms, b in ex.map(work, jobs, chunksize=max(1, len(jobs) // (os.cpu_count() * 4))):
                open(name(v, t), "wb").write(struct.pack("<HH", ms, nv) + b)
    items = []
    for v, t in todo:
        b = open(name(v, t), "rb").read()
        ms, nv = struct.unpack_from("<HH", b)
        items.append(((zlib.crc32(t.encode()) ^ (v + 1) * 2654435761) & 0xFFFFFFFF, ms, nv, b[4:]))
    items.sort()
    assert len({i[0] for i in items}) == len(items), "dos frases con la misma clave"
    ofs, table, data = 16 + 16 * len(items), b"", bytearray()
    most = 0
    for key, ms, nv, b in items:
        while (ofs + len(data)) % 16: data.append(0)
        table += struct.pack("<IIIHH", key, ofs + len(data), len(b), ms, nv)
        data += b
        most = max(most, len(b))
    open(sys.argv[2], "wb").write(struct.pack("<4I", 0x315A4F56, len(items), RATE, most) + table + data)
    print(f"voces.bin: {len(items)} frases ({len(jobs)} nuevas), {sum(i[1] for i in items) / 60000:.1f} min, {(ofs + len(data)) / 1048576:.1f} MB, la mayor {most // 1024} KB")


if __name__ == "__main__":
    main()
