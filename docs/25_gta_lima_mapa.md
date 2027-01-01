# GTA Lima City: el mapa

Seis distritos de Lima Este en un solo mundo de 537 km², a escala 1:1, desde datos abiertos. **No se ha usado Google Maps ni Street View**, ni para copiar, ni para calcar, ni para
mirar: ninguna imagen suya se ha descargado ni guardado.

![Plano generado de los seis distritos](img/gta_lima_mapa.jpg)

San Juan de Lurigancho es el que ya había. El Agustino, Santa Anita, Ate, Lurigancho-Chosica y Chaclacayo son nuevos. Qué viene después: [30 Plan maestro](30_gta_lima_plan_maestro.md).

## De dónde sale cada cosa

| Dato | Fuente | Versión | Licencia |
|---|---|---|---|
| Calles, cruces y puentes | Overture Maps, transporte (OpenStreetMap y algo de TomTom) | 2026-12-16.0 | ODbL 1.0 |
| Límites de los distritos y barrios | Overture Maps, divisiones (OpenStreetMap y Esri Community Maps) | 2026-12-16.0 | ODbL 1.0 y CC BY 4.0 |
| Plantas de las casas | Overture Maps, edificios (Google Open Buildings, OpenStreetMap y Microsoft ML Buildings) | 2026-12-16.0 | ODbL 1.0 |
| Lugares | Overture Maps, lugares (Meta, Foursquare, Microsoft y otros) | 2026-12-16.0 | CDLA-Permissive 2.0 y Apache 2.0 |
| Parques, agua, torres, semáforos, chacras, vía del tren | Overture Maps, base (OpenStreetMap) | 2026-12-16.0 | ODbL 1.0 |
| Relieve | Copernicus DEM GLO-30 | Colección pública en AWS | Uso libre citando la fuente |
| Superficies oficiales y ubigeos | INEI | — | Dato público |

*Google Open Buildings* es un conjunto de datos publicado para reutilizarse; no tiene que ver con Google Maps ni con Street View.

Proyección: UTM 18 Sur. `mundo.bin` es una base de datos derivada y se distribuye bajo ODbL 1.0.

## Cuánto te puedes fiar

| Elemento | Confianza | Detalle |
|---|---|---|
| Forma de los distritos | **Verificado** con la fuente | Cerca de la superficie oficial: Santa Anita, 10,67 km² de 10,69; El Agustino, 13,4 de 12,5; Ate, 84,6 de 77,7. Las diferencias son límites en discusión en los cerros |
| Trazado de las calles | **Verificado** con la fuente | 4.950 km. Los 2.684 que no tienen nombre en el dato salen sin nombre, no con uno inventado |
| Dónde está cada casa y su tamaño | **Aproximado** | 635.066 edificios. Vistos desde satélite: algunos juntan varias casas y se han partido |
| Nombre y sitio de 20.250 establecimientos | **Según el dato** | El sitio dentro de la cuadra y el diseño del letrero son estimados |
| Qué calle es un puente | **Verificado** con la fuente | 117 calles elevadas |
| A qué altura va cada puente | **Estimado** | Lo justo para pasar por debajo, 5,4 m, con rampas de hasta el 13,5 % |
| Relieve | **Aproximado** | Un punto cada 30 m, suavizado y allanado bajo las calles. De 178 a 2.314 m |
| Ancho de las calles | **Estimado** | Medido entre fachadas, con límites por tipo de vía |
| Pisos, color, puertas, rejas, materiales | **Estimado** | Según zona, pendiente y tamaño. En Chaclacayo y Chosica, casas con jardín; en la Carretera Central, naves y multifamiliares |
| Línea 1 | **Verificado** con la fuente | Sin cambios. Detalle, más abajo |
| Interiores | **Ficticio** | Ninguno copia un local real |
| Los 79 locales donde se entra que no son un hospital ni una comisaría nuevos | **Ficticio** | Nombres inventados para el juego |
| Fachada por fachada | **Pendiente** | Haría falta trabajo de campo o fotos con permiso |

**Reconocerás** los valles, las avenidas, el Óvalo Santa Anita, la Carretera Central, la Ramiro Prialé, los puentes, los barrios y los cerros. **No reconocerás** la fachada de tu casa.

Qué hay de cada distrito, calle y establecimiento: [29 Registro de cobertura](29_gta_lima_cobertura.md).

## Cómo se unen los distritos

No hay pantallas de carga ni puertas entre distritos: es el mismo suelo.

- **Las calles cortadas en la raya se han cosido.** El mapa de San Juan de Lurigancho acababa en su límite y 32 calles quedaban cortadas. 30 siguen ahora al otro lado; las otras 2 acaban
  en el dato también.
- **San Juan de Lurigancho no se ha rehecho.** De sus 724 sectores, 671 son iguales byte a byte a los de la 1.1.0. Los 53 de la frontera se han vuelto a montar con sus mismas casas.
- **El Agustino está al otro lado del Rímac.** Se cruza por los puentes.
- **De los 4.950 km de calles, 4.906 forman una sola red.** Se llega en carro de Jicamarca a Salamanca y de Bayóvar a Chosica.

## Puentes, pasos elevados y pasarelas

El dato dice que una calle es un puente, no a qué altura. El programa sube cada una lo justo para pasar sobre otra calle, el río o el tren, y reparte la rampa entre las calles de al lado.

| | |
|---|---|
| Calles elevadas | 117, con 37 pasos por debajo |
| Un puente sobre otro puente | 2, en Las Torres, sobre la Ramiro Prialé |
| Cruces sin sitio para la rampa | 12. Se quedan a nivel: la cuesta sería imposible |
| Pasarelas de peatones | 55, con escalera. 23 no caben |

Tienen petos: no se cae por el lado. Debajo de una rampa hay muro. En San Juan de Lurigancho los 47 tramos elevados siguen a ras del suelo, porque construirlos obligaba a rehacer sus páginas.

## Cómo cabe en la consola

Los 173 MB del mapa no se cargan nunca a la vez.

| Pieza | Tamaño | Cuándo está en memoria |
|---|---|---|
| Raíz: avenidas, límites, locales de la historia, plano general | 300 KB | Siempre. En la 1.1.0, con un solo distrito, eran 760 KB |
| Hoja de índice, 1,9 × 1,9 km: calles para el GPS y el mapa, barrios, rótulos | 62 KB la mayor | Las de alrededor, las del destino y las que enseña el mapa: 480 KB como mucho |
| Página de sector, 468 × 468 m | 195 KB la mayor | Las diez más cercanas |
| Página lejana: masas de edificios | 9,6 KB la mayor | Alrededor |
| Mallas de cada trozo de 117 m | Se construyen al acercarse | 32 de cerca, 16 con detalle, 256 lejanas |

Hay 2.645 sectores con contenido. **Por esto añadir distritos no gasta más memoria:** el índice dejó de estar entero. Si aun así faltara sitio, se suelta primero lo que nadie pide y
después lo menos urgente; el suelo que se pisa es lo último.

## GPS

Busca por dos redes cosidas: calle a calle alrededor de ti y del destino, y por avenidas en medio. Al acercarte, el tramo de avenidas se vuelve a calcular con detalle y la línea no cambia de
golpe. En 240 rutas entre puntos al azar de toda la ciudad, 0 se quedaron sin camino.

## Letreros

19.908 letreros de establecimientos, 26.705 placas de calle y 108 de estación, con letra suavizada. Se escriben en memoria al acercarse, uno por imagen, en 40
huecos de 128 × 16 puntos: guardarlos hechos ocuparía unos 95 MB. Se quedan fuera los nombres de personas particulares y los datos dudosos.

## Línea 1

![Línea 1 y patio de Bayóvar](img/gta_sjl_linea1.png)

| Parte | Cómo es |
|---|---|
| Viaducto | Sin cortes. 446 pilares, un vano máximo de 41 m. En la 1.0.0 había vanos de hasta 864 m sin pilar. Cabezales, parapetos y catenaria |
| Trazado | Sigue el real vía a vía. Pendiente máxima 3,4 %. Donde no cabían los pilares se estrecharon 614 calzadas para dejar sitio a la berma |
| Tras Bayóvar | El viaducto sigue 413 m más al norte, a entre 6 y 8 m sobre el suelo. No se hunde |
| Patio de maniobras | Ramal de bajada y otras cinco vías, de 233 a 483 m, con trenes parados, balasto y topes |
| Estaciones | Bayóvar, Santa Rosa, San Martín, San Carlos, Los Postes, Los Jardines, Pirámide del Sol y Caja de Agua. **Son ocho**: San Juan y Miguel Grau no están en el distrito |
| Subir | Se camina por la escalera hasta el andén y se cruza al de enfrente por debajo de las vías. Se toma el tren arriba o al pie de la escalera |
| Trenes | Seis coches: Alstom Metropolis 9000, blanco y verde, y AnsaldoBreda MB-300, rojo |

El viaje es sentado, junto a la ventana. **No se recorre el tren a pie.** Las medidas de trenes y cabezales vienen de fuentes publicadas:
[viaducto](https://www.construccionyvivienda.com/2015/08/08/solucionando-interferencias-en-un-viaducto-de-12-km/),
[trenes](https://es.wikipedia.org/wiki/L%C3%ADnea_1_del_Metro_de_Lima_y_Callao),
[colores](https://larepublica.pe/sociedad/2023/11/20/metro-de-lima-cuantos-anos-tienen-los-trenes-mas-antiguos-de-la-linea-1-y-cuando-serian-renovados-linea-1-del-metro-de-lima-mtc-1822040)
y [patio](http://desarrolloperuano.blogspot.com/2018/02/metro-linea-1-imagenes-del-patio-taller.html).

## El mapa del menú

Se dibuja con líneas, no con una imagen: no se pixela a ningún aumento. Calles con sus curvas y su nombre, parques, agua, manzanas de casas de cerca, límites y nombres de distrito, la Línea 1 con
su patio y las estaciones. Sale de los mismos datos que el mundo: la línea se separa de la calle 0,16 m de mediana. Al entrar en otro distrito, su nombre aparece unos segundos en la pantalla.

## Rehacerlo

```
sunplay/apps/gta-lima-city/herramientas/geo/generar.sh
```

Baja unos 450 MB la primera vez y tarda unos diez minutos. Solo repite lo que haya cambiado.

| Paso | Qué hace |
|---|---|
| `territorios.py` | Los 50 distritos, en qué etapa entra cada uno y qué se genera junto |
| `descargar.py` → `base.py` | Datos abiertos → calles limpias, casas, límites, **costura** con lo ya hecho |
| `ciudad.py`, `puentes.py`, `linea1.py` | Relieve, aceras, alturas de los puentes, ferrocarril |
| `vestir.py`, `locales.py`, `lugares.py` | Aspecto de cada casa, locales y letreros |
| `mundo.py` | Copia las páginas viejas, hace las nuevas y escribe `mundo.bin` |
| `cobertura.py` | El registro de cada distrito |

Después, para comprobar el archivo ya hecho, unas 50 comprobaciones:

```
TERRITORIO=este python3 sunplay/apps/gta-lima-city/herramientas/geo/verificar.py build/lima/datos/mundo.bin \
  --base build/lima/publicado/gp4/mundo.bin --ciudad build/lima/sjl/ciudad.pkl
```
