#!/bin/bash
# Fabrica los recursos del juego: ciudad.bin, comun.gp4 y audio.bin. Solo rehace lo que haya cambiado.
#   recursos.sh DIR_SALIDA
set -e; O=$(realpath -m "$1"); cd "$(dirname "$0")/.."; R=$(realpath ../../..); mkdir -p "$O/obj"
F="-std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -DGP4_NEON_GLOW -I$R/core/include -Isrc -Iherramientas"
{ echo "all: $O/ciudad.bin $O/comun.gp4 $O/audio.bin"
  L=""; for f in herramientas/{recursos,modelos,texturas}.cpp "$R"/core/src/{bake,human,model,textures,textures_world,pack,hud,pose}.cpp src/host.cpp; do b=$O/obj/$(basename "$f").o; L="$L $b"; printf '%s: %s\n\tg++ %s -MMD -c $< -o $@\n' "$b" "$f" "$F"; done
  printf '%s/recursos: %s\n\tg++ %s -o $@\n' "$O" "$L" "$L"
  L=""; for f in herramientas/auditar.cpp src/city.cpp src/host.cpp "$R"/core/src/pack.cpp; do b=$O/obj/a_$(basename "$f").o; L="$L $b"; printf '%s: %s\n\tg++ %s -MMD -c $< -o $@\n' "$b" "$f" "$F"; done
  printf '%s/auditar: %s\n\tg++ %s -o $@\n' "$O" "$L" "$L"
  printf '%s/comun.gp4: %s/recursos\n\t$< $@.tmp && mv $@.tmp $@\n' "$O" "$O"
  printf '%s/ciudad.crudo: herramientas/gen_ciudad.py herramientas/red.py\n\tpython3 $< $@ %s/mapa.png\n' "$O" "$O"
  printf '%s/ciudad.bin: %s/ciudad.crudo %s/auditar\n\tmkdir -p %s/rev && cp $< %s/rev/ciudad.bin && %s/auditar %s/rev && cp $< $@\n' "$O" "$O" "$O" "$O" "$O" "$O" "$O"
  printf '%s/audio.bin: herramientas/sonido.py src/sfx.h\n\tpython3 $< $@.tmp && mv $@.tmp $@\n' "$O"
  echo "-include \$(wildcard $O/obj/*.d)"; } > "$O/Makefile"
make -s -j"$(nproc)" -f "$O/Makefile"
