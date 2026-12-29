# GTA VI The Single Edition: la calle llena, las voces y la resolución

Qué trae la versión 1.5.0: aceras y calzadas con gente y tráfico de verdad a la vista, voces naturales con conversaciones y
reacciones, subtítulos que se pueden leer y una resolución que no cambia sola. La historia, las misiones, los diálogos y el
guardado no se tocan.

**Nada de esto se ha probado en la placa.** Los recuentos y las imágenes son del simulador. Los tiempos salen de QEMU: son
estimaciones, no medidas.

![A la izquierda la 1.4.0 y a la derecha la 1.5.0, mismo sitio y misma hora](img/gta_vi_calle_antes.jpg)

## Cuánta gente se ve

Se cuenta a quien está dentro del encuadre, a menos de 130 m (260 los vehículos) y sin un edificio delante. No cuentan los que
existen en la memoria y no se ven. Mismo sitio, misma hora y misma dirección, 30 segundos quieto; media y, entre paréntesis, el
momento con menos.

| Sitio y hora | Personas, 1.4.0 | Personas, 1.5.0 | Vehículos, 1.4.0 | Vehículos, 1.5.0 |
|---|---|---|---|---|
@VISTA@

Lo más que he visto a la vez en una imagen son 66 personas en el centro y 32 vehículos en la ciudad residencial. En cuanto se
mira a una pared hay menos: dando vueltas, la media baja a la mitad.

| Alrededor del jugador, a menos de 115 m la gente y 175 los vehículos | Personas | Vehículos |
|---|---|---|
| Centro, mediodía | 327 | 142 |
| Financiero | 298 | 134 |
| Playa | 268 | 110 |
| Residencial | 335 | 139 |
| Suburbio | 146 | 84 |
| Sierra | 3 | 6 |
| Centro, tres y media de la madrugada | 30 | 82 |
| 1.4.0, media de los barrios | 27 | 28 |

El tope es de 440 personas y 150 vehículos ligeros, más 40 y 48 con cuerpo entero.

### Cómo cabe

| Nivel | Quién | Cómo se dibuja |
|---|---|---|
| Ficha | Los 6.000 y los 3.500 | No se dibujan |
| Multitud y caravana | Los que están alrededor | Una figura sacada de los propios modelos, con los colores de esa persona o de ese coche |
| Cuerpo entero | Los de 15 a 48 m, según el sitio | Malla, animación, choques, puertas y conversación |

- Son los mismos 6.000 vecinos y 3.500 vehículos: nadie está dos veces. Al acercarse pasan de un nivel a otro en el mismo sitio y
  con el mismo paso. La prueba comprueba que nadie aparece ni desaparece a la vista.
- Las figuras (`figuras.bin`, 1 MB) son 14 cuerpos con 20 posturas y 21 vehículos, vistos desde varios ángulos.
- El trabajo se reparte entre los dos núcleos: uno prepara la geometría mientras el otro aún coloca objetos, y la calle se mueve
  mientras se pinta la interfaz.

## Qué hace la gente

![Público de un artista, fila en un quiosco, escaparates y una merienda en el césped](img/gta_vi_calle.jpg)

- **Nadie entra en casas, locales ni edificios.** Quien iba a entrar se queda ante el escaparate. La única excepción es un
  dependiente que ya estaba en la 1.4.0: sale a echar al jugador y vuelve a su mostrador.
- Filas ante quioscos y comercios, artistas en las plazas con gente que se para a mirar o a grabarlos, familias y amigos sentados
  en el césped o la arena, bancos, paradas de autobús, gente al teléfono y corredores.
- **Van con los suyos.** En un recorrido por ocho barrios salieron unos 560 grupos familiares, 450 de dos generaciones y una veintena
  de tres. Todos los que van juntos se conocen de verdad.
- Los conocidos que se cruzan se saludan con la mano o se paran a hablar.
- Si pasa algo grave, los de cerca gritan y corren, y luego alguien lo comenta o llama. Los testigos salen de la gente que había.

## Voces

| | |
|---|---|
| Voces | 16: seis de mujer, seis de hombre, tres policías y la central de radio. Las de la historia son las ocho de siempre |
| Frases nuevas | 541, en 82 situaciones |
| Grabaciones nuevas | 2.872, 97 minutos |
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
- **800 × 480 a 30 no cabe.** El mundo entero a esa resolución cuesta entre 38 y 63 ms, y el presupuesto son 33. He bajado su coste un
  25 % pintando de cuatro en cuatro puntos por dentro de cada pieza y de uno en uno en los contornos, y aun así no llega.

## Rendimiento estimado

Código máquina del P4 en QEMU, 1,7 ciclos por instrucción. **No es una medida de la placa.**

| Escena | 1.4.0 a 400 × 240, ms: media · peor | 1.5.0 Fluida | 1.5.0 Nítida |
|---|---|---|---|
@QEMU@

- El presupuesto es de 33,3 ms en Fluida y 50 en Nítida.
- Al volante, *Fluida* va justa: alguna imagen suelta pasa del presupuesto por décimas. *Nítida* baja a unas 16 por segundo.
- Mezclar el sonido cuesta entre 0,3 y 2,5 ms por imagen en su propia tarea, y no está en la tabla.
- El menú principal cuesta 41 ms, unas 24 imágenes por segundo.
- En la presentación, cada cambio de plano tiene una imagen de hasta 139 ms, como antes, con la pantalla en negro.

| Memoria | 1.4.0 | 1.5.0 |
|---|---|---|
| PSRAM del juego | 20.326 KB | 20.751 KB |
| Programa, en PSRAM | 1.039 KB | 1.165 KB |
| Interna del módulo | 42 KB | 52 KB |
| Paquete | 62 MB | 92 MB |

El manifiesto pide ahora 22.000 KB de PSRAM y 90 KB internos. **Va justo:** calculo que el sistema deja unos 22 MB libres.

Lo que se ve al cargar un sector tarda lo mismo que antes: 25 imágenes de media, y 52 la peor.

## La campaña, protegida

- `game/gameplay`, `game/intro` y `game/storage` son idénticos a los de la 1.4.0. También `mundo.bin`, `coches.bin`, `comun.gp4` e
  `interiores.bin`, y las 174 grabaciones de la historia, byte a byte.
- Las partidas de la 1.4.0 siguen valiendo.
- En misión hay menos gente y el tráfico de la 1.4.0. Si además te persigue la policía, la gente despeja la calle y las patrullas
  conducen como antes.

@CAMPANA@

## Pruebas

| Prueba | Con qué | Resultado |
|---|---|---|
| Gente y vehículos a la vista, grupos, filas, nadie entra, nadie aparece | `prueba_multitud` | Bien |
| Conversaciones, robo de coche, policía, historia y subtítulos | `prueba_dialogos` | Bien |
| Resolución fija con cada calidad, en el mapa, los ajustes y con sobrecarga | `prueba_menus` | Bien: 0 cambios |
| Las otras 14 de `sim/` | | Bien |
| Cuatro tareas a la vez, con detector de carreras | `prueba_hilos` | 0 carreras |
| Detector de errores de memoria | Menús, diálogos, multitud, vehículos, atracos, guardado y cinco misiones | 0 errores |
| El módulo real con el cargador del sistema | `spx.sh`, QEMU | Bien, y 0 atómicas fuera de la memoria interna |
| Instalar, jugar, perder la memoria USB, guardar, salir y actualizar | Consola simulada | @CONSOLA@ |
| Los otros juegos | El motor compilado | @OTROS@ |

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
| Conductores visibles | De cerca, el cuerpo; hasta unos 35 m, la silueta. Más allá, el cristal oscuro |
| Niños | No hay: en el juego hay atropellos y peleas. Las familias son de adultos de 18 a 87 años |
| Frases sin fin | 541. En una partida larga acabarás oyendo repetidas |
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
