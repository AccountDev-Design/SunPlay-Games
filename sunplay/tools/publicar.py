#!/usr/bin/env python3
"""Publica un paquete .spg entero en GitHub Releases, como unico archivo de su version, y comprueba la descarga.

  python sunplay/tools/publicar.py build/gta-lima-city-2.0.0.spg [--commit ID] [--notas notas.md]
  python sunplay/tools/publicar.py comprobar gta-lima-city-2.0.0       vuelve a descargarlo y repasa su SHA-256

Necesita el programa `gh` (https://cli.github.com) con la sesion abierta: `gh auth login`. Sin PC, lo mismo se hace en la web de GitHub:
Actions, Publicar paquete, Run workflow. Releases admite archivos de hasta 2 GB,
asi que no hay que partir nada ni subir el .spg al repositorio. Pasos:

  1. Revisa el paquete por dentro, y su .sha256 de sunplay/bin si lo tiene.
  2. Lo sube a un borrador, que nadie mas ve, y compara tamano y SHA-256 con los que calcula GitHub.
  3. Lo hace publico, lo descarga entero sin contrasena por el enlace directo y compara otra vez. Si no coincide, vuelve a borrador.

Solo si todo sale bien escribe PUBLICADO y termina con 0. Repetirlo no hace dano: sigue donde se quedo. Una version publicada no se
sustituye nunca: si el contenido cambia, sube la version en manifest.json."""
import argparse
import hashlib
import json
import pathlib
import re
import subprocess
import sys
import time
import urllib.parse
import urllib.request

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import spg  # noqa: E402

RAIZ = pathlib.Path(__file__).resolve().parents[2]
TOPE = 2 << 30


def git(*a):
    return subprocess.run(["git", "-C", str(RAIZ), *a], check=True, capture_output=True, text=True).stdout.strip()


def api(ruta, metodo="GET", cuerpo=None, archivo=None):
    orden = ["gh", "api", "-X", metodo, ruta]
    if archivo:
        orden += ["-H", "Content-Type: application/octet-stream", "--input", str(archivo)]
    elif cuerpo is not None:
        orden += ["--input", "-"]
    r = subprocess.run(orden, input=json.dumps(cuerpo).encode() if cuerpo is not None else None, capture_output=True)
    if r.returncode:
        raise ValueError(f"GitHub no acepta {metodo} {ruta}: {(r.stderr or r.stdout).decode(errors='replace').strip()}")
    return json.loads(r.stdout) if r.stdout.strip() else None


def suma(f):
    h, n = hashlib.sha256(), 0
    while d := f.read(1 << 20):
        h.update(d)
        n += len(d)
    return h.hexdigest(), n


def buscar(repo, tag):
    """Mira en la lista porque los borradores no salen al preguntar por la etiqueta."""
    k = 1
    while pagina := api(f"repos/{repo}/releases?per_page=100&page={k}"):
        for r in pagina:
            if r["tag_name"] == tag:
                return r
        k += 1
    return None


def descargar(url, sha, total):
    """Como cualquiera que pulse el enlace: sin sesion. Nada se guarda en el disco."""
    for intento in range(4):
        if intento:
            time.sleep(5 * intento)
        try:
            with urllib.request.urlopen(url, timeout=60) as f:
                h, n = suma(f)
            break
        except OSError as e:
            fallo = e
    else:
        raise ValueError(f"no se puede descargar {url}: {fallo}")
    if (h, n) != (sha, total):
        raise ValueError(f"lo descargado no coincide: {n} bytes, SHA-256 {h}")
    print(f"descarga publica correcta: {n} bytes, SHA-256 {h}")


def publicar(repo, o):
    p = pathlib.Path(o.paquete)
    m, files, firma = spg.read(p)
    nombre = f"{m['id']}-{m['version']}.spg"
    if p.name != nombre:
        raise ValueError(f"el archivo tiene que llamarse {nombre}")
    with open(p, "rb") as f:
        sha, total = suma(f)
    if total >= TOPE:
        raise ValueError("pasa de los 2 GB que admiten GitHub Releases y SunPlay OS")
    guardada = RAIZ / "sunplay" / "bin" / (nombre + ".sha256")
    if guardada.exists() and guardada.read_text().split()[0] != sha:
        raise ValueError(f"no es el paquete original: su SHA-256 no es el de {guardada}")
    print(f"{nombre}: {len(files)} archivos, {firma}, {total} bytes, SHA-256 {sha}")
    tag = nombre[:-4]
    r = buscar(repo, tag)
    if not r:
        commit = git("rev-parse", (o.commit or "HEAD") + "^{commit}")
        notas = pathlib.Path(o.notas).read_text("utf-8") if o.notas else m.get("description", "")
        notas += f"\n\nDescarga `{nombre}`, cópialo entero a una memoria USB en FAT32 e instálalo desde SunPlay OS.\n\n`SHA-256 {sha}` · {total} bytes\n"
        r = api(f"repos/{repo}/releases", "POST", {"tag_name": tag, "target_commitish": commit, "name": f"{m['name']} {m['version']}", "body": notas, "draft": True})
    a = next((x for x in r["assets"] if x["name"] == nombre), None)
    if a and r["draft"] and (a["state"] != "uploaded" or a.get("digest") != f"sha256:{sha}"):
        api(f"repos/{repo}/releases/assets/{a['id']}", "DELETE")  # una subida a medias de este borrador
        a = None
    if not a:
        if not r["draft"]:
            raise ValueError(f"{tag} ya es publica y no tiene {nombre}: revisala en {r['html_url']}")
        print("subiendo al borrador...")
        a = api(r["upload_url"].split("{")[0] + "?name=" + urllib.parse.quote(nombre), "POST", archivo=p)
    if a["size"] != total or a.get("digest") not in (None, f"sha256:{sha}"):  # sin dato, decide la descarga
        raise ValueError(f"en GitHub hay otro contenido: {a['size']} bytes, {a.get('digest')}. Si el juego ha cambiado, sube la version")
    print("GitHub tiene el mismo tamano" + (" y SHA-256" if a.get("digest") else "; no da el SHA-256, se comprueba al descargar"))
    nueva = r["draft"]
    if nueva:
        r = api(f"repos/{repo}/releases/{r['id']}", "PATCH", {"draft": False})
    url = f"https://github.com/{repo}/releases/download/{tag}/{nombre}"
    try:
        descargar(url, sha, total)
    except ValueError:
        if nueva:
            api(f"repos/{repo}/releases/{r['id']}", "PATCH", {"draft": True})
            print("devuelto a borrador")
        raise
    print(f"PUBLICADO: {url}")


def comprobar(repo, tag):
    tag = tag.removesuffix(".spg")
    r = buscar(repo, tag)
    a = next((x for x in r["assets"] if x["name"] == tag + ".spg"), None) if r and not r["draft"] else None
    if not a:
        raise ValueError(f"{tag} no esta publicado")
    guardada = RAIZ / "sunplay" / "bin" / (tag + ".spg.sha256")
    sha = guardada.read_text().split()[0] if guardada.exists() else (a.get("digest") or ":").split(":")[1]
    if not sha:
        raise ValueError("no hay ningun SHA-256 con el que comparar")
    descargar(a["browser_download_url"], sha, a["size"])


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("paquete", help="el .spg, o la palabra comprobar")
    a.add_argument("version", nargs="?", help="con comprobar: por ejemplo gta-lima-city-2.0.0")
    a.add_argument("--commit", help="codigo del que salio el paquete; si no, el actual. Tiene que estar ya en GitHub")
    a.add_argument("--notas", help="texto de la version; si no, la descripcion del manifiesto")
    o = a.parse_args()
    if (o.paquete == "comprobar") != bool(o.version):
        a.error("usa: publicar.py PAQUETE.spg   o   publicar.py comprobar NOMBRE-VERSION")
    try:
        repo = re.search(r"([^/:]+/[^/]+?)(\.git)?/?$", git("remote", "get-url", "origin"))[1]
        comprobar(repo, o.version) if o.version else publicar(repo, o)
    except FileNotFoundError as e:
        sys.exit(f"error: falta {e.filename}")
    except subprocess.CalledProcessError as e:
        sys.exit(f"error: git: {e.stderr.strip()}")
    except (OSError, ValueError, KeyError) as e:
        sys.exit(f"error: {e}")


if __name__ == "__main__":
    main()
