#!/usr/bin/env python3
"""Compila los guiones (guion/*.guion) a campana.bin y saca la lista de frases para las voces.

    guion.py CARPETA_DATOS            lee CARPETA_DATOS/nombres.txt (lo deja el generador del mundo)
Escribe campana.bin, frases.txt y banderas.txt. Cualquier nombre mal escrito es un error con su linea.

Las ordenes estan en src/ops.h; los gestos, horas, entidades, objetos y sonidos se leen del propio juego."""
import pathlib
import re
import shlex
import struct
import sys
import zlib

A = pathlib.Path(__file__).resolve().parent.parent
S = A / "src"
NONE = 0xFFFFFFFF


def nhash(s):
    h = 2166136261
    for b in s.encode():
        h = (h ^ b) * 16777619 & NONE
    return h or 1


def names(path, start, end="}"):
    t = (S / path).read_text("utf-8")
    i = t.index(start) + len(start)
    return re.findall(r'"([^"]*)"', t[i:t.index(end, i)])


def enum(path, start):
    t = (S / path).read_text("utf-8")
    i = t.index(start)
    i = t.index("{", i) + 1
    return [x.split("=")[0].strip() for x in re.sub(r"//[^\n]*", "", t[i:t.index("}", i)]).split(",") if x.strip()]


OPS = {m[0].lower(): (i, m[1]) for i, m in enumerate(re.findall(r'^X\((\w+), "([^"]*)"\)', (S / "ops.h").read_text("utf-8"), re.M))}
GEST = {n: i for i, n in enumerate(names("anim.cpp", "kGestName[kGests] = {"))}
MOOD = {n: i for i, n in enumerate(names("scene.cpp", "kMoodName[(int)Mood::Count] = {"))}
WHO = {n: i for i, n in enumerate(re.findall(r'\{"([A-Z]+)", "', (S / "cast.cpp").read_text("utf-8")))}
FOE = {n[2:].lower(): i for i, n in enumerate(enum("cast.h", "enum Foe")) if n != "F_COUNT"}
STATE = {"oculto": 0, "surge": 1, "ronda": 2, "acecha": 3, "persigue": 4, "quieto": 11}
SFX = {n.replace("SFX_", "").lower(): i for i, n in enumerate(enum("sfx.h", "enum Sfx"))}
MUS = {n.replace("MUS_", "").lower(): i for i, n in enumerate(enum("sfx.h", "enum Music"))}
MUS["nada"] = 0
GROUP = {n.replace("LG_", "").lower(): i for i, n in enumerate(enum("mapdata.h", "enum LampGroup"))}
PROP = {m[1]: i for i, m in enumerate(re.findall(r'X\((\w+), "(\w+)"', (S / "props.h").read_text("utf-8")))}
PROP["nada"] = len(PROP)
WORD = {"si": 1, "no": 0, "abierta": 1, "cerrada": 0, "llave": 2, "on": 1, "off": 0}
fbits = lambda f: struct.unpack("<I", struct.pack("<f", float(f)))[0]


class Error(Exception):
    pass


class Pool:
    def __init__(self):
        self.d, self.at = bytearray(), {}

    def add(self, s):
        if s not in self.at:
            self.at[s] = len(self.d)
            self.d += s.replace("«", '"').replace("»", '"').replace("…", "...").encode("utf-8") + b"\0"
        return self.at[s]


class Global:
    """Lo que comparten los seis episodios: banderas, variables y frases."""
    def __init__(self, places, doors, lamps):
        self.places, self.doors, self.lamps = places, doors, lamps
        self.flags, self.vars, self.lines, self.docs, self.nauto = {}, {}, {}, {}, 0
        self.set_, self.read_ = set(), set()

    def flag(self, n):
        if n not in self.flags:
            self.flags[n] = len(self.flags)
            if len(self.flags) > 256:
                raise Error("mas de 256 banderas")
        return self.flags[n]

    def var(self, n):
        if n not in self.vars:
            self.vars[n] = len(self.vars)
            if len(self.vars) > 16:
                raise Error("mas de 16 variables")
        return self.vars[n]

    def line(self, who, text):
        fx = ""
        m = re.match(r"\((\w+)\)\s*", text)
        if m:
            fx, text = m[1], text[m.end():]
        k = (who, text, fx)
        if k not in self.lines:
            self.lines[k] = len(self.lines)
        return self.lines[k], text


class Episode:
    def __init__(self, g, path):
        self.g, self.path = g, path
        self.code, self.scenes, self.routines, self.stops, self.points, self.pool = [], {}, [], [], [], Pool()
        self.jumps, self.stats = [], {"di": 0, "cine": 0, "ente": 0, "objetivo": 0}
        self.parse()

    def split(self, t):
        x = shlex.shlex(t, posix=True, punctuation_chars=False)
        x.whitespace_split, x.commenters, x.quotes, x.escape = True, "", '"', ""
        return list(x)

    def tok_place(self, w, target=False):
        h = -99.0
        if ":" in w:
            w, a = w.split(":")
            h = float(a)
        if target and w in WHO:
            return [nhash(w), fbits(h)]
        if target and re.fullmatch(r"ente\d+", w):
            return [int(w[4:]), fbits(h)]
        if w not in self.g.places:
            raise Error(f"no existe el sitio «{w}»")
        return [nhash(w), fbits(h)]

    def look(self, table, w, what):
        if w not in table:
            raise Error(f"{what} desconocido: «{w}»")
        return table[w]

    def args(self, sig, toks, op):
        out, i, k = [], 0, 0
        toks = list(toks)
        while i < len(sig):
            c = sig[i]
            i += 1
            default = None
            if i < len(sig) and sig[i] == "?":
                m = re.match(r"\?(-?\d+(?:\.\d+)?|-|nada|acecha|sentado|)", sig[i:])
                default, i = m[1], i + len(m[0])
            if k < len(toks):
                w = toks[k]
                k += 1
            elif default is None:
                raise Error(f"{op}: faltan datos")
            else:
                w = default
            if w in ("-", "") and default is not None and k >= len(toks) and (w == default):
                out += {"p": [0, fbits(-99)], "t": [0, fbits(-99)], "j": [0], "s": [NONE], "g": [NONE], "b": [NONE]}.get(c, [0])
                continue
            if c == "f":
                out.append(fbits(w))
            elif c == "i":
                out.append((WORD[w] if w in WORD else int(w)) & NONE)
            elif c == "s":
                out.append(self.pool.add(w))
            elif c in "pt":
                out += self.tok_place(w, c == "t")
            elif c == "w":
                out.append(self.look(WHO, w, "personaje"))
            elif c == "g":
                out.append(self.look(GEST, w, "gesto"))
            elif c == "m":
                out.append(self.look(MOOD, w, "ambiente"))
            elif c == "d":
                if w not in self.g.doors:
                    raise Error(f"no existe la puerta «{w}»")
                out.append(nhash(w))
            elif c == "l":
                if w not in self.g.lamps:
                    raise Error(f"no existe la luz «{w}»")
                out.append(nhash(w))
            elif c == "r":
                out.append(self.look(GROUP, w, "grupo de luces"))
            elif c == "k":
                out.append(self.look(FOE, w, "entidad"))
            elif c == "e":
                out.append(self.look(STATE, w, "estado"))
            elif c == "o":
                out.append(self.look(PROP, w, "objeto"))
            elif c == "a":
                out.append(self.look(SFX, w, "sonido"))
            elif c == "u":
                out.append(self.look(MUS, w, "musica"))
            elif c == "j" and w == "-":
                out.append(0)
            elif c == "j":
                self.jumps.append((w, self.at))
                out.append(nhash(w))
            elif c == "b":
                out.append(self.g.flag(w))
                (self.g.set_ if op in ("pon", "cuadro", "objeto") else self.g.read_).add(w)
            elif c == "v":
                out.append(self.g.var(w))
            elif c == "n":
                out.append(nhash(w))
            elif c == "R":
                self.want_routine = getattr(self, "want_routine", []) + [(w, self.at)]
                out.append(nhash(w))
            elif c == "D":
                if w not in self.g.docs:
                    raise Error(f"no existe el documento «{w}»")
                out.append(self.g.docs[w])
        if k < len(toks):
            raise Error(f"{op}: sobra «{toks[k]}»")
        return out

    def emit(self, op, a):
        self.code.append(OPS[op][0] | len(a) << 8)
        self.code += a
        return len(self.code)

    def cond(self, t):
        """Condicion de «si»: devuelve la orden, sus datos y si va negada."""
        neg = t[0] == "no"
        if neg:
            t = t[1:]
        if t[0] == "bandera":
            self.g.read_.add(t[1])
            return "si_bandera", [self.g.flag(t[1])], neg
        if t[0] == "var":
            if t[2] != ">=":
                raise Error("las variables se comparan con >=")
            return "si_var", [self.g.var(t[1]), int(t[3])], neg
        if t[0] == "cerca":
            return "si_cerca", [self.look(WHO, t[1], "personaje")] + self.tok_place(t[2]) + [fbits(t[3])], neg
        if t[0] == "nombres":
            return "si_nombres", [int(t[2])], neg
        if t[0] == "cargando":
            return "si_carga", [], neg
        raise Error(f"condicion desconocida: {' '.join(t)}")

    def parse(self):
        scene, stack = None, []
        for self.at, raw in enumerate(self.path.read_text("utf-8").splitlines(), 1):
            line = raw.split("#")[0].strip() if '"' not in raw else re.sub(r'#(?=[^"]*$)', "\0", raw).split("\0")[0].strip()
            if not line:
                continue
            try:
                t = self.split(line)
                op = t[0]
                if op == "escena":
                    if scene:
                        raise Error(f"falta «fin» en la escena {scene}")
                    scene = t[1]
                    if scene in self.scenes:
                        raise Error(f"escena repetida: {scene}")
                    self.scenes[scene] = len(self.code)
                elif op == "ronda":
                    items = " ".join(t[2:]).split(",")
                    first = len(self.stops)
                    for it in items:
                        p, g, s = it.split()
                        self.stops.append((self.tok_place(p)[0], self.look(GEST, g, "gesto"), float(s)))
                    if len(items) > 8:
                        raise Error("una ronda tiene como mucho 8 paradas")
                    self.routines.append((nhash(t[1]), first, len(items), t[1]))
                elif not scene:
                    raise Error(f"«{op}» fuera de una escena")
                elif op in ("si", "alcargar"):
                    o, a, neg = self.cond(t[1:]) if op == "si" else ("si_carga", [], False)
                    self.emit(o, a + [1 if neg else 0, 0])     # salta si la condicion NO se cumple
                    stack.append(len(self.code) - 1)
                elif op == "sino":
                    self.emit("salta", [0])
                    self.code[stack.pop()] = len(self.code)
                    stack.append(len(self.code) - 1)
                elif op == "fin":
                    if stack:
                        self.code[stack.pop()] = len(self.code)
                    else:
                        self.emit("regresa" if scene.startswith("_") else "fin", [])
                        scene = None
                elif op == "punto":
                    if scene != f"punto{t[1]}":
                        raise Error("«punto N» va en la escena puntoN")
                    a = self.args("is", t[1:], op)
                    self.points.append((int(t[1]), self.scenes[scene], a[1], t[2]))
                    self.emit("punto", a)
                elif op in ("di", "piensa"):
                    who = WHO[t[1]] if op == "di" and t[1] in WHO else 0 if op == "piensa" else self.look(WHO, t[1], "personaje")
                    text = t[2] if op == "di" else t[1]
                    if op == "piensa" and not text.startswith("("):
                        text = "(mente) " + text
                    n, text = self.g.line(who, text)
                    a = ([who] if op == "di" else []) + [n, self.pool.add(text)]
                    if op == "di":
                        a.append(self.look(GEST, t[3], "gesto") if len(t) > 3 else NONE)
                    self.emit(op, a)
                    self.stats["di"] += 1
                elif op == "objeto":                                  # bandera propia: no reaparece al cargar
                    self.g.nauto += 1
                    a = self.args("opi?1", t[1:], op)
                    n = f"_obj{self.g.nauto}"
                    self.g.set_.add(n)
                    self.emit(op, a + [self.g.flag(n)])
                elif op == "llama":
                    self.emit(op, self.args("j", t[1:], op))
                elif op in OPS and op not in ("salta", "si_bandera", "si_var", "si_cerca", "si_carga", "si_nombres"):
                    self.emit(op, self.args(OPS[op][1], t[1:], op))
                    if op in self.stats:
                        self.stats[op] += 1
                else:
                    raise Error(f"orden desconocida: «{op}»")
            except (Error, ValueError, IndexError, KeyError) as e:
                sys.exit(f"{self.path.name}:{self.at}: {e}\n    {raw.strip()}")
        if scene:
            sys.exit(f"{self.path.name}: falta «fin» en {scene}")
        rn = {r[3] for r in self.routines}
        for w, at in self.jumps:
            if w not in self.scenes:
                sys.exit(f"{self.path.name}:{at}: no existe la escena «{w}»")
        for w, at in getattr(self, "want_routine", []):
            if w not in rn:
                sys.exit(f"{self.path.name}:{at}: no existe la ronda «{w}»")
        if "inicio" not in self.scenes or not self.points:
            sys.exit(f"{self.path.name}: hacen falta la escena «inicio» y al menos un punto")
        used = {w for w, _ in self.jumps} | {"inicio"} | {s for s in self.scenes if s.startswith("punto")}
        for s in self.scenes:
            if s not in used:
                print(f"aviso: {self.path.name}: nadie usa la escena «{s}»")

    def blob(self):
        parts = [struct.pack(f"<{len(self.code)}I", *self.code), b"".join(struct.pack("<II", nhash(n), pc) for n, pc in self.scenes.items()), b"".join(struct.pack("<III", *r[:3]) for r in self.routines),
                 b"".join(struct.pack("<IIf", *s) for s in self.stops), b"".join(struct.pack("<III", *p[:3]) for p in self.points), bytes(self.pool.d)]
        ofs, at = [], 13 * 4
        for p in parts:
            ofs.append(at)
            at += len(p) + 3 & ~3
        head = struct.pack("<13I", 0x44495045, len(self.code), len(self.scenes), len(self.routines), len(self.stops), len(self.points), *ofs, len(self.pool.d))
        return head + b"".join(p + b"\0" * (-len(p) % 4) for p in parts)


def book(path, g):
    pool, docs, nm, eps, cur = Pool(), [], [], [], None
    for at, raw in enumerate(path.read_text("utf-8").splitlines(), 1):
        line = raw.strip()
        if cur:
            if line == "fin":
                docs.append((pool.add(cur[1]), pool.add("\n".join(cur[3]).strip()), cur[2]))
                cur = None
            else:
                cur[3].append(line)
            continue
        if not line or line.startswith("#"):
            continue
        t = shlex.split(line)
        if t[0] == "texto":
            g.docs[t[1]] = len(docs)
            cur = (t[1], t[3], int(t[2]), [])
        elif t[0] == "nombre":
            nm.append(pool.add(t[1]))
        elif t[0] == "episodio":
            eps.append((pool.add(t[1]), pool.add(t[2])))
        else:
            sys.exit(f"{path.name}:{at}: ¿{t[0]}?")
    if len(eps) != 6 or len(docs) > 32 or len(nm) > 24:
        sys.exit(f"{path.name}: {len(eps)} episodios, {len(docs)} documentos, {len(nm)} nombres")
    parts = [b"".join(struct.pack("<III", *d) for d in docs), struct.pack(f"<{len(nm)}I", *nm), b"".join(struct.pack("<II", *e) for e in eps), bytes(pool.d)]
    ofs, at = [], 32
    for p in parts:
        ofs.append(at)
        at += len(p) + 3 & ~3
    return struct.pack("<8I", 0x4B4F4F42, len(docs), len(nm), len(eps), *ofs) + b"".join(p + b"\0" * (-len(p) % 4) for p in parts), len(docs), len(nm)


def main():
    out = pathlib.Path(sys.argv[1])
    kinds = {"sitio": set(), "puerta": set(), "luz": set(), "edificio": set()}
    for ln in (out / "nombres.txt").read_text().splitlines():
        p = ln.split()
        kinds[p[0]].add(p[1])
    g = Global(kinds["sitio"], kinds["puerta"], kinds["luz"])
    bk, nd, nn = book(A / "guion/comun.guion", g)
    eps = [Episode(g, A / f"guion/episodio{i}.guion") for i in range(1, 7) if (A / f"guion/episodio{i}.guion").exists()]
    never = {f for f in g.read_ - g.set_ if not f.startswith("_")}
    if never:
        sys.exit(f"banderas que se leen y nadie pone: {', '.join(sorted(never))}")
    blobs = [e.blob() for e in eps]
    while len(blobs) < 6:
        blobs.append(blobs[-1])
    blobs.append(bk)
    head, body, at = b"", b"", 16 + 16 * 7
    for b in blobs:
        c = zlib.compressobj(9, zlib.DEFLATED, -15)
        z = c.compress(b) + c.flush()
        head += struct.pack("<IIII", at + len(body), len(z), len(b), zlib.crc32(b))
        body += z + b"\0" * (-len(z) % 4)
    (out / "campana.bin").write_bytes(struct.pack("<IIII", 0x3143424C, 1, len(eps), 0) + head + body)
    inv = {i: n for n, i in WHO.items()}
    (out / "frases.txt").write_text("".join(f"{i}\t{inv[w]}\t{fx}\t{t}\n" for (w, t, fx), i in g.lines.items()), "utf-8")
    (out / "banderas.txt").write_text("".join(f"{i} {n}\n" for n, i in g.flags.items()), "utf-8")
    for e in eps:
        print(f"{e.path.stem}: {len(e.scenes)} escenas, {e.stats['di']} frases, {e.stats['cine']} cinemáticas, {e.stats['objetivo']} objetivos, {len(e.points)} puntos de control, {len(e.code) * 4} bytes")
    words = sum(len(t.split()) for _, t, _ in g.lines)
    print(f"campana.bin: {(out / 'campana.bin').stat().st_size // 1024} KB; {len(g.lines)} frases distintas ({words} palabras), {nd} documentos, {nn} nombres, {len(g.flags)} banderas, {len(g.vars)} variables")


if __name__ == "__main__":
    main()
