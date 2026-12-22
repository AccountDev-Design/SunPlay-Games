# Convierte la salida de cache.c en milisegundos: cache.py ADDR2LINE ELF CARPETA SITIO...
# Los ciclos por fallo son SUPUESTOS (el fabricante no publica medidas); se dan tres hipotesis.
import collections, os, subprocess, sys
a2l, elf, out = sys.argv[1:4]
MHZ, DUAL = 360, 1.75
HIP = {'optimista': (1.05, 12, 14, 45), 'media': (1.15, 14, 20, 75), 'pesimista': (1.3, 18, 28, 120)}  # CPI base, L2MEM, L2, PSRAM
FASE = ['logica', 'preparar', 'geometria', 'relleno', 'menus']
pcs, pags = collections.Counter(), collections.Counter()
print('sitio;' + ';'.join(HIP) + ';  media por fases (ms);  fallos a PSRAM por imagen')
for s in sys.argv[4:]:
    p = os.path.join(out, 'r' + s, 'cache.txt')
    if not os.path.exists(p): print(s, 'sin datos'); continue
    lin = open(p).read().split('\n'); n = max(1, int(lin[0].split()[1])); fila = {}
    for l in lin[2:]:
        c = l.split()
        if not c: continue
        if c[0] == 'pc': pcs[int(c[1], 16)] += int(c[2]) / n
        elif c[0] == 'pag': pags[int(c[1], 16)] += int(c[2]) / n
        else: fila[int(c[0])] = [int(x) / n for x in c[1:]]
    def ms(f, h):
        cpi, i, l2, dr = HIP[h]; ins, slow, i1, i2, d1, d2, d3, wb = fila[f]
        c = ins * cpi + slow * 12 + (i1 + d2) * l2 + d1 * i + (i2 + d3 + wb * .5) * dr
        return c / MHZ / 1000 / (DUAL if f in (2, 3) else 1)
    print('%s;%s;  %s;  %s' % (s, ';'.join('%.1f' % sum(ms(f, h) for f in range(5)) for h in HIP), ' '.join('%s %.1f' % (FASE[f], ms(f, 'media')) for f in range(5)), ' '.join('%s %d' % (FASE[f], fila[f][6] + fila[f][3]) for f in range(5))))
keys = list(pcs)
r = subprocess.run([a2l, '-f', '-C', '-a', '-e', elf] + [hex(k) for k in keys], capture_output=True, text=True).stdout.split('\n')
fn = collections.Counter()
for i in range(0, len(r) - 2, 3): fn[r[i + 1][:60] + ' ' + r[i + 2].split('/')[-1].split(' ')[0]] += pcs[int(r[i], 16)]
k = len(sys.argv) - 4
print('\ndonde se falla (por imagen)')
for f, n in fn.most_common(25): print('%7d %s' % (n / k, f))
