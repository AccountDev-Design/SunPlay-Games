#!/usr/bin/env python3
"""Crea, revisa y firma paquetes de SunPlay (.spg).

    spg.py crear CARPETA SALIDA.spg [--clave privada.pem]   la carpeta lleva manifest.json y los archivos
    spg.py ver PAQUETE.spg                                  comprueba todas las sumas y ensena el contenido
    spg.py extraer PAQUETE.spg CARPETA
    spg.py clave privada.pem                                crea una clave de firma y ensena la publica

Firmar necesita `pip install cryptography`. La clave privada no debe entrar nunca en el repositorio.
El formato esta en os/package/spg.h."""
import argparse
import hashlib
import json
import os
import pathlib
import struct
import sys
import zlib

HEAD, ENTRY, SIGN, BLOCK = "<4sHHIIIIQ7I", "<96sQQQII32s", 136, 65536
RESERVED = {"con", "prn", "aux", "nul"}


def check_path(p):
    for n in p.split("/"):
        if not n or len(n.encode()) > 63 or n[0] in ". " or n[-1] in ". " or any(c in '\\:*?"<>|' or ord(c) < 32 for c in n) or n.split(".")[0].lower() in RESERVED:
            raise ValueError(f"nombre no permitido: {p}")
    if len(p.encode()) > 95:
        raise ValueError(f"ruta demasiado larga: {p}")


def pack(data):
    """Bloques de 64 KB por separado; un bloque que no encoge va tal cual. Si apenas gana, no se comprime."""
    out = bytearray()
    for i in range(0, len(data), BLOCK):
        b = data[i:i + BLOCK]
        c = zlib.compressobj(9, zlib.DEFLATED, -15)
        z = c.compress(b) + c.flush()
        out += struct.pack("<I", len(z)) + z if len(z) < len(b) else struct.pack("<I", len(b) | 1 << 31) + b
    return (1, bytes(out)) if len(out) < len(data) * .97 else (0, data)


def sign(blob, key):
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec, utils
    k = serialization.load_pem_private_key(pathlib.Path(key).read_bytes(), None)
    r, s = utils.decode_dss_signature(k.sign(hashlib.sha256(blob).digest(), ec.ECDSA(utils.Prehashed(hashes.SHA256()))))
    n = k.public_key().public_numbers()
    return b"SPK1\0\0\0\0" + b"".join(v.to_bytes(32, "big") for v in (n.x, n.y, r, s))


def create(folder, out, key=None):
    folder = pathlib.Path(folder)
    man = json.loads((folder / "manifest.json").read_text("utf-8"))
    mtext = json.dumps(man, ensure_ascii=False, separators=(",", ":")).encode()
    names = sorted(p.relative_to(folder).as_posix() for p in folder.rglob("*") if p.is_file() and p.name != "manifest.json")
    for n in names:
        check_path(n)
    need = [man["firmware"]] if man.get("type") == "system" else [man["exec"], man["icon"], man["cover"]]
    if miss := [n for n in need if n not in names]:
        raise ValueError(f"faltan archivos: {', '.join(miss)}")
    names.sort(key=lambda n: (n not in need, n))  # portada y ejecutable, delante: se leen enseguida
    sig = SIGN if key else 0
    at = 64 + len(mtext) + 160 * len(names) + sig
    index, tmp = b"", str(out) + ".tmp"
    with open(tmp, "wb") as f:
        f.seek(at)
        for n in names:
            d = (folder / n).read_bytes()
            m, z = pack(d)
            index += struct.pack(ENTRY, n.encode(), len(d), len(z), at, m, 0, hashlib.sha256(d).digest())
            f.write(z)
            at += len(z)
        h = struct.pack(HEAD, b"SPG1", 1, 64, len(mtext), len(index), len(names), sig, at, 0, zlib.crc32(mtext + index), *[0] * 5)[:60]
        h += struct.pack("<I", zlib.crc32(h))
        f.seek(0)
        f.write(h + mtext + index)
        if key:
            f.write(sign(h + mtext + index, key))
    os.replace(tmp, out)
    print(f"{out}: {man['name']} {man['version']}, {len(names)} archivos, {at / 1e6:.1f} MB{', firmado' if key else ''}")


def read(path):
    """Devuelve (manifiesto, {ruta: contenido}, estado de la firma); lanza ValueError si algo no cuadra."""
    with open(path, "rb") as f:
        h = f.read(64)
        magic, ver, hl, ml, il, n, sl, total, *_ = struct.unpack(HEAD, h.ljust(60, b"\0")[:60])
        if magic != b"SPG1" or zlib.crc32(h[:60]) != struct.unpack("<I", h[60:])[0] or ver != 1:
            raise ValueError("no es un paquete valido")
        if total != os.path.getsize(path):
            raise ValueError("incompleto")
        mtext, index, sig = f.read(ml), f.read(il), f.read(sl)
        if zlib.crc32(mtext + index) != struct.unpack_from("<I", h, 36)[0]:
            raise ValueError("manifiesto o indice danados")
        state = "sin firma"
        if sl:
            from cryptography.hazmat.primitives import hashes
            from cryptography.hazmat.primitives.asymmetric import ec, utils
            v = [int.from_bytes(sig[8 + 32 * i:40 + 32 * i], "big") for i in range(4)]
            ec.EllipticCurvePublicNumbers(v[0], v[1], ec.SECP256R1()).public_key().verify(
                utils.encode_dss_signature(v[2], v[3]), hashlib.sha256(h + mtext + index).digest(), ec.ECDSA(utils.Prehashed(hashes.SHA256())))
            state = f"firma correcta, clave {sig[8:16].hex()}..."
        files = {}
        for i in range(n):
            p, size, packed, ofs, m, _, sha = struct.unpack_from(ENTRY, index, 160 * i)
            p = p.split(b"\0")[0].decode()
            check_path(p)
            f.seek(ofs)
            z = f.read(packed)
            if m:
                d, o = bytearray(), 0
                while o < len(z):
                    w = struct.unpack_from("<I", z, o)[0]
                    k = w & 0x7FFFFFFF
                    b = z[o + 4:o + 4 + k]
                    d += b if w >> 31 else zlib.decompress(b, -15)
                    o += 4 + k
                z = bytes(d)
            if len(z) != size or hashlib.sha256(z).digest() != sha:
                raise ValueError(f"{p} esta danado")
            files[p] = z
    return json.loads(mtext), files, state


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = a.add_subparsers(dest="q", required=True)
    c = s.add_parser("crear")
    c.add_argument("carpeta"), c.add_argument("salida"), c.add_argument("--clave")
    s.add_parser("ver").add_argument("paquete")
    x = s.add_parser("extraer")
    x.add_argument("paquete"), x.add_argument("carpeta")
    s.add_parser("clave").add_argument("archivo")
    o = a.parse_args()
    try:
        if o.q == "crear":
            create(o.carpeta, o.salida, o.clave)
        elif o.q in ("ver", "extraer"):
            m, files, state = read(o.paquete)
            print(json.dumps(m, ensure_ascii=False, indent=1))
            for p, d in files.items():
                print(f"  {p:32} {len(d):>12,}")
                if o.q == "extraer":
                    t = pathlib.Path(o.carpeta) / p
                    t.parent.mkdir(parents=True, exist_ok=True)
                    t.write_bytes(d)
            if o.q == "extraer":
                (pathlib.Path(o.carpeta) / "manifest.json").write_text(json.dumps(m, ensure_ascii=False, indent=1), "utf-8")
            print(f"correcto; {state}")
        else:
            from cryptography.hazmat.primitives import serialization
            from cryptography.hazmat.primitives.asymmetric import ec
            if os.path.exists(o.archivo):
                raise ValueError(f"{o.archivo} ya existe")
            k = ec.generate_private_key(ec.SECP256R1())
            fd = os.open(o.archivo, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
            with os.fdopen(fd, "wb") as f:
                f.write(k.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
            n = k.public_key().public_numbers()
            print("clave publica:", (n.x.to_bytes(32, "big") + n.y.to_bytes(32, "big")).hex())
    except (OSError, ValueError, KeyError, struct.error, zlib.error) as e:
        sys.exit(f"error: {e}")


if __name__ == "__main__":
    main()
