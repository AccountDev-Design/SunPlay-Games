# GTA VI The Single Edition: lo lejano, la resolución y las conversaciones privadas

Qué trae la versión 1.5.1: los vehículos y los peatones lejanos miran hacia donde van, la resolución se elige entre siete, y solo se escribe
en pantalla lo que se le dice al jugador. Y la 1.5.2: 800 × 480 cuesta un 28 % menos, con la misma imagen, la misma gente y el mismo
tráfico. **Los 30 a 800 × 480 están en 6 de las 12 escenas, no en todas.**

La historia, las misiones, los diálogos y el guardado no se tocan en ninguna de las dos.

> **Cambia en la 1.6.0:** la resolución elegida vale para todo, también la letra y los menús, y la ampliación la hace el chip cuando puede. Lo de
> esta página sobre la interfaz a 800 × 480 describe la 1.5.2. Lo actual está en [22](22_gta_vi_resolucion_global.md).

**Nada de esto se ha probado en la placa.** Las imágenes y los recuentos son del simulador. Los tiempos salen de QEMU: son
estimaciones, no medidas.

## Vehículos y peatones lejanos

![Cada fila es el mismo giro: el modelo completo, la figura lejana de la 1.5.0 y la de la 1.5.1](img/gta_vi_lejos.png)

**La causa.** De lejos no se dibuja el modelo, sino una imagen suya hecha desde el lado que toca. Solo se guarda media vuelta: la otra media es
la misma imagen en espejo. El programa elegía el espejo al revés. Un coche que iba hacia la derecha enseñaba el morro a la izquierda, y visto
en tres cuartos salía en la diagonal contraria. A los peatones les pasaba lo mismo: parecían andar hacia atrás.

El movimiento siempre fue correcto. Por eso, al acercarse y pasar al modelo completo, se veían bien.

| Comprobación | 1.5.0 | 1.5.1 |
|---|---|---|
| Vehículos: vistas al revés, 12 clases desde 22 ángulos | **262 de 264** | **0** |
| Personas: vistas al revés, andando y corriendo | 74 de 132 | 0 |
| Diferencia media con el modelo completo, vehículos | 85 | 60 |
| Puntos de vista de un vehículo · de quien anda | 9 · 5 | 17 · 9 |
| Tráfico ligero que avanza de lado, en marcha por cuatro barrios | 0,00 % del tiempo | 0,03 % |
| Peatones ligeros que no miran hacia donde andan | 0,53 % | 0,25 % |

Además:

- El eje trasero de los vehículos lejanos sigue al delantero, como ya hacían los cercanos. En las curvas no se deslizan.
- Quien se da la vuelta primero gira y luego anda. Quien acompaña a otro ya no se desplaza de lado para alcanzar su sitio.
- De lejos la simulación avanza cada dos o cuatro imágenes. Entre medias, la posición se adelanta por donde iba: ya no van a tirones.

### Cuatro niveles de detalle

| Nivel | Vehículos | Personas | Cómo se dibuja |
|---|---|---|---|
| 0 | Hasta 11 m | Hasta 8 m | Modelo completo: puertas, golpes, ruedas, cara y manos |
| 1 | Hasta 46 m | Hasta 14 m | Modelo simplificado, con la misma postura y orientación |
| 2 | Hasta 95 m | Hasta 55 m | Figura, con el paso y los colores de cada uno |
| 3 | Más allá | Más allá | Figura mínima. Su vida avanza cada dos o cuatro imágenes |

- Las distancias son las de 800 × 480. Con menos resolución se acortan hasta el 62 %, porque todo se ve más pequeño y sobran triángulos.
- Hay un 7 % de holgura en cada frontera: nadie va y viene de un nivel a otro.
- Al cambiar de nivel, la altura y la anchura varían como mucho dos puntos de pantalla.
- **No hay menos gente ni menos tráfico** que en la 1.5.0.

## Resolución

![El selector y tres de las siete resoluciones](img/gta_vi_resolucion.jpg)

*Configuración → Pantalla → Resolución.* Se marca una, y no cambia nada hasta *Aplicar*. *Cancelar* la descarta y *Volver a la anterior*
deshace el último cambio. La activa sale siempre arriba. El cambio es inmediato, sin reiniciar, y se guarda.

- **Llena la pantalla y no deforma nada.** Las siete son de 5:3, como la pantalla, y se amplían igual a lo ancho y a lo alto.
- **Sin filtros que emborronen.** Cada punto del mundo ocupa la misma superficie. Solo se mezclan los puntos de pantalla que caen entre dos.
- **La interfaz y los subtítulos son siempre de 800 × 480**, iguales punto a punto a cualquier resolución.
- **Nada la cambia sola:** ni la calidad, ni *Restaurar valores* de Gráficos, ni la falta de tiempo. *Restaurar todo de fábrica* sí la
  devuelve a 400 × 240.
- Cambiarla no pide memoria. Quien tuviera *Fluida* o *Nítida* sigue en 400 × 240 o en 800 × 480.

La ampliación la hace el programa y no el chip de imagen de la placa: ese trabaja en pasos de 1/16, y con 360, 480 y 600 dejaría bandas.

## Rendimiento estimado

Código máquina del P4 en QEMU, 1,7 ciclos por instrucción a 360 MHz. **No es una medida de la placa.** El presupuesto para 30 imágenes por
segundo es de 33,3 ms, y 30 es el ritmo de la pantalla: por encima no se sube. El detalle lejano se ajusta solo, como al jugar.

| Resolución | 1.5.1, media | 1.5.2, media | Imágenes por segundo de media | La peor escena | La peor imagen | Escenas dentro de 33,3 ms |
|---|---|---|---|---|---|---|
| 320 × 192 | 23,2 ms | 22,4 ms | 30,0 → 30,0 | 27,9 → 27,9 ms, 30,0 ips | 30,7 ms | 12 → 12 de 12 |
| 360 × 216 | 25,5 ms | 24,4 ms | 30,0 → 30,0 | 31,2 → 29,7 ms, 30,0 ips | 32,0 ms | 12 → 12 de 12 |
| **400 × 240, la de fábrica** | 25,5 ms | 24,1 ms | 30,0 → 30,0 | 31,1 → 29,3 ms, 30,0 ips | 32,4 ms | 12 → 12 de 12 |
| 480 × 288 | 33,3 ms | 30,8 ms | 28,4 → 29,1 | 40,9 → 37,3 ms, 26,8 ips | 40,5 ms | 7 → 8 de 12 |
| 600 × 360 | 43,6 ms | 39,0 ms | 23,3 → 26,0 | 52,0 → 47,0 ms, 21,3 ips | 51,1 ms | 0 → 3 de 12 |
| 640 × 384 | 47,2 ms | 41,9 ms | 21,5 → 24,5 | 56,1 → 50,1 ms, 20,0 ips | 54,6 ms | 0 → 0 de 12 |
| **800 × 480** | 49,7 ms | 36,0 ms | 20,6 → 26,6 | 61,7 → 46,1 ms, 21,7 ips | 52,7 ms | 0 → 6 de 12 |

- **30 imágenes por segundo caben a 320 × 192, 360 × 216 y 400 × 240**, con todas las imágenes a tiempo.
- **800 × 480 llega a 30 en la mitad de las escenas.** En la ciudad residencial, al volante, en la sierra y con mucha gente se queda entre 22 y 24.
  En la 1.5.1 no llegaba en ninguna: entre 16 y 24.
- **800 × 480 va ahora mejor que 600 × 360 y que 640 × 384**, porque lee la textura una vez cada cuatro puntos y no hay que ampliar. Esas dos
  se conservan, pero no compensan.
- El menú principal cuesta 62 ms a 800 × 480 y 40 a 400 × 240. En la presentación, cada cambio de plano tiene una imagen de hasta 148 ms.
  Ya era así.

### 800 × 480, escena a escena

| Escena a 800 × 480, ms: media · peor imagen | 1.5.1 | 1.5.2 | Ahorro | Imágenes por segundo | Con las cachés: mejor caso · medio · peor caso |
|---|---|---|---|---|---|
| Financiero, de noche | 41,7 · 45,4 | 27,6 · 29,3 | 34 % | 24,0 → 30,0 | 20,9 · 24,0 · 28,6 |
| Industrial | 41,0 · 44,2 | 28,1 · 32,5 | 31 % | 24,4 → 30,0 | 21,9 · 25,3 · 30,4 |
| Centro, noche y lluvia | 41,8 · 43,5 | 28,2 · 29,8 | 33 % | 23,9 → 30,0 | 21,6 · 24,8 · 29,7 |
| Centro | 41,9 · 44,7 | 28,6 · 30,9 | 32 % | 23,9 → 30,0 | 21,7 · 25,0 · 30,0 |
| Playa | 45,0 · 50,8 | 30,9 · 34,3 | 31 % | 22,2 → 30,0 | 23,6 · 27,1 · 32,4 |
| Suburbio | 44,2 · 48,1 | 30,9 · 35,2 | 30 % | 22,6 → 30,0 | 23,3 · 26,7 · 31,9 |
| Paseo de la playa, multitud | 54,5 · 57,6 | 41,4 · 44,0 | 24 % | 18,3 → 24,2 | 30,6 · 34,9 · 41,3 |
| Sierra, mirador | 52,2 · 55,8 | 41,7 · 44,3 | 20 % | 19,2 → 24,0 | 29,8 · 33,7 · 39,5 |
| Al volante, autopista | 61,7 · 65,5 | 42,5 · 47,3 | 31 % | 16,2 → 23,5 | 32,0 · 36,6 · 43,5 |
| Tráfico intenso | 55,8 · 64,8 | 42,6 · 50,1 | 24 % | 17,9 → 23,5 | 32,1 · 36,7 · 43,8 |
| Al volante por el centro | 57,1 · 64,0 | 43,7 · 49,9 | 23 % | 17,5 → 22,9 | 32,8 · 37,6 · 44,7 |
| Ciudad residencial | 59,4 · 66,6 | 46,1 · 52,7 | 22 % | 16,8 → 21,7 | 34,2 · 39,1 · 46,5 |

La última columna usa otro modelo, que simula las memorias caché del chip y cuenta cada espera a la PSRAM. Da tres valores según lo rápida que
sea esa memoria. Con el medio caben 6 escenas y la peor va a 25,6 imágenes por segundo; con el mejor, 11, y la peor a 29,2. **Cuál de los
tres es el bueno solo lo dice la placa.**

### Cuánto cuesta cada parte

A 400 × 240, en milisegundos por imagen:

| Escena | Simulación | de ella, tráfico | de ella, gente | Preparar | Geometría | Pintar | Interfaz | Sonido * | Carga *: media · peor | Vehículos y personas dibujados |
|---|---|---|---|---|---|---|---|---|---|---|
| Centro | 2,6 | 0,9 | 0,3 | 1,2 | 2,9 | 11,8 | 2,5 | 1,2 | 0,0 · 1,6 | 4 y 18 |
| Ciudad residencial | 4,0 | 0,8 | 1,5 | 1,7 | 4,2 | 17,0 | 2,4 | 2,1 | 0,2 · 11,9 | 35 y 73 |
| Financiero, de noche | 2,2 | 0,5 | 0,3 | 0,8 | 1,4 | 11,9 | 2,2 | 1,5 | 0,1 · 2,0 | 0 y 1 |
| Industrial | 3,1 | 0,6 | 0,9 | 1,0 | 3,0 | 12,1 | 2,0 | 1,6 | 0,4 · 10,3 | 6 y 3 |
| Playa | 2,3 | 0,4 | 0,4 | 1,2 | 3,0 | 13,2 | 2,1 | 0,6 | 0,2 · 4,3 | 4 y 3 |
| Paseo de la playa, multitud | 3,4 | 0,7 | 0,6 | 1,4 | 4,5 | 15,8 | 2,0 | 2,0 | 0,1 · 4,7 | 15 y 37 |
| Tráfico intenso | 5,0 | 0,9 | 1,5 | 1,4 | 3,6 | 15,5 | 2,6 | 2,2 | 0,7 · 16,1 | 10 y 28 |
| Al volante por el centro | 4,9 | 0,8 | 1,5 | 1,4 | 4,1 | 16,3 | 2,6 | 2,1 | 0,2 · 7,9 | 9 y 47 |
| Al volante, autopista | 3,7 | 0,8 | 0,9 | 1,5 | 4,3 | 15,8 | 2,4 | 2,8 | 0,4 · 7,8 | 30 y 57 |
| Suburbio | 2,9 | 0,5 | 0,7 | 0,9 | 3,1 | 12,4 | 2,1 | 1,0 | 0,5 · 11,4 | 13 y 14 |
| Centro, noche y lluvia | 2,5 | 0,9 | 0,3 | 1,0 | 2,4 | 11,5 | 2,5 | 1,8 | 0,0 · 0,1 | 2 y 9 |
| Sierra, mirador | 1,0 | 0,3 | 0,0 | 0,3 | 2,9 | 17,8 | 2,0 | 1,6 | 0,2 · 9,6 | 4 y 4 |

\* Van en su propia tarea, no suman en la imagen.

- *Tráfico* y *gente* son partes de la simulación. *Preparar* decide qué se ve y con qué detalle; *pintar* incluye ampliar a 800 × 480.
- **Pintar es más de la mitad.** A 800 × 480 sube a entre 20 y 36 ms, y lo demás apenas cambia. En la 1.5.1 eran entre 32 y 49.
- **Falta un dato que QEMU no da:** lo que tarda el chip de imagen en girar y llevar cada imagen a la pantalla. Va por su cuenta mientras se
  calcula la siguiente, y solo se puede medir en la placa. El medidor (F3) lo enseña.

### De dónde sale la mejora de la 1.5.2

De no trabajar en lo que no se ve. No se ha quitado nada de la imagen.

- **Lo que está vacío no se compara.** El motor apunta por dónde ha pintado ya. Donde no hay nada escribe directamente, sin leer antes la
  profundidad.
- **Lo que queda detrás se salta por trozos**, también por dentro de cada triángulo y en árboles y personas.
- **Las filas van de dos en dos con una sola cuenta de perspectiva**, y la niebla también.
- El compilador partía el bucle de pintar en funciones sueltas. Obligarle a no hacerlo ha dado un 12 %.
- **Se pinta antes lo que tapa:** el suelo antes que los cimientos, y el tablero de la autopista antes que lo de debajo.
- El mar solo se dibuja donde hay agua. Antes pasaba entero por debajo de la ciudad.

**Probado y descartado:**

| Idea | Por qué no |
|---|---|
| Calcular filas alternas y rellenar las demás | Todas las escenas bajarían de 33 ms, pero corta las líneas de la calzada y se ve peor que a 480 × 288 |
| Fotos en lugar de los edificios lejanos | 2 ms en tres escenas, y saltos al acercarse |
| Paletas con la niebla ya mezclada | No gana nada y ocupa 130 KB |
| Calcular lo tapado en el otro núcleo | Medio milisegundo a cambio de un reparto más delicado, que sin placa no puedo comprobar |
| Otras opciones del compilador, más niveles de lo tapado, bordes sin perspectiva | Nada, o más lento |

De la 1.5.1 sigue valiendo: el detalle depende de lo que se ve en pantalla, y los triángulos de menos de cuatro puntos tienen un camino propio.

### Errores corregidos en la 1.5.2

![A la izquierda la 1.5.1 y a la derecha la 1.5.2: junto a la pista del aeropuerto y debajo de la autopista](img/gta_vi_suelo.jpg)

- **Faltaba suelo.** Junto a la pista del aeropuerto se veía el mar, y debajo de la autopista, el cielo. Ahora hay césped y hormigón. Estaba
  así desde antes de la 1.5.1.
- **Puertas a rayas.** Vista muy de lado a 800 × 480, una puerta se mezclaba con su pared. Ya no.
- **Una misión podía no empezar.** *La antena* fallaba con «No había sitio para el vehículo» si pasaba un coche por delante, y repetirla no
  servía: el juego creía que en ese coche iban tus acompañantes de antes y no lo quitaba. Pasaba desde la 1.5.0. Ahora se le hace sitio, y
  `prueba_multitud` lo vigila en los 17 vehículos de la historia.
- **Cimientos de más.** Bajaban cinco metros en todas partes. Ahora bajan lo que pide el terreno, y ninguno de los 3.156 edificios queda al aire.

### Memoria

| Memoria | 1.5.0 | 1.5.1 | 1.5.2 |
|---|---|---|---|
| PSRAM del juego | 20.790 KB | 20.759 KB | 20.759 KB |
| Programa, en PSRAM | 1.171 KB | 1.193 KB | 1.252 KB |
| Interna del módulo | 52 KB | 53 KB | 57 KB |
| Interna, datos y bloque de dibujo | 251 KB | 251 KB | 251 KB |
| Figuras lejanas (`figuras.bin`) | 976 KB | 1.209 KB | 1.209 KB |
| Paquete | 91,8 MB | 91,8 MB | 91,9 MB |

Sigue cabiendo en lo que pide el manifiesto: 22.100 KB de PSRAM y 90 internos. El programa crece porque pintar a 800 × 480 tiene ahora un
camino para cada caso.

Las figuras ocupan 233 KB más que en la 1.5.0 por los puntos de vista nuevos. Se compensan con 247 KB que se perdían al cargar: tablas de
paso que no se devolvían. La memoria es la misma a cualquier resolución, y no crece en una hora de juego.

## Conversaciones privadas

![Un vecino y un agente de ronda contestan cuando se les habla](img/gta_vi_hablar.jpg)

Cada frase va por un canal, y solo dos se escriben. Se oye igual que antes: lo que cambia es lo que se lee.

| Canal | Qué es | Se oye | Se escribe |
|---|---|---|---|
| Vecinos | Lo que hablan entre ellos o por teléfono | De cerca | No |
| Policial | Agentes, patrullas y central | De cerca, por el aparato de quien lo lleva | **No, nunca** |
| Calle | Gritos, protestas, órdenes a distancia | De cerca | No |
| Jugador | Un trato cara a cara con él | Sí | Sí |
| Historia | Misiones y cinemáticas | Sí | Sí |

- **Hablar con alguien:** acercarse y pulsar E. Contesta según su carácter, lo que recuerda, el sitio y la hora. Al terminar o al alejarse, el
  texto se va.
- **Los agentes de ronda también contestan.** En la 1.5.0 casi no había: entre 0 y 15 segundos de cada dos minutos. Ahora hay uno siempre en el
  centro, el financiero y la playa. Durante las misiones, no.
- **Cuenta como trato con el jugador** robar un coche con alguien dentro, atracar un local, y que un agente le pida los papeles, lo multe o lo
  detenga. Un «¡alto!» en plena persecución se oye, pero no se escribe.
- Lo interno de la policía no se puede escribir ni por error: aunque una parte del juego lo pida, el subtítulo no sale.

### La red interna de la policía

- Cada agente sabe lo que ve. Los demás se enteran cuando lo cuenta por la emisora, medio segundo después.
- Quien no lo ve corre hacia donde **cree** que está: el último sitio que le han dicho y lo que haya podido avanzar.
- Si lo pierden, se reparten la zona por sectores y se avisan de los ya mirados.
- La central solo se oye si hay un agente o una patrulla al lado.

### Lo que deja de enseñar la pantalla

Eran datos de la policía, no del protagonista:

- La zona punteada donde lo buscan, y los círculos donde investigan.
- Los agentes y patrullas que no ve. El minimapa solo marca los que tiene a la vista o cuya sirena oye.
- El ojo que avisaba de que alguien sospechaba. Se nota en el agente: se queda mirando y habla por la emisora.
- El parpadeo del escudo al esconderse. Los escudos, uno por nivel, siguen.

## 1.5.0, 1.5.1 y 1.5.2

| | 1.5.0 | 1.5.1 | 1.5.2 |
|---|---|---|---|
| Resoluciones | 2 | 7, de 320 × 192 a 800 × 480 | Las mismas |
| A 400 × 240, imágenes por segundo: media · peor escena | 30,0 · 30,0 (26,5 ms) | 30,0 · 30,0 (25,5 ms) | 30,0 · 30,0 (24,1 ms) |
| A 480 × 288 | No se podía elegir | 28,4 · 24,4 | 29,1 · 26,8 |
| A 640 × 384 | No se podía elegir | 21,5 · 17,8 | 24,5 · 20,0 |
| A 800 × 480 | 20,7 · 16,3 (49,4 ms) | 20,6 · 16,2 (49,7 ms) | **26,6 · 21,7 (36,0 ms)** |
| Escenas a 30 a 800 × 480 | 0 de 12 | 0 de 12 | **6 de 12** |
| Vehículos lejanos | De costado o al revés, 262 de 264 vistas | Todas bien | Todas bien |
| Peatones lejanos | Parecían andar hacia atrás, 74 de 132 vistas | Todas bien | Todas bien |
| PSRAM, con el programa | 21.961 KB | 21.952 KB | 22.011 KB |
| Diálogos privados y emisora de la policía | Se escribían, y el minimapa los enseñaba | Se oyen de cerca y no se escriben | Igual |
| Conversaciones que empieza el jugador | Vecinos | Vecinos y agentes de ronda, con texto solo mientras hablan | Igual |

Los tiempos son de QEMU en las tres columnas.

## Pruebas

Todas en simulación, con el paquete final.

| Prueba | Con qué | Resultado |
|---|---|---|
| Orientación de 12 clases de vehículo y de la gente, en 22 ángulos; niveles de detalle | `prueba_orientacion` | Bien |
| Las siete resoluciones, el selector, los ajustes guardados y 74 cambios seguidos | `prueba_resolucion` | Bien: sin bandas, sin restos y sin pedir memoria |
| Conversaciones, robos, policía, historia y subtítulos | `prueba_dialogos`, seis partes | Bien: 0 frases privadas escritas, 0 de la policía |
| Gente y tráfico a la vista | `prueba_multitud` · `prueba_poblacion` | Bien, como en la 1.5.0 |
| Que no falte suelo en los 1.024 trozos del mapa ni cimientos en los 3.156 edificios | `prueba_suelo`, nueva | Bien |
| Que la imagen no cambie: 720 vistas de todo el mapa y las 12 escenas contra la 1.5.1 | Las dos versiones, punto a punto | Bien: cambia el 0,5 % de los puntos, casi todo suelo que faltaba y contornos |
| Nitidez a 800 × 480: 450 vistas contra la misma imagen calculada punto a punto | 28,1 dB la 1.5.1, 27,8 la 1.5.2 | Casi igual. La diferencia está en los pasos de cebra |
| Las otras de `sim/` | | Bien |
| Una hora de juego seguida | `prueba_larga` | Bien: la memoria no crece |
| Accesos de memoria inválidos | `SAN=1`, once pruebas | 0 |
| Cuatro tareas a la vez, con detector de carreras | `prueba_hilos` | 0 carreras |
| El módulo de verdad, cargado por SunPlay OS en QEMU | `spx.sh` | Bien |
| Instalar el paquete 1.5.2 sobre la 1.5.1 | El instalador de SunPlay OS | Bien, comprobado archivo a archivo |
| Abrir en la 1.5.2 partidas y ajustes guardados con la 1.5.0 y con la 1.5.1 | Los tres programas | Bien: dinero, misiones, sitio, hora, vecinos y resolución |
| GTA Retro P4 y NEON REQUIEM | Compilados antes y después | Idénticos byte a byte |

### La historia, protegida

- La historia, sus diálogos, `game/intro` y `game/storage` son idénticos a los de la 1.5.0. También todos los archivos de recursos y de voces,
  salvo `figuras.bin`.
- La 1.5.2 toca dos cosas de `game/`: `world/view`, que decide qué se dibuja, y el sitio donde una misión deja su vehículo.
- Un robot ha jugado la campaña entera 56 veces con la 1.5.1 y 56 con la 1.5.2, con las dos decisiones. Termina 45 y 44. Las demás se quedan en
  detenciones o en atascos al volante, sobre todo en la última misión, que pide 32 reintentos en una y 34 en la otra. En la 1.5.1 escribí
  «15 de 16»: era una muestra pequeña y con suerte.

### Lo que no he podido repetir

`sim/consola/probar.sh`, el recorrido completo con la interfaz de SunPlay OS, necesita LVGL y en este equipo no está. La interfaz del sistema
no ha cambiado. En su lugar he pasado las pruebas del sistema y la instalación del paquete.

## En la placa, en este orden

1. Que el juego abra y que *Continuar* cargue tu partida.
2. Ponte en una avenida del centro y mira los coches a 50 y a 100 metros: el morro por delante, también en las curvas.
3. Lo mismo con los peatones que cruzan delante de ti.
4. *Configuración → Pantalla → Resolución*: prueba las siete, una por una. Pantalla llena, sin bandas y sin cuelgues.
5. Con el medidor en *Detallado* (F3), apunta imágenes por segundo a 400 × 240, 480 × 288 y 800 × 480 en el centro, en la ciudad residencial y
   por la autopista. **Es lo que más falta me hace:** dice cuál de los tres casos del modelo es el bueno, y si faltan 3 ms o 13.
   A 800 × 480, mira también la costa, la pista del aeropuerto, debajo de la autopista y las casas en cuesta: no debe haber huecos ni parpadeos.
6. Apaga y enciende: la resolución tiene que seguir donde la dejaste.
7. Quédate un minuto en la acera: se oyen conversaciones y no se escribe nada. Habla con alguien pulsando E.
8. Que te persiga la policía: se les oye, no se lee nada, y el minimapa solo marca a los que ves u oyes.
9. Una misión del principio y otra de persecución.

## Limitaciones

| Pedido | Qué hay |
|---|---|
| 800 × 480 a 30 imágenes por segundo | **En 6 de 12 escenas. Media, 26,6; la peor, 21,7.** La opción se queda |
| 30 estables a 480 × 288 | En 8 de 12 escenas |
| Probarlo en la placa | Pendiente. Ni la velocidad, ni la imagen, ni el sonido se han visto en ella |
| Medir la transferencia a la pantalla | Solo se puede en la placa |
| Que nadie parezca ir de lado nunca | Entre el 0,03 % y el 0,25 % del tiempo, en giros cerrados |

- **Lo que queda por ganar a 800 × 480 sin perder imagen es poco:** calcular una imagen mientras se pinta la anterior ahorraría unos 2 ms y
  añade retraso a los mandos. A la ciudad residencial le sobran 13. Sin una medida de la placa no sigo por ahí.
- A 800 × 480 la textura se lee una vez cada cuatro puntos: los pasos de cebra lejanos se ven algo más bastos que los contornos. Ya era así.
- Quedan rendijas sueltas de suelo de un par de metros entre piezas, 10.113 casillas de 2,8 millones. Ya estaban antes. Si ves alguna, dime dónde.
- De cerca y a baja resolución, una figura puede ensanchar o estrechar dos puntos de pantalla al cambiar de nivel.

## Archivos

| Archivo | Qué hace |
|---|---|
| `game/world/figuras` · `game/vehicles/siluetas` · `sim/figurar` | Las figuras lejanas: el espejo corregido y más puntos de vista |
| `game/world/detalle.h` | Los cuatro niveles, sus distancias y la holgura |
| `game/traffic/caravana` · `game/npc/multitud` | Tráfico y gente ligeros: giros, eje trasero y movimiento entre pasos |
| `core/include/gp4/gfx.h` · `core/src/gfx.cpp` · `motor/relleno.cpp` | Resoluciones, ampliación, triángulos diminutos y sombras a 800 × 480 |
| `game/render` · `game/screens.cpp` · `game/controls` | El selector y lo que se guarda |
| `game/npc/dialogo` | Los canales y la conversación con el jugador |
| `game/crime/radio` · `game/crime/police` | La red interna y lo que el jugador percibe |
| `game/hud.cpp` | El minimapa |
| `src/mundo.cpp` · `game/world/world_data.cpp` · `game/world/view.cpp` | Memoria que se perdía al cargar |
| `src/fachadas.cpp` · `game/world/view` (1.5.2) | El suelo que faltaba, los cimientos, el mar y el orden en que se pinta |
| `game/session` · `game/gameplay/missions.cpp` (1.5.2) | El hueco para el vehículo de una misión |
| `sim/prueba_orientacion` · `prueba_resolucion` · `prueba_dialogos` · `prueba_suelo` | Las pruebas nuevas |
| `sim/qemu` | `memoria`: quién pide cada bloque. `comparar.py`: las tablas de esta página |
