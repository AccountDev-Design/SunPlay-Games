# Armamento de GTA VI The Single Edition

**Estado:** funciona y está probado en simulación. **Nada se ha probado en la placa.**

Todos los modelos son inventados: formas de juguete, sin mecanismos ni medidas de armas reales. No hay sangre y quien cae
se levanta.

## Jugar

| Tecla (a pie) | Acción |
|---|---|
| Flechas izquierda y derecha | Cambiar de arma. En el coche siguen cambiando la emisora |
| 1 a 8 | Sacar esa; otra vez, guardarla |
| Flecha abajo | Guardar o sacar la última |
| E | Recoger del suelo · entrar en la armería · comprar |
| Botón derecho · izquierdo | Apuntar · disparar |

Con el esquema de teclas *Flechas* se cambia con los números, porque las flechas ya sirven para andar.

Se llevan hasta ocho. Con la mochila llena, al recoger otra se deja en el suelo la de la mano, con sus cargas. Jason y Lucía
llevan cada uno lo suyo, y todo se guarda en la partida. Una detención quita las cargas, no
las armas: se rellenan en la armería.

En pantalla solo aparece la silueta y las cargas, menos de dos segundos, al cambiar, recoger o disparar; y mientras se apunta. El
contador fijo que había junto al minimapa ya no está.

## De dónde salen

| Origen | Cuántas | Cómo |
|---|---|---|
| Armería | 26 | De 420 a 5.600 $. También se venden las que sobran y se rellenan las cargas |
| Caídas | — | Agentes y pandilla llevan modelos del catálogo. Al quedar fuera de combate dejan el suyo tres de cada cuatro veces |
| Escondites | 8 | Una sola vez cada uno: miradores, faro, lagunas, playa, muelle, humedal y bosque |
| Contactos | 6 | Al terminar *El mismo coche*, *La antena*, *Expediente perdido*, *Portada*, *Sin luz* y *Todo el barrio* |

| Familia | Modelos |
|---|---|
| Fusiles | Ceiba 7, Manglar, Centella, Farallón, Pelícano, Barlovento, Cordillera, Tamarindo, Relámpago, Gavilán |
| Subfusiles | Muelle 40, Tranvía, Guayaba, Cocuyo, Marejada, Bolero, Linterna, Trompo, Cigarra, Neón 84 |
| Escopetas | Doña Perla, Almirante, Rompeolas, Caimán, Tormenta, Bocana, Trinidad, Martillo, Cangrejo, Pleamar |
| Proyectores (luz, sonido y discos) | Espumadera, Vinilo, Faro, Sirena, Medusa, Colibrí, Volcán, Cometa, Órbita, Tiburón |

El bastón, el pulsor y la ráfaga de siempre siguen estando.

## Armería Ceiba

Está en la avenida Poniente, en Residential City, con su icono en el mapa. El proyecto no tenía un sitio fijado para una armería:
**la ubicación es una elección de esta edición, no un dato de Rockstar.** Es un edificio que ya existía, el último de la lista
de locales, así que los demás conservan su sitio y su número.

Si se agrede o se dispara al vendedor, o se le apunta más de un segundo:

1. Salta la alarma. El vigilante agarra al protagonista, lo lleva de espaldas hasta la puerta y lo empuja; en la calle trastabilla
   y cae. Son unos segundos con cámara propia. Quien sale por su pie antes, se ahorra el empujón.
2. La policía lo sabe al momento: una estrella por la agresión y otra si el vendedor queda fuera de combate. El local tiene
   cámara, así que además queda un expediente con la ropa que llevaba: cambiarse despista, como en los atracos.
3. Si queda fuera de combate, la tienda cierra 12 horas de juego (24 y 36 si se repite), con la persiana echada. Al reabrir, el
   vendedor no atiende durante otras 36 a quien lo hizo. Si solo hubo amenaza, no cierra, pero lo veta 12 horas.

No hay botín: no aparece ningún arma ni dinero. Es el único comercio que no se puede atracar.

## Para programar

| Pieza (`game/arsenal/`) | Qué hace |
|---|---|
| `catalog` | Los 40 modelos: manejo y receta de piezas. La usan el PC y la consola |
| `forge` | Construye en la consola la malla de cada arma cuando hace falta, en una memoria fija para 12 |
| `hold` | Agarre a dos manos. Lo llama `Body::update`: es el mismo sistema de animación, no otro |
| `arsenal` | Mochila, cambio, escondites, regalos y silueta en pantalla. Agacharse a recoger es `Player::stoop`, igual que con lo demás |
| `armory` | Tienda, incidente, expulsión, cierre y memoria |

- El número de un arma prolonga `Gear`: 1 a 3, el equipo de siempre; 64 a 103, el catálogo. Ese número va en la partida guardada. `CrimeSystem::gear` y `ammo` siguen siendo
  lo que hay en la mano. Para dar un arma desde otro sistema: `crime.arsenal.give(id, cargas)`.
- Añadir un modelo es añadir una fila a `kArm`. Las piezas usan los 16 colores de `kArmColor`, que salen de paletas que ya existían: el
  juego usa 427 de las 430 que admite.
- Gestos nuevos en `gestures`: `Shove`, `Push` y `Stumble`.
- La partida crece por el final. Las antiguas se cargan y conservan su equipo.

| Coste | |
|---|---|
| PSRAM | 178 KB más, medidos en el simulador justo antes y después de añadirlo. De ellos, 160 son la memoria fija de las mallas |
| `comun.gp4` | 8 KB más. Con las mallas dentro del paquete habrían sido 600 |

## Pruebas

`build/sim_vi/prueba_armas RAIZ [parte] [CAPTURAS]`: catálogo, inventario, recogida y escondites, compra, incidente, otras maneras y
guardado. Usa el juego completo y las mismas teclas que una persona.

En la placa, cuando se pueda:

| N.º | Prueba | Debe pasar |
|---|---|---|
| 1 | F3 y cambiar de arma varias veces andando | Sin tirones al sacar un modelo por primera vez |
| 2 | Tiroteo con varios agentes armados | Los FPS se mantienen como en la prueba 3 del documento 13 |
| 3 | Entrar en la armería y ver las cuatro familias | Los modelos se ven y giran sin saltos |
| 4 | Provocar el incidente | La escena entera, sin tirón al salir a la calle |
| 5 | Guardar, apagar, encender y cargar | Vuelven armas, cargas y tienda cerrada |
