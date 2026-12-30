# GTA VI The Single Edition

Mundo abierto para un jugador, sin conexión, instalable en SunPlay OS desde una memoria USB. Vive en
`sunplay/apps/gta-vi-single/`.

**Estado:** se puede jugar de principio a fin y está probado en simulación. **Nada de lo que sigue se ha
comprobado en la placa:** ni la velocidad, ni el sonido, ni los tres aparatos USB con este juego. Los 30
fotogramas por segundo son un objetivo con una estimación detrás, no una medida.

**Aviso.** Es un proyecto personal de aficionado. El nombre es una denominación interna. Historia, ciudad,
misiones, diálogos, arte, música y voces están hechos para esta edición, y no se usa ningún material de Rockstar
Games. «Grand Theft Auto» y «GTA» son marcas de Take-Two Interactive, que no tiene relación con este juego ni lo
respalda. Antes de distribuirlo en público, cámbiale el nombre.

**La 1.7.1** corrige que la 1.7.0 no abriera en la placa por falta de memoria interna.

**Novedades de la 1.7.0:** el motor reorganizado para sostener 30 imágenes por segundo a 400 × 240. Según la estimación llega en todo menos en las
persecuciones más llenas ([23](23_gta_vi_30_fps.md)).

**De la 1.6.0:** una policía que mide la fuerza, con pistola reglamentaria, helicópteros y descenso con cuerdas
([21](21_gta_vi_policia.md)); y una sola resolución para todo, letra y menús incluidos, con 400 × 240 más rápida ([22](22_gta_vi_resolucion_global.md)).

**De la 1.5.2:** 800 × 480 cuesta un 28 % menos y llega a 30 imágenes por segundo en la mitad de las escenas, según la estimación; y el
suelo que faltaba junto a la pista del aeropuerto y debajo de la autopista ([20](20_gta_vi_lejos_y_resolucion.md)).

**De la 1.5.1:** los vehículos y peatones lejanos miran hacia donde van, siete resoluciones para elegir, y lo que hablan
entre sí los vecinos y la policía se oye pero no se escribe ([20](20_gta_vi_lejos_y_resolucion.md)).

**De la 1.5.0:** aceras y calzadas con cientos de personas y coches alrededor, voces nuevas con conversaciones y
reacciones, subtítulos que se pueden leer y una resolución que no cambia sola ([19](19_gta_vi_calle.md)).

**De la 1.4.0:** 3.500 vehículos distintos, cada uno con quien lo conduce, y 6.000 vecinos con familia, amigos, trabajo y
horario ([18](18_gta_vi_poblacion.md)).

**De la 1.3.0:** vehículos que vuelan, caen y vuelcan, personas que salen despedidas y se levantan, cámara lenta en los
accidentes graves, sonidos según lo que choca y más daños a la vista ([17](17_gta_vi_accidentes.md)).

**De la 1.2.0:** neumáticos por rueda, choques en tres dimensiones, daños visibles, y medidor con banco de pruebas
([16](16_gta_vi_fisica.md)).

**De la 1.1.0:** animaciones, puertas, atracos, investigación y multas ([15](15_gta_vi_acciones.md)), y 40 armas con su
armería ([14](14_armamento.md)).

![Capturas del simulador](img/gta_vi.png)

## Jugar

1. Copia `sunplay/bin/gta-vi-single-edition-1.7.1.spg` (92 MB) a una memoria USB en FAT32 con tabla MBR.
2. Conéctala a la consola. SunPlay OS encuentra el paquete solo. Elige *Instalar o agregar juego*, la propia
   memoria USB como destino, y *Jugar*.

No hace falta ningún otro archivo, Internet ni volver a grabar la consola. Instalado ocupa 107 MB, así que no cabe en
el almacenamiento interno: se juega desde la memoria USB y tiene que seguir puesta. Las partidas se guardan donde
diga la configuración de SunPlay OS.

Con un concentrador la memoria va a 1 MB/s. A esa velocidad, la instalación tardaría unos tres minutos y
la carga del juego, unos 8 segundos (cálculo, no medida).

| Tecla | A pie | En vehículo |
|---|---|---|
| W A S D · Ratón | Caminar · Cámara | Conducir · Cámara |
| Mayús · Espacio | Correr · Saltar | — · Freno de mano |
| E · F | Hablar, entrar, usar · Subir, o empujar uno volcado | Grúa si está atascado o volcado · Bajar |
| Botón izquierdo · derecho | Golpear o usar el equipo · Cubrirse o apuntar | — |
| Tab · M · T | Teléfono · Mapa · Cambiar de protagonista | Igual |
| H · L | — | Bocina · Luces |
| V · C · B · R | Cámara · Mirar atrás · Cámara de cine · Centrar | Igual |
| Ctrl + G | Ocultar o mostrar los iconos de acción | Igual |
| Esc · F3 | Pausa, o saltar la cinemática · Medidor | Igual |

Todo se cambia en *Configuración*, y se recuerda.

## Qué hay

- **Ciudad** de 14,02 km² en 64 sectores: 127 km de calles, 3.175 edificios, 41 locales con interior, río, playa,
  dos cayos, puerto, aeropuerto, bosque, humedales, y una sierra de 300 m con túnel.
- **3.500 vehículos**, todos de modelos con carrocería distinta, y ningún deportivo de competición. Cada uno tiene su
  barrio, su matrícula y su conductor. Cinco estados de daño.
- **6.000 vecinos** con nombre, aspecto, carácter, familia, amigos, trabajo, horario y memoria: quedan, van juntos,
  reaccionan a lo que haces y no lo olvidan al alejarte ni al guardar.
- **Jason y Lucía**, cada uno con su dinero, ropa, equipo y garaje. Se cambia de uno a otro cuando la historia lo permite.
- **Campaña** de cinco capítulos y 23 misiones, tres decisiones y dos finales; 13 cinemáticas con el propio motor.
- Taxi, repartos, cuatro circuitos, 14 lugares por descubrir, 19 clases de local, tienda, galería y estudio de fotos.
- **32 minutos de voz** en español latino: 856 frases con movimiento de boca y subtítulos.
- **Interfaz de iconos** en el borde derecho. Durante la partida no hay avisos, barras de detención ni tutoriales: lo
  que pasa se ve, se oye o lo dice alguien. Las explicaciones están en *Ayuda*.

![Plano del mundo](img/gta_vi_mapa.png)

| Zona | Pedido (km²) | Hecho |
|---|---|---|
| Downtown · Financial District | 1,2 · 0,5 | 1,27 · 0,59 |
| Residential City · Suburban City | 2,0 · 1,2 | 1,82 · 1,24 |
| Vice Beach · Industrial y aeropuerto | 0,9 · 1,1 | 0,98 · 1,01 |
| Bosques · Montañas | 2,4 · 3,0 | 2,40 · 2,96 |
| Agua · Parques y humedales | 0,9 · 0,8 | 1,29 · 0,47 |

## Qué está comprobado

| Sistema | En simulación | En la placa |
|---|---|---|
| Un solo `.spg`: detección, instalación, biblioteca y ejecución desde la memoria | Sí, en la consola simulada con la 1.5.0. De la 1.7.0, la instalación y el `.spx` real, en QEMU | No |
| Memoria USB, teclado y ratón a la vez, y sacar la memoria jugando | Sí, con aparatos simulados | No |
| Los 64 sectores y las calles, sin huecos, agua ni obstáculos | Sí, 90.700 puntos de las calles y el suelo de los 1.024 trozos | No |
| Campaña entera, las dos decisiones | Sí, jugada por un robot con las mismas teclas | No |
| Menús, 100 ajustes, 18 locales, fotos y galería | Sí | No |
| Partidas con cortes de corriente y archivos dañados | Sí, 351 cortes y 4.000 daños | No |
| Tareas en paralelo, sin carreras | Sí, con detector | No |
| Las siete resoluciones y el detalle automático | Sí, con una carga fingida | No |
| Sonido y voces | Que cada frase tiene grabación. **Nadie las ha escuchado en la consola** | No |
| 30 fotogramas por segundo | Solo estimado | No |

Resultados de la última pasada:

| Prueba | Resultado |
|---|---|
| Campaña completa sin nadie a los mandos | Terminada en 21 de 28 partidas, con las dos decisiones; 18 de 28 con la 1.6.0. Las demás acaban en detenciones o atascos del robot ([23](23_gta_vi_30_fps.md)) |
| Estabilidad: seis horas de juego en ocho partidas | 183 km, sin memoria nueva ni estados imposibles; 88 de 146 viajes llegan a tiempo, por el tráfico |
| Cuatro tareas reales a la vez | 347.000 imágenes, 9.795 lecturas, 0 errores; 0 carreras |
| Detector de errores de memoria | Sin accesos inválidos en menús, cinemáticas, guardado, vehículos, atracos, armas y cinco misiones |
| Pruebas de SunPlay OS y del concentrador | Siguen pasando |
| GTA Retro P4 y NEON REQUIEM | El módulo compilado es idéntico byte a byte al de antes |

## Rendimiento estimado

> **Lo actual, de la 1.7.0, está en [23](23_gta_vi_30_fps.md).** La tabla de aquí debajo es de la 1.6.0 y usa el modelo sin ajustar a la placa.

Todo se dibuja a la resolución que se elija, de 320 × 192 a 800 × 480: el mundo, la letra y los menús. De fábrica, 400 × 240.
**No cambia sola**: si algo no llega a tiempo, baja el detalle de lo lejano.

Código máquina del P4 en QEMU, 1,7 ciclos por instrucción. **No es una medida.** El presupuesto para 30 imágenes por segundo es de
33,3 ms. Las siete resoluciones y el cálculo ajustado a lo que se ve en la placa,
que sale más lento, están en [22](22_gta_vi_resolucion_global.md).

| Escena, ms: media · peor | 1.5.2 a 400 × 240 | 1.6.0 a 400 × 240 | 1.6.0 a 800 × 480 |
|---|---|---|---|
| Centro | 21,0 · 22,6 | 19,0 · 20,7 | 28,4 · 30,5 |
| Ciudad residencial | 29,3 · 32,4 | 27,0 · 30,1 | 44,0 · 50,3 |
| Financiero, de noche | 18,5 · 20,0 | 16,6 · 18,2 | 27,5 · 29,2 |
| Industrial | 21,2 · 23,8 | 19,4 · 21,9 | 26,9 · 31,5 |
| Playa | 21,8 · 23,6 | 19,7 · 21,3 | 30,6 · 34,0 |
| Paseo de la playa, multitud | 27,1 · 29,4 | 25,9 · 28,9 | 40,1 · 42,7 |
| Tráfico intenso | 28,2 · 30,8 | 25,7 · 29,7 | 41,7 · 48,9 |
| Al volante por el centro | 29,3 · 31,9 | 26,8 · 29,9 | 42,8 · 49,0 |
| Al volante, autopista | 27,8 · 30,1 | 25,6 · 28,1 | 41,5 · 45,5 |
| Suburbio | 21,5 · 24,4 | 19,0 · 22,0 | 30,2 · 34,8 |
| Centro, noche y lluvia | 19,9 · 20,9 | 18,0 · 19,3 | 28,2 · 29,8 |
| Sierra, mirador | 24,1 · 27,1 | 21,7 · 24,6 | 40,5 · 42,9 |

Según esta cuenta, a 400 × 240 cabe todo, pero en la placa se han visto unas 25 imágenes por segundo en sitios llenos con la 1.5.2: la buena es la
ajustada de [22](22_gta_vi_resolucion_global.md). A 800 × 480 cabe la mitad. Al cambiar de plano en la presentación hay imágenes
sueltas de hasta 138 ms. En *Rendimiento* se puede fijar el ritmo a 20 imágenes por segundo, ver qué parte de la física pesa y pasar un
banco de pruebas ([16](16_gta_vi_fisica.md)).

| Memoria | Uso |
|---|---|
| PSRAM | 20,0 MB, más 1,3 de programa; no crece jugando |
| Interna | 56 KB de módulo, 27 KB de datos y 28 KB de pilas, más el bloque de dibujo del sistema |
| Flash | Nada: jugando no se escribe |

La PSRAM es ajustada: calculo que SunPlay OS deja unos 22 MB libres, y la placa puede dejar menos. Si no hay sitio, el
sistema lo dice en vez de abrir el juego.

## Pruebas físicas

En este orden. Si falla una, no sigas: mándame qué has visto y una foto del medidor (F3).

| N.º | Prueba | Debe pasar |
|---|---|---|
| 1 | Copiar el `.spg` a la memoria y conectarla | Aparece *Listo para instalar* |
| 2 | Instalar en la propia memoria y *Jugar* | Llega al menú. **Es la clave:** ejecuta el juego desde la PSRAM |
| 3 | F3 en la calle, conduciendo por Downtown cinco minutos | Apunta imágenes por segundo y resolución |
| 4 | Memoria, teclado y ratón en el concentrador, y jugar | Los tres responden a la vez |
| 5 | Sacar la memoria jugando y volver a ponerla | Se para, espera y sigue |
| 6 | Desenchufar y enchufar teclado y ratón | Vuelven solos |
| 7 | Escuchar una conversación, un coche y la radio | Se entienden y no se cortan |
| 8 | Guardar, apagar, encender y cargar | La partida sigue igual |
| 9 | Una hora seguida | Sin reinicios ni tirones que vayan a más |

Usa un concentrador **con alimentación propia** si la memoria se desconecta sola o el teclado se apaga: el consumo de
los tres juntos no está medido. Los detalles del concentrador están en [09](09_usb_hub.md).

## Lo que no es como se pidió

| Pedido | Qué hay |
|---|---|
| 800 × 480 a 30 imágenes por segundo | En la mitad de las escenas; en las demás, entre 22 y 24. A 30 van 320 × 192, 360 × 216 y 400 × 240, la de fábrica |
| Lista cerrada de superficies por zona | Diferencias de hasta 0,4 km²: más agua y menos parques |
| Vecinos y coches a la vista | De 15 a 60 personas y de 7 a 30 vehículos a la vista en la ciudad, según el sitio ([19](19_gta_vi_calle.md)); el resto sigue su vida sin dibujarse |
| Reflejos | Agua, cristales y suelo mojado con un reflejo aproximado, no de la escena real |
| Voz de cada vecino | Dieciséis voces con tono variado, más ocho de personajes |
| Tienda en línea | No: la tienda es del juego, con dinero del juego |

**Pendiente:** todo lo de la placa; escuchar las voces y ajustar volúmenes; y comprobar que la historia engancha
jugándola una persona, que un robot no lo sabe.

## Historia: qué es oficial y qué no

Los nombres de Jason y Lucía y su punto de partida salen de la web oficial
([Jason](https://www.rockstargames.com/VI/jason), [Lucía](https://www.rockstargames.com/VI/lucia)):
él pasó por el ejército y trabaja en los cayos; ella sale de prisión y busca la vida que soñaba su madre.

**Todo lo demás es interpretación de esta edición**, sin nada tomado del guion: la bahía y sus barrios, Teo, Marisol,
Nadia, Chispa, la inspectora Salgado, Aurelio Montt, las misiones y los finales. También la **casa compartida**: no
consta que vivan juntos. Aquí empiezan cada uno en su sitio y la casa del cayo aparece en el capítulo 4.

Los delitos son mecánicas de juego abstractas, sin métodos reales. El equipo de combate es ficticio, no hay sangre y
quien cae se levanta.

## Para programar

### Auditoría de partida

El repositorio ya tenía motor propio, tráfico, policía, misiones, guardado seguro, SunPlay OS con su SDK y dos juegos
terminados en simulación. Se ha reutilizado todo; no se ha cambiado ninguna dependencia ni SunPlay OS. El mundo anterior
medía 2 km² y cargaba ciudad ya dibujada: a 14 km² no cabía, y por eso el mundo es nuevo.

### Piezas

| Pieza | Carpeta | Qué hace |
|---|---|---|
| Jugabilidad | `game/` | Lo que está aquí sustituye al archivo de `/game` con la misma ruta; lo demás se compila tal cual (`fuentes.mk`) |
| Mundo | `src/` | Construye edificios y suelo en la consola a partir de 5,5 MB de datos |
| Recursos | `herramientas/` | Generan ciudad, coches, personas, interiores, letra y voces |
| Consola | `puerto.cpp` | Lo único que conoce SunPlay OS |
| Pruebas | `sim/` | Simulador, robot, detectores y QEMU |

El motor `core/` tiene opciones nuevas que solo se activan con `GP4_VI`: relleno por ventanas de 36 líneas, para que
800 × 480 quepan en los 225 KB internos que ya había; carrocerías con variantes; y bruma que se acerca si falta tiempo.

**Dos cosas que no se ven en el PC.** En la PSRAM del P4 no funcionan las operaciones atómicas compuestas (`++`,
`exchange`): lo que las use va en memoria interna. Y la tarea que construye la ciudad lee sectores que el juego pone y
quita: solo se cambian con la puerta de `src/obra.h`. Hay una prueba para cada una.

### Construir

```
sunplay/apps/gta-vi-single/construir.sh          # deja build/gta-vi-single-edition-1.7.1.spg
sunplay/apps/gta-vi-single/herramientas/voces.sh # solo si cambian los diálogos de la historia
sunplay/apps/gta-vi-single/herramientas/voces2.sh # solo si cambian las frases de la calle: graba las nuevas
```

Hacen falta Python 3 con numpy, scipy, pillow, shapely 2.1 y fonttools; g++; y el compilador de ESP-IDF 5.5. Las voces
se toman del paquete ya hecho si no se graban otra vez.

### Probar

```
make -C sunplay/apps/gta-vi-single/sim -j4       # SAN=1: errores de memoria; TSAN=1: carreras
build/sim_vi/prueba_campana RAIZ 0 22 1          # RAIZ/gp4 contiene los recursos (build/apps/gta-vi-single/datos)
```

| Prueba (`sim/`) | Comprueba |
|---|---|
| `prueba_calles` · `prueba_vida` · `prueba_escenas` | Red de calles · tráfico y vecinos · cinemáticas |
| `prueba_campana` · `prueba_menus` · `prueba_guardado` | Historia · pantallas y ajustes · partidas |
| `prueba_animacion` · `prueba_puertas` · `prueba_vehiculos` · `prueba_robos` | Lo de [15](15_gta_vi_acciones.md) |
| `prueba_armas` | Lo de [14](14_armamento.md) |
| `prueba_fisica` · `prueba_banco` | Lo de [16](16_gta_vi_fisica.md) |
| `prueba_accidentes` | Los 16 escenarios de [17](17_gta_vi_accidentes.md), y lo que nunca debe pasar |
| `prueba_poblacion` | Lo de [18](18_gta_vi_poblacion.md): el padrón dato a dato y la ciudad en marcha |
| `prueba_multitud` · `prueba_dialogos` | Lo de [19](19_gta_vi_calle.md): gente y vehículos a la vista, conversaciones, voces y subtítulos |
| `prueba_orientacion` · `prueba_resolucion` | Lo de [20](20_gta_vi_lejos_y_resolucion.md): hacia dónde miran los lejanos, niveles de detalle y las siete resoluciones |
| `prueba_larga` · `prueba_hilos` | Horas seguidas · las cuatro tareas a la vez |
| `consola/probar.sh` | El paquete dentro de SunPlay OS, con memoria, teclado y ratón |
| `spx.sh` · `qemu/qemu.sh` | El módulo real del P4 · coste, perfil y atómicas en PSRAM |

`prueba_calles` señala un desnivel de casi un metro en una carretera de sierra y lo cruza con un coche en los dos sentidos: pasa sin daños.

## Licencias

Letra Figtree (SIL OFL 1.1). Voces de la calle: Supertonic 2 (OpenRAIL-M) y Kokoro (Apache-2.0). Voces de la historia, de
Piper: `ald` (es_MX, dominio público), `claude`
(es_MX, Apache-2.0) y `daniela` (es_AR, CC BY-SA 4.0). No imitan a ningún actor. La lista completa está en
[NOTICE](../NOTICE) y en los créditos del juego.
