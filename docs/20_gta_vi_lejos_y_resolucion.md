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

@@TABLA@@

@@RESUMEN@@

@@COSTES@@

### De dónde sale la mejora, y qué no ha funcionado

- El detalle depende de lo que se ve en pantalla y no solo de los metros. A 400 × 240, una persona a 8 m mide 50 puntos de alto y se dibujaba
  con más de 500 triángulos.
- Los triángulos de menos de cuatro puntos de ancho, cuatro de cada diez, tienen un camino propio y corto.
- La niebla no se vuelve a calcular entre vecinos iguales, y la ampliación no mezcla lo que ya es igual.
- **Descartado:** leer la textura una vez por cada cuatro puntos también a menos de 800 × 480. Ahorraba hasta 6 ms, pero cortaba las líneas
  de la calzada y rayaba las sombras.
- **Descartado por no ganar casi nada:** desenrollar el bucle de pintar, recordar lo tapado entre filas y relajar la perspectiva de las paredes.
- A 800 × 480 las sombras salían a rayas desde la 1.5.0. Corregido.

### Memoria

@@MEMORIA@@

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

@@COMPARA@@

## Pruebas

@@PRUEBAS@@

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

@@LIMITES@@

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
