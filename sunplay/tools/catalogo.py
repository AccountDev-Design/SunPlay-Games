#!/usr/bin/env python3
"""Crea el catalogo de SunPlay Store a partir de paquetes .spg.

    python sunplay/tools/catalogo.py CARPETA

En CARPETA van los .spg (juegos y, si se quiere, la actualizacion del sistema). Escribe catalogo.json
junto a ellos: sube la carpeta entera a un servidor HTTPS que admita descargas parciales (Range) y
pon en la consola la direccion de catalogo.json (Configuracion, Red, Servidor de la tienda)."""
import hashlib
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import spg  # noqa: E402


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    d, out = pathlib.Path(sys.argv[1]), {"format": 1, "games": []}
    for p in sorted(d.glob("*.spg")):
        m, files, state = spg.read(p)  # comprueba todas las sumas: nunca se publica un paquete danado
        e = {k: m[k] for k in ("id", "name", "version", "developer", "description", "min_os", "arch") if k in m}
        e.update(url=p.name, size=p.stat().st_size, unpacked=sum(map(len, files.values())), sha256=hashlib.sha256(p.read_bytes()).hexdigest())
        if m["id"] == "sunplay-c6":
            continue  # el firmware del modulo Wi-Fi se instala a mano, desde una unidad
        if m.get("type") == "system":
            out["system"] = e
        else:
            out["games"].append(e)
        print(f"{p.name}: {m['name']} {m['version']}, {state}")
    (d / "catalogo.json").write_text(json.dumps(out, ensure_ascii=False, indent=1), "utf-8")
    print(f"{d / 'catalogo.json'}: {len(out['games'])} juegos{', y sistema ' + out['system']['version'] if 'system' in out else ''}")


main()
