# GTA Lima City

Mundo abierto para un jugador sobre Lima, a escala real y construido por etapas. Hoy están unidos **seis distritos, 537 km²**: San Juan de Lurigancho, El Agustino, Santa Anita, Ate,
Chaclacayo y Lurigancho-Chosica. La historia es la de Mateo Salazar, en 62 misiones. Se instala en SunPlay OS desde una memoria USB y vive en `sunplay/apps/gta-lima-city/`.

Es la continuación de *GTA San Juan de Lurigancho Stories*: el mismo proyecto, sin rehacerlo, con su mapa intacto y sus partidas.

**Estado:** se puede jugar de principio a fin y está probado en simulación. **Nada se ha comprobado en la placa:** ni la velocidad, ni la memoria, ni el sonido, ni la imagen.

![Portada](../sunplay/apps/gta-lima-city/arte/cover.png)

![Capturas del simulador](img/gta_lima.png)

| Más detalle | |
|---|---|
| [25 El mapa](25_gta_lima_mapa.md) | De dónde sale cada dato, qué es exacto y qué es estimado |
| [26 La historia](26_gta_lima_historia.md) | Personajes, misiones, favores, decisiones y voces |
| [27 Memoria y rendimiento](27_gta_lima_rendimiento.md) | Tiempos estimados, reparto de la PSRAM y cómo medir en la placa |
| [28 Qué se reutiliza](28_gta_lima_reutilizacion.md) | Qué cambia respecto a la 1.1.0, recursos y licencias |
| [29 Cobertura](29_gta_lima_cobertura.md) | Qué hay construido de cada distrito, calle, barrio y negocio, y qué falta |
| [30 Plan maestro](30_gta_lima_plan_maestro.md) | Los 50 distritos y cómo se añaden |

**Aviso.** Proyecto personal de aficionado, sin relación con Take-Two Interactive ni Rockstar Games. Historia y personajes son ficticios. La Policía Nacional, el Metro y los demás nombres
reales aparecen como parte del lugar y no respaldan el juego. Antes de distribuirlo en público, cámbiale el nombre.

## Novedades de la 2.0.0

| | GTA SJL Stories 1.1.0 | GTA Lima City 2.0.0 |
|---|---|---|
| Distritos | 1 | 6, sin pantallas de carga entre ellos |
| Superficie · calles | 140 km² · 1.833 km | 537 km² · 4.950 km |
| Edificios · establecimientos con su nombre | 275.600 · 7.465 | 635.066 · 20.250 |
| Locales en los que se entra | 48 | 92 |
| Puentes y pasarelas | Ninguno: a ras del suelo | 117 calles elevadas y 55 pasarelas, en los distritos nuevos |
| Índice del mapa en memoria | 760 KB, todo el distrito | 780 KB como mucho, y no crece con la ciudad |
| GPS | Un distrito | Toda la ciudad, calle a calle cerca y por avenidas en medio |
| Portada, menú, icono y pantalla de carga | SJL Stories | Nuevos: Lima al atardecer, del cerro San Cristóbal a los Andes |
| Al entrar en un distrito | — | Sale su nombre |

La historia, las voces, los vehículos y la Línea 1 no cambian. Las 62 misiones siguen pasando en San Juan de Lurigancho: **los distritos nuevos son para recorrer, trabajar, comprar y meterse en
líos; no tienen misiones propias todavía.**

## Descargar

**[gta-lima-city-2.0.0.spg](https://github.com/AccountDev-Design/SunPlay-Games/releases/download/gta-lima-city-2.0.0/gta-lima-city-2.0.0.spg)**

| | |
|---|---|
| Tamaño | 136.564.518 bytes |
| SHA-256 | `b639c974ec1ec5edd3b0f50c7b578896430d1dd0e693c2f5f23283eb5bee584d` |
| Comprobarlo en Windows | `certutil -hashfile gta-lima-city-2.0.0.spg SHA256` |

El enlace funciona desde que se [publica la versión](#publicar-una-versión). Si responde «Not Found», todavía no se ha hecho: mientras tanto, `python sunplay/tools/partir.py juntar` crea el mismo
archivo en `build/` con el respaldo en dos trozos de `sunplay/bin`.

## Jugar

1. En el PC, [descarga](#descargar) `gta-lima-city-2.0.0.spg` (137 MB). Es un solo archivo: no hay que juntar ni descomprimir nada.
2. Cópialo a una memoria USB en FAT32 con tabla MBR.
3. Conéctala. En SunPlay OS, *Instalar o agregar juego*, la propia memoria como destino, y *Jugar*.

No necesita Internet. Instalado ocupa 239 MB y se juega desde la memoria USB, que tiene que seguir puesta.

### Tus partidas de SJL Stories

**Graba antes el firmware nuevo** (`python tools/grabar.py --sunplay`). Con él, la primera vez que abras GTA Lima City el sistema copia tus partidas y ajustes; las originales se quedan donde
estaban. Con el firmware anterior el juego también abre, pero empieza de cero.

GTA SJL Stories puede seguir instalado: son dos juegos distintos para la consola.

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
| El mapa | 49 comprobaciones sobre el archivo ya hecho, todas bien. San Juan de Lurigancho: 671 páginas idénticas byte a byte | No |
| Ir de un distrito a otro | 240 saltos a cualquier punto de la ciudad: siempre hay suelo, calles y casas en menos de un segundo. 240 rutas de GPS, 3.795 km en total, ninguna sin camino | No |
| Las 62 misiones, con las dos decisiones | Sí, un robot con las mismas teclas. «Una celebración familiar» se le resiste a hora punta: no la acaba a la primera en 7 de 30 intentos, y en la 1.1.0, en 4 de 30 | No |
| Los 12 favores | 11 de 12. «Agua para la ladera» pasa del tiempo de la prueba, igual que en la 1.1.0 | No |
| Partidas de SJL Stories 1.1.0 | Sí: dinero, misiones, vecinos, locales atracados y sitio, idénticos | No |
| Guardar y cargar | 351 cortes de corriente, 4.000 archivos dañados, unidad llena, protegida y ausente | No |
| Policía, atracos, vehículos, vecinos, diálogos, cinemáticas, menús, Línea 1 | Sí | No |
| Memoria y tiempos | Con el código máquina del ESP32-P4 en QEMU: [27](27_gta_lima_rendimiento.md) | No |
| Un solo `.spg`: detección, instalación, inicio, y sacar y poner la memoria | Sí, en SunPlay OS simulado. El programa real del ESP32-P4 abre, juega, guarda y sale en QEMU | No |
| Tareas en paralelo y accesos a memoria, con detector | 0 carreras en dos minutos y 0 errores de memoria en mapa, rutas, metro, menús y partidas | No |

De GTA VI, GTA Retro P4 y NEON REQUIEM no se ha tocado ningún archivo.

## Lo que no está, o está a medias

- **44 distritos.** El plan, en [30](30_gta_lima_plan_maestro.md).
- **Las fachadas reales.** Casas, calles, negocios y cerros están en su sitio y con su nombre, pero el aspecto es estimado.
- **Misiones fuera de San Juan de Lurigancho.**
- **La Línea 1 más allá de Caja de Agua, y la Línea 2.** De la Línea 2 solo hay letreros.
- **El tren de carga no pasa.** Está la vía.
- **Algunos cruces elevados siguen a nivel:** 12 en los distritos nuevos, y los 47 tramos de San Juan de Lurigancho.
- **Cuatro calles de la frontera tienen cuestas de casi el 50 %.** Son las del cerro, donde las dos mitades venían a distinta altura.
- **Manejar por los cerros.** En las rutas al azar el robot tiene problemas en 2 de cada 5 en San Juan de Lurigancho y en 3 de cada 5 en los distritos nuevos, a entre 22 y 31 km/h de media: tráfico,
  cuestas y trochas. Casi siempre llega, pero tarde o con grúa.
- **El Rímac desde arriba** tiene las orillas en zigzag: se dibuja por casillas de 9 m.
- **Voces sintéticas,** y se nota.
- **El tren por dentro a pie.** Se sube al andén caminando, pero se viaja sentado.
- **Cables entre los postes.**
- **Tráfico.** En la estación San Carlos, a hora punta, sigue habiendo esperas de dos a tres minutos. Se deshacen solas.

## Pruebas físicas

Apúntame qué pasa en cada una. Las cinco primeras son las que deciden.

| | Prueba | Qué mirar |
|---|---|---|
| 1 | Grabar el firmware nuevo y conectar la memoria con el `.spg` | *Listo para instalar*, con nombre, icono y portada nuevos |
| 2 | Instalar y *Jugar* | Llega al menú sin «No hay memoria». **Es la clave** |
| 3 | *Continuar*, si tenías partida de SJL Stories | Tu dinero, tu capítulo y tu sitio |
| 4 | *Configuración → Rendimiento → Banco de pruebas* | Minuto y medio. Guarda `banco.txt`: mándamelo |
| 5 | En carro, de Zárate al Óvalo Santa Anita y por la Carretera Central hasta Vitarte | Que no haya parones, que no falten calles ni casas al llegar, y que salga el nombre de cada distrito |
| 6 | Marcar en el mapa un punto de Chosica desde Bayóvar y seguir el GPS | La línea no desaparece ni da saltos |
| 7 | Cruzar un puente a pie y en carro, por encima y por debajo | Nadie se cae ni choca con algo que no se ve |
| 8 | Abrir el mapa, alejarlo del todo y recorrerlo | Nítido, sin esperas largas |
| 9 | Caminar por el mercado de Canto Grande y conducir por Próceres a fondo | Fluidez |
| 10 | Dormir en casa, apagar, encender y *Continuar* | Aparece en la puerta de su casa |
| 11 | Sacar la memoria jugando, y volver a ponerla | Pausa y sigue |
| 12 | Jugar una hora cruzando distritos | Que no se cuelgue ni se caliente |

## Compilar

Necesita Python 3 con numpy, scipy, pillow, shapely 2.1, pyarrow y pyproj; g++; y ESP-IDF 5.5.

```
sunplay/apps/gta-lima-city/construir.sh             # todo: build/gta-lima-city-2.0.0.spg
sunplay/apps/gta-lima-city/construir.sh --modulo    # solo el programa
sunplay/apps/gta-lima-city/herramientas/geo/generar.sh   # solo el mapa
sunplay/apps/gta-lima-city/herramientas/voces.sh    # grabar las voces otra vez
make -C sunplay/apps/gta-lima-city/sim -j4          # pruebas, en build/sim_lima
```

## Publicar una versión

El `.spg` va entero a GitHub Releases, que admite hasta 2 GB por archivo. Al repositorio no se sube. Hace falta [`gh`](https://cli.github.com) con la sesión abierta (`gh auth login`).

```
sunplay/apps/gta-lima-city/construir.sh --publicar               # construye y publica
python sunplay/tools/publicar.py build/gta-lima-city-2.0.0.spg   # publica uno ya construido
python sunplay/tools/publicar.py comprobar gta-lima-city-2.0.0   # lo descarga otra vez y repasa su SHA-256
```

Para una versión nueva: cambia `version` en `manifest.json`, sube el código a GitHub, publica y cambia el enlace y el SHA-256 de [Descargar](#descargar). El programa revisa el paquete, lo sube a un
borrador, lo hace público y lo descarga sin contraseña. Solo escribe `PUBLICADO` si tamaño y SHA-256 coinciden; si no, lo devuelve a borrador. Una versión publicada no se sustituye.

**Sin PC**, desde la web de GitHub: *Actions → Publicar paquete → Run workflow*. Junta los trozos que haya en `sunplay/bin` y hace lo mismo. Es el camino de la 2.0.0, y el de cualquier versión
construida donde no se pueda usar `gh`: se guarda antes con `partir.py partir` y de juntarla se encarga GitHub.

## Contenido del paquete

| Dentro del `.spg` | MB | |
|---|---|---|
| `juego.spx` | 1,7 | Programa |
| `gp4/mundo.bin` | 172,5 | La ciudad, con sus letreros. Comprimida, 81 |
| `gp4/coches.bin` · `figuras.bin` | 21,7 · 1,2 | Vehículos · gente de lejos |
| `gp4/voces.bin` · `voces_1` a `4.voz` | 15,1 · 15,0 | Historia · calle |
| `gp4/audio.gp4` · `comun.gp4` | 5,3 · 4,7 | Sonido · modelos comunes |
| `gp4/interiores.bin` · `poblacion.bin` · `interfaz.bin` | 1,2 | |
| `manifest.json` · `icon.png` · `cover.png` | 0,3 | Identidad |

Vehículos, voces, sonido, modelos, interiores y vecinos son los mismos archivos que en la 1.1.0, byte a byte.
