# Grabar el benchmark en la placa

> Grabar sustituye el firmware actual de la placa y sus ajustes guardados. Haz
> primero la copia de seguridad.

## Con el PC (recomendado)

```
pip install esptool pyserial
python tools/grabar.py
```

1. Busca el puerto. Si hay varios, pregunta cuál.
2. Copia los 16 MB actuales a `copias/placa_FECHA.bin`. Tarda unos minutos.
3. Pide que escribas `si`. Sin eso no se escribe nada.
4. Graba `firmware/bin/gta-retro-p4-fase2.bin` y muestra los mensajes de la placa,
   que también guarda en `resultado_placa.txt`.

Restaurar: `python tools/grabar.py --restaurar copias/placa_FECHA.bin`

## A mano

```
esptool --chip esp32p4 --port COM5 read_flash 0 0x1000000 copia.bin
esptool --chip esp32p4 --port COM5 write_flash 0x0 firmware/bin/gta-retro-p4-fase2.bin
```

El binario es único y va en la dirección **0x0**, no en 0x10000.

## Qué se ve

| Momento | Pantalla |
|---|---|
| Arranque | "Preparando..." unos segundos |
| Unos dos minutos | La calle, con cinco recorridos de cámara en tres densidades |
| Final | Dos páginas que se alternan cada 12 s: tiempos y detalle |
| Al tocar | Cámara libre: arrastrar gira, arriba a la derecha cambia la densidad, arriba a la izquierda vuelve |

Los números van en verde hasta 33,3 ms (30 FPS), en ámbar hasta 45 ms y en rojo
por encima.

## Si algo no sale bien

| Síntoma | Causa probable | Qué hacer |
|---|---|---|
| `requires chip revision in range [v1.0 - v1.99]` | La placa lleva un ESP32-P4 v3 | No fuerces la grabación. Hace falta otra compilación (cambian dos líneas de `sdkconfig.defaults`) |
| No conecta | No entra en modo de grabación | Mantén BOOT, pulsa RESET, suelta BOOT y repite |
| Pantalla negra con mensajes por serie | Falló un paso de la pantalla | Copia la línea `placa: ...`, que dice cuál |
| Imagen boca abajo | Sentido de giro | Cambiar `ROTATION_ANGLE_270` por `90` en `firmware/components/placa/board.cpp` |
| Imagen desplazada o con rayas | Tiempos del panel de ese lote | Una foto y el mensaje serie |
| "Imagen: revisar pagina 2" | Alguna toma no coincide con la simulada | Una foto de la página 2 y de la escena |
