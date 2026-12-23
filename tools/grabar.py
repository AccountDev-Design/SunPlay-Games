#!/usr/bin/env python3
"""Graba GTA Retro P4 en la placa GUITION JC4880P443C, con copia de seguridad previa.

    pip install esptool pyserial
    python tools/grabar.py                     copia de seguridad + grabar el juego
    python tools/grabar.py --sin-copia         volver a grabar sin repetir la copia (tiene que existir una)
    python tools/grabar.py --sunplay           grabar SunPlay OS (sunplay/bin/sunplay-os.bin) en vez del juego
    python tools/grabar.py --benchmark         grabar el medidor grafico de la fase 2 en vez del juego
    python tools/grabar.py --ver               solo mostrar lo que dice la placa
    python tools/grabar.py --restaurar F.bin   volver al firmware anterior
    (en todos: --puerto COM5 si no lo encuentra solo)

Grabar SUSTITUYE lo que haya en la placa y sus ajustes (las partidas estan en la memoria USB). Por eso antes se copian los 16 MB
completos a copias/, y no se escribe nada sin que respondas "si".
"""
import argparse
import datetime
import pathlib
import subprocess
import sys

RAIZ = pathlib.Path(__file__).resolve().parent.parent
BIN = RAIZ / "firmware" / "bin"
FLASH = 0x1000000  # 16 MB


def buscar_puerto():
    from serial.tools import list_ports
    puertos = [p for p in list_ports.comports() if p.vid is not None]
    if not puertos:
        sys.exit("No encuentro ninguna placa por USB. Conecta el cable o usa --puerto COMx")
    for i, p in enumerate(puertos):
        print(f"  [{i}] {p.device}  {p.description}")
    if len(puertos) == 1:
        return puertos[0].device
    return puertos[int(input("Numero de puerto: "))].device


def esptool(puerto, *args):
    orden = [sys.executable, "-m", "esptool", "--chip", "esp32p4", "--port", puerto, "--baud", "921600", *args]
    print(">", " ".join(orden[1:]), flush=True)
    if subprocess.call(orden):
        sys.exit("esptool ha fallado: no se ha seguido adelante.\n"
                 "Prueba a mantener BOOT, pulsar RESET y soltar BOOT, y repite la orden.")


def confirmar(texto):
    if o.si:
        return print(f"{texto} Confirmado con --si.")
    if input(f"{texto} Escribe 'si' para continuar: ").strip().lower() not in ("si", "sí"):
        sys.exit("Cancelado. No se ha escrito nada.")


def monitor(puerto, segundos=None):
    import serial
    import time
    fin = time.time() + segundos if segundos else float("inf")
    print("--- Mensajes de la placa (Ctrl+C para salir) ---")
    with open(RAIZ / "resultado_placa.txt", "ab") as f:
        f.write(f"\n=== {datetime.datetime.now():%Y-%m-%d %H:%M:%S} ===\n".encode())
        try:
            while time.time() < fin:  # al reiniciarse la placa el puerto desaparece un momento: se vuelve a abrir
                try:
                    s = serial.Serial(None, 115200, timeout=1)
                    s.port, s.dtr, s.rts = puerto, False, False  # abrir el puerto no debe reiniciar la placa
                    s.open()
                    with s:
                        while time.time() < fin:
                            d = s.read(256)
                            f.write(d)
                            f.flush()
                            print(d.decode("utf-8", "replace"), end="", flush=True)
                except (serial.SerialException, OSError):
                    time.sleep(.5)
        except KeyboardInterrupt:
            print("\nGuardado en resultado_placa.txt")


a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
a.add_argument("--puerto")
a.add_argument("--ver", action="store_true")
a.add_argument("--benchmark", action="store_true")
a.add_argument("--sunplay", action="store_true")
a.add_argument("--sin-copia", action="store_true")
a.add_argument("--si", action="store_true", help="no pregunta: solo si el dueno de la placa ya ha dicho que si")
a.add_argument("--segundos", type=float, help="deja de escuchar pasado este tiempo")
a.add_argument("--restaurar", type=pathlib.Path, metavar="COPIA")
o = a.parse_args()
puerto = o.puerto or buscar_puerto()

if o.ver:
    monitor(puerto, o.segundos)
elif o.restaurar:
    if not o.restaurar.is_file() or o.restaurar.stat().st_size != FLASH:
        sys.exit("Esa copia no existe o no ocupa 16 MB exactos: no se usa.")
    confirmar(f"Se va a sustituir TODO lo que hay en la placa por {o.restaurar.name}.")
    esptool(puerto, "write_flash", "0x0", str(o.restaurar))
else:
    binario = RAIZ / "sunplay" / "bin" / "sunplay-os.bin" if o.sunplay else BIN / ("gta-retro-p4-fase2.bin" if o.benchmark else "gta-retro-p4.bin")
    if not binario.is_file():
        sys.exit(f"Falta {binario}")
    copias = RAIZ / "copias"
    if o.sin_copia:
        if not [c for c in copias.glob("placa_*.bin") if c.stat().st_size == FLASH]:
            sys.exit("Aun no hay ninguna copia completa en copias/: la primera vez hazlo sin --sin-copia.")
    else:
        copia = copias / f"placa_{datetime.datetime.now():%Y%m%d_%H%M%S}.bin"
        copia.parent.mkdir(exist_ok=True)
        print("Paso 1 de 2: copia de seguridad de los 16 MB (unos minutos)")
        esptool(puerto, "read_flash", "0", hex(FLASH), str(copia))
        if copia.stat().st_size != FLASH:
            sys.exit("La copia salio incompleta: no se graba nada.")
        print(f"Copia guardada en {copia}")
    confirmar(f"Se va a SUSTITUIR el firmware actual de la placa por {binario.name}.")
    esptool(puerto, "write_flash", "0x0", str(binario))
    if o.segundos != 0:
        monitor(puerto, o.segundos)
