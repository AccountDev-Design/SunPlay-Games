#!/usr/bin/env python3
"""Crea bench/expected_crc.h con la huella de las imagenes calculadas en QEMU.
La placa repite las mismas tomas y compara. Uso: crc_table.py DIR_SALIDA_QEMU"""
import sys, zlib, pathlib
d = pathlib.Path(sys.argv[1])
rows = []
for a in ("small", "medium", "dense"):
    rows.append("    {" + ", ".join(f"0x{zlib.crc32((d / f'p4_{a}_{s}.565').read_bytes()):08X}" for s in ("hero", "orbit", "whip", "street", "overview")) + "},")
out = pathlib.Path(__file__).resolve().parent.parent / "bench" / "expected_crc.h"
out.write_text("#pragma once\n// Generado por tools/crc_table.py a partir de la simulacion RISC-V. No editar.\n#include <cstdint>\nnamespace gp4 {\nconstexpr uint32_t kExpectedCrc[3][5] = {\n" + "\n".join(rows) + "\n};\n}  // namespace gp4\n")
print(out)
