# GTA San Juan de Lurigancho Stories

Mundo abierto para un jugador sobre el distrito limeño de San Juan de Lurigancho, a escala real, con la vida de Mateo Salazar en 62 misiones. Se instala
en SunPlay OS desde una memoria USB. Es un juego independiente: vive en `sunplay/apps/gta-sjl-stories/`.

**Estado:** se puede jugar de principio a fin y está probado en simulación. **Nada se ha comprobado en la placa:** ni la velocidad, ni el sonido, ni la
imagen.

![Capturas del simulador](img/gta_sjl.png)

| Más detalle | |
|---|---|
| [25 El mapa](25_gta_sjl_mapa.md) | De dónde sale cada dato, qué es exacto y qué es estimado |
| [26 La historia](26_gta_sjl_historia.md) | Personajes, misiones, favores, decisiones y voces |
| [27 Memoria y rendimiento](27_gta_sjl_rendimiento.md) | Tiempos estimados, reparto de la PSRAM y cómo medir en la placa |
| [28 Qué se reutiliza](28_gta_sjl_reutilizacion.md) | Auditoría, recursos, vecinos, tráfico, sonido y licencias |
| [29 Cobertura](29_gta_sjl_cobertura.md) | Qué hay construido de cada calle, barrio, negocio y estación, y qué falta |

**Aviso.** Proyecto personal de aficionado, sin relación con Take-Two Interactive ni Rockstar Games. Historia y personajes son ficticios. La Policía Nacional,
la Línea 1 y los demás nombres reales aparecen como parte del lugar y no respaldan el juego. Antes de distribuirlo en público, cámbiale el nombre.

## Novedades de la 1.1.0

| | Antes | Ahora |
|---|---|---|
| «No hay memoria para el juego» | 71.392 bytes de una pieza en la memoria interna, que la placa no tiene | 53.520, menos que los 57.696 con los que abría GTA VI 1.6.0 |
| «No hay espacio» para guardar | La memoria interna se llenaba con unas 14 fotos y ya no se guardaba nada | Las partidas pasan solas a la unidad del juego, sin borrar nada. **Necesita el firmware nuevo** |
| Línea 1 | Vanos de hasta 864 m sin pilar, vía hundida tras Bayóvar, estaciones iguales | Viaducto entero, patio de maniobras, ocho estaciones distintas por las que se camina y los dos trenes reales |
| Casas | 2.057 duplicadas y 29 en el corredor del tren | Ninguna en el corredor, en las estaciones ni en medio de una calle |
| Nombres | Letreros de relleno | 7.353 establecimientos con su nombre real y 11.192 placas de calle |
| Mapa del menú | Una imagen que se pixelaba | Líneas: nítido a cualquier aumento |
| Capítulo 1 | Sin peleas ni policía | Se puede pelear con cualquiera y la policía responde |
| Helicóptero | Encontraba dónde soltar gente en 2 de 5 sitios | En 4 de 5 |

Las partidas de la 1.0.0 sirven.

## Jugar

1. Copia `sunplay/bin/gta-sjl-stories-1.1.0.spg` (84 MB) a una memoria USB en FAT32 con tabla MBR.
2. Conéctala. En SunPlay OS, *Instalar o agregar juego*, la propia memoria como destino, y *Jugar*.

Es un solo archivo. No necesita Internet. Para abrirlo no hace falta volver a grabar la consola; para que guarde con la memoria interna llena, sí
(`python tools/grabar.py --sunplay`). Instalado ocupa 120 MB y se juega desde la memoria USB, que tiene que seguir puesta.
Puede convivir con GTA VI: identificador, partidas y ajustes son distintos.

| Tecla | A pie | En vehículo |
|---|---|---|
| W A S D · Ratón | Caminar · Cámara | Conducir · Cámara |
| Mayús · Espacio | Correr · Saltar | — · Freno de mano |
| E · F | Hablar, entrar, usar, tomar el tren · Subir a un vehículo | Grúa si está atascado · Bajar |
| Botón izquierdo · derecho | Golpear o usar el equipo · Cubrirse o apuntar | — |
| Tab · M | Teléfono: trabajos, favores, taxi, tienda · Mapa | Igual |
| H · L | — | Bocina · Luces |
| V · C · B · R | Cámara · Mirar atrás · Cámara de cine · Centrar | Igual |
| Esc · F3 | Pausa, o saltar la cinemática · Medidor | Igual |

Las historias empiezan en la estrella del mapa. De niño, Mateo no conduce ni pelea: se va a pie, en tren o en taxi. Desde el
capítulo 1 pelea; conduce desde el 2.

## Qué está comprobado

| Sistema | En simulación | En la placa |
|---|---|---|
| Un solo `.spg`: detección, instalación, inicio, y sacar y poner la memoria | Sí, en SunPlay OS simulado | No |
| El programa real del ESP32-P4: menú, partida, guardar y salir | Sí, en QEMU | No |
| Las 62 misiones, con las dos decisiones | Sí, un robot con las mismas teclas. Todas se completan; repitió 11 veces en 124 | No |
| Los 12 favores | Sí | No |
| 32 cinemáticas | Sí, hasta el final | No |
| Todo a 400 × 240, sin ninguna otra imagen interna | Sí, 3.123 imágenes y ni una distinta | No |
| Menús, 105 ajustes, 19 clases de local, fotos | Sí | No |
| Guardar y cargar | Sí: 351 cortes de corriente y 4.000 archivos dañados | No |
| Policía: fuerza, detención, multas, helicópteros | Sí, también con Mateo de 16 años: nunca le apuntan | No |
| Voces y subtítulos | 45 comprobaciones. **Nadie las ha escuchado en la consola** | No |
| Estabilidad | Sí: nueve horas de juego en seis partidas, 155 km. Sin cuelgues y sin gastar más memoria | No |
| Tareas en paralelo | Sí, con detector de carreras: 0 | No |
| Accesos a memoria | Con detector, en misiones, cinemáticas, menús, tráfico y policía: 0 | No |
| Operaciones que el P4 no admite en la PSRAM | 0 | No |
| 30 imágenes por segundo | **Solo estimado, y va justo** | No |

GTA VI, NEON REQUIEM y Retro P4 no cambian: ningún archivo suyo se ha tocado, el módulo de GTA VI vuelve a salir idéntico byte a byte, y su campaña,
menús, guardado y las 20 pruebas de SunPlay OS siguen pasando.

## Lo que no está, o está a medias

- **Las fachadas reales.** Casas, calles, negocios y cerros están en su sitio y con su nombre, pero el aspecto es estimado.
- **Voces hiperrealistas.** Son sintéticas y se nota. No hay un modelo libre con acento limeño.
- **El tren por dentro a pie.** Se sube al andén caminando, pero se viaja sentado.
- **Puentes y pasos elevados de calle.** 47 tramos y 12 puentes peatonales se dibujan a ras del suelo.
- **Cables entre los postes.**
- **Oficios peruanos detallados.** Hay vendedores, mototaxistas y choferes; no puestos distintos para cada cosa.
- **Pichangas jugables.** El partido se cuenta, no se juega.
- **Tráfico.** En San Carlos y Pirámide del Sol, a hora punta, todavía hay colas de más de un minuto y medio. Se deshacen solas.
- **Imágenes sueltas incompletas.** Con todo el detalle, 22 de 27.000 pasaron del tope de 12.000 triángulos y perdieron alguna pieza durante un instante. En la
  consola no debería verse: las situaciones medidas no pasan de 5.700.
- **Manejar en hora punta.** El robot llega a tiempo a 80 de 130 destinos, a 18 km/h de media: tráfico, cuestas y pasajes.
- **Calles en ladera.** Algunas suben más del 24 %: el carro las trepa despacio.

## Pruebas físicas

| | Prueba | Qué mirar |
|---|---|---|
| 1 | Conectar la memoria con el `.spg` | *Listo para instalar*, con nombre e icono |
| 2 | Instalar y *Jugar* | Llega al menú sin «No hay memoria». **Es la clave** |
| 3 | *Configuración → Rendimiento → Banco de pruebas* | Minuto y medio. Guarda `banco.txt` |
| 4 | *Nueva partida*, hasta terminar «Un día cualquiera» | Letra legible, subtítulos completos, voces claras |
| 5 | Caminar por el mercado y conducir por Próceres a fondo | Que no haya parones ni falten casas al llegar |
| 6 | Subir al andén de Bayóvar y tomar el tren a San Carlos | Escalera, letreros, imagen y sonido |
| 7 | Dormir en casa, apagar, encender y *Continuar* | Aparece en la puerta de su casa |
| 8 | Sacar la memoria jugando, y volver a ponerla | Pausa y sigue |
| 9 | Jugar una hora | Que no se cuelgue ni se caliente |

## Compilar

Necesita Python 3 con numpy, scipy, pillow, shapely 2.1, pyarrow y pyproj; g++; y ESP-IDF 5.5.

```
sunplay/apps/gta-sjl-stories/construir.sh             # todo: build/gta-sjl-stories-1.1.0.spg
sunplay/apps/gta-sjl-stories/construir.sh --modulo    # solo el programa
sunplay/apps/gta-sjl-stories/herramientas/voces.sh    # grabar las voces otra vez
make -C sunplay/apps/gta-sjl-stories/sim -j4          # pruebas
```

| Dentro del `.spg` | MB | |
|---|---|---|
| `juego.spx` | 1,6 | Programa |
| `gp4/mundo.bin` | 55,6 | El distrito |
| `gp4/coches.bin` · `figuras.bin` | 21,7 · 1,2 | Vehículos · gente de lejos |
| `gp4/voces.bin` · `voces_1` a `4.voz` | 15,1 · 15,0 | Historia · calle |
| `gp4/audio.gp4` · `comun.gp4` | 5,3 · 4,4 | Sonido · modelos comunes |
| `gp4/interiores.bin` · `poblacion.bin` · `interfaz.bin` | 1,0 | |
| `manifest.json` · `icon.png` · `cover.png` | 0,3 | Identidad |
