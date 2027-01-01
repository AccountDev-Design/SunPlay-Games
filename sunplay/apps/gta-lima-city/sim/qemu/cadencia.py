#!/usr/bin/env python3
"""Que se ve en la pantalla, no solo cuanto tarda cada imagen: cadencia.py CARPETA [ESCENA ...]      (tras qemu.sh CARPETA solo "ESCENA ...")

Repite con los tiempos estimados lo que hacen SunPlay OS y firmware/components/placa/board.cpp: la pantalla refresca a 60,5 Hz, cada imagen se queda dos
refrescos, el PPA la copia cuando el framebuffer oculto queda libre, y el juego no toca una imagen que se esta copiando. Una imagen que no llega a su
refresco se paga entera: 16,5 ms mas con la anterior delante. Eso es lo que se nota como un tiron.
UNA=1: un solo bloque de imagen, como a 800 x 480 o en la 1.5.2. PPA=8: lo que tarda el chip en copiarla, en ms; es un SUPUESTO, solo se sabe en la placa.
"""
import os, sys
R = 1000 / (34e6 / (576 * 976))
PPA, UNA = float(os.environ.get("PPA", 8)), os.environ.get("UNA") == "1"
def corre(img):                                  # img: (antes, despues) de cada una. Devuelve cuantos refrescos se queda en pantalla
    t, flip, copiado, dura = 0.0, -R * 2, 0.0, []
    antes = 0.0
    for a, b in img:
        t += a
        if UNA: t = max(t, copiado)              # se dibuja donde aun esta la anterior: hay que esperar a que la suelte
        t += b
        t = max(t, copiado)                      # Screen::show: no hay dos en camino
        ini = max(t, antes, flip + R * .001 + R)  # la tarea de pantalla la recoge tras cambiar la anterior, y espera un refresco
        copiado = ini + PPA
        k = max(copiado, flip + 2 * R - 1e-6)
        nuevo = -(-k // R) * R
        dura.append(round((nuevo - flip) / R))
        antes = flip = nuevo
    return dura[2:]
def leer(d, e):
    p = os.path.join(d, "r" + e, "salida.txt")
    q = [l.strip().split(";") for l in open(p, errors="ignore")]
    return next((x[1] for x in q if x[0] == "FILA"), "?"), [(float(x[1]), float(x[2])) for x in q if x[0] == "IMG"]
if __name__ == "__main__":
    if len(sys.argv) < 2: sys.exit(__doc__)
    d = sys.argv[1]
    es = sys.argv[2:] or sorted((x[1:] for x in os.listdir(d) if x[0] == "r" and x[1:].isdigit()), key=int)
    print("%-34s %7s %7s %7s %7s   %s" % ("situacion", "media", "p95", "peor", "IPS", "imagenes a su hora"))
    for e in es:
        n, i = leer(d, e)
        if len(i) < 10: print(n, "sin datos"); continue
        w = sorted(a + b for a, b in i); c = corre(i)
        print("%-34s %7.1f %7.1f %7.1f %7.1f   %5.1f %%" % (n[:34], sum(w) / len(w), w[int(len(w) * .95)], w[-1], 1000 / R * len(c) / sum(c), 100 * sum(x == 2 for x in c) / len(c)))
