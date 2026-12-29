# GTA VI The Single Edition: la calle llena, las voces y la resolución

Qué trae la versión 1.5.0: aceras y calzadas con gente y tráfico de verdad a la vista, voces naturales con conversaciones y
reacciones, subtítulos que se pueden leer y una resolución que no cambia sola. La historia, las misiones, los diálogos y el
guardado no se tocan.

**Nada de esto se ha probado en la placa.** Los recuentos y las imágenes son del simulador. Los tiempos salen de QEMU: son
estimaciones, no medidas.

**La 1.5.1 cambia tres cosas de esta página** ([20](20_gta_vi_lejos_y_resolucion.md)): solo se escribe lo que se le dice al jugador, la
resolución se elige entre siete, y los lejanos ya miran hacia donde van.

![A la izquierda la 1.4.0 y a la derecha la 1.5.0, mismo sitio y misma hora](img/gta_vi_calle_antes.jpg)

## Cuánta gente se ve

Se cuenta a quien está dentro del encuadre, a menos de 130 m (260 los vehículos) y sin un edificio delante. No cuentan los que
existen en la memoria y no se ven. Mismo sitio, misma hora y misma dirección, 30 segundos quieto; media y, entre paréntesis, el
momento con menos.

| Sitio y hora | Personas, 1.4.0 | Personas, 1.5.0 | Vehículos, 1.4.0 | Vehículos, 1.5.0 |
|---|---|---|---|---|
| Centro, mediodía | 4 (3) | **59** (51) | 3 (0) | **14** (8) |
| Centro, seis de la tarde | 1 (0) | **35** (32) | 1 (0) | **7** (5) |
| Financiero, una de la tarde | 2 (1) | **26** (20) | 1 (0) | **8** (5) |
| Paseo de la playa, cuatro de la tarde | 6 (6) | **52** (46) | 3 (1) | **12** (8) |
| Ciudad residencial, cinco de la tarde | 4 (4) | **28** (25) | 4 (0) | **29** (20) |
| Industrial, diez de la mañana | 3 (1) | **13** (8) | 1 (0) | **12** (6) |
| Suburbio, once de la mañana | 4 (4) | **17** (13) | 1 (1) | **13** (10) |
| Costanera, nueve de la mañana | 5 (4) | **33** (31) | 2 (0) | **9** (6) |

Lo más que he visto a la vez en una imagen son 66 personas en el centro y 36 vehículos en la ciudad residencial. En cuanto se
mira a una pared hay menos: dando vueltas, la media baja a la mitad.

| Alrededor del jugador, a menos de 115 m la gente y 175 los vehículos | Personas | Vehículos |
|---|---|---|
| Centro | 317 | 142 |
| Financiero | 280 | 136 |
| Playa | 271 | 113 |
| Residencial | 348 | 145 |
| Industrial | 292 | 125 |
| Suburbio | 148 | 80 |
| Sierra | 1 | 7 |
| Centro, tres de la madrugada | 30 | 84 |
| 1.4.0, media de los barrios | 27 | 28 |

El tope es de 440 personas y 150 vehículos ligeros, más 40 y 48 con cuerpo entero.

### Cómo cabe

| Nivel | Quién | Cómo se dibuja |
|---|---|---|
| Ficha | Los 6.000 y los 3.500 | No se dibujan |
| Multitud y caravana | Los que están alrededor | Una figura sacada de los propios modelos, con los colores de esa persona o de ese coche |
| Cuerpo entero | Los de 15 a 48 m, según el sitio | Animación, choques, puertas y conversación. Con malla, las nueve personas más cercanas; las demás, con su figura |

- Son los mismos 6.000 vecinos y 3.500 vehículos: nadie está dos veces. Al acercarse pasan de un nivel a otro en el mismo sitio y
  con el mismo paso. La prueba comprueba que nadie aparece ni desaparece a la vista.
- Las figuras (`figuras.bin`, 1 MB) son 14 cuerpos con 20 posturas y 21 vehículos, vistos desde varios ángulos.
- El trabajo se reparte entre los dos núcleos: uno prepara la geometría mientras el otro aún coloca objetos, y la calle se mueve
  mientras se pinta la interfaz.

### Conducir por una ciudad llena

- **Al volante hay menos tráfico que a pie:** la quinta parte en tu sentido, algo más de la mitad de frente y un tercio en las calles
  que cruzan. Se ven unos ocho vehículos de media.
- Un toque de parachoques en una cola ya no saca al otro de su carril: antes bastaba para parar la calle entera. Si insistes, cede.
- Tras un golpe de verdad, los conductores vuelven a su carril en unos cinco segundos.
- Aun así se va **más despacio que en la 1.4.0**: un robot que guarda cola hace 33 km/h de media, y antes 51. Se puede bajar en
  *Configuración*, con *Densidad de tráfico*.

## Qué hace la gente

![Un artista y su corro, una fila, un robo con sus subtítulos, una orden policial y dos vecinos que hablan](img/gta_vi_calle.jpg)

- **Nadie entra en casas, locales ni edificios.** Quien iba a entrar se queda ante el escaparate. La única excepción es un
  dependiente que ya estaba en la 1.4.0: sale a echar al jugador y vuelve a su mostrador.
- Filas ante quioscos y comercios, artistas en las plazas con gente que se para a mirar o a grabarlos, familias y amigos sentados
  en el césped o la arena, bancos, paradas de autobús, gente al teléfono y corredores.
- **Van con los suyos.** En un recorrido por ocho barrios salieron unos 560 grupos familiares, 450 de dos generaciones y una veintena
  de tres. Todos los que van juntos se conocen de verdad.
- Doblan las esquinas por la acera. Antes, en la mitad de las esquinas cortaban por en medio del cruce.
- Los conocidos que se cruzan se saludan con la mano o se paran a hablar.
- Si pasa algo grave, los de cerca gritan y corren, y luego alguien lo comenta o llama. Los testigos salen de la gente que había.

## Voces

| | |
|---|---|
| Voces | 16: seis de mujer, seis de hombre, tres policías y la central de radio. Las de la historia son las ocho de siempre |
| Frases nuevas | 540, en 91 situaciones |
| Grabaciones nuevas | 2.872, 93 minutos |
| Conversaciones | 43, de dos a cuatro turnos |
| Tonos | Calma, alegría, sorpresa, duda, preocupación, nervios, enojo, miedo, grito, aviso, orden y radio |

Cada vecino tiene la voz que le toca por su sexo y su edad, algo más grave o más aguda que la de otro. Un reconocedor de voz ha
escuchado las 2.872 grabaciones para descartar las que no se entienden: se equivoca en el 1,4 % de las letras. **Yo no puedo
oírlas**; si alguna suena mal, dime cuál.

- **Conversaciones.** Dos que están juntos hablan por turnos, con un tema según lo que sean uno para otro, el sitio, la hora y el
  tiempo. No se repite ninguna en cuatro minutos.
- **Robar un coche.** El conductor se sorprende al ver abrirse la puerta, y luego protesta, duda, se pone nervioso, tiene miedo o
  pide ayuda según su carácter. Vuelve a hablar cuando te sientas en su coche, cuando arranca y cuando lo pierde de vista. El
  pasajero reacciona por su cuenta, los testigos comentan, y si hay policía cerca da el alto y avisa por radio.
- **Policía.** Órdenes, avisos, sospechas, instrucciones al compañero, petición de apoyo, accidentes y charla cuando no pasa nada.
  La central contesta por radio.
- **Para añadir más.** Las frases están en archivos de texto (`herramientas/guion`). `herramientas/voces2.sh` graba solo las nuevas y
  deja `voces_N.voz`; el juego abre los que haya, hasta ocho, sin recompilar.

## Subtítulos

El fallo: en cada imagen sin diálogo de historia, el juego mandaba callar todo lo que tuviera menos preferencia que la historia.
Por eso el subtítulo de un vecino duraba un instante, y su voz también.

Ahora todo lo que se dice pasa por el mismo sitio (`game/npc/dialogo`), que une voz, boca y subtítulo:

- El subtítulo sale cuando la voz empieza a oírse, dura lo que ella y nunca menos de lo que se tarda en leerlo.
- Las frases largas van por partes de dos renglones, cortadas donde respira la frase.
- Hay dos sitios en pantalla. Otra voz no quita el que se está leyendo salvo que importe más, y la historia manda siempre.
- Si alguien se calla a la mitad, su subtítulo se va con su voz.

En las pruebas, cero subtítulos cortados antes de tiempo, cero sin voz y cero solapados.

## Resolución

| Modo | Mundo | Salida e interfaz | Ritmo |
|---|---|---|---|
| Fluida, el de fábrica | 400 × 240, cada punto como cuatro iguales | 800 × 480 | 30 por segundo |
| Nítida | 800 × 480 | 800 × 480 | Hasta 20 por segundo |

- **No cambia nunca sola.** Se elige en *Configuración → Gráficos → Imagen* y ahí se queda. El ajuste de calidad ya no la toca. Si
  falta tiempo se recorta el detalle de lo lejano.
- La salida es siempre 800 × 480, punto a punto con la pantalla, sin ampliar ni suavizar.
- **800 × 480 a 30 no cabe.** El mundo entero a esa resolución cuesta entre 38 y 64 ms, y el presupuesto son 33. He bajado su coste un
  25 % pintando de cuatro en cuatro puntos por dentro de cada pieza y de uno en uno en los contornos, y aun así no llega.

## Rendimiento estimado

Código máquina del P4 en QEMU, 1,7 ciclos por instrucción. **No es una medida de la placa.**

| Escena | 1.4.0 a 400 × 240, ms: media · peor | 1.5.0 Fluida | 1.5.0 Nítida |
|---|---|---|---|
| Centro | 24,9 · 26,9 | 23,0 · 24,1 | 37,8 · 39,0 |
| Centro de noche con lluvia | 23,5 · 25,2 | 23,3 · 24,3 | 38,4 · 38,9 |
| Playa | 27,2 · 29,8 | 24,6 · 25,4 | 43,3 · 44,1 |
| Ciudad residencial | 27,3 · 31,4 * | 31,2 · 32,3 | 54,7 · 56,0 |
| Industrial | 20,3 · 23,6 * | 24,2 · 25,6 | 43,3 · 44,8 |
| Sierra | 22,2 · 23,5 | 23,5 · 24,6 | 47,5 · 48,1 |
| Financiero de noche | 19,6 · 21,7 | 19,0 · 20,6 | 37,9 · 38,1 |
| Al volante por el centro | 26,4 · 30,8 * | 31,9 · 33,6 | 61,7 · 63,4 |
| Al volante por la autopista | 28,1 · 28,8 * | 31,7 · 33,3 | 62,5 · 63,8 |
| Suburbio | 20,7 · 24,6 * | 22,9 · 25,0 | 44,2 · 46,0 |

\* Bajando la imagen a 320 × 192 para llegar. La 1.5.0 ya no lo hace.

- El presupuesto es de 33,3 ms en Fluida y 50 en Nítida.
- Contando además lo que se espera a la PSRAM, *Fluida* sale entre 16 y 28 ms de media, y a 33,5 en el peor supuesto.
- Al volante, *Fluida* va justa: alguna imagen suelta pasa del presupuesto por décimas. *Nítida* baja a unas 16 por segundo.
- Mezclar el sonido cuesta entre 0,3 y 2,5 ms por imagen en su propia tarea, y no está en la tabla.
- El menú principal cuesta 41 ms, unas 24 imágenes por segundo.
- En la presentación, cada cambio de plano tiene una imagen de hasta 139 ms, como antes, con la pantalla en negro.

| Memoria | 1.4.0 | 1.5.0 |
|---|---|---|
| PSRAM del juego | 20.326 KB | 20.790 KB |
| Programa, en PSRAM | 1.039 KB | 1.171 KB |
| Interna del módulo | 42 KB | 52 KB |
| Paquete | 62 MB | 92 MB |

El manifiesto pide ahora 22.100 KB de PSRAM y 90 KB internos. **Va justo:** calculo que el sistema deja unos 22 MB libres.

Lo que se ve al cargar un sector tarda lo mismo que antes: 25 imágenes de media, y 52 la peor.

## La campaña, protegida

- `game/gameplay`, `game/intro` y `game/storage` son idénticos a los de la 1.4.0. También `mundo.bin`, `coches.bin`, `comun.gp4` e
  `interiores.bin`, y las 174 grabaciones de la historia, byte a byte.
- Las partidas de la 1.4.0 siguen valiendo.
- En misión hay algo más de la mitad de gente y el tráfico de la 1.4.0. Si además te persigue la policía, la gente despeja la calle y
  las patrullas conducen como antes.
- Cuando una misión va a poner un coche junto a la acera, el tráfico le deja sitio.

Un robot ha jugado lo mismo en las dos versiones, con las mismas reglas:

| | 1.4.0 | 1.5.0 |
|---|---|---|
| Campaña entera, 16 partidas con las dos decisiones | 14 terminadas, 22 reintentos | 15 terminadas, 20 reintentos |
| Cada una de las 23 misiones, 24 veces | 548 de 552 | 546 de 552 |
| De esas, con algún reintento | 30 | 29 |

Las partidas que no terminan son del robot: agota cuatro intentos en la última misión, o pierde de vista a quien sigue. La diferencia
entre versiones cabe en el azar. Al comparar salieron tres fallos, ya corregidos: peatones que cortaban las esquinas por la calzada,
una calle sin hueco para el coche de una misión, y más atropellos de los debidos por lo primero.

## Pruebas

| Prueba | Con qué | Resultado |
|---|---|---|
| Gente y vehículos a la vista, grupos, filas, nadie entra, nadie aparece | `prueba_multitud` | Bien |
| Conversaciones, robo de coche, policía, historia y subtítulos | `prueba_dialogos` | Bien |
| Resolución fija con cada calidad, en el mapa, los ajustes y con sobrecarga | `prueba_menus` | Bien: 0 cambios |
| Las otras 14 de `sim/` | | Bien |
| Cuatro tareas a la vez, con detector de carreras | `prueba_hilos` | 0 carreras |
| Detector de errores de memoria | Menús, diálogos, multitud, vehículos, física, atracos, guardado y cinco misiones | 0 errores |
| Seis horas de juego en ocho partidas | `prueba_larga` | Bien: la memoria no crece y nada se queda sin dibujar |
| El módulo real con el cargador del sistema | `spx.sh`, QEMU | Bien, y 0 atómicas fuera de la memoria interna |
| Instalar, jugar, perder la memoria USB, guardar, salir y actualizar | Consola simulada | Bien. La partida de la 1.4.0 se abre con *Continuar* |
| Los otros juegos | El módulo compilado, antes y ahora | GTA Retro P4 y NEON REQUIEM, idénticos byte a byte |

## En la placa, en este orden

1. Que el juego abra. Pide 500 KB más de PSRAM y 10 internos: si no hay sitio, el sistema lo dice.
2. F3 en el centro a mediodía, quieto, andando y conduciendo cinco minutos. Mira imágenes por segundo y si se mantiene en 30.
3. Lo mismo en la ciudad residencial y en la autopista, que es donde va más justo.
4. Sube a un coche ajeno con alguien dentro y escucha: voz, subtítulo y que no se corten.
5. Quédate un minuto en una acera del centro. Mira si las voces se entienden en tu altavoz y si alguna suena mal.
6. Conducir a toda velocidad de un barrio a otro: que no aparezca gente ni coches delante.
7. *Imagen: Nítida*, y repetir el paso 2. Dime si te compensa.
8. Una misión del principio, otra de coches y la última.
9. Cargar una partida de la 1.4.0.
10. Una hora seguida, y que la PSRAM libre no baje.

## Lo que no es como se pidió

| Pedido | Qué hay |
|---|---|
| 800 × 480 a 30 imágenes por segundo | Una cosa o la otra: *Fluida* a 30 con el mundo a 400 × 240, o *Nítida* a 800 × 480 y hasta 20 |
| 6.000 vecinos a la vista | De 15 a 66 a la vez. Alrededor, hasta 440 |
| Conducir igual que antes | Más despacio: 33 km/h de media con un robot, y antes 51 |
| Conductores visibles | De cerca, el cuerpo; hasta unos 35 m, la silueta. Más allá, el cristal oscuro |
| Niños | No hay: en el juego hay atropellos y peleas. Las familias son de adultos de 18 a 87 años |
| Frases sin fin | 540. En una partida larga acabarás oyendo repetidas |
| Voces de actor | Son generadas por ordenador |

## Archivos

| Archivo | Qué hace |
|---|---|
| `game/npc/multitud` · `game/traffic/caravana` | La gente y el tráfico ligeros |
| `game/world/figuras` · `game/vehicles/siluetas` · `sim/figurar` | Las figuras y con qué se fabrican |
| `game/npc/dialogo` · `game/audio/voces` | Todo lo que se dice, y los bancos de voces |
| `herramientas/guion` · `voces2.py` · `voces2.sh` · `recorta_voces.py` | El guion y la grabación |
| `motor/relleno.cpp` | El relleno de este juego: bloques tapados, figuras y modo nítido |
| `sim/prueba_multitud` · `prueba_dialogos` · `calle` | Las pruebas nuevas y el recuento de lo que se ve |
