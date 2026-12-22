#!/usr/bin/env python3
"""Pruebas de tools/preparar_usb.py en carpetas temporales. Uso: python tests/test_preparar_usb.py"""
import pathlib
import subprocess
import sys
import tempfile
import unittest

RAIZ = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(RAIZ / "tools"))
import lzma  # noqa: E402
import paquete  # noqa: E402
import preparar_usb as pu  # noqa: E402


def orden(*args):
    return subprocess.run([sys.executable, str(RAIZ / "tools/preparar_usb.py"), *map(str, args)], capture_output=True, text=True, stdin=subprocess.DEVNULL)


class Preparar(unittest.TestCase):
    def setUp(self):
        self.t = tempfile.TemporaryDirectory()
        d = pathlib.Path(self.t.name)
        self.src, self.usb, self.pkg = d / "src", d / "usb", d / "P.PKG.xz"
        self.src.mkdir(), self.usb.mkdir()
        for i, n in enumerate(paquete.FILES):  # contenido inventado, pequeno y distinto
            (self.src / n).write_bytes(bytes((k * (i + 3) + k // 251) & 255 for k in range(300000 + i * 70001)))
        self.raw = paquete.manifest(self.src) + b"".join((self.src / n).read_bytes() for n in paquete.FILES)
        self.pkg.write_bytes(lzma.compress(self.raw, preset=0))
        (self.usb / "mis_fotos.txt").write_text("no tocar")
        (self.usb / "gp4" / "partidas").mkdir(parents=True)
        (self.usb / "gp4" / "partidas" / "ranura1.sav").write_text("partida")

    def tearDown(self):
        self.t.cleanup()

    def instala(self, *extra):
        return orden("--carpeta", self.usb, "--origen", self.pkg, "--si", *extra)

    def ajenos_intactos(self):
        self.assertEqual((self.usb / "mis_fotos.txt").read_text(), "no tocar")
        self.assertEqual((self.usb / "gp4/partidas/ranura1.sav").read_text(), "partida")

    def test_instalar_y_repetir(self):
        for _ in range(2):
            r = self.instala()
            self.assertEqual(r.returncode, 0, r.stderr)
            for n in paquete.FILES:
                self.assertEqual((self.usb / "gp4" / n).read_bytes(), (self.src / n).read_bytes())
            self.assertFalse(list(self.usb.rglob("*.tmp")))
            self.ajenos_intactos()
        self.assertEqual(orden("--carpeta", self.usb, "--comprobar").returncode, 0)

    def test_sin_confirmar_no_escribe(self):
        r = orden("--carpeta", self.usb, "--origen", self.pkg)  # sin teclado: no hay "si"
        self.assertNotEqual(r.returncode, 0)
        self.assertFalse((self.usb / "gp4/contenido.man").exists())

    def test_paquete_danado_o_cortado(self):
        self.assertEqual(self.instala().returncode, 0)
        antes = (self.usb / "gp4/mundo.gp4").read_bytes()
        malo = bytearray(self.raw)
        malo[len(malo) - 5000] ^= 1
        for datos in (lzma.compress(bytes(malo)), lzma.compress(self.raw[:-9000]), self.pkg.read_bytes()[:-4000], b"\0" * 5000):
            self.pkg.write_bytes(datos)
            r = self.instala()
            self.assertNotEqual(r.returncode, 0)
            self.assertNotIn("Traceback", r.stderr)
            self.assertEqual((self.usb / "gp4/mundo.gp4").read_bytes(), antes)
            self.assertEqual(orden("--carpeta", self.usb, "--comprobar").returncode, 0)  # la anterior sigue valiendo
            self.assertFalse(list(self.usb.rglob("*.tmp")))
            self.ajenos_intactos()

    def test_comprobar_detecta_un_bit(self):
        self.instala()
        p = self.usb / "gp4/audio.gp4"
        b = bytearray(p.read_bytes())
        b[1234] ^= 8
        p.write_bytes(b)
        r = orden("--carpeta", self.usb, "--comprobar")
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("audio.gp4", r.stdout)

    def test_solo_paquete(self):
        r = self.instala("--paquete")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual((self.usb / "GTARETRO.PKG").read_bytes(), self.raw)
        self.assertFalse((self.usb / "GTARETRO.TMP").exists())
        self.ajenos_intactos()

    def test_formatos_que_no_valen(self):
        self.assertIsNone(pu.problema(pu.Unidad("E:\\", formato="FAT32", tabla="MBR")))
        for u in (pu.Unidad("E:\\", formato="NTFS"), pu.Unidad("E:\\", formato="exFAT"), pu.Unidad("E:\\", formato="FAT32", tabla="GPT")):
            self.assertIsNotNone(pu.problema(u))

    def test_sin_sitio(self):
        r = pu.shutil.disk_usage
        try:
            pu.shutil.disk_usage = lambda p: type("U", (), {"total": 10**6, "free": 10**5, "used": 0})()
            sys.argv = ["x", "--carpeta", str(self.usb), "--origen", str(self.pkg), "--si"]
            with self.assertRaises(pu.Fallo):
                pu.main()
        finally:
            pu.shutil.disk_usage = r
        self.assertFalse((self.usb / "gp4/contenido.man").exists())

    def test_deteccion_en_windows(self):
        """La funcion de Windows con un kernel32 de mentira: C: sistema, D: disco fijo, E: FAT32, F: lector vacio, G: NTFS."""
        import ctypes
        from unittest import mock
        datos = {"E": ("JUEGO", "FAT32", 64, 512), "G": ("FOTOS", "NTFS", 8, 512), "D": ("DATOS", "NTFS", 8, 512)}

        class K:
            def SetErrorMode(self, m): return 0
            def GetLogicalDrives(self): return sum(1 << (ord(c) - 65) for c in "CDEFG")
            def GetDriveTypeW(self, r): return {"C": 3, "D": 3}.get(r[0], 2)
            def GetVolumeInformationW(self, r, n, _, a, b, c, fs, __):
                if r[0] not in datos:
                    return 0
                n.value, fs.value = datos[r[0]][:2]
                return 1
            def GetDiskFreeSpaceW(self, r, a, b, c, d):
                a._obj.value, b._obj.value = datos[r[0]][2:]
                return 1

        uso = type("U", (), {"total": 31 * 10**9, "free": 20 * 10**9, "used": 0})()
        with mock.patch.object(ctypes, "windll", type("W", (), {"kernel32": K()})(), create=True), mock.patch.dict(pu.os.environ, {"SystemDrive": "C:"}), \
             mock.patch.object(pu.shutil, "disk_usage", lambda p: uso), mock.patch.object(pu, "salida", lambda *o: "MBR\r\n"), \
             mock.patch.object(pu.platform, "system", lambda: "Windows"):
            u = {str(x.ruta)[0]: x for x in pu.unidades(False)}
            todas = {str(x.ruta)[0] for x in pu.unidades(True)}
        self.assertEqual(sorted(u), ["E", "F", "G"])  # nunca la del sistema; las fijas, solo si se piden
        self.assertEqual(todas, set("DEFG"))
        self.assertEqual((u["E"].formato, u["E"].cluster, u["E"].tabla, u["E"].nombre), ("FAT32", 32768, "MBR", "JUEGO"))
        self.assertIsNone(pu.problema(u["E"]))
        self.assertIn("FAT32", pu.problema(u["F"]))
        self.assertIsNotNone(pu.problema(u["G"]))
        self.assertIn("32 KB", str(u["E"]))


if __name__ == "__main__":
    unittest.main(verbosity=2)
