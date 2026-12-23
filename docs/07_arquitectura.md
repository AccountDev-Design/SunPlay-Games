# 07 · Arquitectura

## Capas

| Carpeta | Qué es | Puede usar |
|---|---|---|
| `core/` | Motor de dibujo, modelos, texturas, paquetes | Nada más |
| `game/` | El juego completo | `core/` |
| `firmware/` | Pantalla, USB, sonido y tareas de la placa | `game/`, ESP-IDF |
| `tools/sim/` | Lo mismo en un PC, sin ventana, manejado por órdenes | `game/` |
| `tools/world/`, `bake_world.cpp`, `audio/` | Fabrican el contenido en el PC | — |

`core/` y `game/` no saben en qué máquina están: reciben memoria, archivos, mandos
y reloj a través de `game/platform.h`. Por eso el código que se prueba en el PC es
el mismo que se graba.

## Módulos del encargo

| Pedido | Dónde está |
|---|---|
| ENGINE | `core/`, `game/render.*`, `game/ui/`, `game/audio/` |
| WORLD | `game/world/` (carga, choques, clima), `tools/world/` (generador) |
| PLAYER | `game/player/`, `game/controls.*`, `game/input_hid.*` |
| NPC | `game/npc/` |
| VEHICLES | `game/vehicles/` |
| TRAFFIC | `game/traffic/` |
| CRIME | `game/crime/`, `game/crime_ui.cpp` ([10](10_criminalidad.md)) |
| GAMEPLAY | `game/gameplay/`, `game/session.*`, `game/intro/` |
| STORAGE | `game/storage/` |
| OPTIMIZATION | `game/opt/` |

`game/game.*` y `game/screens.cpp` unen todo: qué pantalla toca y qué hace cada menú.

## Una imagen, paso a paso

| Paso | Núcleo 0 | Núcleo 1 |
|---|---|---|
| 1 | Lógica: mandos, jugador, tráfico, peatones, misión, clima | Lee sectores y música en los huecos |
| 2 | Elige qué se ve y lo apunta | Igual |
| 3 | Geometría, mitad | Geometría, mitad |
| 4 | Espera a que la pantalla suelte la imagen anterior | Lee sectores |
| 5 | Relleno, desde arriba | Relleno, desde abajo |
| 6 | Menús e información | Lee sectores |
| 7 | Entrega la imagen; el PPA la gira y amplía ×2,5 | Lee sectores |

La tarea de sonido tiene prioridad sobre el dibujo en el núcleo 1. La de archivos,
la más baja: **el dibujo nunca espera a la unidad USB**. Si un sector no ha llegado,
se ve su versión lejana, que está siempre en memoria.

## Reglas que hay que respetar

- **Solo la tarea de archivos toca la USB.** El resto deja pedidos en
  `game/storage/storage.h` y mira el resultado después.
- **`Game`, `Controls` y todo lo que tenga `std::atomic` va en memoria interna.** En
  la PSRAM del P4 no funcionan las operaciones atómicas compuestas.
- **Nada de `new` ni `malloc` en el bucle.** Las reservas se hacen en `begin()`.
- **Grados y senos con `sinF`, `cosF` y `sinCos`** de `gp4/math.h`: los de la
  biblioteca cuestan varias veces más.
- Metros, eje Y hacia arriba, los modelos miran a +Z y un giro positivo es a la
  izquierda.

## Contenido

```
tools/world/gen_world.py  ->  world.bin          calles, terreno, edificios, objetos
tools/bake_world.cpp      ->  mundo.gp4          sectores listos para dibujar
                              comun.gp4          coches, personas, texturas, interiores
tools/ampliar_comun.cpp   ->  comun.gp4          añade modelos al final, sin rehornear la ciudad
tools/audio/make_audio.py ->  audio.gp4          efectos y música
tools/paquete.py          ->  contenido.man, GTARETRO.PKG
```

Todo sale de código con una semilla fija. No hay ningún recurso de otro juego.

## Cómo ampliar

| Quiero… | Toco… |
|---|---|
| Otra misión | `game/gameplay/missions_data.cpp`: es una lista de pasos |
| Otro local con interior | `SHOPS` en `tools/world/blocks.py` y su sala en `core/src/interiors.cpp` |
| Otro coche | `core/src/vehicles.cpp` (forma) y `game/vehicles/vehicle.cpp` (comportamiento) |
| Otra calle o zona | `tools/world/roads.py`, y regenerar |
| Otra pantalla de menú | `game/screens.cpp`: una función por pantalla |
| Otra tecla | `Settings::defaults` en `game/controls.cpp` |
| Otra infracción | `kCrime` en `game/crime/wanted.cpp` y una llamada a `commit()` |
| Persecuciones más o menos duras | `kFrom`, `kHide` (`wanted.cpp`), `kWant`, `kOnFoot` (`police.cpp`) |

Al cambiar el contenido, sube `kContentVersion` en `game/storage/content.h`: el
launcher ofrecerá reinstalar. Las partidas guardadas se conservan.

## Simulador

```
make -C tools/sim -j4
build/sim/juego CARPETA_USB AJUSTES run 1 tap ENTER wait Main 30 shot menu
```

`CARPETA_USB` es una carpeta que hace de unidad, preparada con
`preparar_usb.py --carpeta`. Las órdenes (teclas, ratón, teletransporte, hora, clima,
capturas, desconectar la unidad, jugar misiones solo) están en `tools/sim/juego.cpp`.
