# GTA VI The Single Edition: lo lejano, la resolución y las conversaciones privadas

Qué trae la versión 1.5.1: los vehículos y los peatones lejanos miran hacia donde van, la resolución se elige entre siete, y solo se escribe
en pantalla lo que se le dice al jugador. La historia, las misiones, los diálogos y el guardado no se tocan.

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
segundo es de 33,3 ms. El detalle lejano se ajusta solo, como al jugar.

| Resolución | Media, 12 escenas | Imágenes por segundo de media | La peor escena | La peor imagen | Escenas dentro de 33,3 ms |
|---|---|---|---|---|---|
| 1.5.0 a 400 × 240 | 26,5 ms | 30,0 | 32,2 ms, 30,0 ips | 35,0 ms | 12 de 12 |
| 1.5.0 a 800 × 480 | 49,4 ms | 20,7 | 61,4 ms, 16,3 ips | 67,0 ms | 0 de 12 |
| 320 × 192 | 23,2 ms | 30,0 | 27,9 ms, 30,0 ips | 30,5 ms | 12 de 12 |
| 360 × 216 | 25,5 ms | 30,0 | 31,2 ms, 30,0 ips | 33,7 ms | 12 de 12 |
| **400 × 240, la de fábrica** | 25,5 ms | 30,0 | 31,1 ms, 30,0 ips | 33,4 ms | 12 de 12 |
| 480 × 288 | 33,3 ms | 28,4 | 40,9 ms, 24,4 ips | 43,1 ms | 7 de 12 |
| 600 × 360 | 43,6 ms | 23,3 | 52,0 ms, 19,2 ips | 55,2 ms | 0 de 12 |
| 640 × 384 | 47,2 ms | 21,5 | 56,1 ms, 17,8 ips | 59,4 ms | 0 de 12 |
| 800 × 480 | 49,7 ms | 20,6 | 61,7 ms, 16,2 ips | 66,6 ms | 0 de 12 |

- **30 imágenes por segundo caben a 320 × 192, 360 × 216 y 400 × 240.** Alguna imagen suelta de la autopista pasa del presupuesto por
  décimas, y 30,0 es el ritmo de la pantalla: por encima no se sube.
- **480 × 288 llega en 7 de 12 escenas.** En la ciudad residencial, con tráfico intenso y al volante, baja a entre 24 y 26.
- **800 × 480 no llega a 30: entre 16 y 24.** Está para quien prefiera nitidez. Cuesta
  casi lo mismo que en la 1.5.0, 49,7 ms frente a 49,4, con las sombras ya bien.
- Tampoco llegan 600 × 360 ni 640 × 384. En una pantalla de 800 × 480 ganan poco frente a la completa: 640 × 384 va solo un 5 % más
  rápida.
- El menú principal cuesta 41 ms a 400 × 240, y en la presentación cada cambio de plano tiene una imagen de hasta 138 ms. Ya era así.

El detalle de cada escena, para ver de dónde salen esas medias:

| Escena, ms: media · peor imagen | 1.5.0 a 400 × 240 | 320 × 192 | 400 × 240 | 480 × 288 | 640 × 384 | 800 × 480 | 1.5.0 a 800 × 480 |
|---|---|---|---|---|---|---|---|
| Centro | 23,6 · 25,4 | 21,0 · 22,5 | 23,4 · 24,9 | 30,2 · 31,8 | 42,5 · 44,4 | 41,9 · 44,7 | 41,8 · 44,0 |
| Ciudad residencial | 31,9 · 34,3 | 27,8 · 30,5 | 30,2 · 32,5 | 38,9 · 41,5 | 54,6 · 58,0 | 59,4 · 66,6 | 59,5 · 67,0 |
| Financiero, de noche | 20,4 · 22,3 | 17,3 · 19,0 | 19,9 · 21,7 | 27,2 · 29,6 | 38,6 · 41,7 | 41,7 · 45,4 | 40,9 · 44,4 |
| Industrial | 24,2 · 25,8 | 21,3 · 23,5 | 22,1 · 23,8 | 29,3 · 31,2 | 42,1 · 44,2 | 41,0 · 44,2 | 42,2 · 45,0 |
| Playa | 24,3 · 25,4 | 21,2 · 22,8 | 24,1 · 26,0 | 30,6 · 32,9 | 43,4 · 46,3 | 45,0 · 50,8 | 44,1 · 49,6 |
| Paseo de la playa, multitud | 28,0 · 29,7 | 26,1 · 27,6 | 27,2 · 29,1 | 35,1 · 36,6 | 50,4 · 53,1 | 54,5 · 57,6 | 54,1 · 56,9 |
| Tráfico intenso | 30,1 · 33,5 | 27,1 · 30,3 | 28,9 · 31,5 | 38,2 · 41,5 | 52,4 · 57,6 | 55,8 · 64,8 | 55,6 · 62,7 |
| Al volante por el centro | 31,2 · 33,6 | 27,8 · 29,7 | 30,0 · 32,7 | 39,3 · 42,5 | 54,1 · 59,4 | 57,1 · 64,0 | 57,2 · 63,4 |
| Al volante, autopista | 32,2 · 35,0 | 27,9 · 29,7 | 31,1 · 33,4 | 40,9 · 43,1 | 56,1 · 58,1 | 61,7 · 65,5 | 61,4 · 65,3 |
| Suburbio | 23,8 · 27,7 | 20,4 · 23,2 | 23,1 · 25,6 | 29,0 · 31,1 | 42,1 · 44,5 | 44,2 · 48,1 | 43,6 · 48,0 |
| Centro, noche y lluvia | 24,0 · 25,3 | 20,0 · 21,0 | 22,5 · 23,6 | 29,2 · 30,5 | 41,5 · 42,7 | 41,8 · 43,5 | 42,1 · 44,0 |
| Sierra, mirador | 24,5 · 26,8 | 20,5 · 22,7 | 23,7 · 26,6 | 32,0 · 34,2 | 48,1 · 51,4 | 52,2 · 55,8 | 50,4 · 52,8 |

### Cuánto cuesta cada parte

A 400 × 240, en milisegundos por imagen:

| Escena | Simulación | de ella, tráfico | de ella, gente | Preparar | Geometría | Pintar | Interfaz | Sonido * | Carga *: media · peor | Vehículos y personas dibujados |
|---|---|---|---|---|---|---|---|---|---|---|
| Centro | 2,8 | 0,9 | 0,3 | 1,2 | 2,8 | 14,1 | 2,4 | 1,2 | 0,0 · 1,6 | 4 y 18 |
| Ciudad residencial | 4,2 | 0,8 | 1,5 | 1,6 | 4,1 | 17,9 | 2,4 | 2,1 | 0,2 · 11,9 | 35 y 73 |
| Financiero, de noche | 2,3 | 0,5 | 0,3 | 0,8 | 1,4 | 13,2 | 2,2 | 1,5 | 0,1 · 2,0 | 0 y 1 |
| Industrial | 3,3 | 0,6 | 0,9 | 0,9 | 2,2 | 13,7 | 2,0 | 1,6 | 0,2 · 4,4 | 6 y 3 |
| Playa | 2,5 | 0,4 | 0,4 | 1,2 | 3,0 | 15,4 | 2,1 | 0,6 | 0,2 · 4,3 | 4 y 3 |
| Paseo de la playa, multitud | 3,5 | 0,7 | 0,6 | 1,3 | 3,8 | 16,5 | 2,0 | 2,0 | 0,1 · 2,0 | 15 y 37 |
| Tráfico intenso | 5,3 | 0,9 | 1,5 | 1,4 | 3,3 | 16,3 | 2,6 | 2,2 | 0,3 · 9,7 | 10 y 28 |
| Al volante por el centro | 5,2 | 0,8 | 1,5 | 1,4 | 3,8 | 17,1 | 2,6 | 2,1 | 0,2 · 7,9 | 9 y 47 |
| Al volante, autopista | 3,9 | 0,8 | 0,9 | 1,5 | 4,2 | 19,0 | 2,4 | 2,8 | 0,3 · 3,6 | 30 y 57 |
| Suburbio | 3,2 | 0,5 | 0,7 | 0,9 | 3,0 | 13,9 | 2,1 | 1,0 | 0,5 · 11,4 | 13 y 14 |
| Centro, noche y lluvia | 2,6 | 0,9 | 0,3 | 1,0 | 2,3 | 14,1 | 2,5 | 1,8 | 0,0 · 0,1 | 2 y 9 |
| Sierra, mirador | 1,0 | 0,3 | 0,0 | 0,3 | 2,9 | 17,4 | 2,0 | 1,6 | 0,2 · 9,6 | 4 y 4 |

\* Van en su propia tarea, no suman en la imagen.

- *Tráfico* y *gente* son partes de la simulación. *Preparar* decide qué se ve y con qué detalle; *pintar* incluye ampliar a 800 × 480.
- **Pintar es más de la mitad.** A 800 × 480 sube a entre 32 y 49 ms y lo demás apenas cambia: por eso no cabe.
- **Falta un dato que QEMU no da:** lo que tarda el chip de imagen en girar y llevar cada imagen a la pantalla. Va por su cuenta mientras se
  calcula la siguiente, y solo se puede medir en la placa. El medidor (F3) lo enseña.

### De dónde sale la mejora, y qué no ha funcionado

- El detalle depende de lo que se ve en pantalla y no solo de los metros. A 400 × 240, una persona a 8 m mide 50 puntos de alto y se dibujaba
  con más de 500 triángulos.
- Los triángulos de menos de cuatro puntos de ancho, cuatro de cada diez, tienen un camino propio y corto.
- La niebla no se vuelve a calcular entre vecinos iguales, y la ampliación no mezcla lo que ya es igual.
- A 800 × 480, la profundidad de paredes y fachadas se calcula una vez por cada dos filas. Son 0,3 ms.
- **Descartado:** leer la textura una vez por cada cuatro puntos también a menos de 800 × 480. Ahorraba hasta 6 ms, pero cortaba las líneas
  de la calzada y rayaba las sombras.
- **Descartado por no ganar casi nada:** desenrollar el bucle de pintar, recordar lo tapado entre filas,
  relajar la perspectiva de las paredes y seguir recta la textura en los bordes a 800 × 480.
- A 800 × 480 las sombras salían a rayas desde la 1.5.0. Corregido.

### Memoria

| Memoria | 1.5.0 | 1.5.1 |
|---|---|---|
| PSRAM del juego | 20.790 KB | 20.759 KB |
| Programa, en PSRAM | 1.171 KB | 1.193 KB |
| Interna del módulo | 52 KB | 53 KB |
| Interna, datos y bloque de dibujo | 251 KB | 251 KB |
| Figuras lejanas (`figuras.bin`) | 976 KB | 1.209 KB |
| Paquete | 91,8 MB | 91,8 MB |

Las figuras ocupan 233 KB más por los puntos de vista nuevos. Se compensan con 247 KB que se perdían al cargar: tablas de paso que no se
devolvían. La memoria es la misma a cualquier resolución, y no crece en una hora de juego.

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

## 1.5.0 y 1.5.1

| | 1.5.0 | 1.5.1 |
|---|---|---|
| Resoluciones | 2: 400 × 240 y 800 × 480 | 7, de 320 × 192 a 800 × 480 |
| Imágenes por segundo a 320 × 192, media · peor escena | No se podía elegir | 30,0 · 30,0 |
| A 400 × 240 | 30,0 · 30,0 (26,5 ms) | 30,0 · 30,0 (25,5 ms) |
| A 480 × 288 | No se podía elegir | 28,4 · 24,4 |
| A 640 × 384 | No se podía elegir | 21,5 · 17,8 |
| A 800 × 480 | 20,7 · 16,3 (49,4 ms) | 20,6 · 16,2 (49,7 ms) |
| Imágenes que llegan tarde a 400 × 240, de 1.080 | 31 | 1 |
| Vehículos lejanos | De costado o al revés, 262 de 264 vistas | Todas bien |
| Peatones lejanos | Parecían andar hacia atrás, 74 de 132 vistas | Todas bien |
| PSRAM, con el programa | 21.961 KB | 21.952 KB |
| Diálogos privados en pantalla | Se escribían | Se oyen de cerca y no se escriben |
| Comunicación interna de la policía | Se escribía, y el minimapa la enseñaba | Entre ellos. El jugador solo sabe lo que ve y oye |
| Conversaciones que empieza el jugador | Vecinos | Vecinos y agentes de ronda, con texto solo mientras hablan |

Los tiempos son de QEMU en las dos columnas.

## Pruebas

Todas en simulación, con el paquete final.

| Prueba | Con qué | Resultado |
|---|---|---|
| Orientación de 12 clases de vehículo y de la gente, en 22 ángulos; niveles de detalle | `prueba_orientacion` | Bien |
| Las siete resoluciones, el selector, los ajustes guardados y 74 cambios seguidos | `prueba_resolucion` | Bien: sin bandas, sin restos y sin pedir memoria |
| Conversaciones, robos, policía, historia y subtítulos | `prueba_dialogos`, seis partes | Bien: 0 frases privadas escritas, 0 de la policía |
| Gente y tráfico a la vista | `prueba_multitud` · `prueba_poblacion` | Bien, como en la 1.5.0 |
| Las otras de `sim/` | | Bien |
| Una hora de juego seguida | `prueba_larga` | Bien: la memoria no crece |
| Accesos de memoria inválidos | `SAN=1`, ocho pruebas | 0 |
| Cuatro tareas a la vez, con detector de carreras | `prueba_hilos` | 0 carreras |
| El módulo de verdad, cargado por SunPlay OS en QEMU | `spx.sh` | Bien |
| Instalar el paquete 1.5.1 sobre la 1.5.0 | El instalador de SunPlay OS | Bien, comprobado archivo a archivo |
| Abrir en la 1.5.1 una partida y unos ajustes guardados con la 1.5.0 | Los dos programas | Bien: dinero, misiones, sitio, hora, vecinos y resolución |
| GTA Retro P4 y NEON REQUIEM | Compilados antes y después | Idénticos byte a byte |

### La historia, protegida

- `game/gameplay`, `game/intro` y `game/storage` son idénticos a los de la 1.5.0. También todos los archivos de recursos y de voces, salvo
  `figuras.bin`.
- Un robot ha jugado la campaña entera 16 veces con cada versión, con las dos decisiones. Termina 15 en las dos, con 19 reintentos en la 1.5.1
  y 16 en la 1.5.0. La que falta agota los intentos en la última misión, en las dos versiones.

### Lo que no he podido repetir

`sim/consola/probar.sh`, el recorrido completo con la interfaz de SunPlay OS, necesita LVGL y en este equipo no está. La interfaz del sistema
no ha cambiado. En su lugar he pasado las pruebas del sistema y la instalación del paquete.

## En la placa, en este orden

1. Que el juego abra y que *Continuar* cargue tu partida de la 1.5.0.
2. Ponte en una avenida del centro y mira los coches a 50 y a 100 metros: el morro por delante, también en las curvas.
3. Lo mismo con los peatones que cruzan delante de ti.
4. *Configuración → Pantalla → Resolución*: prueba las siete, una por una. Pantalla llena, sin bandas y sin cuelgues.
5. Con el medidor en *Detallado* (F3), apunta imágenes por segundo a 400 × 240, 480 × 288 y 800 × 480 en el centro, en la ciudad residencial y
   por la autopista. **Es lo que más falta me hace:** con eso ajusto el modelo de QEMU.
6. Apaga y enciende: la resolución tiene que seguir donde la dejaste.
7. Quédate un minuto en la acera: se oyen conversaciones y no se escribe nada. Habla con alguien pulsando E.
8. Que te persiga la policía: se les oye, no se lee nada, y el minimapa solo marca a los que ves u oyes.
9. Una misión del principio y otra de persecución.

## Limitaciones

| Pedido | Qué hay |
|---|---|
| 800 × 480 a 30 imágenes por segundo | **No llega: 20,6 de media y 16 en la peor escena.** La opción se queda |
| 30 estables a 480 × 288 | En 7 de 12 escenas |
| Probarlo en la placa | Pendiente. Ni la velocidad, ni la imagen, ni el sonido se han visto en ella |
| Medir la transferencia a la pantalla | Solo se puede en la placa |
| Que nadie parezca ir de lado nunca | Entre el 0,03 % y el 0,25 % del tiempo, en giros cerrados |

- **Lo siguiente para ganar tiempo** sería calcular una imagen mientras se pinta la anterior. Cambia el reparto entre los dos núcleos y añade
  una imagen de retraso a los mandos: no lo hago sin una placa donde medirlo.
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
| `sim/prueba_orientacion` · `prueba_resolucion` · `prueba_dialogos` | Las pruebas nuevas |
| `sim/qemu` | `memoria`: quién pide cada bloque. `comparar.py`: las tablas de esta página |
