# GTA VI The Single Edition: accidentes, personas y cámara de cine

Qué trae la versión 1.3.0: vehículos que se levantan, caen y vuelcan de verdad, personas que salen despedidas y se vuelven a
poner de pie, una secuencia a cámara lenta que siempre termina, sonido según lo que choca, y más daños a la vista.

**Nada de esto se ha probado en la placa.** Los tiempos salen de QEMU y son estimaciones, no medidas.

![Un choque de frente a cámara lenta, en el simulador](img/gta_vi_accidente.jpg)

## Cómo encaja

Se amplía lo que había; no hay otro motor. Sobre sus ruedas, un coche sigue con la física de [16](16_gta_vi_fisica.md), que es
barata y conduce bien. Cuando un golpe lo levanta, un eje se queda en el aire o coge un bordillo de lado, pasa a ser un sólido
con seis grados de libertad, con la misma posición, velocidad y giro. Al posarse, vuelve a la de siempre.

```
choque en planta (dinamica) ──► collision_response ──► airborne (sólido) ──► vuelve a sus ruedas
        │                              │
        │ sacudida del asiento         └─► impact.h: cola de golpes ──► impact_audio ──► mezclador
        ▼                                                          └──► destrozos (chapa, cristal, luces)
npc_bridge ──► health_damage (cobra cada golpe una vez)
        │
        └─► character_physics (14 masas) ◄──► character_animation (9 estados) ──► de pie
                       │
                       └─► cinematic (cámara, tiempo) ──► Game: paso de la partida y tono del sonido
```

| Módulo pedido | Archivo | Qué hace |
|---|---|---|
| VehicleDynamics, TireDynamics | `vehicles/dinamica.cpp`, `vehicles/goma` | Los de la 1.2.0; ahora avisan cuando el coche deja de estar apoyado |
| RigidBodySolver | `hvde/rigid_body` | Giro con cuaternión, inercia de caja, apoyos con rozamiento |
| SuspensionSystem, AirbornePhysics, RolloverController | `hvde/airborne.cpp` | Muelle por rueda, gravedad, aterrizaje, bordillos, postura y volver a ponerlo en pie |
| CollisionDetection | `vehicles/rejilla.h`, `cajaCaja()` | El índice de siempre decide las parejas; después, cajas orientadas en 3D |
| CollisionResponse | `hvde/collision_response.cpp` | Impulsos con masa, altura del golpe y rozamiento; muros; sacudida de los asientos |
| VehicleDamage | `vehicles/destrozos` | Capó, retrovisores, faros por esquina, luna en tres estados, arañazos y golpes |
| CharacterPhysics | `hvde/character_physics` | 14 masas, huesos de longitud fija, topes y músculos que no empujan el cuerpo |
| CharacterAnimationController | `hvde/character_animation` | Los nueve estados y la postura de cada momento |
| NPCPhysicsBridge | `hvde/npc_bridge` | Quién sale despedido y por dónde; la misma vía para el protagonista y los demás |
| HealthDamageController | `hvde/health_damage` | Cuatro categorías, dirección, protección y un solo cobro por golpe |
| CinematicController | `hvde/cinematic`, `player/camera` | Las cinco fases, la cámara y la escala del tiempo |
| ImpactAudioSystem | `hvde/impact_audio`, `audio/audio` | Nueve categorías por capas; tono y amortiguado a cámara lenta |
| PhysicsProfiler | `opt/sonda`, `opt/banco` | Dos tramos nuevos, el trabajo del segundo núcleo y una séptima situación, *expulsiones* |

Las rutas cuelgan de `sunplay/apps/gta-vi-single/game/`.

## Vehículos

- **Choques.** Cuentan la velocidad relativa, la masa, el ángulo y la altura a la que pega cada clase. El impulso se conserva
  y nunca aparece energía.
- **Aire.** Caen con la gravedad y conservan avance y giro. Al caer, los muelles absorben casi todo; si no llegan, toca la chapa.
- **Vuelcos.** Nada decide que un coche vuelque. Resbalando de lado en llano, ninguna clase lo hace, ni a 86 km/h. De lado
  contra un bordillo aguantan a 22 km/h y vuelcan a 54.
- **Volcado.** El protagonista puede pedir la grúa (E), salir a gatas (F) y, desde fuera, empujarlo hasta ponerlo en pie (F).
  Los demás salen solos. Un coche de misión vuelve a sus ruedas con su conductor.

## Personas

`NORMAL → IMPACT_REACTION → EJECTION → AIRBORNE → FALLING → GROUND_CONTACT → DOWNED → RECOVERY → STANDING`

El asiento sigue al coche y el cuerpo sigue con la velocidad que llevaba: la diferencia es la **sacudida**. Si pasa de lo que
aguanta el asiento, sale por el hueco que tiene de cara, con la velocidad y el giro del momento.

| Aguanta, en m/s | Frente | Costado | Detrás | Arriba | Moto |
|---|---|---|---|---|---|
| Turismo | 11,5 | 10 | 16 | 13 | 4,8 |

Camiones y autobuses, un 25 % más. Con la puerta o el parabrisas perdidos, bastante menos. Está en `UmbralSalida`.

En el aire manda la física. La animación solo dice hacia qué postura tiran los músculos, y la elige por la dirección, el giro y
el tiempo que queda hasta el suelo: estirado, molinete, ovillo, protegido, de lado o de espaldas. Se levanta según ha caído: de
espaldas, de bruces o por cada costado, y empieza justo en la postura en que lo ha dejado la caída.

| Nivel | Cuándo | Cálculo |
|---|---|---|
| Cerca | Hasta 34 m | Todo, a 120 pasos por segundo |
| Medio | Hasta 95 m, o si sobran cuerpos | Sin músculos ni paredes |
| Lejos | Más allá | La caída sencilla de siempre, con la misma velocidad y postura |

Seis cuerpos a la vez como mucho, uno siempre reservado al protagonista. Sin heridas a la vista.

### Salud

| Categoría | Desde (m/s) | Quita al empezar |
|---|---|---|
| IMPACT_LIGHT | 2,5 | 0 |
| IMPACT_MODERATE | 5 | 7 |
| IMPACT_SEVERE | 8,5 | 24 |
| IMPACT_EXTREME | 13 | 52 |

De lado cuenta más, por detrás menos, y en moto mucho más. La hierba amortigua y resbalar por el asfalto rasca. Un mismo golpe
se cobra una vez; si va a más, solo la diferencia. Se respeta lo de antes: el protagonista no baja de 5 y acaba en el hospital.
Se ajusta en `TablaSalud`.

## Secuencia

| Fase | Qué pasa | Dura |
|---|---|---|
| A · Impacto | Se prepara la cámara | Un instante |
| B · Lenta | El tiempo baja a 0,25 | 0,2 s |
| C · Seguir | La cámara acompaña al cuerpo y se acerca | Hasta que cae |
| D · Caída | Se queda con él y el tiempo empieza a soltarse | 1 s |
| E · Fin | Tiempo, sonido y cámara vuelven a lo normal | 0,85 s |

Va con el reloj de verdad y tiene un **tope de 8,5 s**. También la cortan E, la pausa, el menú, un fundido o que el cuerpo
desaparezca: en todos los casos el tiempo vuelve a 1. Con vecinos solo salta si el protagonista está en el choque, y no más de una
cada 14 s.

*Configuración · Jugabilidad* y *Cámara*: **Cámara lenta en accidentes** (No, 0,25, 0,35 o 0,5) y **Plano de cine en accidentes**.
La física va a paso fijo: a cámara lenta, los coches y las personas acaban en el mismo sitio que a velocidad normal.

## Sonido

28 grabaciones propias, hechas con fórmulas en `herramientas/impactos.py`: metal, cuerpo, cristal, hormigón, asfalto, vehículo,
vuelco, aterrizaje y trozos, tres de cada una, y el roce de la chapa. Cada golpe lleva hasta cuatro capas según los materiales,
la fuerza y la clase. Nunca suena dos veces seguidas la misma, y como mucho hay siete a la vez.

## Límites

| Límite | Valor | Dónde |
|---|---|---|
| Vehículos sueltos a la vez, además del jugador | 2, 4 o 6 | *Calidad de la física* |
| Cuerpos con todo el cálculo | 2, 4 o 6 | *Calidad de la física* |
| Marcas en la pintura, por coche | 4 | `Vehicle::marca` |
| Golpes en cola, por imagen | 16 | `Impactos` |
| Sonidos de golpe a la vez | 7 | `ImpactAudio::maximo` |

Todo sale de depósitos fijos: al chocar no se pide memoria.

## Pruebas

`sim/prueba_accidentes.cpp` juega con la partida entera, no con piezas sueltas.

| N.º | Escenario | Resultado en el PC |
|---|---|---|
| 1 | Colisión leve | Cambio de 2,8 m/s, chapa 0,03 |
| 2 | Moderada | 8,1 m/s, chapa 0,50 |
| 3 | Frontal grave, 137 km/h entre los dos | 20,1 m/s, chapa 0,80, sin volcar |
| 4 | Lateral | 6,7 m/s quien embiste y 9,4 el embestido |
| 5 | Trasera | El de delante sale empujado, 7,1 m/s |
| 6 | Contra obstáculos de la ciudad | 33 lanzamientos, ninguno los atraviesa |
| 7 | En el aire | Error de 0,08 m/s² sobre la gravedad |
| 8 | Aterrizaje | Las 12 clases acaban sobre sus ruedas |
| 9 | Vuelco justificado | 0 en llano; 4 de 4 contra el bordillo a 54 km/h |
| 10 | Expulsión del protagonista | Pasa por todos los estados |
| 11 | Expulsión de un vecino | Igual, por la misma vía |
| 12 | Contacto con el suelo | No flota. En 17 accidentes distintos, lo más que se mete algo en el suelo son 9 cm |
| 13 | Daño | Un cobro por golpe; más velocidad, más daño |
| 14 | Sonidos | Las nueve categorías, 0 repetidas seguidas |
| 15 | Recuperar la velocidad normal | Siempre, también al cortarla de cinco maneras |
| 16 | Recuperar al personaje | De pie, con el mando y andando |

| No debe pasar | Comprobado con |
|---|---|
| Animaciones congeladas o personajes flotando | 18 accidentes distintos, y minuto y medio de golpes seguidos |
| Penetraciones importantes | Entre 5 y 11 cm como mucho, según la pasada |
| Vuelcos aleatorios | 33 derrapes y 40 conducciones a volantazos: ninguno. El mismo choque acaba igual dos veces |
| Cámara lenta permanente | Reloj, sonido y cámara, comprobados al acabar cada secuencia |
| Daños duplicados | Por persona, accidente y fase |
| Sonidos repetitivos | 300 golpes: ninguna grabación dos veces seguidas |
| Pérdidas graves de rendimiento | El banco de abajo |

| Clase de resultado | Qué |
|---|---|
| Compilación | Simulador y módulo del P4, sin avisos |
| Simulación en el PC | Las 16 pruebas de `sim/`. La campaña, por tramos y con las dos decisiones: 23 de 23 misiones. Tres horas de juego sin memoria nueva. Sin errores de memoria ni carreras |
| SunPlay OS simulado | Instalar, jugar, quitar la memoria, guardar y salir; y actualizar desde la 1.2.0 conservando la partida |
| QEMU | El módulo real con el cargador del sistema, los tiempos de abajo y ninguna operación atómica fuera de la memoria interna |
| Placa | **Nada** |

Al probar salieron dos fallos que ya estaban en la 1.2.0, y quedan corregidos:

- En «Turno de noche», quien hay que seguir podía quedarse atrapado para siempre en un cruce bloqueado.
- El guardado automático de una partida recién empezada no apuntaba el sitio: al continuar, el personaje salía en la esquina del
  mapa. Las partidas que ya lo tengan vuelven al principio de la historia.

## Rendimiento estimado

Código máquina del P4 en QEMU, 1,7 ciclos por instrucción. El presupuesto es de 33,3 ms. **No es una medida de la placa.**

| Situación del banco | 1.2.0, ms: media · peor | 1.3.0 | Vehículos, ms | De ellos, sólidos | Personas, ms |
|---|---|---|---|---|---|
| Centro | 25,1 · 28,3 | 25,1 · 28,3 | 0,18 | 0 | 0 |
| Residencial | 26,1 · 28,5 | 26,0 · 28,3 | 0,17 | 0 | 0 |
| Tráfico elevado | 25,5 · 28,6 | 25,6 · 28,7 | 0,21 | 0 | 0 |
| Choques en cadena | 21,1 · 21,6 | 21,0 · 21,8 | 1,38 | 0,48 | 0 |
| Veinte vehículos activos | 21,0 · 23,8 | 21,5 · 24,1 | 1,20 | 0,29 | 0 |
| Efectos de daño | 20,9 · 21,5 | 22,3 · 23,2 | 1,77 | 0,58 | 0 |
| Expulsiones | — | 23,5 · 25,0 | 0,87 | 0,18 | 1,46 |

Ninguna de esas imágenes llega tarde. La media de las doce escenas de [13](13_gta_vi_single_edition.md) cambia 0,1 ms o menos.
«Al volante por el centro» sigue siendo la más justa: 9 de cada 90 imágenes pasan de 33,3 ms, igual que antes de este cambio.

| Memoria | 1.2.0 | 1.3.0 |
|---|---|---|
| PSRAM del juego | 19.869 KB | 20.051 KB, de ellos 155 de sonidos |
| Programa, en PSRAM | 879 KB | 996 KB |
| Interna del módulo | 41 KB | 42 KB |

El manifiesto pide ahora 21.200 KB de PSRAM en vez de 20.900.

El medidor *Física* (F3) enseña también el trabajo del segundo núcleo y lo que el primero lo espera. En el PC y en QEMU sale a
cero: solo se mide en la consola.

## En la placa, en este orden

1. Que el juego abra. Pide 300 KB más de PSRAM: si no hay sitio, el sistema lo dice.
2. *Banco de pruebas* y copiar `banco.txt`. La fila *expulsiones* es la nueva.
3. Un choque de frente a toda velocidad con el medidor *Física*: que la media no pase de 33 ms ni durante la cámara lenta.
4. Tres accidentes seguidos y comprobar que el tiempo, el sonido y la cámara vuelven siempre a lo normal.
5. **Escuchar los golpes en el altavoz de la placa.** Nadie los ha oído: el volumen y los graves están ajustados sobre el papel.
6. Volcar un coche en un bordillo, salir a gatas, empujarlo y volver a subir.
7. Atropellar y chocar por el centro diez minutos, y mirar que la PSRAM libre no baje.
8. Si va justo, *Calidad de la física* en bajo y repetir el paso 3.

## Lo que no es como se pidió

| Pedido | Qué hay |
|---|---|
| Sonido con posición | El juego suena en mono: solo cambia el volumen con la distancia |
| Lunas por separado | El parabrisas se raja y salta; las laterales comparten color con él y se van a la vez |
| Techo hundido | No es una zona aparte: al volcar se rompen lunas y retrovisores, pero el techo no se aplasta |
| Todos los ocupantes salen despedidos | Conductores y copilotos. Autobuses, coches de misión y acompañantes de la historia, no: si no, una misión podría quedarse sin terminar |
| Daños en la partida guardada | Se guarda la chapa. Las marcas, los faros y las lunas vuelven enteros |
| Detección continua | Pasos cortos: 1/60 s, y 1/120 al ir suelto. En las pruebas nadie atraviesa un muro a 200 km/h, pero no hay un barrido general |
