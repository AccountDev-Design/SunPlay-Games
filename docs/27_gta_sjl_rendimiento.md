# GTA San Juan de Lurigancho Stories: memoria y rendimiento

**Nada de esto se ha medido en la placa.** Los tiempos son una estimación con el código máquina del ESP32-P4 en QEMU, a 2,35 ciclos por instrucción: el
valor que daba las 25 imágenes por segundo que se veían en la placa con GTA VI 1.5.2. Tu placa puede dar otra cosa.

## Imágenes por segundo, estimadas

Todo a 400 × 240, la única resolución del juego. Para llegar a 30 hay que bajar de 33,3 ms. 180 imágenes por situación.

| Situación | Media, ms | Peor, ms | Por segundo | A su hora | 1.0.0: media, por segundo |
|---|---|---|---|---|---|
| Avenida densa, a pie | 27,1 | 31,8 | 30 | 100 % | 28,0 · 30 |
| Avenida densa, al volante | 35,0 | **41,4** | **28,1** | 85 % | 30,9 · 30 |
| Mercado de Canto Grande | 29,3 | 33,6 | 30 | 100 % | 29,1 · 30 |
| Pasajes del barrio | 31,2 | 35,4 | 30 | 100 % | 30,5 · 30 |
| Ladera llena de casas | 29,9 | 34,2 | 30 | 100 % | 29,9 · 30 |
| Mirador de Huáscar | 32,7 | 36,1 | 29,9 | 98 % | 32,0 · 30 |
| Persecución, cinco estrellas | 35,9 | **43,7** | **27,6** | 81 % | 30,7 · 30 |
| A pie, cinco estrellas | 27,9 | 36,0 | 29,8 | 97 % | 28,2 · 30 |
| Cinemática | 27,5 | 30,4 | 30 | 100 % | 27,2 · 30 |
| A fondo por Próceres, cambiando de sector | 33,4 | **51,9** | 29,2 | 93 % | 29,4 · 30 |
| Guardando una vez por segundo | 31,8 | 39,1 | 29,3 | 94 % | 28,7 · 30 |
| Noche y lluvia, San Carlos | 27,5 | 35,3 | 30 | 99 % | 24,9 · 30 |
| Todo al máximo, avenida y cinco estrellas | 36,0 | **44,3** | **27,5** | 80 % | 30,7 · 30 |
| Todo al máximo, mercado | 29,3 | 34,1 | 30 | 100 % | 29,7 · 30 |

*A su hora*: imágenes que llegan a la pantalla sin repetir la anterior. Una suelta de 45 ms no se nota si las de al lado son cortas.

**Va más justo que la 1.0.0.** Tres situaciones bajan de 30, las tres en carro junto a la estación Santa Rosa. Allí hay ahora una estación de verdad y se ven 97
personas donde antes se veían 30. No se ha quitado gente, carros ni detalle para compensarlo. Si la placa sale un 10 % más lenta que la estimación, bajarán
también el mirador y los pasajes.

| De una imagen, al volante por la avenida | ms |
|---|---|
| Pintar | 15,7 |
| Geometría | 7,3 |
| Simulación: tráfico, gente, policía | 6,5 |
| Indicadores, minimapa y texto | 3,0 |
| Preparar la escena | 2,5 |

## Memoria

| PSRAM | KB |
|---|---|
| Modelos, texturas y animaciones comunes | 4.541 |
| Casas y calles ya construidas | 4.246 |
| Páginas del mapa y vehículos cargados | 3.176 |
| Motor de dibujo: tablas de luz, triángulos y los dos lienzos | 2.474 |
| Sonido y voces | 1.285 |
| Índice del distrito, vecinos, carriles y GPS | 3.936 |
| Partida, interfaz y todo lo demás | 702 |
| **Datos** | **20.360** |
| Programa | 1.498 |
| **Total**, de 22.100 pedidos | **21.858** |

**Memoria interna: 139 KB, más 52 del programa, que tienen que salir de una sola pieza.** Es la causa más probable
de «No hay memoria para el juego» en la 1.0.0: pedía 71.392 bytes seguidos. Ahora pide 53.584. GTA VI abría con 57.696 y dejó de abrir con 69.968, así que `construir.sh` se niega a hacer un paquete que
pase de 57.696. **Falta confirmarlo en la placa.**

Todo se pide al arrancar: jugando no se reserva ni se suelta nada, así que no puede fragmentarse. No hay ningún lienzo de 800 × 480: el chip amplía el de
400 × 240 al enviarlo.

## Qué se ha hecho para que quepa

| Cambio | Efecto estimado |
|---|---|
| No pintar lo que tapan las franjas de las cinemáticas | 36,8 → 30,4 ms |
| Mallas de tamaño variable, en vez de huecos iguales | Todas las casas caben; antes faltaban algunas |
| Tres niveles de casa, de gente y de tráfico | Sin esto no hay juego |
| Juntar los nudos de cada cruce y dejar de enviar carros a una avenida parada | De 8 sitios con carros clavados, a 2 de 16 |
| 1.1.0: el minimapa vectorial se dibuja en dos imágenes, 15 veces por segundo | Indicadores: 5,9 → 3,0 ms |
| 1.1.0: las piezas de cada malla, agrupadas por zonas de 20 m | Geometría, al volante: 8,8 → 7,9 ms |
| 1.1.0: lo que da la espalda se descarta por su grosor real, no por la esfera que lo envuelve | 7,9 → 7,3 ms, con los mismos triángulos en pantalla |

## Medirlo en la placa

*Configuración → Rendimiento → Banco de pruebas*. Ocho situaciones: avenida, mercado, pasajes, a fondo, cerro, persecución, en corro y choques. Tarda minuto y
medio y deja `banco.txt` junto a las partidas, con imágenes por segundo, media, peor, memoria libre y coste de cada parte. **Mándame ese archivo**: es lo que
hace falta para afinar de verdad.

Repetir la estimación:

```
LENTO=235 CALOR=300 N=180 sunplay/apps/gta-sjl-stories/sim/qemu/qemu.sh /tmp/m solo "0 1 2 3 4 5 6 7 8 9 10 11 14 15"
python3 sunplay/apps/gta-sjl-stories/sim/qemu/cadencia.py /tmp/m
```
