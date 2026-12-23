#!/usr/bin/env python3
"""Fabrica los paquetes que usan las pruebas, buenos y malos, en la carpeta indicada."""
import hashlib, json, os, pathlib, random, shutil, struct, sys, zlib
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "tools"))
import spg
T, SPX = pathlib.Path(sys.argv[1]), sys.argv[2]
R = random.Random(3)
def folder(name, man, files):
    d = T / name
    shutil.rmtree(d, ignore_errors=True)
    for p, b in files.items():
        (d / p).parent.mkdir(parents=True, exist_ok=True)
        (d / p).write_bytes(b)
    (d / "manifest.json").write_text(json.dumps(man, ensure_ascii=False), "utf-8")
    return d
man = {"format": 1, "id": "prueba", "name": "Juego de prueba", "version": "1.0.0", "developer": "SunPlay", "description": "Para las pruebas", "min_os": "1.0.0", "arch": "esp32p4", "exec": "juego.spx",
       "icon": "icon.png", "cover": "cover.png", "requires": {"psram_kb": 1000, "fast_kb": 80, "keyboard": True}, "video": {"w": 320, "h": 180}}
files = {"juego.spx": pathlib.Path(SPX).read_bytes(), "icon.png": b"\x89PNG icono", "cover.png": b"\x89PNG portada", "datos/mapa.bin": b"mapa de prueba " * 9000, "datos/ruido.bin": R.randbytes(150000)}
d = folder("paquete", man, files)
spg.create(d, T / "juego.spg")
key = T / "clave.pem"
if not key.exists():
    os.system(f'{sys.executable} "{spg.__file__}" clave "{key}" > "{T}/clave.out"')
    (T / "clave.txt").write_text((T / "clave.out").read_text().split(":")[1].strip())
spg.create(d, T / "firmado.spg", key)
spg.create(folder("p2", {**man, "version": "1.1.0"}, {**files, "datos/mapa.bin": b"otro mapa " * 9000}), T / "juego2.spg")
spg.create(folder("p3", {**man, "min_os": "9.0"}, files), T / "nuevo.spg")
spg.create(folder("p4", man, {**files, "datos/ruido.bin": R.randbytes(9000000)}), T / "grande.spg")
b = bytearray((T / "juego.spg").read_bytes())  # una ruta que se sale de la carpeta, con sumas correctas
i = b.index(b"datos/mapa.bin")
b[i:i + 14] = b"../../robo.bin"
m, x = struct.unpack_from("<II", b, 8)
struct.pack_into("<I", b, 36, zlib.crc32(b[64:64 + m + x]))
struct.pack_into("<I", b, 60, zlib.crc32(b[:60]))
(T / "ruta.spg").write_bytes(b)
s = {"format": 1, "type": "system", "id": "sunplay-os", "name": "SunPlay OS", "version": "1.1.0", "arch": "esp32p4", "firmware": "sunplay-os.bin"}
spg.create(folder("sistema", s, {"sunplay-os.bin": b"\xe9" + R.randbytes(400000)}), T / "sistema.spg")
spg.create(folder("s2", s, {"sunplay-os.bin": b"\x00" * 1000}), T / "sistema_malo.spg")
spg.create(folder("s3", {**s, "version": "0.9.0"}, {"sunplay-os.bin": b"\xe9" * 1000}), T / "sistema_viejo.spg")
c6 = {**s, "id": "sunplay-c6", "name": "ESP32-C6", "version": "2.13.1", "firmware": "network_adapter.bin"}
img = bytearray(b"\xe9" + R.randbytes(200000))
img[12:14] = b"\x0d\x00"
spg.create(folder("c6", c6, {"network_adapter.bin": bytes(img)}), T / "c6.spg")
img[12] = 18  # imagen del P4
spg.create(folder("c6b", c6, {"network_adapter.bin": bytes(img)}), T / "c6_malo.spg")
g = (T / "grande.spg").read_bytes()
(T / "catalogo.json").write_text(json.dumps({"format": 1, "games": [{**{k: man[k] for k in ("id", "name", "version", "developer", "description", "min_os", "arch")}, "url": "grande.spg", "size": len(g), "unpacked": 9400000, "sha256": hashlib.sha256(g).hexdigest()},
    {"id": "malo", "name": "x", "version": "1", "url": "file:///etc/passwd", "size": 100, "sha256": "00" * 32}]}))

# ---- Imagenes de disco minimas: solo lo que mira el sistema para reconocerlas ----
def fat32(label=b"SUNPLAY_USB"):
    spc, reserved, fat = 8, 32, 64
    b = bytearray(512 * (reserved + 2 * fat + 64))
    b[0:3], b[3:11] = b"\xeb\x58\x90", b"MSDOS5.0"
    struct.pack_into("<HBHBHHBH", b, 11, 512, spc, reserved, 2, 0, 0, 0xF8, 0)
    struct.pack_into("<I", b, 36, fat), struct.pack_into("<I", b, 44, 2), struct.pack_into("<I", b, 67, 0x1234ABCD)
    b[71:82], b[82:90], b[510:512] = b"NO NAME    ", b"FAT32   ", b"\x55\xaa"
    root = 512 * (reserved + 2 * fat)
    b[root:root + 11], b[root + 11] = label.ljust(11), 8  # la etiqueta que pone Windows
    return bytes(b)
def mbr(part, kind=0x0C):
    b = bytearray(1024)
    b[446 + 4] = kind
    struct.pack_into("<II", b, 446 + 8, 2, len(part) // 512)
    b[510:512] = b"\x55\xaa"
    return bytes(b) + part
def other(oem):
    b = bytearray(1024)
    b[0:3], b[3:11], b[510:512] = b"\xeb\x76\x90", oem, b"\x55\xaa"
    return bytes(b)
f16 = bytearray(512 * 64)
f16[0:3] = b"\xeb\x3c\x90"
struct.pack_into("<HBHBHHBH", f16, 11, 512, 4, 1, 2, 512, 0, 0xF8, 8)
struct.pack_into("<I", f16, 39, 0x0BADCAFE)
f16[43:54], f16[54:62], f16[510:512] = b"NO NAME    ", b"FAT16   ", b"\x55\xaa"
for n, d in {"fat32": fat32(), "fat32_mbr": mbr(fat32()), "fat16": bytes(f16), "gpt": mbr(b"EFI PART" + bytes(1016), 0xEE), "exfat": mbr(other(b"EXFAT   "), 7), "ntfs": other(b"NTFS    "), "vacio": bytes(4096)}.items():
    (T / f"{n}.img").write_bytes(d)
# Las herramientas de PC, con los mismos paquetes: leer, detectar danos y publicar el catalogo
import shutil, subprocess
assert spg.read(T / "juego.spg")[0]["id"] == "prueba"
bad = bytearray((T / "juego.spg").read_bytes())
bad[-10] ^= 1
(T / "roto.bin").write_bytes(bad)
try:
    spg.read(T / "roto.bin")
    raise SystemExit("spg.py no detecta un paquete danado")
except ValueError:
    pass
pub = T / "publicar"
shutil.rmtree(pub, ignore_errors=True)
pub.mkdir()
for n in ("juego.spg", "sistema.spg", "c6.spg"):
    shutil.copy(T / n, pub)
subprocess.run([sys.executable, str(pathlib.Path(spg.__file__).with_name("catalogo.py")), str(pub)], check=True, stdout=subprocess.DEVNULL)
cat = json.loads((pub / "catalogo.json").read_text("utf-8"))
assert [g["id"] for g in cat["games"]] == ["prueba"] and cat["system"]["id"] == "sunplay-os" and cat["system"]["version"] == "1.1.0", cat
