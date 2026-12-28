# GTA VI The Single Edition: física de los vehículos

Qué cambia en la versión 1.2.0: neumáticos por rueda, choques en tres dimensiones, chapa que se hunde, piezas que saltan, humo
y fuego, y un medidor para saber qué cuesta cada cosa. **Nada de esto se ha probado en la placa.** Los tiempos salen de QEMU y son estimaciones.
Lo que vino después, con vuelcos y personas despedidas, está en [17](17_gta_vi_accidentes.md).

## Qué hay

| Sistema | Archivo | Resumen |
|---|---|---|
| Sonda | `game/opt/sonda` | Ciclos del P4 (CSR `cycle`) por subsistema, percentiles y memoria. Apagada cuesta una comparación |
| Banco | `game/opt/banco` | Siete situaciones que salen siempre igual; la última, desde la 1.3.0. En la consola, en QEMU y en el PC |
| Índice espacial | `game/vehicles/rejilla.h` | Casillas de 8 m, sin memoria dinámica, contando el tamaño de cada vehículo |
| Suelo y paredes | `game/world/collision` | Cota sin normal; cada vehículo recuerda el suelo si no se mueve y los obstáculos de alrededor |
| Paso fijo y niveles | `game/vehicles/dinamica.cpp` | 1/60 s, con interpolación si sobra tiempo (cámara lenta) |
| Neumáticos | `game/vehicles/goma`, `tyres()` | Curva de Pacejka en una tabla de 97 valores; cuatro ruedas con su carga, superficie, giro y deriva |
| Choques | `collide()` | Hasta cuatro puntos, altura compartida, masa, centro de gravedad, rozamiento, cabeceo y balanceo |
| Chapa, piezas y partículas | `game/vehicles/destrozos` | Nueve zonas por coche, 10 piezas y hasta 96 partículas en depósitos fijos |

**La chapa no añade mallas.** Las de los coches ya tenían «huesos» para las puertas. Al cargar un modelo, los vértices de la
carrocería se reparten en zonas, y hundir una es darle otra matriz. Cada deformación deja quieto el plano que la separa de la
vecina: por eso no se abre. Un coche intacto se dibuja como antes.

### Niveles

| Nivel | Quién | Cálculo |
|---|---|---|
| A · Completa | El jugador, los implicados en un choque (2,5 s) y los sueltos a menos de 44 m | Cuatro neumáticos, 60 pasos por segundo |
| B · Simple | Los demás sueltos hasta 260 m | El modelo de antes, 30 pasos por segundo |
| C · Lejana | El tráfico que va por su carril y el parque de 1.000 | Lo lleva `Traffic` o `Fleet`, sin fuerzas |
| D · Dormida | Aparcados, y sueltos parados más de 1,2 s | Nada, hasta que algo los toque o los conduzcan |

Se entra en A a menos de 44 m y se sale a más de 58, con medio segundo de espera. Si la imagen llega tarde y los vehículos
cuestan más de 2 ms, `govern()` baja el tope de A de uno en uno y lo recupera despacio.

### Límites

| Límite | Valor | Dónde se cambia |
|---|---|---|
| Vehículos en A, además del jugador | 3, 8 o 14 | *Calidad de la física* |
| Pasos por imagen | 4 como mucho | `Vehicles::step` |
| Partículas | 40, 72 o 96; 0 sin *Partículas* | *Calidad de la física* · *Gráficos* |
| Piezas sueltas | 10, 16 s cada una, hasta 45 m | `Destrozos::kTrozos` |
| Coches con chapa hundida o puertas abiertas dibujados a la vez | 10, a menos de 34 m | `Vehicles::kBones` |
| Humo | De cerca, partículas; de 45 a 90 m, tres imágenes calculadas | `Destrozos::humear` |

## Medir en la placa

*Configuración · Rendimiento*, o F3 hasta la página que interese:

| Medidor | Enseña |
|---|---|
| Física | IPS, p95 y p99, MHz reales, tiempo de cada subsistema, vehículos por nivel y memoria usada y libre |
| Física y puerto serie | Lo mismo, y una línea cada 5 segundos por el puerto serie |

*Banco de pruebas* (desde el menú principal, sin partida abierta) recorre las siete situaciones en menos de dos minutos,
enseña una tabla y deja `banco.txt` con las partidas. No toca el guardado automático. Dos pasadas mueven los coches igual al
milímetro: si cambian los tiempos, es por el código o por la placa.

## Antes y después

Código máquina del P4 en QEMU, 1,7 ciclos por instrucción. **No es una medida de la placa.** Los tiempos por imagen de las tres
primeras no son del todo comparables: la conducción cambia, y la cámara acaba mirando otra calle.

| Situación | Vehículos, µs: antes | Solo optimizado, física de antes | Ahora, con todo | Imagen, ms: antes | Ahora |
|---|---|---|---|---|---|
| Centro | 187 | 108 | 162 | 24,3 · peor 27,4 | 25,1 · 28,3 |
| Residencial | 197 | 103 | 156 | 25,0 · 27,0 | 26,1 · 28,5 |
| Tráfico elevado | 224 | 122 | 185 | 24,8 · 27,8 | 25,5 · 28,6 |
| Choques en cadena | 724 | 366 | 674 | 19,9 · 20,3 | 21,1 · 21,6 |
| Veinte vehículos activos | 1.163 | 553 | 803 | 20,7 · 22,4 | 21,0 · 23,8 |
| Efectos de daño | 813 | 420 | 831 | 20,5 · 23,2 | 20,9 · 21,5 |

| Subsistema, con veinte activos (µs) | Antes | Ahora |
|---|---|---|
| Suelo | 419 | 228 |
| Paredes | 411 | 55 |
| Contactos | 139 | 133, con hasta cuatro puntos y el doble de pasos |
| Efectos | — | 13; 52 en la escena de daño |

Las doce escenas de [13](13_gta_vi_single_edition.md) quedan igual, con diferencias de 0,2 ms o menos. En «al volante por el
centro», la más justa, la media pasa de 27,2 a 27,4 ms, la peor de 37,2 a 37,5 y las lentas de 9 a 11 de cada 90.

Con el modelo de cachés, la media sube entre 0,2 y 0,7 ms, y 1,4 en los choques en cadena: cada vehículo ocupa ahora 348 bytes en
vez de 184.

| Memoria | Antes | Ahora |
|---|---|---|
| PSRAM del juego | 19.840 KB | 19.869 KB |
| Programa, en PSRAM | 826 KB | 879 KB |
| Interna del módulo | 39 KB | 41 KB |

**Dónde se va el tiempo de verdad.** Comparar los 48 vehículos entre sí costaba 0,05 a 0,14 ms de unos 20 a 25. Lo que manda es el
relleno de la imagen: 13 a 19 ms. Si en la placa hay que ganar tiempo, el sitio es ese.

## Conducción

De 0 a 72 km/h, cada clase tarda lo de antes con un 5 % de margen: 3,4 s la moto, 23,9 el autobús. Lo que cambia:

- Desde 72 km/h, los ligeros frenan en más metros (un turismo, 23,0 en vez de 20,9) y los pesados en menos (un autobús, 36 en vez de 42).
- Frenar a fondo en curva deja un 26 % menos de agarre para girar.
- El freno de mano bloquea las ruedas de atrás; al soltarlo, el agarre vuelve en 0,7 a 1,3 s.
- Delanteras, traseras y a las cuatro. El deportivo y la camioneta, sin control de tracción completo, se cruzan más.
- Hierba, arena y tierra restan agarre a cada rueda que las pisa.

El conductor automático, en 56 viajes por la ciudad: 49 llegan (antes 47), 115 golpes (137), 23 grúas (29) y un 1,6 % del tiempo
fuera de la calzada (2,1 %). La campaña se termina entera con las dos decisiones. En el tramo más difícil, con ocho semillas, pide
la grúa 11 veces, las mismas que antes.

## Pruebas

| Prueba | Qué comprueba |
|---|---|
| `prueba_fisica` | Índice y suelo iguales al bit que preguntándolo todo; conducción de las 12 clases; paso fijo; choques; niveles; chapa y depósitos |
| `prueba_banco` | El banco termina, sale igual dos veces, se cancela y no pide memoria |
| `qemu.sh SALIDA solo "12 13 14 15 16 17"` | El banco con el código del P4 |

`prueba_puertas` cambia en una cosa: las zonas de la chapa cuentan como carrocería.

| Clase de resultado | Qué |
|---|---|
| Compilación | Simulador y módulo del P4, sin avisos. El motor de los otros dos juegos no cambia ni un byte |
| Simulación en el PC | Las 15 pruebas de `sim/`, con la campaña entre ellas, los detectores de memoria y de carreras, y el paquete dentro de SunPlay OS simulado: instalación limpia y actualización desde la 1.1.0 sin perder la partida |
| QEMU | El módulo real con el cargador del sistema, los tiempos de arriba y ninguna operación atómica en PSRAM |
| Placa | **Nada** |

## En la placa, en este orden

1. *Banco de pruebas* y copiar `banco.txt`. Es lo que dice si los números de arriba valen.
2. Con el medidor *Física*, que los MHz salgan cerca de 360. Si no, los tiempos por subsistema no valen.
3. PSRAM libre tras diez minutos, y que no baje.
4. Conducir cinco minutos por el centro. Si se pasa de 33 ms, probar *Calidad de la física* en bajo: dirá si es la física.
5. Derrapar con el freno de mano, frenar en curva y chocar de frente y de lado: aquí manda el tacto, no un número.
6. Un choque de varios coches con humo a pantalla completa: es el peor caso de relleno.

## Lo que no es como se pidió

| Pedido | Qué hay |
|---|---|
| Humo denso | Claro: las partículas del motor solo suman luz. Uno oscuro pide otra operación de mezcla |
| Parachoques que se caen | Salta la pieza y el morro se hunde, pero la malla no lo tiene aparte: en el coche se sigue viendo |
| Puertas | La del jugador no se cae nunca, para que pueda salir. A más de 14 m, una perdida se vuelve a ver cerrada |
| Mallas por estado de daño | Deformación por zonas: con 500 modelos, tres mallas de cada uno no caben |
| Golpes en la partida guardada | Se guarda la salud, no la forma: al cargar, el coche sale con golpes propios de su estado |
| Resolución y frecuencia | Sin cambios: 400 × 240, 320 × 192 de emergencia y 30 o 20 por segundo ya existían |
