# GTA Lima City: memoria y rendimiento

**Nada de esto se ha medido en la placa.** Los tiempos son una estimación con el código máquina del ESP32-P4 en QEMU, a 2,35 ciclos por instrucción: el valor que daba las 25 imágenes por
segundo que se veían en la placa con GTA VI 1.5.2. La memoria sí es exacta: es lo que pide el programa, byte a byte. **Hasta que lo midas tú, el juego no se puede dar por optimizado.**

## Lo esencial

- **Cuatro veces más ciudad con la misma memoria:** 21.842 KB de los 22.100 pedidos. La 1.1.0, con un distrito, gastaba 21.858.
- **En los distritos nuevos, 30 imágenes por segundo** en las ocho situaciones medidas; la que menos, 29,8.
- **Lo que iba justo sigue yendo justo.** Conducir por la avenida Próceres y las persecuciones se quedan en 26,5 a 28,3, entre 0,3 y 1,7 menos que en la 1.1.0. No se ha quitado gente, carros ni detalle para disimularlo.

## Imágenes por segundo, estimadas

Todo a 400 × 240, la única resolución del juego. Para llegar a 30 hay que bajar de 33,3 ms. 180 imágenes por situación.

### Distritos nuevos

| Situación | Media, ms | Peor, ms | Por segundo | A su hora |
|---|---|---|---|---|
| Óvalo Santa Anita, al volante · Santa Anita | 26,0 | 52,1 | 30 | 100 % |
| Mercado Mayorista, al volante · Santa Anita | 25,5 | 47,4 | 30 | 100 % |
| Carretera Central en Vitarte, a pie · Ate | 32,5 | 42,0 | 30 | 99 % |
| Huaycán, a pie · Ate | 28,2 | 30,9 | 30 | 100 % |
| Salamanca, a pie · Ate | 29,9 | 33,6 | 30 | 100 % |
| Vía de Evitamiento, a fondo · El Agustino | 27,4 | 41,6 | 30 | 100 % |
| Cerro El Agustino, a pie · El Agustino | 31,4 | 37,3 | 29,8 | 97 % |
| Chosica, a pie · Lurigancho-Chosica | 27,4 | 33,5 | 30 | 100 % |

### San Juan de Lurigancho

| Situación | Media, ms | Peor, ms | Por segundo | A su hora | 1.1.0: media · por segundo |
|---|---|---|---|---|---|
| Avenida densa, a pie | 26,4 | 30,6 | 30 | 100 % | 27,1 · 30 |
| Avenida densa, al volante | 36,0 | 55,1 | **27,5** | 80 % | 35,0 · 28,1 |
| Mercado de Canto Grande | 28,3 | 33,2 | 30 | 100 % | 29,3 · 30 |
| Pasajes del barrio | 31,4 | 36,4 | 30 | 100 % | 31,2 · 30 |
| Ladera llena de casas | 30,4 | 38,7 | 30 | 100 % | 29,9 · 30 |
| Mirador de Huáscar | 31,9 | 34,1 | 30 | 100 % | 32,7 · 29,9 |
| Persecución, cinco estrellas | 36,6 | 48,5 | **27,3** | 79 % | 35,9 · 27,6 |
| A pie, cinco estrellas | 30,8 | 42,5 | **28,3** | 86 % | 27,9 · 29,8 |
| Cinemática | 28,3 | 30,2 | 30 | 100 % | 27,5 · 30 |
| A fondo por Próceres, cambiando de sector | 36,2 | 54,3 | **27,5** | 80 % | 33,4 · 29,2 |
| Guardando una vez por segundo | 31,6 | 38,3 | **29,4** | 94 % | 31,8 · 29,3 |
| Noche y lluvia, San Carlos | 27,7 | 35,2 | 30 | 99 % | 27,5 · 30 |
| Todo al máximo, avenida y cinco estrellas | 37,6 | 47,5 | **26,5** | 71 % | 36,0 · 27,5 |
| Todo al máximo, mercado | 30,1 | 33,9 | 30 | 100 % | 29,3 · 30 |

*A su hora*: imágenes que llegan a la pantalla sin repetir la anterior.

A pie y quieto, las dos versiones cuestan lo mismo. Al volante la comparación es orientativa: el carro no acaba en el mismo sitio y se ve otra cantidad de gente. En la carrera por Próceres, 1,1 ms de la
diferencia es un choque que en la 1.1.0 no ocurrió.

Si la placa sale un 10 % más lenta que la estimación, bajarán también el mirador, los pasajes, Vitarte y el cerro El Agustino.

## Memoria

| PSRAM | KB |
|---|---|
| Texturas comunes | 1.901 |
| Modelos, animaciones y paletas comunes | 2.640 |
| Geometría de casas y calles ya construidas | 4.204 |
| Páginas del mapa (10), índice por hojas (480) y vehículos cargados | 3.611 |
| Motor de dibujo: tablas de luz, triángulos y los dos lienzos | 2.474 |
| Índice fijo, vecinos, carriles y GPS | 2.246 |
| Sonido y voces | 1.238 |
| Partida, interfaz y todo lo demás | 1.999 |
| **Datos** | **20.313** |
| Programa | 1.529 |
| **Total del juego**, de 22.100 pedidos | **21.842** |

| | KB |
|---|---|
| PSRAM de la placa | 32.768 |
| Para el juego | 22.100, y sobran 258 |
| Para SunPlay OS, la pantalla, el USB y la red | 10.668 |
| Memoria interna del juego | 139, más 52 del programa, de una sola pieza |

**La pieza interna mide 53.568 bytes.** GTA VI abría con 57.696 y dejó de abrir con 69.968, así que `construir.sh` se niega a hacer un paquete que pase de 57.696. **Falta confirmarlo en la placa.**

**Fragmentación: ninguna, por diseño.** Todo se pide al arrancar; jugando no se reserva ni se suelta nada. En la prueba larga, con viajes, cargas y desconexiones, la memoria no crece ni un byte.

### Si faltara sitio

Lo que se carga tiene un hueco fijo. Cuando no cabe algo, se suelta por este orden: lo que ya nadie pide, lo más lejano del mapa abierto, las calles del destino del GPS y, lo último, lo que rodea al jugador.
Si los tiempos se alargan, el detalle automático baja primero la distancia a la que las casas tienen ventanas y la gente cuerpo entero. El suelo que se pisa no se toca nunca.

Del índice por hojas caben 480 KB. Lo peor que se puede pedir hoy, el centro con una ruta de 6,5 km, son 435.

## Carga

| | |
|---|---|
| Abrir el juego | 1,0 s de proceso, más lo que tarde en leer la memoria USB. Se ve la portada con una barra |
| Cargar un sector, sin contar la lectura | De 3 a 46 ms, repartidos en la tarea de carga. El dibujo no espera |
| Saltar a cualquier punto de la ciudad | 25 imágenes de media, menos de un segundo. La que más, 30 |
| Calcular una ruta de punta a punta | 34 imágenes como mucho, repartidas: 500 cruces por imagen |
| Lectura por sector | 195 KB como mucho, comprimidos en bloques de 64 |

## Qué se ha hecho en la 2.0.0 para que quepa

| Cambio | Efecto |
|---|---|
| El índice del mapa se carga por hojas de 1,9 km | Raíz fija: de 760 a 300 KB, con cuatro veces más ciudad. Entero, habrían sido 2,8 MB |
| El GPS busca en la red de avenidas lo que no está cargado | 107 KB fijos, mida lo que mida la ciudad |
| Las páginas densas siguen el relieve con algo menos de finura | La mayor, de 266 a 195 KB. Como hay diez a la vez, 700 KB |
| El relieve se hunde por vértices, no por casillas | Desaparecen las rendijas por las que se veía el cielo junto a ríos y solares. Mismo coste, y también arregla San Juan de Lurigancho |
| Saber de un vistazo si hay un puente cerca | Los choques no cuestan más donde no hay puentes, que es casi siempre |

Lo de versiones anteriores sigue: tres niveles de casa, de gente y de tráfico; lo que da la espalda no se pinta; el minimapa se dibuja en dos imágenes.

## Medirlo en la placa

*Configuración → Rendimiento → Banco de pruebas*. Ocho situaciones: avenida, mercado, pasajes, a fondo, cerro, persecución, en corro y choques. Tarda minuto y medio y deja `banco.txt` junto a las partidas, con
imágenes por segundo, media, peor, memoria libre y coste de cada parte. **Mándame ese archivo**: es lo que hace falta para afinar de verdad. Con F3 se ve lo mismo mientras juegas, también en los distritos nuevos.

Repetir la estimación, unos seis minutos:

```
LENTO=235 CALOR=300 N=180 sunplay/apps/gta-lima-city/sim/qemu/qemu.sh /tmp/m solo "0 1 2 3 4 5 6 7 8 9 10 11 14 15 28 29 30 31 32 33 34 35"
python3 sunplay/apps/gta-lima-city/sim/qemu/cadencia.py /tmp/m
sunplay/apps/gta-lima-city/sim/qemu/qemu.sh /tmp/m memoria
```
