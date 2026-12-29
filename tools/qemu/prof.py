# Resume un perfil de QEMU por funcion y por linea: prof.py ADDR2LINE ELF muestras.bin [fuente]
import sys, struct, subprocess, collections
a2l, elf, raw = sys.argv[1:4]
data = open(raw, 'rb').read(); pcs = collections.Counter(struct.unpack('<%dI' % (len(data) // 4), data)); tot = sum(pcs.values()); keys = list(pcs)
out = subprocess.run([a2l, '-f', '-C', '-i', '-a', '-e', elf] + [hex(k) for k in keys], capture_output=True, text=True).stdout.split('\n')
fn, ln = collections.Counter(), collections.Counter(); cur = None; chain = []
def flush():
    if cur is None or not chain: return
    n = pcs[cur]; fn[chain[-1][0].split('(anonymous namespace)::')[-1][:70]] += n; ln[chain[0][1].split('/')[-1].split(' ')[0]] += n
i = 0
while i < len(out):
    if out[i].startswith('0x'): flush(); cur = int(out[i], 16); chain = []; i += 1; continue
    if i + 1 < len(out) and out[i]: chain.append((out[i], out[i + 1])); i += 2; continue
    i += 1
flush()
print('por funcion'); [print('%5.1f%% %s' % (100 * n / tot, f)) for f, n in fn.most_common(int(sys.argv[5]) if len(sys.argv) > 5 else 34)]
print('por linea'); 
for f, n in ln.most_common(int(sys.argv[4]) if len(sys.argv) > 4 else 45): print('%5.1f%% %s' % (100 * n / tot, f))
