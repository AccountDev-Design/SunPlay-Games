# GTA Lima City

Mundo abierto para un jugador sobre Lima, a escala real y construido por etapas. Hoy están unidos **diez distritos, 617 km²**: San Juan de Lurigancho, El Agustino, Santa Anita, Ate,
Chaclacayo, Lurigancho-Chosica y, desde la 3.0.0, el **Cercado de Lima, el Rímac, San Martín de Porres y La Victoria**. La historia es la de Mateo Salazar, en 62 misiones. Se instala en SunPlay OS desde una memoria USB y vive en `sunplay/apps/gta-lima-city/`.

Es la continuación de *GTA San Juan de Lurigancho Stories*: el mismo proyecto, sin rehacerlo, con su mapa intacto y sus partidas.

**Estado:** se puede jugar de principio a fin y está probado en simulación. **Nada se ha comprobado en la placa:** ni la velocidad, ni la memoria, ni el sonido, ni la imagen.

![Portada](../sunplay/apps/gta-lima-city/arte/cover.png)

![Lima centro en el simulador](img/gta_lima_centro.jpg)

![Capturas del simulador: los distritos del este](img/gta_lima.png)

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

## Novedades de la 3.0.0

| | 2.0.0 | 3.0.0 |
|---|---|---|
| Distritos | 6 | 10, sin pantallas de carga entre ellos |
| Superficie · calles | 537 km² · 4.950 km | 617 km² · 6.852 km |
| Edificios · establecimientos con su nombre | 635.066 · 20.250 | 812.006 · 46.152 |
| Locales en los que se entra | 92 | 144 |
| Línea 1 | 8 estaciones, 10,7 km. Acababa cortada pasada Caja de Agua | 13 estaciones, 16,5 km, hasta Arriola. Cruza el Rímac a su altura, por sus dos puentes de verdad |
| Estaciones por dentro | Escaleras y andén | Entrada, boletería, torniquetes, escaleras fijas y mecánicas, ascensor y andenes. Cada una, con su planta |
| Cerros y calles | El cerro lejano tapaba el 10 % de las pistas y enterraba una de cada ocho casas | Ninguna pista tapada. Los cerros siguen siendo los mismos |
| Centro histórico | — | Casonas con balcón de cajón, portales, 28 edificios con forma propia, cinco monumentos y la cruz del San Cristóbal |

![Antes y después](img/gta_lima_antes_despues.jpg)

La historia, las voces y los vehículos no cambian. Las 62 misiones siguen pasando en San Juan de Lurigancho: **los distritos nuevos son para recorrer, trabajar, comprar y meterse en líos; no tienen
misiones propias todavía.**

### Por qué los cerros tapaban las calles

Había cuatro causas, todas al dibujar de lejos. Ningún cerro se ha quitado ni aplanado.

| Causa | Arreglo |
|---|---|
| A más de 205 m el relieve se dibuja con un punto cada 39 m. Entre dos puntos, el terreno de verdad se hunde, y el plano que los une pasaba por encima de la pista | Los puntos que están junto a calles y casas bajan lo justo para que el plano pase siempre por debajo |
| El cerro se pintaba antes que las casas. A 600 m la profundidad solo distingue de 14 en 14 m, y en los empates ganaba el cerro | Primero casas y avenidas; el cerro, al final |
| Entre 100 y 205 m, las casillas de 18 m también pasaban por encima de la pista | Cada casilla baja lo que sobresale, medido dentro de ella |
| Las avenidas desaparecían a 205 m del jugador | Viajan con el mapa lejano, a su altura |

| Medido sobre el mapa publicado | 2.0.0 | 3.0.0 |
|---|---|---|
| Pistas lejanas tapadas más de 30 cm | 10,3 % | 0,0 % |
| Lo peor | 53,9 m | 0,3 m |
| Pistas a media distancia tapadas más de 5 cm | 7,3 % | 0,0 % |
| Casas lejanas enterradas más de un metro | 12,6 % | 0,5 % |

Como se mide la altura de cada punto y no una imagen, vale para cualquier giro de cámara. Además, al saltar lejos o cambiar de
sector ya no quedan huecos en el horizonte: si algo no cabe, es lo del fondo, dentro de la niebla.

## Descargar

**[gta-lima-city-3.0.0.spg](https://github.com/AccountDev-Design/SunPlay-Games/releases/download/gta-lima-city-3.0.0/gta-lima-city-3.0.0.spg)**

| | |
|---|---|
| Tamaño | 162.637.847 bytes |
| SHA-256 | `e1fa306be91907f6c593b7890b86a38d6e88c6a32f032bfe947086e3ccb6fdce` |
| Comprobarlo en Windows | `certutil -hashfile gta-lima-city-3.0.0.spg SHA256` |

El enlace funciona desde que se [publica la versión](#publicar-una-versión). Si responde «Not Found», todavía no se ha hecho: mientras tanto, `python sunplay/tools/partir.py juntar` crea el mismo
archivo en `build/` con el respaldo en dos trozos de `sunplay/bin`.

## Jugar

1. En el PC, [descarga](#descargar) `gta-lima-city-3.0.0.spg` (163 MB). Es un solo archivo: no hay que juntar ni descomprimir nada.
2. Cópialo a una memoria USB en FAT32 con tabla MBR.
3. Conéctala. En SunPlay OS, *Instalar o agregar juego*, la propia memoria como destino, y *Jugar*.

No necesita Internet. Instalado ocupa 288 MB y se juega desde la memoria USB, que tiene que seguir puesta.

### Tus partidas

**De la 2.0.0:** se abren solas. Como el mapa ha crecido hacia el oeste, el juego corrige tu sitio y el de tus vehículos la primera vez.

**De SJL Stories:** graba antes el firmware nuevo (`python tools/grabar.py --sunplay`). Con él, la primera vez que abras GTA Lima City el sistema copia tus partidas y ajustes; las originales se quedan donde
estaban. Si ya lo grabaste para la 2.0.0, no hace falta repetirlo. Con el firmware anterior el juego también abre, pero empieza de cero.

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
| El mapa | 59 comprobaciones sobre el archivo ya hecho, todas bien. 2.610 de los 2.645 sectores de la 2.0.0, idénticos | No |
| El mapa, rehecho de cero | Con `generar.sh`, en diez minutos, sale el mismo archivo byte a byte | No |
| Ir de un distrito a otro | 120 saltos a cualquier punto de la ciudad: siempre hay suelo, calles y casas en menos de un segundo. 120 rutas de GPS, 1.909 km en total, ninguna sin camino | No |
| Las trece estaciones | Un robot entra desde la calle, pasa los torniquetes, sube a los 26 andenes y vuelve. Los 19 ascensores funcionan. Seis viajes en tren | No |
| Cerros | [Medido](#por-qué-los-cerros-tapaban-las-calles) en toda la ciudad, y mirado en capturas girando la cámara y cruzando sectores | No |
| Las 62 misiones, con las dos decisiones | Sí, un robot con las mismas teclas. «Llegar a fin de mes» se le resiste: en 3 de 18 intentos no acaba en los 25 minutos de la prueba, y en la 2.0.0, en 2 de 18 | No |
| Los 12 favores | Sí. «Agua para la ladera» necesita media hora, igual que en la 2.0.0 | No |
| Partidas de la 2.0.0 | Sí: dinero, misiones, vecinos, vehículos y sitio | No |
| Guardar y cargar | 351 cortes de corriente, 4.000 archivos dañados, unidad llena, protegida y ausente | No |
| Policía, atracos, vehículos, vecinos, diálogos, cinemáticas, menús | Sí | No |
| Memoria y tiempos | Con el código máquina del ESP32-P4 en QEMU: [27](27_gta_lima_rendimiento.md) | No |
| Un solo `.spg`: detección, instalación, inicio, y sacar y poner la memoria | Sí, en SunPlay OS simulado. El programa real del ESP32-P4 abre, juega, guarda y sale en QEMU | No |
| Tareas en paralelo y accesos a memoria, con detector | 0 carreras y 0 errores de memoria en mapa, metro, partidas y dibujo | No |

De GTA VI, GTA Retro P4 y NEON REQUIEM no se ha tocado ningún archivo.

## Lo que no está, o está a medias

- **40 distritos.** El plan, en [30](30_gta_lima_plan_maestro.md).
- **Memoria para el siguiente.** Sobran 33 KB: antes de otro distrito hay que recortar.
- **Las fachadas reales.** Casas, calles, negocios y cerros están en su sitio y con su nombre, pero el aspecto es estimado. También el de las estaciones por dentro: no se ha conseguido ninguna foto con permiso.
- **Misiones fuera de San Juan de Lurigancho.**
- **La Vía Expresa va a ras del suelo,** no hundida, y cinco avenidas la cruzan a su nivel. Igual los pasos a desnivel de Alfonso Ugarte, Tacna y Garcilaso, y el túnel de la Línea Amarilla.
- **El Metropolitano y la Línea 2.** Sus vías van como una calle más; no hay estaciones ni buses propios.
- **Las vías de maniobra entre Gamarra y Arriola,** y la Línea 1 más al sur.
- **Cinco pasos por debajo de un puente quedan bajos,** de 1,0 a 2,0 m, donde una rampa se junta con la pista. Dos ya estaban en la 2.0.0.
- **Dos defectos de la 2.0.0 que esta versión no toca,** porque sus páginas se copian tal cual: un pilar en medio de una pista, en Ate, y ocho calles que bajan de golpe al acabar un puente. En los distritos nuevos están corregidos.
- **El tren de carga no pasa.** Está la vía.
- **Cuatro calles de la frontera tienen cuestas de casi el 50 %.** Son las del cerro, donde las dos mitades venían a distinta altura.
- **Manejar por los cerros.** En los distritos nuevos el robot llegó en 59 de 60 rutas al azar, a unos 31 km/h de media; en 1 de cada 5, tarde o con grúa: tráfico, cuestas y trochas.
- **El Rímac desde arriba** tiene las orillas en zigzag: se dibuja por casillas de 9 m.
- **Voces sintéticas,** y se nota.
- **El tren por dentro a pie.** Se viaja sentado.
- **Cables entre los postes.**
- **Tráfico.** En la estación San Carlos, a hora punta, sigue habiendo esperas de dos a tres minutos. Se deshacen solas.

## Pruebas físicas

Apúntame qué pasa en cada una. Las cinco primeras son las que deciden.

| | Prueba | Qué mirar |
|---|---|---|
| 1 | Grabar el firmware nuevo y conectar la memoria con el `.spg` | *Listo para instalar*, con nombre, icono y portada nuevos |
| 2 | Instalar y *Jugar* | Llega al menú sin «No hay memoria». **Es la clave** |
| 3 | *Continuar*, con tu partida de la 2.0.0 | Tu dinero, tu capítulo y **tu mismo sitio**, no otro punto del mapa |
| 4 | *Configuración → Rendimiento → Banco de pruebas* | Minuto y medio. Guarda `banco.txt`: mándamelo |
| 5 | Entrar en Caja de Agua, subir, tomar el tren y bajar en Miguel Grau | Se pasa el torniquete, el ascensor sube, el tren cruza el río por lo alto |
| 6 | De Grau a pie o en carro hasta la Plaza Mayor, el Rímac y San Martín de Porres | Que no haya parones ni falten calles o casas al llegar, y que salga el nombre de cada distrito |
| 7 | Subir al cerro San Cristóbal y a una ladera de San Juan de Lurigancho, y girar la cámara del todo | Ningún cerro delante de una calle o de las casas |
| 8 | Marcar en el mapa un punto de Chosica desde San Martín de Porres y seguir el GPS | La línea no desaparece ni da saltos |
| 9 | Cruzar un puente a pie y en carro, por encima y por debajo | Nadie se cae ni choca con algo que no se ve |
| 10 | Abrir el mapa, alejarlo del todo y recorrerlo | Nítido, sin esperas largas |
| 11 | Caminar por el mercado de Canto Grande y conducir por Próceres a fondo | Fluidez |
| 12 | Sacar la memoria jugando, y volver a ponerla | Pausa y sigue |
| 13 | Jugar una hora cruzando distritos | Que no se cuelgue ni se caliente |

## Compilar

Necesita Python 3 con numpy, scipy, pillow, shapely 2.1, pyarrow y pyproj; g++; y ESP-IDF 5.5.

```
sunplay/apps/gta-lima-city/construir.sh             # todo: build/gta-lima-city-3.0.0.spg
sunplay/apps/gta-lima-city/construir.sh --modulo    # solo el programa
sunplay/apps/gta-lima-city/herramientas/geo/generar.sh   # solo el mapa
sunplay/apps/gta-lima-city/herramientas/voces.sh    # grabar las voces otra vez
make -C sunplay/apps/gta-lima-city/sim -j4          # pruebas, en build/sim_lima
```

## Publicar una versión

El `.spg` va entero a GitHub Releases, que admite hasta 2 GB por archivo. Al repositorio no se sube. Hace falta [`gh`](https://cli.github.com) con la sesión abierta (`gh auth login`).

```
sunplay/apps/gta-lima-city/construir.sh --publicar               # construye y publica
python sunplay/tools/publicar.py build/gta-lima-city-3.0.0.spg   # publica uno ya construido
python sunplay/tools/publicar.py comprobar gta-lima-city-3.0.0   # lo descarga otra vez y repasa su SHA-256
```

Para una versión nueva: cambia `version` en `manifest.json`, sube el código a GitHub, publica y cambia el enlace y el SHA-256 de [Descargar](#descargar). El programa revisa el paquete, lo sube a un
borrador, lo hace público y lo descarga sin contraseña. Solo escribe `PUBLICADO` si tamaño y SHA-256 coinciden; si no, lo devuelve a borrador. Una versión publicada no se sustituye.

**Sin PC**, desde la web de GitHub: *Actions → Publicar paquete → Run workflow*. En la casilla, escribe `gta-lima-city-3.0.0`. Junta los trozos que haya en `sunplay/bin` y hace lo mismo. Es el camino de la 2.0.0 y la 3.0.0, y el de cualquier versión
construida donde no se pueda usar `gh`: se guarda antes con `partir.py partir` y de juntarla se encarga GitHub.

## Contenido del paquete

| Dentro del `.spg` | MB | |
|---|---|---|
| `juego.spx` | 1,7 | Programa |
| `gp4/mundo.bin` | 222,0 | La ciudad, con sus letreros. Comprimida, 107 |
| `gp4/coches.bin` · `figuras.bin` | 21,7 · 1,2 | Vehículos · gente de lejos |
| `gp4/voces.bin` · `voces_1` a `4.voz` | 15,1 · 15,0 | Historia · calle |
| `gp4/audio.gp4` · `comun.gp4` | 5,3 · 4,7 | Sonido · modelos comunes |
| `gp4/interiores.bin` · `poblacion.bin` · `interfaz.bin` | 1,2 | |
| `manifest.json` · `icon.png` · `cover.png` | 0,3 | Identidad |

Vehículos, voces, sonido, modelos, interiores y vecinos son los mismos archivos que en la 2.0.0, byte a byte.
