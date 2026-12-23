#!/bin/bash
# El cargador de modulos, con codigo maquina del P4 dentro de QEMU.
#   1. Un modulo C++ completo se carga en tres parejas de direcciones y funciona en todas.
#   2. Reubicar da byte a byte lo mismo que volver a enlazar en la direccion nueva.
set -e; cd "$(dirname "$0")/../.."; T=${1:-../build/spx}; mkdir -p "$T"; T=$(realpath "$T")
X=${CROSS:-$(ls -d /opt/esp/tools/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-}; export CROSS=$X
MOD=${2:-}; if [ -z "$MOD" ]; then sdk/compilar.sh "$T/m.spx" "$T/o" tests/spx/modulo.cpp; MOD=$T/o/modulo.elf; cp "$T/m.spx" "$T/usar.spx"; else python3 tools/spx.py "$MOD" "$T/usar.spx"; fi
python3 - "$T" "$MOD" "$X" <<'P'
import re, struct, subprocess, sys
sys.path.insert(0, "tools")
import spx
T, elf, X = sys.argv[1:]
mk = open(elf.replace("modulo.elf", "Makefile")).read()
cmd = re.search(r"modulo\.elf: .*\n\t(.*)", mk).group(1).replace("$(EXTRA)", "-Wl,--defsym=SPX_BIG_BASE=0x48123000 -Wl,--defsym=SPX_FAST_BASE=0x4ff57000").replace("$@", T + "/otro.elf")
subprocess.run(cmd, shell=True, check=True, stderr=subprocess.DEVNULL)
def load(p):
    m = spx.convert(open(p, "rb").read()); h = struct.unpack_from("<IHHHHII4I4IIIIII", m)
    seg = [bytearray(m[h[10]:h[10] + h[8]]), bytearray(m[h[14]:h[14] + h[12]])]
    return h, seg, struct.unpack_from(f"<{h[16]}I", m, h[15])
a, sa, ra = load(elf); b, sb, rb = load(T + "/otro.elf")
d = [b[7] - a[7], b[11] - a[11], 0]
for r in ra:
    s, k, t, o = r >> 31, r >> 29 & 3, r >> 27 & 3, r & 0x7FFFFFF
    v = struct.unpack_from("<I", sa[s], o)[0] + d[t] - (d[s] if k == 2 else 0)
    struct.pack_into("<I", sa[s], o, v & 0xFFFFFFFF)
bad = [(s, i) for s in (0, 1) for i in range(len(sa[s])) if sa[s][i] != sb[s][i]]
print(f"reubicado = reenlazado: {'si' if not bad and ra == rb else 'NO'} ({len(ra)} reubicaciones, {len(sa[0]) + len(sa[1])} bytes)")
sys.exit(bool(bad) or ra != rb)
P
[ -n "$2" ] && exit 0
F="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu++2b -O2 -fno-rtti -fno-exceptions -fno-threadsafe-statics -I. -Isdk/include"
cat > "$T/file.S" <<A
.section .data
.balign 16
.globl spx_file
spx_file: .incbin "$T/usar.spx"
.balign 4
.globl spx_file_size
spx_file_size: .word $(stat -c %s "$T/usar.spx")
A
${X}g++ $F -nostartfiles -T ../tools/qemu/virt.ld -Wl,--no-warn-rwx-segments ../tools/qemu/start.S ../tools/qemu/rt.cpp "$T/file.S" tests/spx/qemu.cpp os/games/spx.cpp os/base/crc.cpp tests/spx/texto.cpp -o "$T/qemu.elf" 2>&1 | { grep -i "error\|undefined" || true; }
timeout 60 qemu-system-riscv32 -M virt -m 512M -cpu rv32 -nographic -bios none -kernel "$T/qemu.elf" | tr -d '\r' | tee "$T/salida.txt"; grep -q '^OK' "$T/salida.txt"
