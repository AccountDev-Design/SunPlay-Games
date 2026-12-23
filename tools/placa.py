#!/usr/bin/env python3
"""Maneja y prueba GTA Retro P4 en la placa, desde el PC y por el mismo cable con el que se graba.

    pip install esptool pyserial
    python tools/placa.py detectar             puerto, chip, revision, flash; no escribe nada
    python tools/placa.py orden "estado"       manda una orden (ver game/remote.h) y ensena la respuesta
    python tools/placa.py foto pantalla.png    captura de lo que dibuja el juego
    python tools/placa.py tecla ENTER [ms]     pulsa una tecla (letras, ENTER ESC ARRIBA ABAJO ... o W+MAYUS)
    python tools/placa.py prueba [--minutos 10]  prueba completa; deja informe, capturas y registro en pruebas_placa/
    (en todos: --puerto COM5 si no lo encuentra solo)

La captura es la imagen que calcula la placa. Que el panel la ensene bien (colores, giro, cortes)
solo se comprueba mirandolo.
"""
import argparse
import base64
import datetime
import pathlib
import re
import struct
import subprocess
import sys
import time
import zlib

RAIZ = pathlib.Path(__file__).resolve().parent.parent
TECLAS = {"ENTER": 0x28, "INTRO": 0x28, "ESC": 0x29, "ATRAS": 0x2A, "TAB": 0x2B, "ESPACIO": 0x2C, "DERECHA": 0x4F, "IZQUIERDA": 0x50, "ABAJO": 0x51,
          "ARRIBA": 0x52, "CTRL": 0xE0, "MAYUS": 0xE1, "F3": 0x3C, **{chr(65 + i): 4 + i for i in range(26)}}


class Fallo(Exception):
    pass


def puertos():
    from serial.tools import list_ports
    return [p for p in list_ports.comports() if p.vid is not None]


def buscar_puerto():
    ps = puertos()
    esp = [p for p in ps if p.vid == 0x303A]  # Espressif: la conexion USB del propio chip
    c = esp or ps
    if len(c) == 1:
        return c[0].device
    if not c:
        raise Fallo("No hay ninguna placa por USB. Conecta el cable de datos al conector que aparece como puerto COM.")
    raise Fallo("Hay varios puertos; elige uno con --puerto:\n" + "\n".join(f"  {p.device}  {p.description}" for p in c))


def detectar(puerto):
    """Pregunta al chip quien es. Solo lee; al terminar lo reinicia."""
    r = subprocess.run([sys.executable, "-m", "esptool", "--chip", "auto", "--port", puerto, "flash_id"], capture_output=True, text=True, timeout=90)
    t = r.stdout + r.stderr
    if r.returncode:
        raise Fallo("esptool no puede hablar con la placa:\n" + t[-800:])
    d = {"puerto": puerto}
    for clave, exp in (("chip", r"(?:Chip is|Chip type:)\s*(.+)"), ("caracteristicas", r"Features:\s*(.+)"), ("flash", r"Detected flash size:\s*(\S+)")):
        m = re.search(exp, t)
        d[clave] = m.group(1).strip() if m else "?"
    m = re.search(r"revision v(\d+)\.(\d+)", d["chip"])
    d["revision"] = f"{m.group(1)}.{m.group(2)}" if m else "?"
    d["es_p4"] = "ESP32-P4" in d["chip"]
    # El firmware entregado es para las revisiones 1.x
    d["sirve"] = d["es_p4"] and bool(m) and int(m.group(1)) == 1 and d["flash"] == "16MB"
    return d


def png(ruta, ancho, alto, rgb565, escala=2):
    filas = bytearray()
    for y in range(alto):
        fila = bytearray()
        for (v,) in struct.iter_unpack("<H", rgb565[y * ancho * 2:(y + 1) * ancho * 2]):
            r, g, b = v >> 11, v >> 5 & 63, v & 31
            fila += bytes((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)) * escala
        filas += (b"\0" + fila) * escala
    trozo = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    ruta.write_bytes(b"\x89PNG\r\n\x1a\n" + trozo(b"IHDR", struct.pack(">IIBBBBB", ancho * escala, alto * escala, 8, 2, 0, 0, 0)) + trozo(b"IDAT", zlib.compress(bytes(filas), 6)) + trozo(b"IEND", b""))


class Placa:
    def __init__(self, puerto, registro=None):
        self.puerto, self.reg, self.s, self.id, self.resto = puerto, registro, None, 0, b""
        self.mensajes = []  # lineas que no son respuestas: el registro normal de la placa
        self.abrir()

    def abrir(self, espera=20):
        import serial
        fin = time.time() + espera
        while True:
            try:
                s = serial.Serial()
                s.port, s.baudrate, s.timeout, s.write_timeout = self.puerto, 115200, .1, 5
                s.dtr = s.rts = False  # abrir el puerto no debe reiniciar la placa
                s.open()
                self.s, self.resto = s, b""
                return
            except (serial.SerialException, OSError) as e:
                if time.time() > fin:
                    raise Fallo(f"No se puede abrir {self.puerto}: {e}. Cierra cualquier otro programa que lo use (monitor serie, Arduino IDE).")
                time.sleep(.5)

    def cerrar(self):
        self.s.close()

    def lineas(self, segundos):
        """Lineas que llegan durante un tiempo. Lanza OSError si la placa se desconecta."""
        fin = time.time() + segundos
        while time.time() < fin:
            d = self.s.read(max(1, self.s.in_waiting))
            if self.reg and d:
                self.reg.write(d)
                self.reg.flush()
            self.resto += d
            *ls, self.resto = self.resto.split(b"\n")
            for x in ls:
                yield x.decode("utf-8", "replace").rstrip("\r")

    def orden(self, texto, espera=15):
        """Devuelve (bien, texto final, lineas, imagen)."""
        self.id = self.id % 9000 + 1
        marca = f"@{self.id}"
        self.s.write(f"\n{self.id} {texto}\n".encode())
        datos, img = [], {}
        for x in self.lineas(espera):
            if x.startswith(marca + "| "):
                datos.append(x[len(marca) + 2:])
            elif x.startswith(marca + "# "):
                n, b = x[len(marca) + 2:].split(" ", 1)
                img[int(n)] = b
            elif x.startswith(marca + " ok"):
                return True, x[len(marca) + 4:], datos, img
            elif x.startswith(marca + " error"):
                return False, x[len(marca) + 7:], datos, img
            elif x and not x.startswith("@"):
                self.mensajes.append(x)
        raise Fallo(f"La placa no contesta a '{texto}'. ¿Tiene el firmware del juego y estaba el PC conectado al encenderla?")

    def pide(self, texto, espera=15):
        bien, t, datos, _ = self.orden(texto, espera)
        if not bien:
            raise Fallo(f"{texto}: {t}")
        return datos

    def estado(self):
        return dict(x.split("=", 1) for x in self.pide("estado") if "=" in x)

    def en_partida(self, texto, espera=15):
        """Como pide(), pero espera a que la ciudad termine de cargarse alrededor del jugador."""
        fin = time.time() + 90
        while True:
            bien, t, datos, _ = self.orden(texto, espera)
            if bien:
                return datos
            if "no hay partida" not in t and "ahora" not in t or time.time() > fin:
                raise Fallo(f"{texto}: {t}")
            time.sleep(1)

    def foto(self, ruta):
        for _ in range(3):
            bien, t, _, img = self.orden("foto", 30)
            if not bien:
                raise Fallo("foto: " + t)
            w, h, crc = t.split()
            try:
                px = base64.b64decode("".join(img[i] for i in range(len(img))))
            except (KeyError, ValueError):
                continue
            if len(px) == int(w) * int(h) * 2 and zlib.crc32(px) == int(crc, 16):
                ruta = pathlib.Path(ruta)
                png(ruta, int(w), int(h), px)
                return ruta
        raise Fallo("La captura llega danada tres veces seguidas: revisa el cable.")

    def tecla(self, nombre, ms=70):
        cod = []
        for t in nombre.upper().split("+"):
            if t not in TECLAS:
                raise Fallo(f"Tecla desconocida: {t}. Hay: {' '.join(sorted(TECLAS))}")
            cod.append(f"{TECLAS[t]:X}")
        return self.pide(f"tecla {'+'.join(cod)} {ms}", ms / 1000 + 10)

    def hasta(self, pantalla, espera):
        fin = time.time() + espera
        while time.time() < fin:
            e = self.estado()
            if e["pantalla"] in pantalla.split("/"):
                return e
            if e["pantalla"] == "Fatal":
                raise Fallo(f"El juego se ha parado: {e.get('contenido', '')}")
            time.sleep(.5)
        raise Fallo(f"Se esperaba la pantalla {pantalla} y sigue en {e['pantalla']} ({e.get('contenido', '')})")

    def reiniciar(self):
        """Reinicio de verdad: por orden y esperando a que vuelva a contestar."""
        try:
            self.orden("reinicio", 5)
        except OSError:
            pass
        time.sleep(1.5)
        self.despertar(40)

    def despertar(self, espera):
        import serial
        fin = time.time() + espera
        while True:
            try:
                if self.orden("hola", 2)[0]:
                    return
            except (Fallo, OSError, serial.SerialException):
                if time.time() > fin:
                    raise Fallo("La placa no contesta despues de reiniciar.")
                try:
                    self.s.close()
                except Exception:
                    pass
                self.abrir()


# ---- Prueba completa ----------------------------------------------------------------------
SITIOS = [("centro_dia", 1154, 545, 180, 12, 0), ("centro_noche_lluvia", 1240, 700, 90, 22, 2), ("paseo_atardecer", 1040, 902, 80, 18, 0),
          ("montana", 430, 500, 90, 10, 0), ("puerto_niebla", 1745, 690, 0, 9, 3), ("tormenta", 1290, 575, 270, 20, 4)]


def prueba(puerto, minutos, simulada=False):
    d = RAIZ / "pruebas_placa" / f"{datetime.datetime.now():%Y%m%d_%H%M%S}"
    d.mkdir(parents=True)
    filas, medida = [], []

    def paso(nombre, f):
        t = time.time()
        print(f"- {nombre}...", flush=True)
        try:
            r, bien = f() or "", True
        except Fallo as e:
            r, bien = str(e), False
        filas.append((nombre, bien, r))
        print(f"    {'bien' if bien else 'FALLO'} ({time.time() - t:.0f} s) {r}", flush=True)
        return bien

    with open(d / "serie.txt", "wb") as reg:
        p = Placa(puerto, reg)

        def arranque():
            t = time.time()
            p.reiniciar()
            e = p.hasta("Launcher", 20)
            if e.get("error_anterior"):
                raise Fallo("Aviso del arranque anterior: " + e["error_anterior"])
            p.foto(d / "01_launcher.png")
            return f"version {e['version']}, {time.time() - t:.0f} s hasta contestar"

        def datos():
            ls = p.pide("placa")
            (d / "placa.txt").write_text("\n".join(ls), encoding="utf-8")
            return "; ".join(ls)

        def unidad():
            fin = time.time() + 30
            while True:
                e = p.estado()
                if e["unidad"] == "1" and "omprob" not in e["contenido"]:
                    return e["contenido"]
                if time.time() > fin:
                    raise Fallo(e.get("aviso_unidad", "No hay ninguna memoria USB conectada") if e["unidad"] == "0" else e["contenido"])
                time.sleep(1)

        def usb():
            v = dict(x.split("=") for x in p.pide("usb", 70))
            t = f"{int(v['kb_por_s']) / 1024:.1f} MB/s; lectura de 32 KB: {v['ms_32k']} ms de media, {v['ms_32k_peor']} ms la peor"
            hub = any("concentrador" in x for x in p.pide("placa"))
            if int(v["kb_por_s"]) < (900 if hub else 1500):  # el concentrador va a 12 Mbit/s: 1 MB/s es su maximo
                raise Fallo(t + (" (en modo hub deben ser 0,9 MB/s)" if hub else " (hacen falta 1,5 MB/s)"))
            t += "; modo hub" if hub else "; modo directo"
            return t

        def medir():
            p.pide("medir")
            time.sleep(5)
            p.hasta("Bench", 60)
            fin = time.time() + 240
            while time.time() < fin:
                bien, t, ls, _ = p.orden("medida")
                if bien and "guardando" not in t:
                    medida.extend(ls)
                    (d / "rendimiento.txt").write_text("\n".join(ls), encoding="utf-8")
                    p.foto(d / "02_rendimiento.png")
                    f = [x.split(";") for x in ls if x.count(";") > 8][1:]
                    peor = min(f, key=lambda r: float(r[1]))
                    return f"{len(f)} sitios; IPS de {min(float(r[1]) for r in f)} a {max(float(r[1]) for r in f)}; el peor, {peor[0]}; {t}"
                time.sleep(3)
            raise Fallo("La medicion no termina")

        def partida():
            p.tecla("ESC")
            p.hasta("Main/Bench", 20)
            p.pide("nueva")
            e = p.hasta("Play", 30)
            return "posicion " + e["posicion"]

        def sitios():
            r = []
            for i, (n, x, z, g, h, c) in enumerate(SITIOS):
                p.en_partida(f"hora {h}")
                p.en_partida(f"clima {c}")
                p.en_partida(f"ir {x} {z} {g}", 30)
                time.sleep(4)
                e = p.estado()
                p.foto(d / f"1{i}_{n}.png")
                r.append(f"{n} {float(e['fps']):.1f}")
            return "IPS: " + ", ".join(r)

        def guardado():
            p.en_partida("clima 0")
            p.en_partida("ir 1300 700 0", 30)
            time.sleep(1)
            a = p.estado()["posicion"].split()
            p.en_partida("guardar 3", 20)
            p.reiniciar()
            p.hasta("Launcher", 20)
            unidad()
            p.pide("cargar")
            p.hasta("Main/Intro", 60)
            p.pide("abrir 3")
            p.en_partida("clima 0")
            b = p.estado()["posicion"].split()
            if max(abs(float(x) - float(y)) for x, y in zip(a[::2], b[::2])) > 3:
                raise Fallo(f"guardado en {a} y recuperado en {b}")
            return "guardada, placa reiniciada y recuperada en el mismo sitio"

        def aguante(estrellas=0, minutos=minutos):
            """Con `estrellas`, la policia persigue todo el rato: el peor caso de trafico, gente y sonido a la vez."""
            nombre = "persecucion" if estrellas else "aguante"
            p.en_partida(f"buscado {estrellas} fijo" if estrellas else "buscado 0")
            p.en_partida(f"conducir {minutos}")
            t0, minimo, m0 = time.time(), None, len(p.mensajes)
            with open(d / f"{nombre}.csv", "w", encoding="utf-8") as f:
                claves = ["auto_hecho", "fps", "ms_total", "ms_pico", "ms_logica", "ms_preparar", "ms_geometria", "ms_relleno", "ms_menus", "ms_espera", "detalle", "triangulos", "interna_libre", "psram_libre", "perdidas", "musica_cortes", "posicion", "hora", "estrellas", "patrullas", "agentes", "detenciones"]
                f.write(";".join(claves) + "\n")
                while True:
                    e = p.estado()
                    f.write(";".join(e.get(k, "") for k in claves) + "\n")
                    f.flush()
                    if "auto_hecho" not in e:
                        raise Fallo("La placa se ha reiniciado durante la prueba")
                    minimo = min(minimo or 1 << 30, int(e["interna_minima"]))
                    if float(e["auto_queda"]) <= 0:
                        break
                    if time.time() - t0 > minutos * 90 + 120:
                        raise Fallo(f"El recorrido se ha parado en la pantalla {e['pantalla']} tras {e['auto_hecho']} s")
                    time.sleep(min(5, max(1, minutos * 6)))
            p.foto(d / ("31_persecucion.png" if estrellas else "30_final.png"))
            (d / f"memoria_{nombre}.txt").write_text("\n".join(p.pide("memoria")), encoding="utf-8")
            malos = [x for x in p.mensajes[m0:] if re.match(r"(\x1b\[[\d;]*m)?E \(", x) or "Guru" in x or "abort()" in x]
            n = max(1, int(e["auto_imagenes"]))
            t = (f"{float(e['auto_hecho']) / 60:.1f} min, {e['auto_viajes']} viajes; {100 * int(e['auto_perdidas']) / n:.2f} % de imagenes tardias; IPS minimos {e['auto_fps_min']}; "
                 f"peor imagen {e['auto_peor_ms']} ms; memoria interna minima {minimo // 1024} KB; cortes de musica {e['musica_cortes']}")
            if "tarde_logica" in e:
                t += "; las tardias: " + ", ".join(f"{k} {e['tarde_' + k]}" for k in ("logica", "preparar", "geometria", "relleno", "menus")) + " ms"
            if malos:
                raise Fallo(t + f"; {len(malos)} mensajes de error, el primero: {malos[0]}")
            return t

        try:
            if paso("Arranque y launcher", arranque):
                paso("Datos de la placa", datos)
                paso("Tono de prueba (hay que oirlo)", lambda: p.pide("sonido") and "" or "emitido")
                if paso("Memoria USB y juego instalado", unidad):
                    paso("Velocidad de la memoria USB", usb)
                    if paso("Rendimiento en 10 sitios", medir) and paso("Partida nueva", partida):
                        paso("Capturas en seis sitios", sitios)
                        paso("Guardar, reiniciar y recuperar", guardado)
                        paso(f"Aguante: {minutos:g} minutos conduciendo", aguante)
                        paso(f"Persecucion: {min(minutos, 5):g} minutos con cinco estrellas", lambda: aguante(5, min(minutos, 5)))
        except OSError as e:
            filas.append(("Conexion con la placa", False, f"se ha cortado: {e}"))
        p.cerrar()
    donde = "SIMULADOR (no es la placa)" if simulada else "placa real"
    t = [f"# Prueba automatica en {donde}", "", f"Fecha: {datetime.datetime.now():%Y-%m-%d %H:%M}", "", "| Prueba | Resultado | Detalle |", "|---|---|---|"]
    t += [f"| {n} | {'Bien' if b else '**Fallo**'} | {r.replace('|', '/')} |" for n, b, r in filas]
    if medida:
        t += ["", "## Rendimiento", "", "```", *medida, "```"]
    t += ["", "Las capturas son la imagen calculada; el panel, el sonido y el tactil se comprueban a mano."]
    (d / "informe.md").write_text("\n".join(t) + "\n", encoding="utf-8")
    print(f"\nInforme: {d / 'informe.md'}")
    return all(b for _, b, _ in filas)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("que", choices=["detectar", "orden", "foto", "tecla", "prueba"])
    a.add_argument("valor", nargs="*")
    a.add_argument("--puerto")
    a.add_argument("--minutos", type=float, default=10)
    a.add_argument("--simulada", action="store_true", help=argparse.SUPPRESS)
    o = a.parse_args()
    puerto = o.puerto or buscar_puerto()
    if o.que == "detectar":
        for k, v in detectar(puerto).items():
            print(f"{k}: {v}")
    elif o.que == "prueba":
        sys.exit(not prueba(puerto, o.minutos, o.simulada))
    else:
        if not o.valor:
            raise Fallo("Falta el valor: mira la ayuda con -h")
        p = Placa(puerto)
        if o.que == "foto":
            print(p.foto(o.valor[0]))
        elif o.que == "tecla":
            p.tecla(o.valor[0], int(o.valor[1]) if len(o.valor) > 1 else 70)
        else:
            bien, t, ls, _ = p.orden(" ".join(o.valor), 70)
            print("\n".join(ls + [("ok " if bien else "error ") + t]))
            sys.exit(not bien)


if __name__ == "__main__":
    try:
        main()
    except Fallo as e:
        sys.exit(f"\n{e}")
