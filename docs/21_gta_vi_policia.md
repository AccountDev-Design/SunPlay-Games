# GTA VI The Single Edition: sistema policial V2

Fase 1 de la versión 1.6.0: una sola decisión de fuerza para toda la policía, pistola reglamentaria, agentes con estados, helicópteros y
descenso con cuerdas. La historia, las misiones y los diálogos no se tocan.

**Nada de esto se ha probado en la placa.** Está jugado en el simulador; los tiempos salen de QEMU y son estimaciones.

![Aviso con la palma, bastones, pistola, el helicóptero y el descenso, de día y de noche](img/gta_vi_policia.jpg)

## Qué fuerza usan

Lo decide `game/crime/amenaza` para todos a la vez. Ningún agente elige por su cuenta si saca el arma: por eso no se contradicen.

| Nivel | Cuándo | Qué hacen |
|---|---|---|
| Palabra | Una estrella, recién empezada | Se paran a unos pasos, enseñan la palma y le hablan |
| Manos | No hace caso, echa a correr o tiene dos estrellas | Lo persiguen y lo sujetan. Sin nada en la mano |
| Contener | Agrede a alguien, lleva un arma en la mano, el delito es grave o tiene tres estrellas | Bastones |
| Fuego | Ha disparado, ha tumbado a dos agentes, cinco estrellas, o cuatro con un motivo de peso | Pistolas; las unidades especiales, arma larga |

- **Pegar a un agente con las manos no hace que saquen la pistola.** Responden con el bastón.
- Sube de nivel en nivel, salvo que haya disparos. Y baja: quien guarda el arma y se queda quieto tres segundos deja de estar encañonado.
- La gravedad de cada delito está en una sola tabla, `kCrime`, en `game/crime/wanted.cpp`.

| Gravedad | Delitos |
|---|---|
| Leve | Alterar el orden, choque, daños a un vehículo, robar un coche aparcado, agresión, quitarle sus cosas a alguien |
| Grave | Atropello, robo con conductor, dejar a alguien fuera de combate, atraco, embestir a la policía, agredir a un agente |
| Extrema | Disparos, derribar a un agente |

## Estrellas

| Estrellas | Patrullas | Además |
|---|---|---|
| 1 | 1 | Aviso, y multa si es poca cosa |
| 2 | 2 | Persiguen, piden refuerzos y placan al que corre |
| 3 | 3 | Bastones y cerco |
| 4 | 4 | Unidades especiales, controles de carretera y **un helicóptero** |
| 5 | 5 | **Otro helicóptero**; hasta ocho agentes a pie |

El primer helicóptero sale unos seis segundos después de la cuarta estrella, y el segundo, a los catorce de la quinta. A los 105 segundos se va a
repostar (150 con cinco estrellas) y el relevo tarda: es el momento de escapar.

## Helicóptero

- **No sabe dónde estás.** Mira varias veces por segundo desde donde está, con edificios, tableros y túneles por medio. Entre los árboles, a pie, solo
  te distingue casi desde encima; de noche y con lluvia ve menos, salvo dentro del foco.
- Si te pierde, vuela en círculos cada vez más anchos alrededor de donde **cree** que estás y barre la zona con el faro. Lo que ve lo cuenta por la
  emisora, y así se enteran los de abajo.
- Vuela por encima de los tejados: mira lo que tiene delante y frena si no le da tiempo a subir.
- Modelo propio con puertas corredizas, piloto y agentes dentro, rotores, luces rojas y azules, luces de posición, faro orientable y sombra.
- Palas y turbina con distancia y efecto Doppler. Habla por el altavoz y por la radio; como toda la emisora policial, se oye y no se escribe.
- En el minimapa es un aspa que gira, solo si lo ves o lo oyes.

### Descenso

Busca un claro a 13 o más metros de ti: sin tejados, cables, farolas, agua ni coches. Se coloca de costado, abre las puertas, caen las cuerdas y bajan
de dos en dos, con tres maneras de bajar. Tarda unos 10 segundos. Cada agente existe desde que se asoma y, al tocar el suelo, es uno más de la policía.
Si te alejas antes de que salga nadie, lo deja. No baja gente si vas en coche en marcha ni si ya hay ocho agentes en la calle.

La cámara echa un vistazo de dos segundos hacia arriba, sin quitarte el mando, y como mucho una vez cada minuto y medio. Se apaga con la cámara
cinematográfica, en *Configuración*.

## Pistola

- Todos los agentes llevan una *Reglamentaria* en la cadera, con doce cargas. La sacan, la guardan y cambian el cargador con su gesto y su sonido.
- Al caer la dejan en el suelo tres de cada cuatro veces, con las cargas que les quedaban. Se recoge con **E** y va a la mochila como cualquier otra arma.
- No se multiplica: cada agente deja una sola aunque caiga varias veces, en el suelo hay cuatro como mucho, desaparecen a los 70 segundos y al recoger
  otra solo se suman cargas, hasta 45. No está en la armería, pero se puede vender allí.

## Estados de los agentes

Patrulla, investiga, advierte, persigue, arresta, inmoviliza, pide refuerzos, flanquea, registra, combate, vigila y vuelve. Salen todos de
`Police::officerThink`. Nadie repite su último gesto ni el que está haciendo el compañero de al lado. Al acabar la búsqueda enfundan, dan el aviso y
siguen su ronda.

## Pruebas

`build/sim_vi/prueba_policia CARPETA [parte 0..7] [CAPTURAS]`. En cada paso vigila además que no haya números inválidos, que nadie salte de sitio, que
el helicóptero no toque nada ni aparezca a la vista, y que nadie lleve un arma de fuego sin permiso.

| Parte | Resultado |
|---|---|
| Decisión de fuerza, 12 casos | Bien |
| Seis delitos leves | Ni una pistola; aviso en los seis |
| Agredir a un agente con las manos, tres veces | Bastones, 0 armas |
| Disparar y luego guardar el arma | Desenfundan a los 0,5 s, cada uno a su tiempo; después enfundan |
| Pistola: caer, recoger, duplicados, topes, disparar y guardar | Bien |
| Cinco niveles, a pie y en coche | 1, 2, 3, 4 y 5 patrullas; helicópteros 0, 0, 0, 1 y 2 |
| Helicóptero de día y de noche: encuentra, pierde, busca, recupera y se va | Bien |
| Descenso en cinco barrios | En cuatro de cinco encuentra un claro; 20 agentes por la cuerda, ninguno a más de 9 m/s |
| Diez minutos de persecuciones al azar | Bien, sin pedir memoria |
| Accesos de memoria inválidos (`SAN=1`) · carreras entre tareas (`TSAN=1`) | 0 · 0 |
| Las otras 20 pruebas del juego | Bien |

### La campaña

Un robot ha jugado la historia entera 28 veces con la 1.5.2 y 28 con esta versión, con las dos decisiones y las mismas semillas.

| | 1.5.2 | Esta versión |
|---|---|---|
| Campañas terminadas | 20 de 28 | 19 de 28 |
| Misiones repetidas, en total | 51 | 57 |
| Motivo más frecuente | Detenido en *Pleamar* | El mismo |

La diferencia cabe en el azar. Las que no acaban son detenciones en la última misión y atascos de tráfico del propio robot, como antes. De paso ha
salido que la frase «Está bien. Me rindo.» no tiene grabación: sale solo escrita. Ya pasaba en la 1.5.2.

**Fallo encontrado así.** Con el coche cercado, un agente y el jugador podían quedarse empujándose sin fin junto a la puerta: ni subía ni lo detenían.
Ahora, a los dos segundos lo sujeta, y también puede sacarlo por la otra puerta.

## Coste estimado

A 400 × 240, cinco estrellas y 25 segundos de persecución, con las dos fases terminadas. Las partidas no son idénticas: sirve para comparar, no como
medida.

| Escena, ms: media · peor | 1.5.2 | 1.6.0 |
|---|---|---|
| A pie, en el paseo de la playa | 30,2 · 33,9 | 30,0 · 32,7 |
| A pie, de noche en el centro | 18,8 · 21,6 | 17,9 · 20,3 |
| Al volante por el centro | 37,9 · 42,6 | 34,5 · 40,1 |

Con el modelo ajustado a lo que se ve en la placa sale más lento, entre 21 y 30 imágenes por segundo: está en
[22](22_gta_vi_resolucion_global.md). Los dos helicópteros gastan 0,04 ms de lógica; dibujarlos, entre 1 y 2 ms cuando están a la vista.

Memoria: 74 KB más de PSRAM (modelo y sonidos) y 44 de programa. Los totales, en [22](22_gta_vi_resolucion_global.md).

## Lo que no es como se pidió

| Pedido | Qué hay |
|---|---|
| Comunicaciones por radio nuevas | Se usan las frases de policía ya grabadas. Grabar otras pide descargar los modelos de voz, y no lo he hecho en esta sesión |
| Daños al helicóptero | No se puede derribar ni alcanzar. Quien baja por la cuerda tampoco recibe golpes hasta llegar al suelo |
| Refuerzos sin límite | Ocho agentes a pie y seis patrullas como mucho: es lo que cabe |

## En la placa, en este orden

1. Pega a un vecino delante de un agente: aviso, y nadie saca la pistola.
2. Sube a cuatro estrellas en el centro, de día: el helicóptero llega a los pocos segundos y no atraviesa edificios.
3. Métete en un local o bajo la autopista y espera: tiene que dejar de seguirte.
4. Lo mismo de noche: mira el foco y el medidor (F3).
5. Espera quieto a que bajen por las cuerdas. Luego, tumba a un agente y recoge su pistola.
6. Escucha las palas, las tres sirenas y la radio a la vez: sin cortes.

## Archivos

| Archivo | Qué hace |
|---|---|
| `game/crime/amenaza` | Nuevo. La decisión de fuerza |
| `game/crime/helicoptero` · `helicoptero_medidas.h` | Nuevos. Vuelo, vista, faro, cuerdas y dibujo |
| `herramientas/helicoptero.h` | Nuevo. El modelo |
| `sim/prueba_policia.cpp` | Nuevo. Las pruebas |
| `game/crime/police` · `crime` · `wanted` · `radio.h` | Estados, equipo, placaje, pistolas en el suelo, gravedad de los delitos y helicópteros en la red |
| `game/arsenal/catalog` · `hold` · `forge.h` | La pistola, cómo se empuña y la funda |
| `game/player/gestures` · `people.cpp` | Alto, desenfundar, enfundar, otear, placaje y rodilla en tierra |
| `game/npc/crowd` · `dialogo` | Quien cuelga de una cuerda; la voz desde el aire |
| `game/hvde/cinematic` | El vistazo |
| `herramientas/impactos.py` · `game/audio` · `game/game.cpp` | Cinco sonidos nuevos y las sirenas |
