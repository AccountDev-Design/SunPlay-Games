# GTA VI: animaciones, vehículos, robos y policía

Qué cambia en la versión 1.1.0 y cómo está hecho. El juego en general está en [13](13_gta_vi_single_edition.md) y las armas,
en [14](14_armamento.md).

**Estado:** funciona y está probado en simulación. **Nada se ha probado en la placa.**

![Andar, correr, recoger, sentarse, subir a una patrulla, un atraco, la puerta de un local y puertas de vehículos](img/gta_vi_acciones.jpg)

## Qué hay

### Animaciones

| Acción | Qué se ve |
|---|---|
| Caminar y correr | El pie de apoyo se queda clavado en el suelo. Zancada, cadera, brazos e inclinación cambian con la velocidad, el giro y la cuesta; cada persona anda a su manera |
| Parar y girar | Termina el paso y recoloca los pies de uno en uno |
| Saltar | Impulso, vuelo, piernas que buscan el suelo y rodillas que amortiguan |
| Sentarse y levantarse | Va al asiento, se da la vuelta, se inclina y baja, con los pies quietos. También los vecinos en los bancos |
| Hablar y esperar | Ocho gestos que se encadenan. En reposo cambia el peso, mira el reloj, se cruza de brazos o se rasca |
| Cada uso, su gesto | Recoger, nevera, beber, comer, mando de la tele, armario, mochila, tablero, lavarse, pagar, entregar… con el objeto en la mano |
| Levantarse del suelo | Se sienta, se apoya en las manos, en cuclillas y de pie |

### Vehículos

- Las puertas de los 500 modelos y de los de servicio **se abren de verdad**: una sola pieza que gira en su bisagra. El autobús
  tiene una hoja corredera por hueco.
- Protagonista, conductores, policías, acompañantes y pasajeros suben y bajan con la misma secuencia: rodean el coche, abren, meten una
  pierna, se sientan, meten la otra y cierran. A la moto se sube pasando la pierna por detrás. Con prisa, la puerta se cierra sola.
- Nadie aparece ni desaparece junto a un coche. Hay vecinos que cogen el suyo y coches que paran a dejar a alguien.
- Las puertas de los locales se abren al entrar y al salir. Las gasolineras, el varadero y una bodega no tienen pared donde
  ponerla y siguen con un fundido.

### Recoger cosas

Quien queda aturdido suelta lo que llevaba. Con **E** el protagonista se agacha, lo recoge y se levanta: el dinero va al bolsillo y
los objetos, a la mochila. Se venden en los bares y se guardan en la partida. Si nadie toca sus cosas, su dueño las recoge al
despertar; si faltan, pide ayuda.

### Atracos, investigación y multas

| Sistema | Cómo funciona |
|---|---|
| Atraco | En tiendas, gasolineras, cafés, bares, restaurantes, ropa y banco: botón derecho mirando a quien atiende. Unos ceden y otros se niegan; los clientes se agachan o huyen. Hay que recoger la bolsa en el mostrador |
| Aviso | Silencioso. La patrulla tarda según el barrio. Si te quedas dentro, entran dos agentes |
| Expediente | Lo grave deja uno con lo que vieron: ropa, coche, matrícula, cámara. Una pareja investiga en el lugar. Desde la 1.5.1 el mapa ya no marca la zona |
| Reconocimiento | Un agente que te ve con esa ropa o ese coche se fija, pregunta por radio y va a por ti. Cambiarse lo despista y los días lo enfrían |
| Multas | Por poca cosa, un agente la escribe y te vas. Si apuntan la matrícula de tu coche, llega sola. Lo que no pagas queda en deuda |
| Comisaría | Se pagan las multas y se cierran expedientes. *Teléfono, Expediente* dice qué tienen de ti |
| Detención | Se pierden el botín, los objetos y las cargas de las armas, y se pagan las multas abiertas |
| El local | Cerrado hasta la mañana siguiente, dos días sin venderte, una semana más caro y con menos caja |

Es una mecánica de ficción: no explica ni reproduce métodos reales.

## Qué se sabe de GTA VI

No he podido abrir las páginas, solo leer lo que resumen los buscadores, y son guías y prensa, no documentos de Rockstar. Coinciden en que
se pueden atracar tiendas en partida libre, en que la policía acude cuando alguien da el aviso y en que la ropa y el
vehículo sirven para reconocerte
([Red Bull](https://www.redbull.com/us-en/gta-6-gameplay-details), [Mobalytics](https://mobalytics.gg/gamebase/guides/grand-theft-auto-6-everything-new),
[Insider Gaming](https://insider-gaming.com/gta-6-reactive-npcs-criminal-profiles-police/)). También citan una zona del delito
que sigue marcada en el mapa ([AllThings.how](https://allthings.how/gta-6-gameplay-reveal-the-new-features-and-hidden-details-explained/)).

No he encontrado nada sobre recoger objetos de personas aturdidas. **Los detalles, los tiempos, las multas, los expedientes y las
consecuencias en cada local son invención de esta edición.**

## Qué está comprobado

| Prueba | Resultado en simulación |
|---|---|
| Deslizamiento del pie de apoyo | 1,3 % andando y 0,1 % corriendo. En la 1.0.0, con la misma medida: 105 % y 70 %. Por la calle, con giros y bordillos: 5 % el protagonista y 7 % los vecinos |
| Gestos | 20, sin tirones y con los pies quietos |
| Puertas | 512 vehículos: 0 piezas compartidas con la carrocería (eran 20.362 en 502) y 0 estiradas |
| Subir y bajar | 12 clases, por los dos lados |
| Gente que aparece o desaparece a la vista | 0 en una persecución, diez robos de coche y tres minutos de calle |
| Recoger | 12 de 12 llegan a la mochila |
| Atracos | 21, siete clases de local por tres equipos: casi todos ceden, y la policía acude siempre |
| Reconocimiento | A seis metros, unos 3 segundos con la misma ropa y más de 12 con otra |
| Detectores de memoria y de carreras | Sin errores |
| Partidas de la 1.0.0 | Se abren. Al revés, no: la 1.0.0 no abre las nuevas |

## Pendiente de probar en la placa

| N.º | Prueba | Debe pasar |
|---|---|---|
| 1 | F3 en Downtown, andando y conduciendo, con la policía detrás | Imágenes por segundo parecidas a antes |
| 2 | Subir y bajar de una patrulla, una furgoneta, un autobús y una moto | Una sola puerta, sin parpadeos ni huecos |
| 3 | Caminar, correr y girar cerca de la cámara | Los pies no patinan |
| 4 | Atracar un café, salir y cambiarse de ropa | Aviso, patrulla y expediente en el teléfono |
| 5 | Dejar a alguien aturdido y recoger sus cosas | El dinero sube y el objeto está en la mochila |
| 6 | Guardar, apagar y cargar | Siguen los objetos y los expedientes |
| 7 | Escuchar al dependiente y las puertas | Se entienden y suenan a tiempo |

## Límites

- Las manos no tienen dedos: agarran por la muñeca.
- Las caras tienen ocho ojos y ocho bocas dibujados. No llega a hiperrealismo; el límite es el tiempo por imagen.
- Dormir y ducharse siguen acabando en un fundido.
- Más allá de 34 metros las puertas no se dibujan abiertas.
- Durante las misiones no se puede atracar ni te reconocen por lo de otro día, para no romper la historia.

## Para programar

| Pieza | Archivo |
|---|---|
| Marcha y colocación de pies y manos | `game/player/rig.*` |
| Gestos | `game/player/gestures.*`: posturas clave en centímetros y grados |
| Quién está apoyado y dónde | `Body` en `game/player/people.*` |
| Subir y bajar | `game/vehicles/boarding.*` |
| Puertas de los locales | `game/world/doors.*` |
| Recoger, atracos, expedientes | `game/crime/loot.cpp`, `heist.cpp`, `cases.*` |
| Pruebas | `sim/prueba_animacion`, `prueba_puertas`, `prueba_vehiculos`, `prueba_robos` |

Las piezas de cada puerta llevan un hueso en la malla cercana (`core/src/vehicles.cpp`, solo con `GP4_CAR_VARIANTS`). **Al soldar
vértices hay que respetar el hueso** (`core/src/model.cpp`): si no, el borde de la carrocería se va con la puerta y parece que hay dos.
