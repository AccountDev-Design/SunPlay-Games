# Registro de problemas, decisiones y checkpoints

## Checkpoints

| Checkpoint | Commit | Estado |
|---|---|---|
| Motor propio, comparativa y pruebas | `c8cb88a` | Estable en simulación |
| Firmware de benchmark | `b759a71` | Compila; sin probar en placa |
| Sin carreras de datos entre núcleos | `75fef6f` | Estable en simulación |
| Juego 4 ms más rápido por imagen (estimado) | `4600d12` | Estable en simulación |
| Historia completa jugada ocho veces | `8144eeb` | Estable en simulación |
| Criminalidad y policía, contenido versión 2 | `b2e8f3f` | Estable en simulación; compila; sin probar en placa |
| Firmware y contenido entregados | `85699e7` (versión que enseña la placa) | Compila; sin probar en placa |
| LUMBRE 1.0.0, tercer juego | `8f51939` | Estable en simulación; el módulo del P4, en QEMU; sin probar en placa |

Para volver a uno: `git checkout COMMIT`. La versión grabada sale abajo en el
launcher.

## Problemas resueltos

### Imagen

| Problema | Causa | Solución |
|---|---|---|
| Imagen distinta según las franjas o el núcleo | Los bordes se calculaban desde el principio de cada franja, con otro redondeo | Cada borde se evalúa en su primera fila y avanza en enteros |
| Puntos de cielo entre triángulos del suelo | Al recortar, dos vecinos calculaban distinto el mismo punto | Se recorta siempre del lado visible al oculto y se reutiliza el vértice original |
| Desbordamiento en triángulos casi planos | Gradientes enormes con signo | Aritmética sin signo |
| Píxeles demasiado claros en bordes | El redondeo sacaba la luz de rango | Luz limitada a 2–252 |
| Aceras quemadas de día | Luz ambiente y sol sumaban de más en tonos claros | Colores y exposición reajustados con fotos de referencia |
| Edificios de espaldas a la calle | Sentido del contorno invertido en algunas parcelas | Corregido en el generador y revisado con capturas |

### Velocidad

| Problema | Causa | Solución |
|---|---|---|
| La lógica gastaba 6,6 ms (estimado) | `sinf` y `cosf` de la biblioteca, muy lentos con ángulos grandes | Funciones propias con error menor que 4·10⁻⁷ |
| La luz se recalculaba sin parar | Cualquier cambio mínimo de la hora la invalidaba | Solo cuando la diferencia se nota |
| Las poses de personas costaban de más | Producto de matrices genérico | Producto desarrollado a mano |

### Placa y memoria

| Problema | Causa | Solución |
|---|---|---|
| ESP-IDF rechaza placas anteriores a la revisión 3 | Es su valor por defecto en 5.5 | `SELECTS_REV_LESS_V3` y `REV_MIN_100`, las dos |
| El tampón de 225 KB podía no caber | Pantalla y USB trocean la memoria interna al arrancar | Se reserva lo primero de todo en `app_main` |
| Contadores compartidos en PSRAM | Allí no funcionan las operaciones atómicas compuestas | `Game` y `Controls` en memoria interna |
| Carreras entre la tarea de archivos y el juego | Variables compartidas sin protección | Atómicas o copiadas; comprobado con ThreadSanitizer |
| Teclado y ratón invisibles en un concentrador | Modo directo: no se traducen velocidades | El modo hub se activa solo ([09](09_usb_hub.md)) |
| Un puerto quedaba muerto, o la placa se reiniciaba, al accionar un interruptor | Reintentos y comprobaciones del controlador de Espressif | Se reintenta y se recupera; probado en PC, no en placa |

### Guardado e instalación

| Problema | Causa | Solución |
|---|---|---|
| Dos cortes de corriente seguidos devolvían una partida antigua | El segundo guardado pisaba el archivo temporal del primero, que era el más nuevo | Si el temporal es válido y más nuevo, se asciende antes de seguir |
| Se aceptaban archivos con la cabecera dañada | La suma no cubría la cabecera | Ahora cubre todo |
| Se borraba una partida de una versión más nueva | Se trataba como dañada | Se conserva y se avisa |
| "Unidad desconectada" en bucle | Un archivo ilegible se confundía con una desconexión | Son dos avisos distintos, y se busca el archivo dañado |

### Juego

| Problema | Causa | Solución |
|---|---|---|
| Un coche quedaba atrapado y la misión no se podía seguir | Laderas, o huecos entre aparcados | *E: Volver a la calzada* a los 5 segundos, aunque haya coches a ambos lados |
| Los circuitos dependían de la suerte con el tráfico | Retenciones en los cruces | Menos coches durante la carrera y tiempos ajustados |
| Pedir un coche junto a un cruce fallaba | Solo se probaba un sitio | Se buscan nueve alrededor |
| Un coche golpeado saltaba hasta 9 m al volver a su carril | Cerca de un cruce, el punto más cercano del carril era su inicio, aún lejos | Solo se engancha si está encima |
| Un peatón saltaba 2,5 m junto a un coche lento | El coche lo sacaba de golpe | Lo aparta poco a poco |
| Las patrullas sabían dónde se escondía el jugador | Salían de alrededor de su posición real | Salen del último sitio conocido |
| Un coche sin salud no avanzaba y no lo decía | Quedaba a 0 sin mensaje | Aviso de avería y taller o coche nuevo |

### LUMBRE

| Problema | Causa | Solución |
|---|---|---|
| Un sector del valle podía soltarse mientras se dibujaba | La espera contaba vueltas de la tarea de fondo, no imágenes | Se suelta cuando han empezado tres imágenes. Lo encontró el detector de carreras |
| Una frase nueva podía mezclarse con la anterior | El canal se reutilizaba con una lectura de la unidad a medias | Un canal que se está leyendo no se reutiliza |
| Sin pilas y con la linterna encendida, la carga no volvía nunca | Gastaba más de lo que recuperaba | Sin concentrar el haz, siempre recupera |
| Un callado esperaba para siempre detrás de una pared | Se paraba al borde de la luz sin mirar si te veía | Solo espera si te tiene a la vista |
| Una persona encima de un objeto impedía cogerlo | *Hablar* ganaba siempre | Lo que se coge va primero |
| Los vecinos nunca charlaban | El estado se borraba en la misma imagen en que empezaba | Corregido; además, se acercan unos a otros |
| Un módulo recién construido se colgaba al abrirlo | `compilar.sh` llamado una vez con ruta relativa y otra absoluta: las dependencias no casaban y quedaban objetos viejos | La carpeta de objetos se usa siempre en absoluto |
| El humo de las entidades parecía discos negros | La mezcla usaba la misma opacidad en toda la imagen | La opacidad sale del brillo de cada punto |

## Fallos que eran de las pruebas

Conviene recordarlos para no buscarlos en el juego: el jugador automático se quedaba
detrás de los autobuses, no pedía otro coche tras una avería y no repostaba en
recorridos largos.

## Decisiones

| Decisión | Motivo |
|---|---|
| Motor propio | Ninguno de los medidos cabe en el presupuesto: [02](02_motor_3d.md) |
| Imagen final en PSRAM | Se escribe una vez por imagen; la memoria interna hace falta para USB y sonido |
| Programa ejecutado desde PSRAM | Sobre el papel es más rápido que la flash, y guardar ajustes no detiene los núcleos. **Por confirmar en la placa** |
| Todo el contenido generado por código | Sin recursos de terceros, y se puede regenerar idéntico |
| Memoria USB solo en FAT32 | Es lo único que lee el controlador de Espressif. Los demás formatos se explican, no se formatean |
| Unidad y teclado en conectores distintos | El controlador de Espressif no admite teclados a través de un concentrador rápido: [01](01_auditoria_hardware.md) |
| Sin descarga por red | La conectividad de la placa no está comprobada |
| La historia, sin armas ni violencia | No las necesita. El sistema de criminalidad, pedido después, es aparte y de fantasía |
| Atropellar o tumbar no mueve dinero | Pedido expreso: las consecuencias son policiales |
| Contenido nuevo siempre al final de `comun.gp4` | Texturas y paletas conservan su número y los 69 MB de `mundo.gp4` no cambian |
