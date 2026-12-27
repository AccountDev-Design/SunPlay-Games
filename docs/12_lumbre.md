# LUMBRE

Terror psicológico en tercera persona, de principio a fin: seis episodios, con cinemáticas y voces. Es del mismo
género que *Alan Wake* (2010), pero la historia, los personajes, los diálogos, la música, los modelos y las texturas son
originales. Vive en `sunplay/apps/lumbre/` y se instala en SunPlay OS como un juego más.

**Estado:** completo y probado en simulación. **Nada de lo que sigue se ha comprobado en la placa.** Los 30 fotogramas
por segundo son un objetivo con una estimación detrás, no una medida. Nadie ha escuchado todavía las voces ni la música.

![Capturas del simulador, a la resolución real de 320×180](img/lumbre.png)

## Jugar

1. Copia `sunplay/bin/lumbre-1.0.0.spg` (10,7 MB) a una memoria USB en FAT32.
2. Conéctala, elige *Instalar o agregar juego*, la unidad de destino y después *Jugar*.

Ocupa 13 MB instalado: **no cabe en el almacenamiento interno**, así que se instala en la memoria USB, la microSD o el
disco. No hace falta volver a grabar SunPlay OS. Pide teclado y ratón.

| Tecla | Acción |
|---|---|
| W A S D · Ratón | Andar · Mirar |
| Mayús · C | Correr · Sigilo |
| E | Usar, hablar, decir un nombre |
| F · Botón derecho | Linterna · Concentrar el haz: quema más y gasta más |
| Q | Encender una bengala |
| Espacio | Esquivar; en una escena, saltarla (*PRESIONA SPACE PARA SALTAR*) |
| Tab · J | Objetivo · Cuaderno |
| V · Esc · F3 | Cambiar de hombro · Pausa · Medidor |

Todo se cambia en *Opciones → Controles*. *Opciones → Imagen* elige entre 800×450 y 640×360 nítida, las dos centradas.

## Qué hay

- **Historia.** Inés, electricista, vuelve a Valdehondo cuando el embalse que ahogó el pueblo viejo se queda seco. Hay
  algo que se alimenta de lo que nadie recuerda, y la luz y los nombres son lo único que lo para. Seis episodios, 36
  cinemáticas, 293 frases con voz (18,8 minutos), 20 documentos y 24 nombres que encontrar.
- **Valle** de 768 × 768 m sin pantallas de carga dentro de un episodio: pueblo, monte, presa, central y el pueblo
  sumergido. 576 sectores que se leen de la unidad mientras se anda.
- **Linterna** calculada por píxel, con sombras. Gasta pila, se recupera junto a una luz fija y se cambia sola por la de
  repuesto. Hay luces que protegen, zonas a oscuras y cuadros eléctricos que resolver.
- **Cinco entidades** con conducta propia: el *callado* se arrodilla con la luz y se deshace al oír su nombre; el
  *zahorí* no ve, pero oye; la *lavandera* se bebe la luz; el *can* ronda fuera del haz; el *capataz* solo cede bajo un foco.
- **Trece personajes.** Los vecinos tienen rutinas, charlan entre ellos, se apartan, se asustan y vuelven a lo suyo.
- **Animación por huesos** con apoyo de pies, 34 gestos, caras con parpadeo y labios que siguen a la voz.
- Guardado en 28 puntos de control, selección de episodios, tres dificultades y opciones completas.

![Plano del valle: en rojo, por donde no se pasa; en amarillo, luces y sitios del guion](img/lumbre_mapa.png)

El jugador automático tarda 37 minutos en ver los seis episodios enteros, yendo derecho a cada objetivo. Una persona
tardará bastante más, pero no lo ha medido nadie.

## Qué está comprobado

| Sistema | Compilado para el P4 | En simulación | En la placa | Por una persona |
|---|---|---|---|---|
| Paquete, instalación y lanzamiento desde SunPlay OS | Sí | Sí: consola simulada, y el `.spx` real en QEMU | No | No |
| Campaña entera, saltando escenas y sin saltarlas | Sí | Sí, con jugador automático | No | No |
| Saltar una escena deja el mundo igual que verla | Sí | Sí: las 36 | — | No |
| Guardado con cortes de corriente en cada paso | Sí | Sí | No | No |
| Quitar y devolver la memoria USB jugando | Sí | Sí | No | No |
| Teclado, ratón y lectura de la unidad a la vez | Sí | Sí, con la unidad limitada a 1 MB/s | No | No |
| 30 fotogramas por segundo | — | Solo estimado | No | No |
| Voces, música y efectos | Sí | Sin cortes ni saturación, medido | No | **No** |

102 comprobaciones correctas, repetidas con detectores de errores de memoria. Las cuatro tareas del juego se han probado
además a la vez con un detector de carreras: ninguna. En SunPlay OS ese detector señala dos, anteriores a este trabajo
y sin corregir: `os/ui/pages.cpp:64` y `os/games/host.h:46`.

| Medida en el PC | Resultado |
|---|---|
| Deslizamiento del pie apoyado, por imagen | Andando, 0,2 cm de media y 0,7 como mucho; corriendo, 0,4 y 1,4 |
| Carrera de 25 minutos por el valle a 1 MB/s | El suelo que se pisa y los 24 m de alrededor, siempre cargados |
| Música y voz a la vez a 1 MB/s | Ningún corte |

## Coste estimado

Código máquina del P4 ejecutado en QEMU. La cuenta fija (1,7 ciclos por instrucción) puede fallar un 30 %. El presupuesto
es 33,3 ms. *Lentas* son las imágenes que se pasan, de 240.

| Escena | Media | Peor | Lentas |
|---|---|---|---|
| Entrada del valle, cinemática | 19,4 | 21,4 | 0 |
| Plaza al atardecer, siete personas | 28,2 | 32,7 | 0 |
| Bar, cinemática | 26,3 | 30,8 | 0 |
| Bosque de noche | 17,0 | 22,1 | 0 |
| La línea, con cuatro entidades | 29,5 | **35,5** | 13 |
| Aserradero, con seis | 31,2 | **36,8** | 23 |
| Sala de turbinas, con tres | 29,3 | **38,0** | 49 |
| El encargado | 25,7 | **33,6** | 2 |
| Pueblo de abajo, con seis | 22,1 | 23,6 | 0 |
| La Velada | 20,0 | 22,6 | 0 |

Las peores tienen más entidades de las que pone la campaña. Ahí el detalle automático ya baja a su mínimo: en la placa
puede haber tirones en los combates. Un segundo modelo, que cuenta las cachés, da entre 13 y 24 ms.

| Memoria | Uso |
|---|---|
| PSRAM | 10 MB, con el programa |
| Interna | 32 KB de programa y datos, 26 KB del motor y 22 KB de pilas, más el bloque de dibujo del sistema |
| Texturas y modelos · Efectos | 2,4 MB · 1,6 MB |
| Flash | Nada: el programa va en PSRAM y jugando no se escribe |

La interna es lo más justo de la placa (con GTA Retro P4 se midieron mínimos de 1 a 3 KB libres). LUMBRE usa unos 4 KB
menos que NEON REQUIEM.

## Límites conocidos

- Las voces son sintéticas: una sola voz española con el tono cambiado para cada personaje. Se entienden, pero no actúan.
- Las caras y los cuerpos son de pocos polígonos, y de noche cuesta ver sin la linterna. *Brillo de la noche* lo ajusta.
- Teclado, ratón y memoria a la vez dependen del modo hub de SunPlay OS. En la placa se detectaron los tres juntos el
  22-12-2026, pero no se ha comprobado que teclado y ratón respondan así: [USB con concentrador](09_usb_hub.md).
- Sin la unidad conectada no se puede seguir: el valle y las voces se leen de ella. El sistema pausa y espera.

## Pruebas físicas

En este orden. Si falla una, no sigas: mándame qué has visto. El juego deja sus medidas en `medicion.csv`, junto a tus
partidas, con una línea por punto de control.

| # | Prueba | Bien si |
|---|---|---|
| 1 | Instalar desde la memoria USB y pulsar *Jugar* | Llega a la portada en menos de 15 segundos |
| 2 | Concentrador con teclado, ratón y memoria; *Opciones → Prueba de los tres USB* | Los tres contadores avanzan a la vez durante diez minutos |
| 3 | Desenchufar y volver a poner cada uno, en esa pantalla y jugando | Los demás siguen; ninguna tecla se queda pulsada |
| 4 | Episodio 1 entero con F3 | Anota los FPS en la plaza, en el bar y con los dos callados del final |
| 5 | Escuchar voces, música, pasos y viento | Se entienden, sin cortes ni chasquidos |
| 6 | Correr de la plaza a la presa | El valle llega a tiempo; nada aparece de golpe ni te caes |
| 7 | Mirar los pies al andar, girar y parar | No patinan |
| 8 | Saltar una escena, y ver otra entera | La historia sigue igual |
| 9 | Sacar la memoria jugando y volver a ponerla | SunPlay OS pausa; al volver, sigue donde estabas |
| 10 | Quitar la corriente justo al salir *Guardado* | Al volver está ese punto o el anterior |
| 11 | *Opciones → Imagen*: los dos tamaños | Centrada, sin deformar |
| 12 | Las turbinas del episodio 4 con F3 | Anota los FPS: es lo más caro de la campaña |
| 13 | Media hora seguida, y abrir y cerrar diez veces | Sin reinicios; *RAM min* no baja cada vez |
| 14 | La campaña hasta los créditos | Termina, y se abren los seis episodios |

Si va justo: *Detalle* en *Bajo*.

## Archivos

```
sunplay/apps/lumbre/
  puerto.cpp           conexión con SunPlay OS: memoria, archivos, mandos, pantalla, sonido y tareas
  src/                 el juego: world, scene, anim, actors, foes, script, audio, input, save, game, ui
  guion/               los seis episodios en texto: escenas, planos, diálogos, objetivos
  herramientas/        generan valle, modelos, texturas, voces, efectos y música
  sim/                 simulador, jugador automático, pruebas y medidas
```

Fuera de su carpeta, LUMBRE ha tocado esto:

| Archivo | Cambio |
|---|---|
| `core/` (`gfx`, `gfx_raster`, `bake`) | Linterna, luces móviles, sombras y humo blando, solo con `GP4_LUZ`. Sin ella, el código máquina de los otros juegos es idéntico al de antes: comprobado |
| `sunplay/sdk/compilar.sh` | La carpeta de objetos, siempre en absoluto. Mezclar las dos formas dejaba objetos viejos y un módulo que se colgaba |
| `sunplay/tests/spx/juego_qemu.cpp` | Banco de pruebas para el `.spx` de LUMBRE |

## Construir y probar

```
sunplay/apps/lumbre/construir.sh sunplay/bin/lumbre-1.0.0.spg   # recursos, módulo y paquete (ESP-IDF 5.5 y pico2wave)
make -C sunplay/apps/lumbre/sim -j4                              # simulador y pruebas; SAN=1 o TSAN=1, con detectores
sunplay/apps/lumbre/sim/probar.sh build/apps/lumbre/datos CARPETA    # las 102 comprobaciones
sunplay/apps/lumbre/sim/spx.sh                                   # el módulo del paquete en QEMU
sunplay/apps/lumbre/sim/qemu.sh build/apps/lumbre/datos SALIDA   # coste estimado
```

Los fallos que aparecieron por el camino están en el [registro](registro.md#lumbre).
