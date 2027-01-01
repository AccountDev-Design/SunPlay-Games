#!/usr/bin/env python3
"""Guarda en trozos un paquete de mas de 100 MB, que es lo que GitHub admite por archivo, y lo vuelve a juntar.

Para repartir un juego no hace falta: publicar.py sube el .spg entero a GitHub Releases. Los trozos son el respaldo dentro del repositorio, y
de ellos sale el archivo entero cuando se publica desde la web de GitHub (.github/workflows/publicar.yml).

  python sunplay/tools/partir.py partir build/gta-lima-city-2.0.0.spg      deja en sunplay/bin: gta-lima-city-2.0.0.spg.parte1, .parte2... y .sha256
  python sunplay/tools/partir.py juntar                                    junta todos los que haya en sunplay/bin y deja cada .spg en build/
  python sunplay/tools/partir.py juntar gta-lima-city-2.0.0 [CARPETA]      solo ese, en CARPETA (por ejemplo, la memoria USB: E:\\)

No necesita nada mas que Python 3. Si un trozo falta o esta danado lo dice y no deja un paquete a medias."""
import hashlib
import pathlib
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
BIN = RAIZ / "sunplay" / "bin"
TROZO = 90 << 20


def partir(origen, destino=BIN):
    origen = pathlib.Path(origen)
    d = origen.read_bytes()
    for viejo in destino.glob(origen.name + ".parte*"):
        viejo.unlink()
    n = (len(d) + TROZO - 1) // TROZO
    for k in range(n):
        q = destino / f"{origen.name}.parte{k + 1}"
        q.write_bytes(d[k * TROZO:(k + 1) * TROZO])
        print(f"{q.name}: {q.stat().st_size} bytes")
    (destino / (origen.name + ".sha256")).write_text(f"{hashlib.sha256(d).hexdigest()}  {origen.name}\n{len(d)} bytes en {n} trozos\n", newline="\n")


def juntar(nombre=None, destino=None, origen=BIN):
    destino = pathlib.Path(destino) if destino else RAIZ / "build"
    firmas = sorted(origen.glob("*.spg.sha256"))
    if nombre:
        firmas = [f for f in firmas if f.name.startswith(nombre)]
    if not firmas:
        sys.exit("No hay ningun paquete en trozos" + (f" que empiece por {nombre}" if nombre else ""))
    destino.mkdir(parents=True, exist_ok=True)
    for f in firmas:
        a, b = f.read_text().splitlines()[:2]
        suma, spg = a.split()
        total, n = int(b.split()[0]), int(b.split()[3])
        h, sale = hashlib.sha256(), destino / (spg + ".tmp")
        with open(sale, "wb") as o:
            for k in range(n):
                p = origen / f"{spg}.parte{k + 1}"
                if not p.exists():
                    o.close()
                    sale.unlink()
                    sys.exit(f"Falta {p}")
                d = p.read_bytes()
                h.update(d)
                o.write(d)
        if h.hexdigest() != suma or sale.stat().st_size != total:
            sale.unlink()
            sys.exit(f"{spg}: algun trozo esta danado. Vuelve a descargarlo")
        sale.replace(destino / spg)
        print(f"Listo: {destino / spg} ({total / 1e6:.0f} MB). Copialo a la memoria USB")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "partir":
        partir(sys.argv[2])
    elif len(sys.argv) >= 2 and sys.argv[1] == "juntar":
        juntar(*sys.argv[2:4])
    else:
        sys.exit(__doc__)
