#!/usr/bin/env python3
"""Crea GTA Retro P4 para SunPlay (.spg) en cualquier PC, sin compilar. Solo Python 3.8+.

    python sunplay/tools/preparar_juego.py [SALIDA.spg] [--clave privada.pem] [--modulo juego.spx]

Junta el codigo ya compilado (sunplay/bin/gta-retro-p4.spx) con los recursos del juego (datos/). El
archivo que sale se copia tal cual a una memoria USB, disco o microSD: la consola lo encuentra e instala."""
import argparse
import json
import lzma
import pathlib
import shutil
import sys
import zlib

R = pathlib.Path(__file__).resolve().parent.parent.parent
APP, WORK = R / "sunplay/apps/gta-retro-p4", R / "build/apps/gta-retro-p4"
sys.path[:0] = [str(R / "tools"), str(R / "sunplay/tools")]
import spg  # noqa: E402
from paquete import MAXF, read_manifest  # noqa: E402


def resources(out):
    """Los recursos salen del paquete del juego autonomo, sin cambios y comprobados."""
    src, stamp = R / "datos/GTARETRO.PKG.xz", WORK / "recursos.ok"
    if stamp.exists() and stamp.stat().st_mtime > src.stat().st_mtime:
        return
    out.mkdir(parents=True, exist_ok=True)
    with lzma.open(src) as f:
        head = f.read(16 + MAXF * 48)
        (out / "contenido.man").write_bytes(head)
        for name, size, crc in read_manifest(head):
            c, left = 0, size
            with open(out / name, "wb") as o:
                while left:
                    b = f.read(min(left, 1 << 20))
                    if not b:
                        sys.exit(f"{name}: datos/ esta incompleto")
                    o.write(b)
                    c, left = zlib.crc32(b, c), left - len(b)
            if c != crc:
                sys.exit(f"{name}: suma incorrecta")
    stamp.touch()


a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
a.add_argument("salida", nargs="?", type=pathlib.Path)
a.add_argument("--clave")
a.add_argument("--modulo", type=pathlib.Path, default=R / "sunplay/bin/gta-retro-p4.spx")
o = a.parse_args()
v = json.loads((APP / "manifest.json").read_text("utf-8"))["version"]
out, pack = o.salida or R / f"build/gta-retro-p4-{v}.spg", WORK / "paquete"
pack.mkdir(parents=True, exist_ok=True)
resources(pack / "gp4")
for f in (APP / "manifest.json", APP / "arte/icon.png", APP / "arte/cover.png"):
    shutil.copy(f, pack)
if o.modulo.resolve() != (pack / "juego.spx").resolve():
    shutil.copy(o.modulo, pack / "juego.spx")
spg.create(pack, out, o.clave)
print(f"{out}: {out.stat().st_size / 1e6:.1f} MB")
