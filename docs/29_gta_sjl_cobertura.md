# GTA San Juan de Lurigancho Stories: registro de cobertura

Qué hay construido de cada cosa, con qué referencia y qué falta. Sale de los mismos datos con los que se hace el mundo (`herramientas/geo/cobertura.py` y
`mundo.py`), así que no puede decir más de lo que hay.

| Archivo | Una fila por |
|---|---|
| [`data/sjl_calles.csv`](data/sjl_calles.csv) | Calle con nombre: clase, kilómetros, tramos y ancho |
| [`data/sjl_barrios.csv`](data/sjl_barrios.csv) | Barrio: calles, edificios y establecimientos |
| [`data/sjl_establecimientos.csv`](data/sjl_establecimientos.csv) | Establecimiento: nombre, clase, dirección, coordenadas, fuente, confianza y estado |
| [`data/sjl_metro.csv`](data/sjl_metro.csv) | Elemento de la Línea 1 |

## Los siete estados

| Estado | Qué significa aquí |
|---|---|
| 1 Pendiente de investigación | Se sabe que falta información, no cuál |
| 2 Identificado | Consta que existe. No está construido, o su aspecto es estimado |
| 3 Referencia verificada | Contrastado con una segunda fuente independiente |
| 4 En construcción | A medias |
| 5 Construido | Está en el mundo, con el sitio y el tamaño del dato |
| 6 Revisado | Construido, y además comprobado por un programa y mirado en capturas |
| 7 Completado | Comparado con una fotografía del lugar |

**Nada está en 7.** No se ha podido ver ni una foto con permiso de uso: Google Maps y Street View no permiten copiarse, y Wikimedia Commons no respondió a
ninguna petición. No hay ningún porcentaje total, porque sería inventado.

## Estado

| Elemento | Construido | Estado | Qué falta |
|---|---|---|---|
| Calles con nombre | 1.507 calles, 874 km | 5 | Ancho medido entre fachadas, no en el sitio |
| Calles sin nombre en los datos | 959 km | 2 | El nombre. Se construyen y no se rotulan |
| Placas de calle | 11.192 | 5 | — |
| Viviendas y edificios | 275.600 | 5 el sitio y la planta · 2 la fachada | Aspecto, alturas (solo 577 constan) y colores |
| Muros de colegios, cementerios y recintos | 5.379 tramos | 5 | El dato no trae todas las puertas: 108 están donde pasa la calle más cercana |
| Colegios | 997 de 1.002 | 5 | Fachada real |
| Iglesias y templos | 337 de 340 | 5 | Fachada real |
| Salud | 737 de 740 | 5 | Fachada real |
| Comida, tiendas, servicios y otros comercios | 5.132 de 5.166 | 5 | Fachada real, colores y logotipos |
| Mercados y supermercados | 127 de 130 | 5 | Puestos y fachada real |
| Instituciones | 118 de 122 | 5 | Fachada real |
| Grifos | 17 de 17 | 5 | Surtidores según la marca |
| Estaciones de la Línea 1 | 8 de 8 | 6 | Altura, forma exacta de la cubierta y escaleras |
| Viaducto y pilares | 10,66 km, 446 pilares | 6 el trazado · 5 los pilares | El sitio exacto de cada pilar no consta |
| Patio de maniobras de Bayóvar | 6 vías, 1.993 m | 6 | Talleres y oficinas: hay edificios, sin saber cuál es cuál |
| Trenes | Alstom y AnsaldoBreda | 5 | Forma exacta del frente e interior |
| Relieve | 140,5 km² | 5 | Un dato cada 30 m |

## Lo que pediste por su nombre

| Lugar | Dirección del dato | Estado | Nota |
|---|---|---|---|
| Colegio Adventista El Buen Pastor (Canto Rey) | C. El Collar 452 | 5 | Con su nombre en la fachada |
| Trilce Wisse | Jr. El Rosario 530 | 5 | Con su nombre en la fachada |
| IASD Los Ángeles | Jr. Júpiter 105 | 5 | **Ningún dato abierto la trae.** Está donde dice la dirección que diste, siguiendo la numeración de la calle: el sitio es estimado |

## Lo que se descartó, y por qué

| Cuántos | Motivo |
|---|---|
| 4.275 | La propia fuente les da menos de 0,4 de confianza sobre 1: pueden no existir |
| 307 | Repetidos con otro nombre a menos de 130 m |
| 294 | No son un local: paraderos, zonas, páginas de internet |
| 19 | Son nombres de personas particulares |
| 18 | El nombre no se puede leer |
| 52 | Sin sitio (46 sin edificio a menos de 48 m, 6 con las fachadas de alrededor ya llenas). **Están en el registro como identificados** |

## Pendiente

- **Todas las fachadas, una a una.** Necesita fotos con permiso o trabajo de campo.
- **Los 959 km de calles sin nombre.** Se arreglan solas en cuanto alguien las rotule en OpenStreetMap.
- **47 tramos elevados de calle y 12 puentes peatonales** se dibujan a ras del suelo.
- **Cables entre postes.**
- **Edificios del patio** de Bayóvar.
- **165 de 91.863 fachadas miradas** quedan algo enterradas, en laderas extremas.

Para añadir o corregir un lugar: OpenStreetMap, y volver a generar el mapa. O, si es uno solo, `herramientas/geo/lugares.py`.
