# 06 · Informe del juego: fases 3 a 10

| Etiqueta | Significado |
|---|---|
| **Simulación** | Funciona en el simulador de PC o en QEMU, con pruebas repetibles |
| **Compilado** | Compila para el ESP32-P4; no se ha ejecutado en la placa |
| **Pendiente** | Hace falta la placa para saberlo |

**Nada de este informe es una prueba en hardware.** Las fases 3 a 10 están
terminadas en simulación y el firmware está listo para grabar. No se dan por
cerradas hasta pasar la [lista de la placa](grabar_en_la_placa.md).

![Capturas del simulador, a la resolución real de 320×180](img/juego.png)

## Resumen por fase

| Fase | Contenido | Simulación | En la placa |
|---|---|---|---|
| 3 Base jugable | Personaje, cámara libre, conducción, choques | Hecho | Compilado |
| 4 Mundo abierto | 2 km², 200 sectores, carga en segundo plano | Hecho | Compilado |
| 5 Peatones y tráfico | Semáforos, autobuses, taxis, peatones con rutina | Hecho | Compilado |
| 6 Sistemas | Misiones, trabajos, dinero, 15 locales, GPS, guardado | Hecho | Compilado |
| 7 Clima, luz y audio | Cinco climas, día de 24 minutos, sonido y música propios | Hecho | Compilado |
| 8 Launcher y USB | Comprobar, instalar, reconectar; herramienta de PC | Hecho con unidades simuladas | Compilado |
| 9 Introducción | 60 segundos, con el motor del juego | Hecho | Compilado |
| 10 Optimización y pruebas | Ver abajo | Hecho | Pendiente |

## Fase 3 · Base jugable

- **Personaje:** camina, corre, salta, sube y baja del coche, se sienta y conduce.
- **Cámara:** gira 360° sin mover al personaje; tercera persona, lejana y de
  cine, con zoom y choque suave contra las paredes.
- **Vehículos:** doce tipos que cubren las diez categorías. Agarre, peso,
  suspensión, inercia, daños y gasolina.
- **Archivos:** `game/player/`, `game/vehicles/`, `game/world/collision.*`.
- **Límite:** la física de los coches del tráfico es simplificada hasta que algo los
  golpea.

## Fase 4 · Mundo abierto

Auditoría automática del generador (`tools/world/`). Regenerado desde cero, el
mundo sale idéntico byte a byte.

| Comprobación | Resultado |
|---|---|
| Superficie | 2 000 000,00 m², sin huecos ni solapes (12 332 piezas) |
| Carreteras | 27,6 km, 291 tramos, 181 cruces |
| Tramos sin conectar · cruces sin altura | 0 · 0 |
| Pendiente máxima | 13,7 % |
| Bordes de calzada abiertos | 0 |
| Edificios | 1035, ninguno repetido, ni en datos ni en geometría |
| Objetos | Más de 10 000: 7000 árboles, 680 farolas, 162 semáforos, 87 bancos |

| Zona | Pedido (km²) | Hecho (km²) |
|---|---:|---:|
| Centro | 0,35 | 0,30 |
| Residencial | 0,55 | 0,59 |
| Montaña | 0,40 | 0,40 |
| Comercial | 0,25 | 0,16 |
| Industrial | 0,20 | 0,19 |
| Periferia y naturaleza | 0,25 | 0,35 |

La zona comercial quedó más pequeña y la naturaleza más grande: el río y la playa
ocupan sitio. Hay puentes, un viaducto, un túnel y una glorieta.

## Fase 5 · Peatones y tráfico

- **Tráfico:** carriles, distancia de seguridad, semáforos, reserva de cruces,
  adelantamientos y conductores con carácter distinto. Seis líneas de autobús con
  26 paradas; taxis; menos coches de noche y más prudencia con lluvia.
- **Peatones:** pasean, esperan y cruzan, hablan en grupo, se sientan, entran en
  locales, cogen el autobús y se apartan de los coches. Hasta 32 a la vez.
- **Pruebas:** 0 coches solapados; el autobús recoge al jugador en las 26 paradas.
- **Límite:** fuera de unos 100 metros no hay peatones simulados.

## Fase 6 · Sistemas

| Sistema | Contenido |
|---|---|
| Historia | 8 misiones: conversaciones, reparto, seguimiento, fotos, contrarreloj |
| Trabajos | Reparto, taxi y cuatro circuitos con medallas |
| Descubrir | 10 lugares |
| Dinero | Ropa, comida, coches, gasolina, taller, multas y deudas con el hospital |
| Locales | 15 con interior, cargados al entrar |
| GPS | Ruta por calles, giros, minimapa y mapa completo |
| Guardado | 3 partidas y una automática, con copia y verificación |

La historia no tiene armas ni violencia. Fuera de ella hay un sistema de
[criminalidad y policía](10_criminalidad.md), añadido después, con combate de fantasía.
La multa por atropello de esta fase ya no existe.

**Pruebas:** un jugador automático completa las 8 misiones y los 6 trabajos. Jugó
la historia entera seguida ocho veces, con condiciones distintas, y la terminó
siempre. En dos partidas tuvo que repetir una misión: en una perdió el vehículo y
en otra entregó tarde. Además hizo 70 recorridos seguidos (unos 93
minutos de juego) con cuatro desconexiones de la unidad, sin bloqueos y con el uso
de memoria constante.

## Fase 7 · Clima, luz y audio

- Despejado, nublado, lluvia, niebla y tormenta, siempre con transición. Con
  lluvia el asfalto brilla y agarra menos.
- Farolas, faros, pilotos y ventanas de noche. Las sombras son de contacto.
- 34 efectos y 6 piezas de música, todos sintetizados para este proyecto por
  `tools/audio/`. 16 canales, con prioridad a lo cercano.
- El altavoz de la placa es pequeño: *Opciones → Altavoz: pequeño* quita los graves
  que lo saturarían.
- **Pendiente:** cómo suena de verdad.

## Fase 8 · Launcher y USB

- **Arranque:** launcher, detección, comprobación, instalación si hace falta y
  juego. Si no hay unidad ni paquete, lo dice y explica qué hacer.
- **Orígenes reales de la instalación:** la herramienta del PC, o un paquete
  `GTARETRO.PKG` en la misma unidad o en otra. **No hay descarga por red:** no está
  comprobado que la conectividad funcione en esta placa.
- **Nunca se formatea.** NTFS, exFAT y GPT se detectan y se explican.
- **Desconexión jugando:** pausa, aviso y continuación al reconectar.
- **Pruebas:** 12 averías provocadas (desconectar jugando, guardando, cargando o
  dentro de un local; unidad vacía; archivos dañados; cancelar la instalación…) y
  cortes de corriente en cada paso del guardado. Siempre queda una partida válida.
- **Pendiente:** todo el USB real, y sobre todo unidad y teclado a la vez.

## Fase 9 · Introducción

![Introducción y menú](img/intro.png)

Pantalla negra, faro del estudio ficticio *Faro Nueve*, ciudad, tráfico, gente,
paisajes, título y menú, con música propia. Son planos del mundo real del juego, no
un vídeo. Se ve entera tras instalar, se salta con Espacio y se puede repetir desde
*Opciones* o el launcher.

## Fase 10 · Rendimiento

**Estimación, no medida.** El juego completo se ejecutó en QEMU con el código
máquina del P4 y se calculó el tiempo de dos maneras. Límite para 30 imágenes por
segundo: 33,3 ms.

| Sitio | Ciclos fijos: media / peor | Modelo de memoria: media (margen) |
|---|---:|---:|
| Centro, giro | 21,9 / 26,7 | 17,9 (15,9–20,9) |
| Centro, noche y lluvia | 23,6 / 27,0 | 19,0 (16,9–22,2) |
| Comercial, giro | 22,4 / 28,6 | 18,4 (16,3–21,5) |
| Paseo del Mar a 50 km/h | 16,2 / 24,8 | 13,1 (11,6–15,3) |
| Avenida del Puente a 90 km/h | 22,3 / 31,8 | 18,1 (16,1–21,3) |
| Residencial, giro | 21,7 / 25,0 | 17,9 (15,8–21,0) |
| Puerto, giro | 18,8 / 23,7 | 15,2 (13,5–17,7) |
| Tormenta en el centro | 23,9 / 33,5 | 19,1 (17,0–22,2) |
| Montaña, giro | 21,5 / 33,1 | 16,8 (15,0–19,5) |
| Vista aérea | 27,2 / 31,8 | 21,9 (19,4–25,7) |

- El primer método puede fallar un 30 % en cualquier sentido. Si falla en contra,
  la vista aérea y la montaña no llegarían a 30.
- Se midió con la calidad automática, que en el primer método bajó la distancia de
  detalle a entre un 66 y un 78 %. Si la placa es más rápida, sube sola.
- Ninguno de los dos incluye el USB, el sonido ni el paso de la imagen a pantalla.
- Datos: [`data/juego_qemu.txt`](data/juego_qemu.txt). La placa hace la misma
  medida con *Medir rendimiento*.

### Memoria

| Memoria | Uso | De dónde sale |
|---|---:|---|
| PSRAM, juego | 20,2 MB de 32 | Contado en el simulador |
| PSRAM, pantalla y programa | 2,3 MB | Tamaño de los dos framebuffers y del binario |
| Interna, programa | 157 KB | Mapa del enlazador |
| Interna, imagen de trabajo | 225 KB en un solo bloque | Hay una zona libre de 256 KB para él |
| Interna, resto | Unos 120 KB para USB, sonido y tareas | Cálculo; la placa lo enseña |
| Flash | 1 MB de 16 | Binario |
| Unidad USB | 76 MB | Paquete |

El bucle principal no pide memoria: todo se reserva al empezar.

### Pruebas automáticas

| Prueba | Resultado |
|---|---|
| Comprobaciones de lógica, guardado e instalación | 19 616, sin fallos |
| Descriptores de teclado y ratón aleatorios | 300 000, sin fallos |
| Estabilidad de imagen (fase 2) | 8 de 8 |
| Accesos inválidos a memoria (ASan y UBSan) | Sin avisos en 14 misiones y trabajos |
| Carreras entre tareas (ThreadSanitizer) | Sin avisos |
| Herramienta `preparar_usb.py` | 8 de 8 en Linux, una con un Windows simulado; sin probar en Windows ni macOS reales |
| cppcheck y clang-tidy | Dos fallos reales, corregidos |

## Limitaciones conocidas

- Sin la placa no se sabe nada de velocidad real, USB, sonido, táctil ni calor.
- `preparar_usb.py` detecta unidades en Windows con código que no se ha ejecutado en
  Windows. Si falla: `--carpeta E:\`.
- A más de unos cientos de metros los edificios son siluetas con fachada pintada.
- El programa se ejecuta desde PSRAM, que en teoría es más rápido que la flash. Si
  diera problemas, se quita `CONFIG_SPIRAM_XIP_FROM_PSRAM` y se recompila.

## Próximos pasos

1. Pasar la [lista de la placa](grabar_en_la_placa.md).
2. Ajustar detalle y tráfico con `rendimiento.txt`.
3. Decidir la conexión definitiva de unidad y teclado.
4. Cerrar las fases y ampliar: más misiones, interiores y zonas.
