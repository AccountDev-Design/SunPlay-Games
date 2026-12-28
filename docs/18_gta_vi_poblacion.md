# GTA VI The Single Edition: 3.500 vehículos y 6.000 vecinos

Qué trae la versión 1.4.0: un parque de 3.500 vehículos, cada uno de un modelo distinto y con su conductor, y 6.000 vecinos con
nombre, familia, amigos, trabajo y horario. La historia, las misiones, los diálogos y el guardado no se tocan.

**Nada de esto se ha probado en la placa.** Los tiempos salen de QEMU y son estimaciones, no medidas.

![Vecinos con los suyos y coches con quien los conduce, en el simulador](img/gta_vi_poblacion.jpg)

## Recuento

Contado sobre los datos del paquete por `herramientas/poblacion.py` y comprobado otra vez, ya cargados en el juego, por
`sim/prueba_poblacion.cpp`.

| Pedido | Hay |
|---|---|
| 3.500 vehículos | 3.500 |
| Como mucho 2 o 3 modelos repetidos | 0. Son 3.500 modelos de 71 carrocerías y 60 marcas inventadas |
| Un conductor visible para cada uno | 3.500 conductores distintos, todos del padrón: no se suman a los 6.000 |
| 6.000 vecinos únicos | 6.000 nombres y 6.000 combinaciones distintas de cuerpo, ropa, pelo, piel y calzado |
| Relaciones de verdad | 7.224 grupos y 36.083 parejas de conocidos. Nadie está sin nadie |

| Zona | Vehículos | Vecinos |
|---|---|---|
| Downtown | 780 | 1.260 |
| Residential City | 560 | 1.500 |
| Financial District | 390 | 720 |
| Vice Beach | 400 | 780 |
| Suburban City | 320 | 780 |
| Industrial District | 230 | 330 |
| Aeropuerto | 130 | 200 |
| Autopistas | 420 | — |
| Bosques y montañas | 140 | 110 |
| Carreteras rurales | 130 | 80 |
| Parques | — | 240 |

El centro y el financiero tienen 614 y 661 vehículos por km²; el suburbio, 258.

| Clase | Cuántos | Clase | Cuántos |
|---|---|---|---|
| Turismos | 810 | Camiones | 136 |
| Todoterrenos | 707 | Motos | 110 |
| Compactos | 469 | Taxis | 84 |
| Deportivos y cupés | 438 | Autobuses | 58 |
| Camionetas | 330 | Patrullas | 26 |
| Furgonetas | 320 | Ambulancias | 12 |

## Vehículos

![48 de los 3.500 modelos](img/gta_vi_vehiculos.jpg)

- **Diferencias de verdad.** Cambian las medidas, el morro, la caída de la zaga, las puertas, los faros, la parrilla, los
  parachoques, los pasos de rueda, el techo, la carga y el equipo. Color, matrícula y textura no cuentan. Un modelo solo entra
  en el catálogo si se separa lo bastante de todos los de su clase.
- **Comprobado en la malla final.** La prueba compara el contorno de los 3.500 por arriba, por abajo, a lo largo y a lo ancho. La
  pareja más parecida difiere 5,8 mm de media en todo el contorno, y además lleva piezas distintas; lo normal son 3,5 cm.
- **Los de antes siguen.** Los 1.000 vehículos de la 1.3.0 conservan número, plaza, color y matrícula. Los 500 que repetían
  modelo estrenan uno. Las 26 furgonetas antiguas tienen ahora cabina con cristal, para que se vea al conductor.
- **El mismo código para todos.** Física, tráfico, carriles, semáforos, luces, choques, sonido y daños son los que ya había. Cada
  modelo solo aporta sus medidas y su asiento.

| Dónde está cada uno | Cuántos |
|---|---|
| Tiene plaza en la calle y sale de ella | 997 |
| Trabaja en la calle: taxi, autobús, reparto, patrulla | 397 |
| Duerme en un garaje y sale cuando su dueño lo necesita | 2.106 |

De día circulan entre 1.500 y 1.800 a la vez; a las tres de la madrugada, unos 250. Alrededor del jugador hay unos 24 en el
centro, 28 en la ciudad residencial, 19 en el suburbio y 7 en la sierra. Son fichas que avanzan por su carril; las que
están cerca del jugador tienen cuerpo.

## Conductores

- El conductor es su dueño, siempre el mismo. Va sentado donde toca en cada carrocería, con las manos en el volante y girándolo.
- Aparece y desaparece con su vehículo. Mientras conduce no puede estar en la calle, y al bajar es la misma persona.
- Más o menos uno de cada siete lleva además a alguien de la familia o a un amigo que tenía el rato libre.
- Cerca se dibuja el cuerpo entero, los siete más próximos; a media distancia, su silueta tras el cristal, con su piel y su ropa.
- Si dejó el coche aparcado, vuelve andando hasta él y se lo lleva.

## Vecinos

| Grupo | Cuántos | Qué comparten |
|---|---|---|
| Hogares | 2.517; 2.110 de dos o más | Portal, y los hijos, los apellidos de sus padres |
| Parentelas | 530 | Hermanos, padres, abuelos o primos en casas distintas |
| Amigos | 2.239 | Un sitio y unos días para verse. El 82 % de las parejas de amigos son de barrios distintos |
| Compañeros de trabajo | 892 | El edificio y el turno |
| Estudiantes | 111 | Clase y horario |
| Vecinos de escalera | 839 | Portal o manzana |
| Parroquianos | 96 | Un bar, un café o una plaza |

- Las relaciones van por número de persona, no por cercanía, y valen igual en los dos sentidos.
- **Horario.** Trece oficios y ocho costumbres: madrugar, hacer deporte, leer, charlar, quedarse en casa, trasnochar… Salen 5.542
  días distintos entre 6.000 personas, con unos ocho cambios de actividad al día.
- **Citas.** Los amigos quedan. Quien llega antes espera; al verse se saludan y siguen juntos.
- **En grupo.** Andan a la par por la acera, esperan en los cruces, se giran al hablar, entran juntos en los locales y, si uno se
  asusta o cae, los demás reaccionan. Entre el 40 y el 75 % de quienes se ven de día van con alguien suyo.
- **Se reconocen.** Dos que se conocen y se cruzan se saludan; los más cercanos se paran, y si tienen tiempo, siguen juntos.
- Caminan hacia un sitio de su vida, y en cada cruce eligen la calle que los acerca. Si llueve, se resguardan.
- Al hablar con un vecino, el subtítulo dice su nombre.

## Cómo cabe

| Nivel | Quién | Qué cuesta |
|---|---|---|
| Ficha | Los 6.000 y los 3.500 | Nada mientras nadie los mire |
| Agenda | Los 6.000, 125 por imagen | Menos del 1 % de la imagen |
| Lista | Quien estaría en la calle a menos de 190 m | Una comparación |
| Cuerpo | Los que rodean al jugador, hasta 36 | Animación, cara, choques y conversación |

El parque también se repasa por turnos y con más frecuencia cuanto más cerca. No hay copias: cada persona y cada vehículo está
en un solo nivel, y al alejarse vuelve a su ficha con lo que recuerda.

**Mallas.** 3.500 modelos ocuparían 148 MB. `src/compacta` los deja en 37 MB, y cada uno va en tres piezas: de cerca, a media
distancia y de lejos. Solo se lee la que hace falta, y todas comparten 800 KB de PSRAM.

| Archivo | Qué hace |
|---|---|
| `herramientas/catalogo.py` | Los 3.500 modelos y la distancia mínima entre ellos |
| `herramientas/poblacion.py` | Hogares, parientes, amigos, trabajos, conductores y reparto por barrios |
| `herramientas/compactar.h`, `src/compacta` | Comprimir y descomprimir las mallas |
| `game/npc/folk` | Padrón: quién es quién, agenda, citas y compañía |
| `game/npc/crowd` | Los que tienen cuerpo: grupos, saludos, destinos, esperas y su propio coche |
| `game/vehicles/fleet` | El parque: garajes, salidas según la agenda del dueño y búsqueda por zonas |
| `game/traffic` | Conductor y acompañante de cada vehículo; los autobuses de línea salen del parque |
| `core/src/vehicles.cpp` | Carrocerías nuevas. Solo existen con `GP4_CAR_VARIANTS`: en los otros juegos el código compilado es idéntico |

## La historia

No se ha tocado ningún archivo de misiones, escenas, diálogos ni guardado. Además:

- Durante una misión vuelven los límites de gente y tráfico de la 1.3.0, no se forman grupos y nadie se queda junto al objetivo.
- Ningún coche nuevo tiene su plaza a menos de 80 m de un sitio que nombre una misión.
- Quien sube a un coche rodea también los que tenga pegados. Hizo falta: con más coches aparcados, el jugador podía empujar uno
  hasta dejarlo morro con morro, y Chispa se quedaba encajado entre los dos en «Todo el barrio». Con 3.801 casos así preparados
  a propósito, en la 1.3.0 no llegaban a la puerta 922; ahora llegan todos.
- Las partidas de la 1.3.0 siguen valiendo: mismo archivo, mismo sitio, misma misión.

| Comprobación | 1.3.0 | 1.4.0 |
|---|---|---|
| Campaña entera jugada por el robot, con las dos decisiones | 7 de 9 partidas | 8 de 8 |
| Las 23 misiones por separado, con ocho semillas | 182 de 184 | 183 de 184 |
| Otras cuatro semillas, con el código definitivo | — | 92 de 92 |
| «Pleamar», la última, 24 semillas | 24 de 24 | 24 de 24 |
| «El abogado», 30 semillas | 27 de 30 | 29 de 30 |

En «El abogado» hay un fallo que ya estaba: si el jugador pierde al perseguido y deja su coche cruzado en la calle, al repetir la
misión ese coche puede cerrarle el paso y la misión no avanza. Se arregla apartándolo, o abandonando la misión y volviendo a
empezarla. No lo he tocado: es de la misión.

## Pruebas

| N.º | Pedida | Con qué | Resultado |
|---|---|---|---|
| 1 | 3.500 vehículos | `prueba_poblacion` | Bien |
| 2 | Repetidos | Ídem, las 3.500 formas | 0 |
| 3 | Conductores asignados | Ídem | 3.500, enlazados en los dos sentidos. Todo lo que circula lleva el suyo |
| 4 | Carriles, giros, semáforos y curvas | `prueba_vida`, `prueba_calles`, `prueba_larga` | Bien |
| 5 | 6.000 vecinos | `prueba_poblacion` | Bien |
| 6 | Relaciones y grupos | Ídem | Todos los que van juntos se conocen de verdad |
| 7 | Conducta según la hora | Ídem, ocho barrios y horas | De madrugada, 4 vecinos alrededor; de día, entre 23 y 28 |
| 8 | Pasar de un sector a otro | Ídem, ida y vuelta | Nadie se duplica ni cambia de cara; los aparcados son los mismos |
| 9 | Partidas largas | `prueba_larga` | Tres horas en cuatro partidas, 137 km: la memoria no crece y nadie se pierde |
| 10 | Carga alta en el centro | `prueba_banco`, QEMU | La tabla de abajo |
| 11 | Historia y misiones | `prueba_campana` | La tabla de arriba |
| 12 | Que lo anterior siga | Las otras 13 pruebas de `sim/` | Todas pasan |
| 13 | SunPlay OS y JC4880P443C | Consola simulada y módulo real en QEMU | Instala, juega, pierde la memoria USB, guarda, sale y actualiza desde la 1.3.0. **En la placa, nada** |

Sin accesos inválidos a memoria ni carreras entre tareas, y ninguna operación atómica fuera de la memoria interna.

## Rendimiento estimado

Código máquina del P4 en QEMU, 1,7 ciclos por instrucción. El presupuesto es de 33,3 ms. **No es una medida de la placa.**

| Escena | 1.3.0, ms: media · peor | 1.4.0 |
|---|---|---|
| Centro | 26,5 · 28,6 | 24,9 · 26,9 |
| Centro de noche con lluvia | 22,4 · 24,0 | 23,5 · 25,2 |
| Playa | 27,2 · 29,4 | 27,2 · 29,8 |
| Ciudad residencial | 28,0 · 32,4 | 27,3 · 31,4 |
| Industrial | 23,1 · 27,5 | 20,3 · 23,6 (a 320 × 192) |
| Sierra | 21,4 · 22,4 | 22,2 · 23,5 |
| Financiero de noche | 18,4 · 22,6 (a 320 × 192) | 19,6 · 21,7 |
| Al volante por el centro | 27,3 · **37,5** | 26,4 · 30,8 |
| Al volante por la autopista | 27,1 · 28,9 | 28,1 · 28,8 |
| Suburbio | 25,8 · 28,5 | 20,7 · 24,6 (a 320 × 192) |

- Al volante por el centro ya no llega tarde ninguna imagen; antes, 9 de cada 90.
- La simulación cuesta unos 0,5 ms más: hay 28 coches y 26 vecinos alrededor en vez de 22 y 22. Se compensa con mallas más
  ligeras de lejos y con el ajuste automático, que en el industrial y el suburbio baja antes la resolución.
- A igual resolución, 400 × 240: industrial 23,0 frente a 23,1 ms, suburbio 25,9 frente a 25,8 y residencial 31,1 frente a 32,9.
- En el banco de pruebas, *Tráfico elevado* sube de 25,6 · 28,7 a 26,7 · 30,2 ms. Las otras seis cambian menos de medio milisegundo.
- En la presentación, preparar cada plano lleva 16 imágenes lentas en vez de 5. La pantalla está en negro mientras tanto.

| Memoria | 1.3.0 | 1.4.0 |
|---|---|---|
| PSRAM del juego | 20.051 KB | 20.326 KB |
| Programa, en PSRAM | 996 KB | 1.039 KB |
| Interna del módulo | 42 KB | 42 KB |
| Paquete | 34 MB | 62 MB |

El manifiesto pide ahora 21.500 KB de PSRAM en vez de 21.200.

## En la placa, en este orden

1. Que el juego abra. Pide 300 KB más de PSRAM: si no hay sitio, el sistema lo dice.
2. F3 en el centro a mediodía, a pie y conduciendo cinco minutos. Mira imágenes por segundo, resolución y la línea *coches*.
3. Conducir a toda velocidad de un barrio a otro. **Es lo que más puede fallar:** las mallas se leen de la memoria USB mientras
   juegas. Si los coches aparecen tarde o a saltos, apúntalo.
4. Mirar de cerca varios coches parados en un semáforo: conductor sentado, manos en el volante, nada que atraviese la puerta.
5. Seguir a un grupo dos manzanas, y volver a las tres de la madrugada: tiene que haber muy poca gente.
6. Una misión del principio y otra de coches, enteras.
7. Cargar una partida de la 1.3.0 y comprobar que sigue donde estaba.
8. Una hora seguida, y que la PSRAM libre no baje.
9. Si va justo, bajar *Tráfico* y *Peatones* en *Configuración* y repetir el paso 2.

## Lo que no es como se pidió

| Pedido | Qué hay |
|---|---|
| Hijos | Todos los vecinos son mayores de edad, de 18 a 87 años, y los hijos son hijos adultos. En el juego hay atropellos y peleas, y no he querido poner niños |
| 3.500 vehículos y 6.000 vecinos a la vez | Existen todos, con su horario en marcha, pero con cuerpo solo los que rodean al jugador: unos 28 vehículos y 26 vecinos de fábrica |
| Conductor siempre visible | De cerca, el cuerpo; hasta unos 35 m, la silueta, y en motos y descapotables hasta 62. Más allá se ve el cristal oscuro: a esta resolución serían dos puntos |
| Entrar en casa o en la oficina | Entran en los locales con interior. En los demás edificios llegan al portal, pero no se les ve entrar |
| Saludos y encuentros | Pocos por minuto: entre 26 personas de 6.000 es raro cruzarse con un conocido. Lo que se ve a menudo son los grupos |
| Conversaciones | Con gestos y las frases que ya había. No hay voces nuevas que hablen de su familia |
| Más cruces y maniobras | El tráfico conduce igual que en la 1.3.0. Hay más, no uno nuevo |
