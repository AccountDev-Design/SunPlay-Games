# GTA VI The Single Edition: hacia los 30 estables

Versión 1.7.0. Mismo juego, misma gente, mismo tráfico y misma policía, con el motor reorganizado. La historia, las misiones y los diálogos no se tocan.

**Nada de esto se ha probado en la placa.** Los tiempos salen de QEMU con 2,35 ciclos por instrucción, el valor que da las 25 imágenes por segundo que
veías con la 1.5.2 ([22](22_gta_vi_resolucion_global.md)). Son estimaciones: lo que vale es comparar una columna con la otra.

> **La 1.7.0 no abría en la placa** («No hay memoria»). La 1.7.1 lo corrige sin tocar el rendimiento: está en [Memoria](#memoria).

## Resultado, a 400 × 240

- **Sin persecución, las nueve escenas salen a su hora siempre**, también la de máxima gente y tráfico.
- **Con cinco estrellas, todavía no.** A pie casi: entre el 95 y el 97 % de las imágenes. En los tres peores casos se queda en 25-27 por segundo; antes, 19-21.

| Escena | 1.6.0, ms: media · peor | 1.7.0, ms: media · peor | Imágenes por segundo | A su hora |
|---|---|---|---|---|
| Centro | 23,2 · 30,7 | 21,1 · 30,6 | 30 → 30 | 100 → 100 % |
| Ciudad residencial | 35,9 · 44,4 | 28,1 · 44,5 | 27,5 → **30** | 80 → **100 %** |
| Sierra, mirador | 23,6 · 30,2 | 21,2 · 26,6 | 30 → 30 | 100 → 100 % |
| Al volante por el centro | 29,9 · 38,8 | 25,3 · 35,2 | 30 → 30 | 100 → 100 % |
| Al volante, autopista | 29,1 · 36,4 | 24,1 · 37,8 | 30 → 30 | 100 → 100 % |
| Suburbio | 31,2 · 37,5 | 27,0 · 32,4 | 30 → 30 | 99 → **100 %** |
| Tráfico intenso | 30,9 · 40,4 | 25,7 · 37,7 | 29,7 → **30** | 96 → **100 %** |
| Paseo de la playa, multitud | 24,5 · 33,0 | 20,9 · 28,7 | 30 → 30 | 100 → 100 % |
| **Gente y tráfico al máximo**, residencial | 39,6 · 53,5 | 30,1 · 41,3 | 25,2 → **30** | 60 → **100 %** |
| **Cinco estrellas** | | | | |
| A pie | 40,1 · 46,7 | 31,5 · 37,6 | 24,9 → 29,5 | 57 → 95 % |
| A pie, paseo lleno | 40,8 · 47,8 | 31,7 · 36,8 | 24,4 → 29,7 | 52 → 97 % |
| Al volante, todo al máximo | 43,2 · 52,5 | 34,1 · 44,0 | 23,2 → 28,9 | 39 → 90 % |
| Al volante | 46,8 · 56,2 | 36,8 · 43,8 | 21,4 → 26,8 | 23 → 75 % |
| Residencial, todo al máximo | 53,0 · 63,6 | 39,3 · 44,9 | 18,8 → 25,4 | 6 → 62 % |
| Noche y lluvia, todo al máximo | 52,0 · 63,3 | 38,8 · 46,9 | 19,2 → 25,0 | 22 → 58 % |

*A su hora*: imágenes que llegan a la pantalla sin que se repita la anterior. Una suelta de 40 ms no se nota si las de al lado son cortas, porque hay dos
imágenes en juego; por eso puede haber 100 % con picos por encima de 33,3. Lo calcula `sim/qemu/cadencia.py`.

En las de cinco estrellas la prueba te mantiene vivo 25 segundos con ocho o diez agentes a dos pasos. Jugando, eso dura menos.

| Otras resoluciones, media de seis escenas en ms | 1.6.0 | 1.7.0 |
|---|---|---|
| 320 × 192 | 31,8 | 26,4 |
| 640 × 384 | 60,3 | 47,5 |
| 800 × 480 | 63,7 | 58,0 |

## Qué lo frenaba

De la escena más cara, repartiendo todo el trabajo de los dos núcleos:

| Parte | Peso | Qué pasaba |
|---|---|---|
| Pintar | 60 % | Se pintan 97.000 puntos, casi ninguno dos veces, pero a **69 instrucciones cada uno**. No era pintar: era preparar triángulos y filas |
| Geometría | 18 % | Vértices repetidos: hasta 1.023 en un cuerpo de 417 sitios |
| Simulación y preparar | 15 % | Repartida en decenas de funciones. Destacaban el tráfico y quién se aparta de los coches |
| Sonido | 4 % | Hasta 15 sonidos a la vez |
| Esperas | — | Un núcleo parado mientras el otro simulaba: unos 3 ms |

La P4 no tiene una GPU que dibuje triángulos: todo lo de arriba lo hacen los dos núcleos. Las esperas a la PSRAM apenas cambian con esta versión.

## Qué se ha hecho

| Cambio | Dónde | Efecto estimado |
|---|---|---|
| **Imágenes encadenadas.** Mientras un núcleo simula, el otro ya pinta la imagen que se acaba de preparar | `game/opt/bucle` | 1,5-2 ms |
| **Caras de cuatro lados.** Dos triángulos que son mitades de lo mismo se transforman, se descartan y se pintan de una vez. Se buscan al cocinar los modelos | `core/cuadra.h`, `gfx.cpp`, `relleno.cpp` | Un 15-18 % menos de relleno |
| **Charcos de luz sumados.** Farolas y faros que se pisan se suman primero en una cuadrícula y se aplican una vez | `Gfx::enfoca` | La mitad de su coste, de noche |
| Sombras, luces y halos por bloques de 2 × 2 | `relleno.cpp` | Entre un 30 y un 50 % de cada uno |
| Texturas que dan la vuelta solas, una lectura para dos puntos donde están ampliadas y una división por fila | `relleno.cpp` | 1-2 ms |
| Lo que ya está tapado en las puntas de una fila se quita antes de calcular nada | `relleno.cpp` | 0,6 ms |
| Vértices repetidos: se transforman una vez, y en la gente se sueldan las normales casi iguales | `bake.cpp`, `recursos.cpp` | Un 12 % de la geometría de la gente, y 300 KB menos |
| Tráfico, vecinos y policía miran solo lo que tienen cerca; las piernas se doblan solo a quien se ve | `traffic`, `crowd`, `people` | 1 ms |
| Mezcla de sonido en dos vueltas cortas | `audio.cpp` | 0,3 ms de un núcleo |

Lo que cambia a la vista: los agentes a más de 24 metros que llevan solo la porra, y los vecinos agachados a más de 9, usan la figura que ya usaba el
resto de la calle. Un arma en la mano se dibuja siempre. Todo lo demás es casi igual: menos del 0,5 % de los puntos con un cambio visible en 60 vistas.

![Arriba, 1.6.0; abajo, 1.7.0](img/gta_vi_rendimiento.jpg)

*Arriba, 1.6.0; abajo, 1.7.0.*

**A cambio:** la imagen sale a la pantalla cuando acaba la simulación de la siguiente, unos 3-5 ms más tarde. No es una imagen entera de retraso.

### Probado y descartado

| Idea | Por qué no |
|---|---|
| Franjas de imagen el doble de altas | No cambia nada |
| Preguntar bloque a bloque si algo se ve | Cuesta más de lo que evita |
| Compilar con el perfil de ejecución (PGO) | Un 1 %, a cambio de 550 KB |
| Árboles a media lectura de textura | Más caros y peores a la vista |
| Acercar más la bruma | Medio milisegundo en una escena y nada en las otras |

## Qué queda

En las persecuciones al máximo faltan entre 1 y 6 ms. Ya no hay un culpable: el coste está repartido entre los agentes a dos pasos, el suelo, los
edificios del fondo y la geometría, y cada idea nueva da menos del 1 %. Lo siguiente que podría dar un salto son las instrucciones vectoriales del P4
para pintar varios puntos a la vez. QEMU no las tiene, así que hace falta la placa para probarlas.

Si quieres 30 también ahí, hoy por hoy, **320 × 192**.

## Memoria

| Memoria | 1.6.0 | 1.7.0 | 1.7.1 |
|---|---|---|---|
| **PSRAM en total**, de 22.100 KB pedidos | 22.068 KB | 21.791 KB | **21.809 KB** |
| **Interna del módulo**, de una sola pieza | 57.696 bytes | 69.968 bytes | **51.776 bytes** |
| Interna que pide después: pilas y datos | 54 KB | 56 KB | 56 KB |
| Interna, bloque de dibujo, reservado por el sistema | 225 KB | 225 KB | 225 KB |

**Qué pasó con la 1.7.0.** Al repartir el relleno en más funciones, su código en la memoria interna creció 12 KB. Ese segmento se pide de una pieza al
abrir el juego, y en la placa no la había. El simulador no lo vio porque no imita cuánta memoria interna queda libre.

**Qué hace la 1.7.1.** Saca de ahí 18 KB: las funciones que ni en su peor escena llegan al 1,5 % del tiempo y tres tablas de poco uso (la curva de
color, el texto de la ayuda y el del banco de pruebas). Las que hacen el trabajo no se han movido. Mismas instrucciones por imagen y mismos tiempos en
las seis escenas repetidas, y lo mismo con el modelo de cachés. `construir.sh` se para ahora si el segmento pasa de lo que ocupaba en la 1.6.0.

## Pruebas

| Prueba | Resultado |
|---|---|
| Las 20 pruebas del juego y las 8 de la policía | Bien |
| Las tareas a la vez con el reparto nuevo, con detector de carreras | 0 carreras |
| Detector de errores de memoria: menús, diálogos, multitud, policía y resolución | 0, tras corregir los de abajo |
| Campaña entera jugada por el robot, 28 veces | Termina **21**. Con la 1.6.0, 18; con la 1.5.2, 20 |
| El módulo de verdad, cargado por SunPlay OS en QEMU | Bien: arranca, juega, guarda y sale |
| Instalar la 1.7.0 sobre la 1.6.0 | Bien |
| Datos de la historia, misiones y diálogos | Sin un solo cambio |
| Formato de partidas y ajustes | No se ha tocado |
| GTA Retro P4 y NEON REQUIEM | Idénticos byte a byte |

**La campaña.** Las siete que no acaban: cinco en la última misión (cuatro detenciones y una huida), una en la que el robot se queda en un atasco y una en
la que solo falta grabar «Está bien. Me rindo.», que ya faltaba antes.

**Fallos encontrados y corregidos, dos de ellos anteriores:** un agente inconsciente se quedaba con la pistola en la mano al bajar el nivel de fuerza; y
una patrulla sin calle asignada leía fuera de una tabla al pedir ruta.

**Sin repetir:** las seis horas de juego seguidas y la batería con el ahorro forzado.

## En la placa, en este orden

0. **Con la 1.7.1: que abra.** Si no, apunta el mensaje entero: si dice cuántos KB hay libres, ese número es el que hace falta.

1. A 400 × 240, con el medidor en *Detallado* (F3), apunta imágenes por segundo en la ciudad residencial, al volante por el centro y en el paseo de la playa.
   **Es lo que más falta me hace.** Si con la 1.6.0 veías 25 en alguna, compara esa misma.
2. Cinco estrellas, a pie y en coche, de día y de noche con lluvia.
3. Mueve la cámara deprisa y conduce: fíjate en si notas los mandos más lentos que antes.
4. De noche, los charcos de luz de farolas y faros: sin cortes ni parpadeos.
5. Sombras de coches y personas junto a la cámara y en los bordillos.
6. Entra y sale de menús, mapa y locales varias veces: sin imágenes a medias al cambiar.
7. Radio, motor, sirenas y una conversación a la vez: sin cortes.
8. Sal del juego y vuelve a abrirlo dos o tres veces, también tras usar el Wi-Fi: la memoria interna queda más repartida.

## Para medirlo otra vez

```
cd sunplay/apps/gta-vi-single
LENTO=235 CALOR=300 N=180 sim/qemu/qemu.sh /tmp/m solo "0 3 5 7 8 11 14 19"
LENTO=235 CALOR=750 N=180 sim/qemu/qemu.sh /tmp/m solo "20 22 23 24 25 26 27"
python3 sim/qemu/cadencia.py /tmp/m 0 3 5 7 8 11 14 19 20 22 23 24 25 26 27
```
