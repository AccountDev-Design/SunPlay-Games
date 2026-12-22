# Registro de problemas y checkpoints

## Checkpoints

| Checkpoint | Commit | Estado |
|---|---|---|
| Motor propio, comparativa y pruebas | `c8cb88a` | Estable en simulación |
| Firmware de benchmark, versión del binario entregado | `b759a71` | Compila; sin probar en placa |

Para volver a uno: `git checkout COMMIT`. El número de versión sale en la pantalla
de resultados de la placa.

## Problemas resueltos

| Problema | Causa | Solución |
|---|---|---|
| Imagen distinta según las franjas o el núcleo | Los bordes se calculaban desde el principio de cada franja, con otro redondeo | Cada borde se evalúa en su primera fila y avanza en enteros |
| Puntos de cielo entre triángulos del suelo | Al recortar, dos vecinos calculaban distinto el mismo punto | Se recorta siempre del lado visible al oculto y se reutiliza el vértice original |
| Se aceptaban paquetes con la cabecera dañada | La suma de comprobación no cubría la cabecera | Ahora cubre todo el fichero |
| Lectura de memoria liberada al empaquetar | Añadir texturas movía la memoria que el motor estaba leyendo | Se añaden todas al final |
| Desbordamiento de enteros en triángulos casi planos | Gradientes enormes con signo | Aritmética sin signo, que da la vuelta de forma definida |
| Píxeles demasiado claros en bordes | El redondeo sacaba la luz de rango | Luz limitada a 2–252 |
| La cámara de prueba atravesaba coches | El recorrido invadía un carril | Recorridos sobre la línea central y junto a los aparcados |
| ESP-IDF rechaza placas anteriores a la revisión 3 | Es su valor por defecto en 5.5 | `SELECTS_REV_LESS_V3` y `REV_MIN_100`, las dos |

## Decisiones

| Decisión | Motivo |
|---|---|
| Motor propio | Ninguno de los medidos cabe en el presupuesto: [02](02_motor_3d.md) |
| Imagen final en PSRAM y no en memoria interna | Se escribe una vez por frame; la interna hará falta para USB y audio |
| Recursos dentro del binario en la Fase 2 | La medida no debe depender del USB, que aún no está probado |
| Vigilante de tareas desactivado en el benchmark | El bucle ocupa los dos núcleos a propósito. En el juego se reactivará |
