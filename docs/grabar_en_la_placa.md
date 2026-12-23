# Grabar el juego y probarlo en la placa

Guía para la primera vez, en orden. Nada de esto se ha hecho todavía: el juego
funciona en simulación y el firmware compila, pero **ninguna parte se ha probado
en la placa**.

> Grabar sustituye el firmware actual (por ejemplo, FlexOS) y sus ajustes.
> `grabar.py` hace antes una copia completa de los 16 MB y pide confirmación.

## Qué hace falta

| Cosa | Detalle |
|---|---|
| Este repositorio en el PC | Rama `claude/kind-ptolemy-wojtxg` (`git pull`, o *Code → Download ZIP* en GitHub) |
| Python 3.8 o más | `pip install esptool pyserial` |
| Memoria USB en **FAT32** con tabla **MBR** | 100 MB libres. NTFS, exFAT y GPT no sirven: el launcher lo detecta y lo explica |
| Adaptador USB-C a USB-A | Uno por cada dispositivo que no sea USB-C |
| Teclado y ratón USB | El receptor del K400+ cuenta como los dos |
| Altavoz pequeño, en el conector de altavoz de la placa | Opcional |

Si la memoria está en otro formato, formatéala tú desde el PC, después de copiar
lo que tenga: formatear lo borra todo. Ni el juego ni las herramientas formatean
nunca. Con bloques de 32 KB lee más deprisa.

**Los dos conectores USB-C.** Uno es el *lento*: al enchufarlo al PC aparece como
puerto COM. El otro es el *rápido*: ahí va siempre la memoria.

## Paso 1. Preparar la memoria USB (en el PC)

```
python tools/preparar_usb.py
```

Enseña las memorias que encuentra, con capacidad, formato y espacio libre;
eliges una, escribes `si` y copia el juego (77 MB) a la carpeta `gp4`. No toca
nada más. Después comprueba lo escrito.

Para probar también el instalador de la placa, usa
`python tools/preparar_usb.py --paquete`: copia un único `GTARETRO.PKG` y la
instalación se hace desde el launcher.

## Paso 2. Grabar

Conecta el PC al conector lento.

```
python tools/grabar.py
```

1. Copia los 16 MB actuales a `copias/placa_FECHA.bin`. Tarda unos minutos.
   Guarda ese archivo.
2. Pide que escribas `si`. Sin eso no escribe nada.
3. Graba `firmware/bin/gta-retro-p4.bin` y se queda mostrando los mensajes de la
   placa, que también guarda en `resultado_placa.txt`.

Para volver a lo que había:
`python tools/grabar.py --restaurar copias/placa_FECHA.bin`

## Paso 3. Primera prueba, con el PC conectado

PC en el conector lento y memoria en el rápido. Sin teclado: los menús se manejan
**tocando la pantalla**.

| # | Qué hacer | Qué debería pasar |
|---|---|---|
| 1 | Encender | Launcher con "Conectada" e "Instalación correcta" en verde |
| 2 | Si copiaste el paquete: *Instalar el juego* | Barra de progreso, verificación y "Instalación correcta" |
| 3 | *Prueba de la placa* | Lista de datos: unidad, táctil "sí", sonido "sí", errores 0 |
| 4 | Tocar las cuatro esquinas | La cruz sale debajo del dedo |
| 5 | *Sonido* | Un tono de un segundo |
| 6 | *Velocidad USB* | Más de 1,5 MB/s y "Suficiente para el juego" |
| 7 | *Patrón de imagen* | Marco rojo entero, colores correctos y la barra blanca sin partirse |
| 8 | *Volver* y *Medir rendimiento* | 90 segundos de recorridos y una tabla de tiempos |

El paso 8 es **la medida que decide**: dice si la placa llega a 30 imágenes por
segundo. Se guarda sola en `gp4/rendimiento.txt`, dentro de la memoria.

## Paso 4. Jugar con teclado y ratón

El conector lento se necesita para el teclado, así que el PC se desconecta.

1. Apaga la placa. Deja la memoria en el conector rápido y pon el receptor del
   teclado en el lento.
2. Alimenta la placa. Con los dos conectores ocupados hace falta un **cable OTG en
   Y** (con entrada de 5 V) o la batería. No metas 5 V por dos sitios a la vez.
3. Enciende. En *Prueba de la placa* tienen que salir el nombre del teclado y el
   ratón, y verse las teclas que pulsas.
4. *Jugar*: la primera vez se ve la introducción (Espacio la salta) y después el
   menú.

**Si no funcionan los dos a la vez**, prueba el plan B: en *Prueba de la placa*
cambia *Modo* a *hub* y conecta memoria y teclado a un concentrador **con
alimentación propia**, en el conector rápido. La memoria irá a 1 MB/s como mucho y
los edificios tardarán más en aparecer.

## Paso 5. Lista de comprobación

| Prueba | Cómo | Bien si |
|---|---|---|
| Introducción | Dejarla entera una vez | Imagen y música sin cortes; el siguiente inicio va directo al menú |
| Imagen | Girar la cámara despacio y muy deprisa, a pie y en coche | Sin parpadeos, rayas ni cortes horizontales |
| Carga de la ciudad | Cruzarla en coche a tope, del faro al monte | Sin parones; ningún hueco en el suelo |
| Noche y lluvia | Jugar un día completo (24 minutos) | Las luces cambian sin saltos |
| Sonido | Coche, bocina, pasos, lluvia, música | Sin chasquidos ni silencios |
| Guardar | *Pausa → Guardar*, apagar de golpe, *Continuar* | Vuelve al mismo sitio |
| Corte al guardar | Quitar la corriente justo al guardar, tres veces | Siempre queda una partida que se puede cargar |
| Desconexión | Sacar la memoria jugando y volver a ponerla | Pausa, aviso, y sigue donde estaba |
| Criminalidad y policía | Lista en [10](10_criminalidad.md#pruebas-físicas-pendientes) | Persecuciones fluidas y detención completa |
| Aguante | Una hora seguida | Sin reinicios; la placa caliente pero no quema |

F3 enseña el medidor de rendimiento mientras juegas.

## Qué mandarme después

1. `gp4/rendimiento.txt`, de la memoria USB.
2. `resultado_placa.txt`, de la carpeta del proyecto.
3. Una foto de *Prueba de la placa* y otra de cualquier cosa que se vea mal.

Con eso se ajusta el detalle, se corrige lo que falle y se cierran las fases que
dependen de la placa.

## Si algo no sale bien

| Síntoma | Causa probable | Qué hacer |
|---|---|---|
| `requires chip revision in range [v1.0 - v1.99]` | La placa lleva un ESP32-P4 v3 | No fuerces la grabación: hace falta otra compilación (dos líneas de `firmware/sdkconfig.defaults`) |
| El PC no conecta | No entra en modo de grabación | Mantén BOOT, pulsa RESET, suelta BOOT y repite |
| Pantalla negra | Falló el arranque de la pantalla o la PSRAM | `python tools/grabar.py --ver`, pulsa RESET y copia los mensajes |
| Se reinicia una y otra vez | Falta de corriente o un fallo al arrancar | Fuente de 5 V y 2 A. El launcher dice el motivo del último reinicio |
| "No hay sitio para el motor" | Memoria interna troceada | Copia los mensajes del puerto serie |
| Imagen boca abajo | Sentido de giro del panel | Cambiar `ROTATION_ANGLE_270` por `90` en `firmware/components/placa/board.cpp` |
| Imagen desplazada o con rayas | Tiempos del panel de ese lote | Foto y mensajes del puerto serie |
| La placa no ve la memoria | Formato, conector o corriente | Mira el aviso del launcher; prueba el otro conector y otra memoria |
| Hay teclado con el PC conectado, pero no sin él | Solo se busca al encender | Conecta el teclado antes de encender, o pulsa RESET |
| No hay sonido | Códec o altavoz | *Prueba de la placa* dice en qué paso falló |
| Menos de 30 imágenes por segundo | La placa es más lenta que la estimación | *Configuración gráfica → Calidad: rápida*, y manda `rendimiento.txt` |

## A mano, sin `grabar.py`

```
esptool --chip esp32p4 --port COM5 read_flash 0 0x1000000 copia.bin
esptool --chip esp32p4 --port COM5 write_flash 0x0 firmware/bin/gta-retro-p4.bin
```

El binario es único y va en la dirección **0x0**, no en 0x10000.

El medidor gráfico de la fase 2, que no necesita USB, sigue disponible con
`python tools/grabar.py --benchmark`. Sirve para separar un problema de pantalla
de uno de USB o de memoria.
