#!/usr/bin/env python3
"""Junta las salidas de qemu.sh en una tabla: comparar.py ETIQUETA=salida.txt [ETIQUETA=salida.txt ...]

Son estimaciones con el codigo maquina del P4 en QEMU, no medidas de la placa. Las imagenes por segundo se limitan a 30, que es el ritmo
de la pantalla. El menu y la presentacion no cuentan en las medias.
"""
import re, sys
def leer(f):
    d = {}
    for l in open(f, errors="ignore"):
        q = l.strip().split(";")
        if len(q) == 12 and re.match(r"\d+x\d+$", q[1]): d[q[0]] = q
    return d
R = [(a.split("=", 1)[0], leer(a.split("=", 1)[1])) for a in sys.argv[1:]]
if not R: sys.exit(__doc__)
K = list(R[0][1])
print("media · peor, en ms".ljust(30), *[n.rjust(14) for n, _ in R])
for k in K: print(k[:29].ljust(30), *[(f"{r[k][2]}·{r[k][3]}" if k in r else "falta").rjust(14) for _, r in R])
for n, r in R:
    s = [k for k in K if k in r and k not in ("menu principal", "presentacion")]
    if not s: continue
    m = [float(r[k][2]) for k in s]
    print(f"{n:12s} {len(s)} escenas: media {sum(m)/len(m):.1f} ms, {sum(min(30, 1000/x) for x in m)/len(m):.1f} ips; la peor escena {max(m):.1f} ms, {min(30, 1000/max(m)):.1f} ips; "
          f"la peor imagen {max(float(r[k][3]) for k in s):.1f} ms; caben en 33,3 ms {sum(x <= 33.3 for x in m)}; detalle {sum(float(r[k][11]) for k in s)/len(s):.2f}")
