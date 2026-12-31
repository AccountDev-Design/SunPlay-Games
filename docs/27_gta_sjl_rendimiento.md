# GTA San Juan de Lurigancho Stories: memoria y rendimiento

**Nada de esto se ha medido en la placa.** Los tiempos son una estimación con el código máquina del ESP32-P4 en QEMU, a 2,35 ciclos por instrucción: el
valor que daba las 25 imágenes por segundo que se veían en la placa con GTA VI 1.5.2. Tu placa puede dar otra cosa.

## Imágenes por segundo, estimadas

Todo a 400 × 240, la única resolución del juego. Para llegar a 30 hay que bajar de 33,3 ms. 180 imágenes por situación.

| Situación | Media, ms | Peor, ms | Por segundo | A su hora |
|---|---|---|---|---|
| Avenida densa, a pie | 28,0 | 32,4 | 30 | 100 % |
| Avenida densa, al volante | 30,9 | **47,4** | 30 | 100 % |
| Mercado de Canto Grande | 29,1 | 33,5 | 30 | 100 % |
| Pasajes del barrio | 30,5 | 35,4 | 30 | 100 % |
| Ladera llena de casas | 29,9 | 36,3 | 30 | 100 % |
| Mirador de Huáscar | 32,0 | 35,4 | 30 | 100 % |
| Persecución, cinco estrellas | 30,7 | **43,6** | 30 | 100 % |
| A pie, cinco estrellas | 28,2 | 32,8 | 30 | 100 % |
| Cinemática | 27,2 | 30,4 | 30 | 100 % |
| A fondo por Próceres, cambiando de sector | 29,4 | **44,1** | 30 | 98,9 % |
| Guardando una vez por segundo | 28,7 | 33,3 | 30 | 100 % |
| Noche y lluvia, San Carlos | 24,9 | 30,8 | 30 | 100 % |
| Todo al máximo, avenida y cinco estrellas | 30,7 | 38,5 | 30 | 100 % |
| Todo al máximo, mercado | 29,7 | 33,7 | 30 | 100 % |

*A su hora*: imágenes que llegan a la pantalla sin repetir la anterior. Una suelta de 45 ms no se nota si las de al lado son cortas.

**Va justo.** En todas las situaciones el detalle de lo lejano está ya en su mínimo automático: no queda margen. Si la placa sale un 10 % más lenta que la
estimación, el mirador, los pasajes y la avenida bajarán de 30.

| De una imagen media | ms |
|---|---|
| Pintar | 14 |
| Geometría | 6 |
| Simulación: tráfico, gente, policía | 5 |
| Indicadores, minimapa y texto | 2,3 |
| Preparar la escena | 2 |
| Sonido, en su tarea | 1 |
| Cargar sectores, en su tarea | 0,2 de media, 12 el peor |

## Memoria

| PSRAM | KB |
|---|---|
| Modelos, texturas y animaciones comunes | 4.318 |
| Casas y calles ya construidas | 4.203 |
| Páginas del mapa y vehículos cargados | 3.151 |
| Motor de dibujo: tablas de luz, triángulos y los dos lienzos | 2.450 |
| Sonido y voces | 1.285 |
| Índice del distrito, vecinos, carriles y GPS | 3.892 |
| Partida, interfaz y todo lo demás | 738 |
| **Datos** | **20.037** |
| Programa | 1.390 |
| **Total**, de 22.100 pedidos | **21.427** |

GTA VI 1.7.0 usa 21.791. Interna: 139 KB, más 70 del programa. Se pide toda al arrancar: jugando no se reserva ni se suelta nada, así que no puede fragmentarse. No hay
ningún lienzo de 800 × 480: el chip amplía el de 400 × 240 al enviarlo.

## Qué se ha hecho para que quepa

| Cambio | Efecto estimado |
|---|---|
| No pintar lo que tapan las franjas de las cinemáticas | 36,8 → 30,4 ms |
| Mallas de tamaño variable, en vez de huecos iguales | Todas las casas caben; antes faltaban algunas |
| Tres niveles de casa, de gente y de tráfico | Sin esto no hay juego |
| Juntar los nudos de cada cruce y dejar de enviar carros a una avenida parada | De 8 sitios con carros clavados, a 2 de 16 |

## Medirlo en la placa

*Configuración → Rendimiento → Banco de pruebas*. Ocho situaciones: avenida, mercado, pasajes, a fondo, cerro, persecución, en corro y choques. Tarda minuto y
medio y deja `banco.txt` junto a las partidas, con imágenes por segundo, media, peor, memoria libre y coste de cada parte. **Mándame ese archivo**: es lo que
hace falta para afinar de verdad.

Repetir la estimación:

```
LENTO=235 CALOR=300 N=180 sunplay/apps/gta-sjl-stories/sim/qemu/qemu.sh /tmp/m solo "0 1 2 3 4 5 6 7 8 9 10 11 14 15"
python3 sunplay/apps/gta-sjl-stories/sim/qemu/cadencia.py /tmp/m
```
