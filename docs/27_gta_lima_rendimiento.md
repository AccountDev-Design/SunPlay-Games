# GTA Lima City: memoria y rendimiento

**Nada de esto se ha medido en la placa.** Los tiempos son una estimación con el código máquina del ESP32-P4 en QEMU, a 2,35 ciclos por instrucción: el valor que daba las 25 imágenes por
segundo que se veían en la placa con GTA VI 1.5.2. La memoria sí es exacta: es lo que pide el programa, byte a byte. **Hasta que lo midas tú, el juego no se puede dar por optimizado.**

## Lo esencial

- **Cuatro distritos más, en la misma memoria:** 22.067 KB de los 22.100 pedidos. **Queda muy justo: sobran 33 KB**, y en la 2.0.0 sobraban 258. El próximo distrito obliga a recortar antes: [cómo](#si-faltara-sitio).
- **En el Cercado, el Rímac, San Martín de Porres y La Victoria, 30 imágenes por segundo** en las diez situaciones medidas, también con todo al máximo y cinco estrellas.
- **Lo que iba justo sigue yendo justo.** La avenida Próceres y las persecuciones se quedan entre 27,1 y 29,3: lo mismo o algo mejor que en la 2.0.0. No se ha quitado gente, carros ni detalle para disimularlo.

## Imágenes por segundo, estimadas

Todo a 400 × 240, la única resolución del juego. Para llegar a 30 hay que bajar de 33,3 ms. 180 imágenes por situación.

### Lima centro, nuevo en la 3.0.0

| Situación | Media, ms | Peor, ms | Por segundo | A su hora |
|---|---|---|---|---|
| Plaza Mayor, a pie · Cercado | 29,1 | 34,7 | 30 | 100 % |
| Jirón de la Unión, a pie · Cercado | 23,4 | 39,0 | 30 | 100 % |
| Avenida Abancay, al volante · Cercado | 27,5 | 33,0 | 30 | 100 % |
| Alfonso Ugarte, a fondo · Cercado | 30,8 | 40,7 | 30 | 100 % |
| Todo al máximo, Abancay y cinco estrellas · Cercado | 28,0 | 37,3 | 30 | 100 % |
| Rímac antiguo, a pie · Rímac | 24,5 | 32,1 | 30 | 100 % |
| Cerro San Cristóbal, a pie · Rímac | 23,5 | 28,3 | 30 | 100 % |
| Avenida Perú, al volante · San Martín de Porres | 26,8 | 38,5 | 30 | 100 % |
| Gamarra, a pie · La Victoria | 21,6 | 28,8 | 30 | 100 % |
| Bajo la estación Miguel Grau · La Victoria | 25,8 | 33,0 | 30 | 100 % |

### Distritos del este

| Situación | Media, ms | Peor, ms | Por segundo | A su hora |
|---|---|---|---|---|
| Óvalo Santa Anita, al volante · Santa Anita | 26,6 | 52,6 | 30 | 100 % |
| Mercado Mayorista, al volante · Santa Anita | 25,0 | 46,2 | 30 | 100 % |
| Carretera Central en Vitarte, a pie · Ate | 31,6 | 42,3 | 30 | 98 % |
| Huaycán, a pie · Ate | 28,3 | 31,2 | 30 | 100 % |
| Salamanca, a pie · Ate | 30,7 | 35,4 | 30 | 100 % |
| Vía de Evitamiento, a fondo · El Agustino | 27,3 | 39,5 | 30 | 100 % |
| Cerro El Agustino, a pie · El Agustino | 31,6 | 37,5 | 29,8 | 97 % |
| Chosica, a pie · Lurigancho-Chosica | 27,8 | 34,4 | 30 | 100 % |

### San Juan de Lurigancho

| Situación | Media, ms | Peor, ms | Por segundo | A su hora | 2.0.0: media · por segundo |
|---|---|---|---|---|---|
| Avenida densa, a pie | 27,0 | 32,4 | 30 | 100 % | 26,4 · 30 |
| Avenida densa, al volante | 34,8 | 42,4 | **28,6** | 88 % | 36,0 · 27,5 |
| Mercado de Canto Grande | 28,4 | 33,2 | 30 | 100 % | 28,3 · 30 |
| Pasajes del barrio | 31,5 | 36,6 | 30 | 100 % | 31,4 · 30 |
| Ladera llena de casas | 30,4 | 38,8 | 30 | 100 % | 30,4 · 30 |
| Mirador de Huáscar | 31,9 | 34,2 | 30 | 100 % | 31,9 · 30 |
| Persecución, cinco estrellas | 36,1 | 47,0 | **27,4** | 79 % | 36,6 · 27,3 |
| A pie, cinco estrellas | 30,2 | 43,5 | **28,3** | 86 % | 30,8 · 28,3 |
| Cinemática | 28,0 | 30,5 | 30 | 100 % | 28,3 · 30 |
| A fondo por Próceres, cambiando de sector | 33,4 | 50,5 | **29,3** | 94 % | 36,2 · 27,5 |
| Guardando una vez por segundo | 32,3 | 47,8 | **29,3** | 93 % | 31,6 · 29,4 |
| Noche y lluvia, San Carlos | 26,1 | 35,6 | 30 | 99 % | 27,7 · 30 |
| Todo al máximo, avenida y cinco estrellas | 36,6 | 43,9 | **27,1** | 77 % | 37,6 · 26,5 |
| Todo al máximo, mercado | 30,2 | 34,4 | 30 | 100 % | 30,1 · 30 |

*A su hora*: imágenes que llegan a la pantalla sin repetir la anterior.

A pie y quieto, las dos versiones cuestan lo mismo. Al volante la comparación es orientativa: el carro no acaba en el mismo sitio y se ve otra cantidad de gente.

Si la placa sale un 10 % más lenta que la estimación, bajarán también el mirador, los pasajes, Vitarte, Alfonso Ugarte y el cerro El Agustino.

## Memoria

| PSRAM | KB |
|---|---|
| Texturas comunes | 1.901 |
| Modelos, animaciones y paletas comunes | 2.640 |
| Geometría de casas y calles ya construidas | 4.224 |
| Páginas del mapa (10), índice por hojas (480) y vehículos cargados | 3.611 |
| Motor de dibujo: tablas de luz, triángulos y los dos lienzos | 2.474 |
| Índice fijo, vecinos, carriles y GPS | 2.417 |
| Sonido y voces | 1.238 |
| Partida, interfaz y todo lo demás | 1.999 |
| **Datos** | **20.504** |
| Programa | 1.563 |
| **Total del juego**, de 22.100 pedidos | **22.067** |

| | KB |
|---|---|
| PSRAM de la placa | 32.768 |
| Para el juego | 22.100, y sobran 33 |
| Para SunPlay OS, la pantalla, el USB y la red | 10.668 |
| Memoria interna del juego | 139, más 53 del programa, de una sola pieza |

**La pieza interna mide 53.840 bytes.** GTA VI abría con 57.696 y dejó de abrir con 69.968, así que `construir.sh` se niega a hacer un paquete que pase de 57.696. **Falta confirmarlo en la placa.**

**Fragmentación: ninguna, por diseño.** Todo se pide al arrancar; jugando no se reserva ni se suelta nada. En la prueba larga, con viajes, cargas y desconexiones, la memoria no crece ni un byte.

### Si faltara sitio

Lo que se carga tiene un hueco fijo. Cuando no cabe algo, se suelta por este orden: lo que ya nadie pide, lo más lejano del mapa abierto, las calles del destino del GPS y, lo último, lo que rodea al jugador.
Si los tiempos se alargan, el detalle automático baja primero la distancia a la que las casas tienen ventanas y la gente cuerpo entero. El suelo que se pisa no se toca nunca.

Para el próximo distrito hará falta sitio. Por orden de lo que menos se nota: el plano general del mapa, de 96 a 128 m por punto (36 KB); los nombres de la raíz, que se pueden leer al abrir el mapa (34 KB); y la red de
avenidas en dos niveles, que es lo que quita el problema de raíz.

Del índice por hojas caben 480 KB. Lo peor que se puede pedir hoy, el centro con una ruta de 6,5 km, son 435.

## Carga

| | |
|---|---|
| Abrir el juego | 1,0 s de proceso, más lo que tarde en leer la memoria USB. Se ve la portada con una barra |
| Cargar un sector, sin contar la lectura | De 3 a 46 ms, repartidos en la tarea de carga. El dibujo no espera |
| Saltar a cualquier punto de la ciudad | 25 imágenes de media, menos de un segundo. La que más, 30 |
| Calcular una ruta de punta a punta | 34 imágenes como mucho, repartidas: 500 cruces por imagen |
| Lectura por sector | 195 KB como mucho, comprimidos en bloques de 64 |

## Qué se ha hecho en la 3.0.0 para que quepa

| Cambio | Efecto |
|---|---|
| Las curvas de la red de avenidas se guardan de punto a punto, en dos bytes, y cada avenida en 16 y no en 20 | La raíz baja de 524 a 452 KB |
| Los trozos lejanos se agrupan en lotes más grandes | Un 6 % menos de memoria por barrio, y menos que mirar al dibujar |
| Si lo lejano no cabe, se suelta lo que está más al fondo, ya en la niebla, y se vuelve a intentar | Antes se quedaba un hueco en el horizonte hasta irse de allí. Solo pasa en lo más denso de San Juan de Lurigancho |
| Al viajar lejos, el mapa lejano de donde estabas se suelta en el acto | El de la llegada ya no espera dos segundos |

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

Repetir la estimación, unos ocho minutos:

```
LENTO=235 CALOR=300 N=180 sunplay/apps/gta-lima-city/sim/qemu/qemu.sh /tmp/m solo "0 1 2 3 4 5 6 7 8 9 10 11 14 15 28 29 30 31 32 33 34 35 36 37 38 39 40 41 42 43 44 45"
python3 sunplay/apps/gta-lima-city/sim/qemu/cadencia.py /tmp/m
sunplay/apps/gta-lima-city/sim/qemu/qemu.sh /tmp/m memoria
```
