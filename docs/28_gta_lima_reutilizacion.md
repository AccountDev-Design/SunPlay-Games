# GTA Lima City: qué se reutiliza y qué es nuevo

El juego es una tercera capa: GTA Retro P4 → GTA VI The Single Edition → GTA Lima City. Para cada archivo se usa el de esta carpeta si existe; si no, el de GTA VI; si no, el
común. Lo decide `sunplay/apps/gta-lima-city/fuentes.mk`.

GTA Lima City parte de GTA San Juan de Lurigancho Stories 1.1.0. **No se ha rehecho ni quitado nada de aquel**: la historia, las voces, los personajes y los vehículos son los mismos archivos.

## Lo que cambia la 3.0.0

| Parte | Qué cambia | Por qué |
|---|---|---|
| Mapa | Cuatro distritos más. De los 2.645 sectores de la 2.0.0, 2.610 se copian tal cual | El origen se corre 24 sectores al oeste: se suma lo mismo a la posición de sus puentes, y nada más |
| Partidas | Las anteriores se corrigen al abrirlas: posición, vehículos guardados y marcador | Lo mismo |
| Línea 1 | Estaciones construidas por piezas, con torniquetes y ascensor; viga cajón en los dos puentes del Rímac; diez trenes en vez de seis | Antes todas salían de la misma plantilla |
| Relieve lejano | Pasa siempre por debajo de calles y casas, y se pinta al final | Los cerros tapaban las calles: [24](24_gta_lima_city.md#por-qué-los-cerros-tapaban-las-calles) |
| Casas | Casona, portales, galería comercial, catedral, palacio, plaza de toros y monumento, además de las de antes | El centro no es como Huáscar |
| Locales | 52 nuevos en los que se entra, detrás de los 92 de siempre | Las partidas anteriores guardan su número |

No cambia nada de SunPlay OS ni de los demás juegos: el firmware de la 2.0.0 sirve.

## Lo que cambió la 2.0.0

| Parte | Qué cambia | Por qué |
|---|---|---|
| Índice del mapa | De estar entero en memoria a cargarse por hojas de 1,9 km | Con 50 distritos ocuparía unos 15 MB |
| GPS | Busca por dos redes: calle a calle cerca, avenidas en medio | Con el índice por hojas ya no están todas las calles a la vez |
| Mapa del menú | Pide las hojas que enseña, nombres de distrito y límites | Igual |
| Mallas y choques | Puentes de carretera, rampas y pasarelas | En San Juan de Lurigancho no había ninguno construido |
| Casas | Casa con jardín, chalé, multifamiliar y nave, además de las de ladrillo | Ate y Chaclacayo no son como Huáscar |
| Locales | 44 nuevos en los que se entra, detrás de los 48 de siempre | Las partidas anteriores guardan su número |
| Partidas | Memoria de atracos para 128 locales, no 64 | Se añade al final: las anteriores siguen valiendo |

**SunPlay OS, compartido con los demás juegos:** el manifiesto de un paquete admite `previous`, la lista de identificadores que tuvo antes. Al abrirlo por
primera vez, el sistema copia sus partidas y no borra las originales. Un paquete sin esa línea funciona como siempre. Está en `os/package/spg`, `os/saves/saves`
y `os/games/host`, con su prueba en `tests/pruebas.cpp`. **Necesita grabar el firmware nuevo.**

De GTA VI, de GTA Retro P4 y de NEON REQUIEM no se ha tocado ningún archivo.

## Lo que cambió la 1.1.0

La 1.0.0 no modificó ningún archivo ajeno. La 1.1.0 tocó cinco cosas compartidas, todas por los dos errores que no dejaban abrir o guardar:

| Archivo | Cambio | A quién afecta |
|---|---|---|
| `sunplay/sdk/module.ld`, `core/include/gp4/frio.h`, `core/src/gfx.cpp`, `sunplay/apps/gta-vi-single/motor/relleno.cpp` | Tablas de poco uso, de la memoria interna a la PSRAM. Es el arreglo que GTA VI ya tiene en su rama `claude/vibrant-ride-4pwlco` | A GTA VI, cuando se vuelva a construir. Su paquete publicado no cambia |
| `sunplay/os/saves/`, `os/games/`, `os/system/` | Si la memoria interna está llena, las partidas van a la unidad del juego; y mensajes que dicen qué falla | A todos los juegos, al grabar el firmware nuevo |

## Auditoría

De las 28.336 líneas de juego de GTA VI, **26.704 se usan tal cual (el 94 %)**: 83 archivos enteros y la mayor parte de otros 49 que este juego sustituye.

Los porcentajes se midieron en la 1.0.0.

| Sistema | Reutilizado | Nuevo o cambiado |
|---|---|---|
| Dibujo, luces, cielo, clima | Todo | Las filas que tapan las franjas de cine no se pintan |
| Animaciones, ragdoll, puertas, física, daños | Todo | La mototaxi: tres ruedas y pasajeros detrás |
| Interfaz, menús, minimapa, iconos | 93 % | Una sola resolución, soles, abreviaturas *Av.*, *Jr.*, página de favores y de la Línea 1. Mapa vectorial |
| Delitos, estrellas, persecuciones, detención | 98 % | Quedarse quieto sirve para entregarse aunque te empujen. Fuerza limitada con un menor. El helicóptero mide los tejados casa por casa |
| Tráfico y carriles | 89 % | Cruces de hasta ocho calles, calles estrechas, y atascos que se deshacen solos |
| Vecinos, multitud, diálogos | 97 % | Acera según la calle; un vecino distinto en cada parte del distrito |
| Mundo, carga y colisiones | 60 a 90 % | Páginas para un mapa diez veces mayor, estaciones por las que se camina, letreros con nombres reales |
| Guardado | 99 % | Edad de Mateo, 62 misiones y favores. Carpeta e identificador propios |
| GPS global, Línea 1 | — | Nuevos |
| Mapa, protagonista, historia, misiones, voces, uniformes y patrulleros | **Nada** | Todo nuevo |

## Inventario

| Recurso | Cantidad | Origen |
|---|---|---|
| Modelos civiles | 1.980 | Catálogo de GTA VI, escogidos por cuotas: muchos compactos, furgonetas y buses; ninguna autocaravana |
| Mototaxis | 120 | Nuevas |
| Camionetas PNP | 6, más 26 patrulleros del catálogo rotulados | Blanco y verde, barra de luces, sirena |
| Uniformes PNP | Verde olivo, gorra, chaleco con rótulo a la espalda | Nuevos. **Genéricos**: no copian insignias oficiales |
| Personajes de la historia | 24, con Mateo en tres edades | Nuevos, sobre el esqueleto común |
| Interiores | Casa de los Salazar, cuarto de Mateo, centro de reinserción y tren, nuevos; el resto, de GTA VI | |
| Texturas | Ladrillo, calamina, rejas, portones, pistas parchadas, losa | Repintadas por código |
| Música y efectos | De GTA VI | |

Los vehículos no llevan marcas reales. Los trenes son los dos de la Línea 1. Los letreros sí llevan el nombre de establecimientos reales, sin sus logotipos.

## Vecinos

- 6.000 con familia, trabajo, horario y memoria. En otra parte de la ciudad, el mismo número es otra persona.
- Tres niveles: hasta 40 personas completas cerca; hasta 440 más sencillas alrededor, dibujadas como imágenes a partir de cierta distancia; el resto, solo su agenda.
- Hay más gente en mercados, estaciones y paraderos, y según la hora.
- **Límite:** los oficios vienen de GTA VI. Hay vendedores en la calle, pero no puestos distintos para cada producto.

## Tráfico

- 3.500 vehículos con dueño. Los cercanos (22 a 40) conducen con semáforos, prioridades y adelantamientos; los de lejos, por carriles simplificados.
- Por los pasajes de menos de 5,8 m pasan sobre todo mototaxis y motos.
- Si una avenida ya no avanza, dejan de llegar carros hasta que se despeja.

## Sonido

Música, efectos y voces se mezclan en su propia tarea. Prioridad: historia, Mateo, sucesos, charla. Las voces de historia se leen del USB al decirse, en
bloques de 68 KB que se reutilizan. Las de calle van en cuatro bancos y se oyen por cercanía. **Lo que hablan los vecinos entre sí se oye, pero no se escribe.**

## Licencias

| Qué | Licencia |
|---|---|
| Mapa | ODbL 1.0 y las de [25](25_gta_lima_mapa.md). `mundo.bin` es una base derivada: se distribuye bajo ODbL |
| Voces: Supertonic 2 | Código MIT, modelo OpenRAIL-M |
| Voces: Kokoro 1.0 | Apache 2.0 |
| Voces: Piper es_MX «ald» | Dominio público |
| Letra Figtree | SIL OFL 1.1 |
| Todo lo demás | Propio |

«GTA» es marca de Take-Two Interactive, sin relación con este proyecto. Antes de distribuirlo en público, cámbiale el nombre.
