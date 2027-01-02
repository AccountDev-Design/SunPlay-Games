# GTA Lima City: registro de cobertura

Qué hay construido de cada cosa, con qué referencia y qué falta. Sale de los mismos datos con los que se hace el mundo (`herramientas/geo/cobertura.py`), así que
no puede decir más de lo que hay.

| Archivo | Una fila por |
|---|---|
| [`data/lima_distritos.csv`](data/lima_distritos.csv) | Distrito, los 50: etapa, estado, superficie, calles, barrios, edificios y establecimientos |
| [`data/lima_puentes.csv`](data/lima_puentes.csv) | Calle que va sobre un puente, en los nueve distritos que los tienen construidos |
| `data/<distrito>_calles.csv` | Calle con nombre: clase, kilómetros, tramos y ancho |
| `data/<distrito>_barrios.csv` | Barrio: calles, edificios y establecimientos |
| `data/<distrito>_establecimientos.csv` | Establecimiento: identificador, nombre, clase, distrito, dirección, coordenadas, modelo con el que se ve, fuente, fecha, confianza y estado |
| [`data/lima_metro.csv`](data/lima_metro.csv) | Elemento de la Línea 1: las trece estaciones con sus entradas, escaleras, ascensores y torniquetes, los puentes y las vías |

`<distrito>` es `sjl`, `el_agustino`, `santa_anita`, `ate`, `lurigancho`, `chaclacayo`, `lima`, `rimac`, `san_martin_de_porres` o `la_victoria`. Lo que el dato no trae pone **pendiente de investigación**; no se deja en blanco ni se
rellena.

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

**Nada está en 7.** No hay fotos con permiso de uso de cada sitio, y Google Maps y Street View no permiten copiarse. Por eso **ningún distrito se declara terminado al detalle de fachada**:
se declara construido. No hay ningún porcentaje total, porque sería inventado.

## Los diez distritos

| Distrito | km² | INEI, km² | Calles, km | Con nombre, km | Barrios | Edificios | Establecimientos puestos | Sin sitio | Unido al resto |
|---|---|---|---|---|---|---|---|---|---|
| **Cercado de Lima** | 21,5 | 22,0 | 497 | 383 | 77 | 38.227 | 11.463 | 866 | 99,0 % |
| **Rímac** | 12,2 | 11,9 | 207 | 143 | 30 | 28.536 | 1.678 | 89 | 97,0 % |
| **San Martín de Porres** | 36,4 | 36,9 | 958 | 628 | 55 | 89.346 | 6.492 | 13 | 99,9 % |
| **La Victoria** | 9,1 | 8,7 | 240 | 208 | 22 | 20.831 | 6.269 | 200 | 99,3 % |
| San Juan de Lurigancho | 140,5 | 131,3 | 1.833 | 874 | 67 | 275.600 | 7.465 | 52 | 99,3 % |
| El Agustino | 13,4 | 12,5 | 244 | 164 | 11 | 22.561 | 1.298 | 13 | 99,8 % |
| Santa Anita | 10,7 | 10,7 | 271 | 215 | 4 | 19.764 | 2.681 | 28 | 99,8 % |
| Ate | 84,6 | 77,7 | 1.249 | 471 | 34 | 149.764 | 6.166 | 34 | 98,9 % |
| Lurigancho-Chosica | 245,7 | 236,5 | 1.202 | 447 | 56 | 151.339 | 1.958 | 64 | 96,9 % |
| Chaclacayo | 42,7 | — | 151 | 95 | 15 | 16.038 | 682 | 22 | 99,5 % |
| **Total** | **616,7** | | **6.852** | **3.628** | **371** | **812.006** | **46.152** | **1.381** | 99 % |

*Unido al resto*: parte de sus cruces desde los que se llega en carro a los demás distritos. Lo que falta son 167 trozos sueltos, casi todos caminos de cerro que en OpenStreetMap no llegan
a tocar la calle de al lado. No se han unido a mano, porque sería inventar una calle.

**El ancho de la cobertura no es el mismo en todas partes.** Santa Anita, El Agustino y los cuatro de Lima centro son ciudad cerrada. En Lurigancho-Chosica casi todo son cerros: lo urbano sigue el Rímac y las
quebradas de Jicamarca, Huachipa, Ñaña y Chosica.

## Lima centro: Cercado, Rímac, San Martín de Porres y La Victoria

| Elemento | Construido | Estado | Qué falta |
|---|---|---|---|
| Calles | 1.902 km, 1.362 con nombre | 5 | Ancho medido entre fachadas, no en el sitio |
| Viviendas y edificios | 176.940 | 5 el sitio y la planta · 2 la fachada | Aspecto, alturas y colores |
| Edificios con forma propia | 28: la Catedral, el Palacio de Gobierno, el Municipal, el Arzobispal, el Legislativo, el de Justicia, Torre Tagle, el Museo de Arte, Correos, Desamparados, la Biblioteca, el Hotel Bolívar, el Edificio Palacio, 12 iglesias, Acho, los Descalzos y la Quinta de Presa | 5 el sitio · 2 la forma | Comparar con fotos. Las Nazarenas, la Merced y el Teatro Municipal no traen su planta con nombre en el dato y van como casas |
| Monumentos | La pileta de la Plaza Mayor, San Martín, Bolívar, Dos de Mayo y Bolognesi. Y la cruz del cerro San Cristóbal | 5 el sitio · 2 la forma | Medidas reales |
| Casonas con balcón, portales y galerías | 1.816, 402 y 958 | 2 | La zona sale del dato; qué casa concreta, no |
| Estaciones de la Línea 1 | Presbítero Maestro, El Ángel, Miguel Grau, Gamarra y Arriola | 6 | Fotos. Medidas interiores, estimadas |
| Viaducto | Hasta Arriola, con los puentes Rímac y Huáscar | 6 | Las vías de maniobra entre Gamarra y Arriola |
| Puentes de carretera | 151 calles elevadas, 145 pasos por debajo | 5 el sitio · 2 la altura | — |
| Cruces que se quedan a nivel | 33: 15 porque no cabe la rampa y 18 porque el puente habría quedado a menos de 2,4 m | 2 | La Vía Expresa hundida y los pasos a desnivel |
| Pasos algo bajos | 6, de 2,6 a 3,4 m: pasa un auto. Otros 3 quedan en 2 m o menos, donde una rampa se junta con la pista | 2 | — |
| Pasarelas de peatones | 34 | 5 | Otras 42 no se han construido: no hay sitio para la escalera |
| Hospitales y comisarías | 4 y 12, con su nombre y en su sitio | 5 | Edificio real e interior |
| Locales en los que se entra | 52 | 5 | Salvo esos 16, son **ficticios**, con nombre inventado para el juego |
| Metropolitano y Línea 2 | Nada propio: sus vías van como una calle más, y el túnel, a ras | 2 | Estaciones, carriles y buses |

### Lo que se descartó en ellos, y por qué

| Cuántos | Motivo |
|---|---|
| 18.855 | La propia fuente les da menos de 0,4 de confianza sobre 1: pueden no existir |
| 1.050 | Repetidos con otro nombre a menos de 130 m |
| 1.004 | No son un local: paraderos, zonas, páginas de internet |
| 157 | El nombre no se puede leer |
| 151 | El propio nombre dice que es de otro distrito |
| 69 | Son nombres de personas particulares |
| 1.168 | Sin sitio: no hay edificio cerca o las fachadas de alrededor ya están llenas. **Están en el registro como identificados** |

## Los cinco distritos del este

| Elemento | Construido | Estado | Qué falta |
|---|---|---|---|
| Calles | 3.117 km, 1.392 con nombre | 5 | Ancho medido entre fachadas, no en el sitio. 1.725 km no tienen nombre en los datos y no se rotulan |
| Viviendas y edificios | 359.466 | 5 el sitio y la planta · 2 la fachada | Aspecto, alturas y colores |
| Placas de calle | 15.513 | 5 | — |
| Letreros de establecimiento | 12.555 | 5 | Diseño y colores reales |
| Puentes de carretera | 117 calles elevadas, 37 pasos por debajo | 5 el sitio · 2 la altura | La altura es estimada: el dato solo dice que es un puente |
| Cruces donde no cabe la rampa | 12 | 2 | Se quedan a nivel. Con los datos que hay, la cuesta pasaría del 13,5 % |
| Pasarelas de peatones | 55 | 5 | Otras 23 no se han construido: no hay sitio para la escalera sin pisar una casa o la pista |
| Hospitales y comisarías | 5 y 8, con su nombre y en su sitio | 5 | Edificio real e interior |
| Locales en los que se entra | 44 | 5 | Salvo esos 13, son **ficticios**, con nombre inventado para el juego |
| Ferrocarril Central | La vía, de El Agustino a Chosica | 5 | No pasan trenes |
| Línea 2 del Metro | 5 letreros de estación | 2 | Las estaciones subterráneas no están construidas |
| Zona arqueológica de Cajamarquilla, Puruchuco y otras huacas | El terreno y su nombre | 2 | Ningún volumen propio |
| Río Rímac | Cauce, hundido 2,4 m | 2 | La profundidad es estimada |

### Lo que se descartó en ellos, y por qué

| Cuántos | Motivo |
|---|---|
| 7.108 | La propia fuente les da menos de 0,4 de confianza sobre 1: pueden no existir |
| 493 | No son un local: paraderos, zonas, páginas de internet |
| 414 | Repetidos con otro nombre a menos de 130 m |
| 36 | El nombre no se puede leer |
| 33 | El propio nombre dice que es de otro distrito, como Miraflores o Lurín: casi siempre, un punto mal puesto |
| 25 | Son nombres de personas particulares |
| 161 | Sin sitio: 123 sin edificio a menos de 48 m y 38 con las fachadas de alrededor ya llenas. **Están en el registro como identificados** |

## San Juan de Lurigancho

Las mismas calles, casas y negocios desde la 1.1.0. En la 3.0.0 cambian las estaciones por dentro.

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
| Estaciones de la Línea 1 | 8 de 8 | 6 | Fotos. Salvo en Caja de Agua, entrada, ascensor y qué escalera es mecánica son estimados |
| Viaducto y pilares | 10,66 km, 446 pilares | 6 el trazado · 5 los pilares | El sitio exacto de cada pilar no consta |
| Patio de maniobras de Bayóvar | 6 vías, 1.993 m | 6 | Talleres y oficinas: hay edificios, sin saber cuál es cuál |
| Trenes | Alstom y AnsaldoBreda | 5 | Forma exacta del frente e interior |
| Relieve | 140,5 km² | 5 | Un dato cada 30 m |

### Lo que pediste por su nombre

| Lugar | Dirección del dato | Estado | Nota |
|---|---|---|---|
| Colegio Adventista El Buen Pastor (Canto Rey) | C. El Collar 452 | 5 | Con su nombre en la fachada |
| Trilce Wisse | Jr. El Rosario 530 | 5 | Con su nombre en la fachada |
| IASD Los Ángeles | Jr. Júpiter 105 | 5 | **Ningún dato abierto la trae.** Está donde dice la dirección que diste, siguiendo la numeración de la calle: el sitio es estimado |

### Lo que se descartó, y por qué

| Cuántos | Motivo |
|---|---|
| 4.275 | La propia fuente les da menos de 0,4 de confianza sobre 1: pueden no existir |
| 307 | Repetidos con otro nombre a menos de 130 m |
| 294 | No son un local: paraderos, zonas, páginas de internet |
| 19 | Son nombres de personas particulares |
| 18 | El nombre no se puede leer |
| 52 | Sin sitio (46 sin edificio a menos de 48 m, 6 con las fachadas de alrededor ya llenas). **Están en el registro como identificados** |

## Pendiente en los diez

- **Todas las fachadas, una a una.** Necesita fotos con permiso o trabajo de campo.
- **Las calles sin nombre.** Se arreglan solas en cuanto alguien las rotule en OpenStreetMap.
- **En San Juan de Lurigancho, 47 tramos elevados de calle y 12 puentes peatonales** siguen a ras del suelo. Construirlos obligaba a rehacer sus páginas, y esta etapa no las toca.
- **Cables entre postes.**
- **Edificios del patio** de Bayóvar.
- **Algunas fachadas algo enterradas**, en laderas extremas: 1.141 de 796.491.

Para añadir o corregir un lugar: OpenStreetMap, y volver a generar el mapa. O, si es uno solo, `herramientas/geo/lugares.py`.
