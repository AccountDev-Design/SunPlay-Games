#!/bin/bash
# El paquete de verdad en SunPlay OS simulado: una memoria USB que solo lleva el .spg, un teclado y un raton, los tres a la vez.
# Lo detecta, lo instala en la propia memoria, lo abre, juega, pierde y recupera la memoria, guarda desde el sistema y sale.
#   sim/consola/probar.sh [PAQUETE.spg] [CARPETA_DE_CAPTURAS]      antes: construir.sh y make -C sim consola
set -e; D=$(cd "$(dirname "$0")/../.." && pwd); R=$(cd "$D/../../.." && pwd)
V=$(python3 -c "import json;print(json.load(open('$D/manifest.json'))['version'])"); P=$(realpath "${1:-$R/build/gta-vi-single-edition-$V.spg}"); T=$(mktemp -d); F=${2:-$T/fotos}; mkdir -p "$T/int" "$T/usb0" "$F"; F=$(realpath "$F")
cp "$P" "$T/usb0/"
"${CONSOLA:-$R/build/sim_vi/consola}" "$T" \
  espera 3500 elige "Instalar o agregar juego" espera 700 foto "$F/1_detectado.png" tecla intro espera 400 tecla intro espera 6000 foto "$F/2_instalado.png" tecla intro espera 900 estado \
  elige Jugar espera 8000 tecla esc espera 1500 foto "$F/3_menu.png" estado tecla intro espera 4500 tecla esc espera 2500 foto "$F/4_partida.png" \
  raton 500 200 espera 100 raton 640 220 tecla w tecla w tecla w estado \
  quitar 1 espera 900 foto "$F/5_sin_memoria.png" estado poner 1 espera 1800 estado tecla intro espera 2500 foto "$F/6_recuperado.png" estado \
  tecla esc espera 700 tecla arriba tecla arriba tecla intro espera 500 tecla abajo tecla intro espera 1500 \
  menu espera 700 elige "Guardar partida" espera 2500 foto "$F/7_guardado.png" elige "Salir al menú principal" espera 700 elige "No guardar" espera 2500 foto "$F/8_fuera.png" estado | tee "$T/salida.txt"
estados=$(grep -o "juego [0-9]" "$T/salida.txt" | tr -d 'jueo g\n'); echo "estados del juego: $estados"
mal=0
[ "$estados" = "02244220" ] || [ "$estados" = "0224420" ] || { echo "FALLO: se esperaba parado, jugando, jugando, en pausa sin memoria, en pausa, jugando y parado"; mal=1; }
grep -q "mal uso [1-9]" "$T/salida.txt" && { echo "FALLO: el sistema ha visto un mal uso de la pantalla"; mal=1; }
grep -q "no esta:" "$T/salida.txt" && mal=1
ls "$T"/int/SunPlay/partidas/*/gta-vi-single-edition/partidas/ranura0.sav > /dev/null || { echo "FALLO: no hay partida guardada"; mal=1; }
[ $mal = 0 ] && echo OK || echo MAL
exit $mal
