#!/usr/bin/env python3
"""Prepara una memoria USB con GTA Retro P4. No necesita instalar nada: solo Python 3.8 o mas.

    python tools/preparar_usb.py                 elige la memoria en una lista y copia el juego
    python tools/preparar_usb.py --paquete       copia solo GTARETRO.PKG: lo instala la placa desde su launcher
    python tools/preparar_usb.py --comprobar     revisa una memoria ya preparada, sin escribir nada
    python tools/preparar_usb.py --carpeta DIR   usa una carpeta en vez de buscar memorias
    python tools/preparar_usb.py --todas         ensena tambien los discos USB que no se anuncian como extraibles

Esta herramienta NUNCA formatea ni borra tus archivos. Solo escribe dentro de la carpeta
gp4/ de la memoria (o el archivo GTARETRO.PKG) y siempre pregunta antes. Las partidas
guardadas, en gp4/partidas, no se tocan.
"""
import argparse
import lzma
import os
import pathlib
import platform
import shutil
import subprocess
import sys
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from paquete import MAXF, read_manifest  # noqa: E402

RAIZ = pathlib.Path(__file__).resolve().parent.parent
PAQUETE = RAIZ / "datos" / "GTARETRO.PKG.xz"
CABECERA = 16 + MAXF * 48
BLOQUE = 1 << 20
MARGEN = 8 << 20  # sitio para las partidas


class Fallo(Exception):
    """Algo que se explica al usuario sin asustarle con un volcado."""


def mb(n):
    return f"{n / 1e9:.1f} GB" if n >= 1e9 else f"{n / 1e6:.1f} MB"


# ---- Unidades -----------------------------------------------------------------------------
class Unidad:
    def __init__(self, ruta, nombre="", formato="?", total=0, libre=0, cluster=0, tabla="", extraible=True):
        self.ruta, self.nombre, self.formato, self.total, self.libre = pathlib.Path(ruta), nombre, formato, total, libre
        self.cluster, self.tabla, self.extraible = cluster, tabla, extraible

    def __str__(self):
        c = f", bloques de {self.cluster // 1024} KB" if self.cluster else ""
        return f"{self.ruta}  {self.nombre or '(sin nombre)'}  {self.formato}{c}  {mb(self.total)}, libres {mb(self.libre)}"


def salida(*orden):
    try:
        return subprocess.run(orden, capture_output=True, text=True, timeout=20).stdout
    except (OSError, subprocess.SubprocessError):
        return ""


def unidades_windows(todas):
    import ctypes
    k = ctypes.windll.kernel32
    k.SetErrorMode(1)  # sin ventanas de aviso por un lector de tarjetas vacio
    sistema = os.environ.get("SystemDrive", "C:")[0].upper()
    for i in range(26):
        letra = chr(65 + i)
        if not k.GetLogicalDrives() >> i & 1 or letra == sistema:
            continue
        r = f"{letra}:\\"
        tipo = k.GetDriveTypeW(r)  # 2 extraible, 3 fija
        if tipo != 2 and not (todas and tipo == 3):
            continue
        nombre, fs = ctypes.create_unicode_buffer(261), ctypes.create_unicode_buffer(261)
        if not k.GetVolumeInformationW(r, nombre, 261, None, None, None, fs, 261):
            yield Unidad(r, formato="sin formato reconocible", extraible=tipo == 2)
            continue
        a, b, c, d = (ctypes.c_ulong() for _ in range(4))
        k.GetDiskFreeSpaceW(r, *(ctypes.byref(x) for x in (a, b, c, d)))
        u = shutil.disk_usage(r)
        tabla = salida("powershell", "-NoProfile", "-Command", f"(Get-Partition -DriveLetter {letra} | Get-Disk).PartitionStyle").strip()
        yield Unidad(r, nombre.value, fs.value, u.total, u.free, a.value * b.value, tabla, tipo == 2)


def unidades_linux(todas):
    nombres = {"vfat": "FAT32", "exfat": "exFAT", "ntfs": "NTFS", "ntfs3": "NTFS", "fuseblk": "NTFS o exFAT"}
    for linea in open("/proc/mounts", encoding="utf-8"):
        disp, punto, fs = linea.split()[:3]
        if not disp.startswith("/dev/sd") and not disp.startswith("/dev/mmcblk"):
            continue
        punto = punto.replace("\\040", " ")
        base = os.path.basename(disp)
        disco = base.split("p")[0] if base.startswith("mmc") else base.rstrip("0123456789")
        try:
            quitable = open(f"/sys/block/{disco}/removable").read().strip() == "1" or "/usb" in os.path.realpath(f"/sys/block/{disco}")
        except OSError:
            quitable = False
        if punto in ("/", "/boot", "/boot/efi", "/home") or not (quitable or todas):
            continue
        u, v = shutil.disk_usage(punto), os.statvfs(punto)
        tabla = salida("lsblk", "-no", "PTTYPE", disp).strip().split("\n")[0]
        yield Unidad(punto, os.path.basename(punto), nombres.get(fs, fs), u.total, u.free, v.f_frsize, {"dos": "MBR", "gpt": "GPT"}.get(tabla, ""), quitable)


def unidades_mac(todas):
    import plistlib
    for v in pathlib.Path("/Volumes").iterdir():
        try:
            i = plistlib.loads(subprocess.run(["diskutil", "info", "-plist", str(v)], capture_output=True, timeout=20).stdout)
        except Exception:
            continue
        if i.get("Internal", True) and not todas or i.get("SystemImage"):
            continue
        u = shutil.disk_usage(v)
        fs = {"msdos": "FAT32", "exfat": "exFAT", "ntfs": "NTFS"}.get(i.get("FilesystemType", ""), i.get("FilesystemType", "?"))
        yield Unidad(v, i.get("VolumeName", ""), fs, u.total, u.free, i.get("VolumeAllocationBlockSize", 0), "", i.get("Ejectable", False))


def unidades(todas):
    f = {"Windows": unidades_windows, "Linux": unidades_linux, "Darwin": unidades_mac}.get(platform.system())
    return list(f(todas)) if f else []


def problema(u):
    """Por que la placa no podria leer esta unidad, o None."""
    if "FAT32" not in u.formato.upper():
        return (f"Formato de esta unidad: {u.formato}. La placa solo lee FAT32.\n"
                "Esta herramienta no formatea. Si la memoria esta vacia, o ya has copiado lo que tenga en otro sitio,\n"
                "formateala tu en FAT32 (formatear BORRA TODO su contenido):\n"
                "  - Hasta 32 GB: Explorador de Windows > clic derecho en la unidad > Formatear > FAT32, tamano 32 KB.\n"
                "  - Mayores: el Explorador no ofrece FAT32; lo mas sencillo es usar una memoria de 32 GB o menos.")
    if u.tabla.upper() == "GPT":
        return ("Esta unidad usa una tabla de particiones GPT y la placa necesita MBR, lo habitual en las memorias USB.\n"
                "Lo mas sencillo es usar otra memoria. No se ha cambiado nada.")
    return None


def elegir(todas):
    us = unidades(todas)
    if not us:
        raise Fallo("No encuentro ninguna memoria USB. Conectala y repite, o usa --todas o --carpeta.")
    print("Memorias USB encontradas:\n")
    for i, u in enumerate(us):
        print(f"  [{i + 1}] {u}")
    r = input("\nNumero de la memoria (Intro para salir): ").strip()
    if not r.isdigit() or not 1 <= int(r) <= len(us):
        raise Fallo("Cancelado. No se ha escrito nada.")
    return us[int(r) - 1]


# ---- Contenido ----------------------------------------------------------------------------
def barra(hecho, total, texto):
    print(f"\r  [{'#' * (hecho * 30 // max(total, 1)):30}] {hecho * 100 // max(total, 1):3} %  {texto:28}", end="", flush=True)


def abrir_paquete(ruta):
    if not ruta.is_file():
        raise Fallo(f"Falta {ruta}. Descarga el proyecto completo (la carpeta datos/ incluida).")
    return lzma.open(ruta, "rb") if ruta.suffix == ".xz" else open(ruta, "rb")


def leer(f, n):
    try:
        b = f.read(n)
    except (EOFError, lzma.LZMAError):
        b = b""
    if len(b) != n:
        raise Fallo("El paquete esta incompleto: vuelve a descargarlo.")
    return b


def suma(ruta, avisa=None):
    c = 0
    with open(ruta, "rb") as f:
        if hasattr(os, "posix_fadvise"):  # que se lea de la memoria USB y no de la copia que guarda el sistema
            os.posix_fadvise(f.fileno(), 0, 0, os.POSIX_FADV_DONTNEED)
        while True:
            b = f.read(BLOQUE)
            if not b:
                return c
            c = zlib.crc32(b, c)
            if avisa:
                avisa(len(b))


def asegurar(f):
    f.flush()
    os.fsync(f.fileno())


def limpiar(*temporales):
    for t in temporales:  # solo los .tmp que crea esta herramienta
        try:
            t.unlink()
        except OSError:
            pass


def instalar(origen, destino):
    """Mismo orden que el instalador de la placa: archivos nuevos aparte, comprobacion y la lista al final."""
    gp4 = destino / "gp4"
    gp4.mkdir(exist_ok=True)
    (gp4 / "partidas").mkdir(exist_ok=True)
    with abrir_paquete(origen) as f:
        cab = leer(f, CABECERA)
        lista = read_manifest(cab)
        total, hecho = sum(s for _, s, _ in lista) * 2, 0
        for nombre, tam, crc in lista:
            tmp, c, quedan = gp4 / (nombre + ".tmp"), 0, tam
            with open(tmp, "wb") as o:
                while quedan:
                    b = leer(f, min(BLOQUE, quedan))
                    o.write(b)
                    c, quedan, hecho = zlib.crc32(b, c), quedan - len(b), hecho + len(b)
                    barra(hecho, total, f"copiando {nombre}")
                asegurar(o)
            if c != crc:
                raise Fallo("El paquete esta danado: vuelve a descargarlo. La instalacion anterior sigue como estaba.")
        for nombre, tam, crc in lista:
            def avisa(n):
                nonlocal hecho
                hecho += n
                barra(hecho, total, f"comprobando {nombre}")
            if suma(gp4 / (nombre + ".tmp"), avisa) != crc:
                raise Fallo(f"{nombre} no se ha grabado bien: la memoria puede estar fallando. Prueba con otra.")
    man = gp4 / "contenido.man"
    if man.exists():  # desde aqui la instalacion anterior deja de valer
        man.unlink()
    for nombre, _, _ in lista:
        os.replace(gp4 / (nombre + ".tmp"), gp4 / nombre)
    with open(gp4 / "contenido.tmp", "wb") as o:
        o.write(cab)
        asegurar(o)
    os.replace(gp4 / "contenido.tmp", man)
    if hasattr(os, "sync"):
        os.sync()
    print()


def copiar_paquete(origen, destino):
    final, tmp = destino / "GTARETRO.PKG", destino / "GTARETRO.TMP"
    with abrir_paquete(origen) as f, open(tmp, "wb") as o:
        cab = leer(f, CABECERA)
        lista = read_manifest(cab)
        total, hecho, todo = CABECERA + sum(s for _, s, _ in lista), CABECERA, zlib.crc32(cab)
        o.write(cab)
        for nombre, tam, crc in lista:
            c, quedan = 0, tam
            while quedan:
                b = leer(f, min(BLOQUE, quedan))
                o.write(b)
                c, todo, quedan, hecho = zlib.crc32(b, c), zlib.crc32(b, todo), quedan - len(b), hecho + len(b)
                barra(hecho, total, "copiando GTARETRO.PKG")
            if c != crc:
                raise Fallo("El paquete esta danado: vuelve a descargarlo.")
        asegurar(o)
    if suma(tmp) != todo:
        raise Fallo("El paquete no se ha grabado bien: la memoria puede estar fallando. Prueba con otra.")
    os.replace(tmp, final)
    print()


def comprobar(destino):
    man = destino / "gp4" / "contenido.man"
    if not man.is_file():
        raise Fallo("Esta memoria no tiene el juego instalado (falta gp4/contenido.man).")
    try:
        lista = read_manifest(man.read_bytes())
    except ValueError as e:
        raise Fallo(f"La lista de archivos no vale: {e}. Vuelve a preparar la memoria.")
    malos = []
    for nombre, tam, crc in lista:
        p = destino / "gp4" / nombre
        bien = p.is_file() and p.stat().st_size == tam and suma(p) == crc
        print(f"  {nombre:14} {mb(tam):>9}  {'bien' if bien else 'MAL'}")
        if not bien:
            malos.append(nombre)
    if malos:
        raise Fallo("Hay archivos danados. Vuelve a preparar la memoria: las partidas se conservan.")
    print("La instalacion esta completa y correcta.")


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--paquete", action="store_true")
    a.add_argument("--comprobar", action="store_true")
    a.add_argument("--todas", action="store_true")
    a.add_argument("--carpeta", type=pathlib.Path)
    a.add_argument("--origen", type=pathlib.Path, default=PAQUETE, help=argparse.SUPPRESS)
    a.add_argument("--si", action="store_true", help=argparse.SUPPRESS)  # para las pruebas automaticas
    o = a.parse_args()

    if o.carpeta:
        if not o.carpeta.is_dir():
            raise Fallo(f"No existe la carpeta {o.carpeta}")
        d = shutil.disk_usage(o.carpeta)
        u = Unidad(o.carpeta, "carpeta indicada", "FAT32 sin comprobar", d.total, d.free)
    else:
        u = elegir(o.todas)
    if o.comprobar:
        return comprobar(u.ruta)
    p = problema(u)
    if p:
        raise Fallo(p)

    with abrir_paquete(o.origen) as f:
        lista = read_manifest(leer(f, CABECERA))
    bytes_ = sum(s for _, s, _ in lista)
    falta = bytes_ + MARGEN
    if u.libre < falta:
        raise Fallo(f"No hay sitio: hacen falta {mb(falta)} y quedan {mb(u.libre)}. Libera espacio y repite; no se ha escrito nada.")

    ya = (u.ruta / "GTARETRO.PKG") if o.paquete else (u.ruta / "gp4" / "contenido.man")
    print(f"\nMemoria:  {u}")
    print(f"Se copia: {mb(bytes_)} en {u.ruta / ('GTARETRO.PKG' if o.paquete else 'gp4')}")
    print("No se formatea nada y los demas archivos de la memoria no se tocan.")
    if ya.exists():
        print("Ya hay una version del juego: se SUSTITUIRA. Las partidas guardadas se conservan.")
    if not u.extraible:
        print("ATENCION: el sistema no la reconoce como extraible. Asegurate de que es la memoria correcta.")
    if u.cluster and u.cluster < 16384:
        print(f"Aviso: usa bloques de {u.cluster // 1024} KB. Funciona, pero lee mas despacio que con bloques de 32 KB.")
    if not o.si and input("\nEscribe 'si' para continuar: ").strip().lower() not in ("si", "sí"):
        raise Fallo("Cancelado. No se ha escrito nada.")
    try:
        (copiar_paquete if o.paquete else instalar)(o.origen, u.ruta)
    except (Fallo, ValueError, KeyboardInterrupt):
        limpiar(u.ruta / "GTARETRO.TMP", *(u.ruta / "gp4" / (n + ".tmp") for n, _, _ in lista))
        raise
    except OSError as e:
        raise Fallo(f"\nLa memoria ha dado un error ({e.strerror or e}). Si se desconecto, vuelve a conectarla y repite.")
    if o.paquete:
        print("Listo. Conecta la memoria a la placa y elige \"Instalar el juego\" en el launcher.")
    else:
        comprobar(u.ruta)
        print("Listo. Expulsa la memoria con seguridad y conectala a la placa.")


if __name__ == "__main__":
    try:
        main()
    except Fallo as e:
        sys.exit(f"\n{e}")
    except KeyboardInterrupt:
        sys.exit("\nCancelado.")
    except (ValueError, lzma.LZMAError) as e:
        sys.exit(f"\nEl paquete no vale: {e}")
