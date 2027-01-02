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

## GTA Lima City 2.0.0

| Problema | Causa | Solución |
|---|---|---|
| Chosica quedaba aislada | Sus carreteras pasan por Chaclacayo, que no estaba en la etapa | Entró como distrito de enlace |
| El índice de la ciudad no cabía entero | 2,8 MB ya con seis distritos | Se carga por hojas de 1,9 km, y solo las avenidas están siempre |
| Un puente a 0,6 m de la calle de abajo, o acabado en el aire | La calle de al lado no seguía al cruce cuando este subía, y el límite cortaba tableros | Todas las calles de un cruce comparten su altura, y el corte apoya en el suelo |
| En la orilla, el jugador «caía al río» yendo por la calle | El tablero nacía un palmo por debajo del terreno, y esa casilla era agua | Donde hay un tablero a esa altura, no es río |
| Petos que cerraban la incorporación a una rampa | Se ponían aunque el suelo de al lado estuviera al mismo nivel | Sin desnivel, sin peto |
| Líneas de cielo junto a ríos y solares, también en la 1.1.0 | Cada casilla del relieve se hundía por su cuenta y dejaba un escalón abierto | Se hunden los vértices, que son comunes |
| El GPS no salía de una calle suelta | En los datos no toca a la de al lado | Sigue desde la calle más cercana que sí está unida |
| Nombres como «Parque huaura !!! :D» o «Estadio Municipal de Los Olivos» en Ate | Así están en el dato abierto | Se limpian, y se descartan los que dicen ser de otro distrito |
| Un vehículo guardado en Chosica se perdía al cargar | La partida no admitía alturas de más de 400 m | Hasta 2.500 |

## GTA Lima City 3.0.0

| Problema | Causa | Solución |
|---|---|---|
| Los cerros tapaban calles y casas de lejos | El relieve simplificado pasaba por encima de las hondonadas, y se pintaba antes que las casas | Pasa siempre por debajo y se pinta al final: [24](24_gta_lima_city.md#por-qué-los-cerros-tapaban-las-calles) |
| El viaducto cruzaba el Rímac 12 m por debajo de su sitio | Seguía el terreno a altura fija | Pasa por las cotas del plano de la obra |
| Puentes y viaducto de los distritos viejos, a 11 km de donde tocaba | Al correr el origen, la página se copiaba tal cual, pero los tableros llevan la posición entera | Se les suma el corrimiento. Lo encontró el verificador, no la vista |
| Faltaban barrios enteros en el horizonte tras un viaje | Las páginas lejanas de la salida ocupaban el sitio dos segundos más, y un trozo que no cabía se quedaba vacío para siempre | Se sueltan en el acto, se reintenta y cede sitio lo más lejano |
| Puentes a un metro de la pista que cruzan | La rampa no cabía y se quedaba a medias | Esa calle va por el suelo |
| El jugador frenaba el tráfico al llegar a una estación | El punto de llegada estaba en el borde de la pista | 1,6 m hacia la entrada |
| Dos calles de la raya acababan en la nada | Su último cruce caía en un sector donde el distrito ya no llega | Ese sector también se construye |
| Al acabar un puente, el carro caía al suelo en el último tramo | La línea simplificada de la calle mide unos centímetros menos, y su última punta se daba por fuera del puente | Se mide sobre el largo de verdad. Ocho siguen así en páginas de la 2.0.0 |
| Un pilar de un puente, en medio de la pista de abajo | Solo se miraban las calles a ras, no las que también van elevadas | Se miran todas las que pasan por debajo |
| Los locales nuevos dejaban el juego sin puertas | El índice admitía 128 y ya hay 144 | 256 |

## Fallos que eran de las pruebas

**No regeneres el mundo mientras corre una prueba.** Lee el archivo mientras cambia y falla de formas que no se repiten.

**Al renombrar una carpeta, compila desde cero.** Los objetos viejos apuntan a cabeceras que ya no existen y `make` los da por buenos: la policía dejó de detener a nadie y no era el juego.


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
| Los `.spg` de más de 100 MB, en GitHub Releases | El repositorio no los admite y partirlos obligaba a juntarlos a mano: [24](24_gta_lima_city.md#publicar-una-versión) |
| Sin descarga por red | La conectividad de la placa no está comprobada |
| La historia, sin armas ni violencia | No las necesita. El sistema de criminalidad, pedido después, es aparte y de fantasía |
| Atropellar o tumbar no mueve dinero | Pedido expreso: las consecuencias son policiales |
| Contenido nuevo siempre al final de `comun.gp4` | Texturas y paletas conservan su número y los 69 MB de `mundo.gp4` no cambian |
