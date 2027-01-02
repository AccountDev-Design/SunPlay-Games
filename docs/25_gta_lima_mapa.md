# GTA Lima City: el mapa

Diez distritos de Lima en un solo mundo de 617 km², a escala 1:1, desde datos abiertos. **No se ha usado Google Maps ni Street View**, ni para copiar, ni para calcar, ni para
mirar: ninguna imagen suya se ha descargado ni guardado.

![Plano generado de los diez distritos](img/gta_lima_mapa.jpg)

El Cercado de Lima, el Rímac, San Martín de Porres y La Victoria son los nuevos de la 3.0.0; los otros seis ya estaban. Qué viene después: [30 Plan maestro](30_gta_lima_plan_maestro.md).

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
| Niveles, accesos, ascensores y escaleras mecánicas de las estaciones | Wikipedia en español, una ficha por estación | Consultada el 1 de enero de 2027 | CC BY-SA 4.0. Solo se han tomado datos, ningún texto ni foto |
| Cota del carril y del terreno en el puente Huáscar | Plano de la AATE, en [Pfleiderer, UPC, 2014](http://hdl.handle.net/10757/336115) | 2014 | Se citan las cifras |
| Vanos y canto de los dos puentes de la Línea 1 | [ULMA Construction](https://www.ulmaconstruction.com.pe/es-pe/proyectos/puentes-viaductos/metro-lima-linea-1-peru) y la misma tesis | — | Se citan las cifras |

*Google Open Buildings* es un conjunto de datos publicado para reutilizarse; no tiene que ver con Google Maps ni con Street View.

Proyección: UTM 18 Sur. `mundo.bin` es una base de datos derivada y se distribuye bajo ODbL 1.0.

## Cuánto te puedes fiar

| Elemento | Confianza | Detalle |
|---|---|---|
| Forma de los distritos | **Verificado** con la fuente | Cerca de la superficie oficial: Santa Anita, 10,67 km² de 10,69; El Agustino, 13,4 de 12,5; Ate, 84,6 de 77,7; Cercado, 21,5 de 22,0; Rímac, 12,2 de 11,9; San Martín de Porres, 36,4 de 36,9; La Victoria, 9,1 de 8,7. Las diferencias son límites en discusión en los cerros |
| Trazado de las calles | **Verificado** con la fuente | 6.852 km. Los 3.224 que no tienen nombre en el dato salen sin nombre, no con uno inventado |
| Dónde está cada casa y su tamaño | **Aproximado** | 812.006 edificios. Vistos desde satélite: algunos juntan varias casas y se han partido |
| Nombre y sitio de 46.152 establecimientos | **Según el dato** | El sitio dentro de la cuadra y el diseño del letrero son estimados |
| Qué calle es un puente | **Verificado** con la fuente | 268 calles elevadas |
| A qué altura va cada puente | **Estimado** | Lo justo para pasar por debajo, 5,4 m, con rampas de hasta el 13,5 % |
| Relieve | **Aproximado** | Un punto cada 30 m, suavizado y allanado bajo las calles. De 16 a 2.314 m. Junto al puente Huáscar sale de 4 a 5 m más alto que el del plano |
| Ancho de las calles | **Estimado** | Medido entre fachadas, con límites por tipo de vía |
| Pisos, color, puertas, rejas, materiales | **Estimado** | Según zona, pendiente y tamaño. En Chaclacayo y Chosica, casas con jardín; en la Carretera Central, naves y multifamiliares |
| Edificios del centro con forma propia | **El sitio, verificado; la forma, a grandes rasgos** | 28: catedral, palacios, iglesias, Acho, Desamparados… Proporciones, color y portada recuerdan al de verdad; no es una copia |
| Casonas, portales y galerías | **Estimado** | La zona sale del dato. Qué casa concreta lleva balcón, no |
| Línea 1: trazado, andenes, cubiertas y escaleras | **Verificado** con la fuente | Detalle, más abajo |
| Línea 1: altura | **De plano** en el puente Huáscar; gálibo del dato en Grau, Gamarra y Arriola; **estimada** en lo demás | Lo normal, 9,2 m sobre la pista |
| Interiores | **Ficticio** | Ninguno copia un local real |
| Los 115 locales donde se entra que no son un hospital ni una comisaría nuevos | **Ficticio** | Nombres inventados para el juego |
| Fachada por fachada | **Pendiente** | Haría falta trabajo de campo o fotos con permiso |

**Reconocerás** los valles, las avenidas, el Óvalo Santa Anita, la Carretera Central, la Ramiro Prialé, los puentes, los barrios y los cerros. **No reconocerás** la fachada de tu casa.

Qué hay de cada distrito, calle y establecimiento: [29 Registro de cobertura](29_gta_lima_cobertura.md).

## Cómo se unen los distritos

No hay pantallas de carga ni puertas entre distritos: es el mismo suelo.

- **Las calles cortadas en la raya se han cosido.** Al unir el centro, 62 calles de San Juan de Lurigancho y El Agustino acababan en el límite: 55 siguen ahora al otro lado. Las otras 7 son casi
  todas calles que también acaban ahí en el dato.
- **Lo publicado no se ha rehecho.** De los 2.645 sectores de la 2.0.0, 2.610 son los mismos byte a byte, salvo que la posición de sus puentes se cuenta desde la esquina nueva. Los otros 35, los de la
  frontera y los del corredor nuevo del tren, se han vuelto a montar con sus calles y sus casas. Faltan 4 casas de 9.451: el viaducto pasaba por encima.
- **De los 6.887 km de calles, 6.836 forman una sola red.** Se llega en carro de San Martín de Porres a Chosica y de Bayóvar a Gamarra.
- **El origen del mapa se ha corrido 11.232 m al oeste**, 24 sectores justos, para que quepa San Martín de Porres. Las partidas anteriores se corrigen solas al abrirlas.

## Puentes, pasos elevados y pasarelas

El dato dice que una calle es un puente, no a qué altura. El programa sube cada una lo justo para pasar sobre otra calle, el río o el tren, y reparte la rampa entre las calles de al lado.

| | |
|---|---|
| Calles elevadas | 268, con 182 pasos por debajo |
| Un puente sobre otro puente | 7 |
| Cruces sin sitio para la rampa | 45. Se quedan a nivel: la cuesta sería imposible |
| Pasarelas de peatones | 89, con escalera. 65 no caben |

**La Vía Expresa va a ras del suelo, y en la realidad va hundida.** Entre la pista de abajo y la auxiliar hay un muro vertical y un par de metros, y el terreno del juego tiene un punto cada 9 m: no puede
dibujarlo. Cinco avenidas que la cruzan por puente (28 de Julio, Bausate y Meza, Isabel la Católica, Canadá y Javier Prado) pasan aquí a su mismo nivel. Igual con los pasos a desnivel de Alfonso Ugarte, Tacna, Garcilaso de la Vega y el túnel de la Línea Amarilla.

Tienen petos: no se cae por el lado. Debajo de una rampa hay muro. En San Juan de Lurigancho los 47 tramos elevados siguen a ras del suelo, porque construirlos obligaba a rehacer sus páginas.

## Cómo cabe en la consola

Los 222 MB del mapa no se cargan nunca a la vez.

| Pieza | Tamaño | Cuándo está en memoria |
|---|---|---|
| Raíz: avenidas, límites, locales de la historia, plano general | 452 KB | Siempre. En la 2.0.0 eran 300: la red de avenidas casi se ha doblado |
| Hoja de índice, 1,9 × 1,9 km: calles para el GPS y el mapa, barrios, rótulos | 62 KB la mayor | Las de alrededor, las del destino y las que enseña el mapa: 480 KB como mucho |
| Página de sector, 468 × 468 m | 195 KB la mayor | Las diez más cercanas |
| Página lejana: masas de edificios y avenidas | 9,7 KB la mayor | Alrededor |
| Mallas de cada trozo de 117 m | Se construyen al acercarse | 32 de cerca, 16 con detalle, 256 lejanas |

Hay 3.080 sectores con contenido. **Casi todo lo que se añade con un distrito no gasta memoria:** solo crece la raíz. Si aun así faltara sitio, se suelta primero lo que nadie pide y
después lo menos urgente; el suelo que se pisa es lo último.

## GPS

Busca por dos redes cosidas: calle a calle alrededor de ti y del destino, y por avenidas en medio. Al acercarte, el tramo de avenidas se vuelve a calcular con detalle y la línea no cambia de
golpe. En 240 rutas entre puntos al azar de toda la ciudad, 0 se quedaron sin camino.

## Letreros

44.464 letreros de establecimientos, 42.900 placas de calle y 167 de estación, con letra suavizada. Se escriben en memoria al acercarse, uno por imagen, en 40
huecos de 128 × 16 puntos: guardarlos hechos ocuparía unos 95 MB. Se quedan fuera los nombres de personas particulares y los datos dudosos.

## Línea 1

![Línea 1 y patio de Bayóvar](img/gta_sjl_linea1.png)

| Parte | Cómo es |
|---|---|
| Viaducto | 16,5 km sin cortes. 665 pilares. Cabezales de 7,5 × 1,7 × 1,5 m, parapetos y catenaria |
| Trazado | Sigue el real vía a vía. Pendiente máxima 3,4 %. Donde no cabían los pilares se estrechó la calzada para dejar sitio a la berma |
| Tras Bayóvar | El viaducto sigue 413 m más al norte, a entre 6 y 8 m sobre el suelo. No se hunde |
| Patio de maniobras | Ramal de bajada y otras cinco vías, de 233 a 483 m, con trenes parados, balasto y topes |
| Estaciones | Trece, de Bayóvar a Arriola |
| Trenes | Seis coches: Alstom Metropolis 9000, blanco y verde, y AnsaldoBreda MB-300, rojo |

### El viaducto después de Caja de Agua

La 2.0.0 lo llevaba a la misma altura de siempre hasta el río y allí lo cortaba. En la realidad sube: cruza el Rímac y la Vía de Evitamiento por dos puentes en voladizo.

| | Vanos | Canto de la viga | Carril sobre el terreno del mapa, en sus cuatro apoyos |
|---|---|---|---|
| Puente Rímac | 65 + 110 + 65 m | 6,0 m en los pilares, 2,8 en medio | 13,8 · 17,5 · 19,2 · 19,4 m |
| Puente Huáscar | 75 + 124 + 75 m | 7,0 m en los pilares, 3,2 en medio | 21,3 · 20,6 · 20,2 · 20,6 m |

El plano de la AATE da el carril a 202,35 m sobre el mar en el puente Huáscar: el juego lo tenía entre 11,6 y 12,2 m por debajo. **Ahora pasa por esas cuatro cotas.** El plano da unos 25 m sobre el terreno y el juego,
21, porque el relieve de satélite está ahí de 4 a 5 m más alto que el medido en obra. Se ha respetado la cota del carril.

### Las estaciones

![Las cuatro estaciones por dentro](img/gta_lima_estaciones.jpg)

Cada una se construye pieza a pieza con su propia planta: 1.437 piezas entre las trece. Se entra andando desde la calle, se pasan los torniquetes, se sube por la escalera o en ascensor, y se toma el tren en el andén.

| Estación | Niveles | Entrada | Carril sobre la calle | De dónde sale |
|---|---|---|---|---|
| Caja de Agua | 2 | Una, a pie de calle | 8,8 m | Planta, andenes y escaleras: OpenStreetMap. Niveles, boletería abajo, mecánicas y ascensores: Wikipedia |
| Presbítero Maestro | 2 | Una, a pie de calle | 9,4 m | Igual |
| El Ángel | 2 | Una sola, al sur | 9,0 m | Igual. El punto exacto de la puerta es estimado |
| Miguel Grau | 3: sala, entrepiso de paso y andenes | Dos al sur, por la pasarela, y una a pie de calle | 13,3 m | Igual, y OpenStreetMap dice qué escalera va a cada nivel |
| Gamarra | 2 | Dos, norte y sur | 9,0 m | Accesos: Wikipedia |
| Arriola | 2 | Una sola, al sur | 9,2 m | Igual |
| Las siete de San Juan de Lurigancho hasta Pirámide del Sol | 2 | Las del cruce peatonal más cercano | De 8,2 a 9,5 m | Planta, andenes y escaleras: OpenStreetMap. Entrada, ascensor y cuál es mecánica: estimados |

**No se ha encontrado una foto con permiso de uso de ninguna**: Wikimedia Commons rechazó las descargas. Las medidas interiores, los materiales, los colores y la forma exacta de la cubierta son estimados.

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

Baja unos 700 MB la primera vez y tarda unos quince minutos. Solo repite lo que haya cambiado.

| Paso | Qué hace |
|---|---|
| `territorios.py` | Los 50 distritos, en qué etapa entra cada uno y qué se genera junto |
| `descargar.py` → `base.py` | Datos abiertos → calles limpias, casas, límites, **costura** con lo ya hecho |
| `ciudad.py`, `puentes.py`, `linea1.py`, `estaciones.py` | Relieve, aceras, alturas de los puentes, viaducto y estaciones pieza a pieza |
| `correr.py` | Lleva lo ya hecho a la esquina nueva del mapa |
| `vestir.py`, `locales.py`, `lugares.py` | Aspecto de cada casa, locales y letreros |
| `mundo.py` | Copia las páginas viejas, hace las nuevas y escribe `mundo.bin` |
| `cobertura.py` | El registro de cada distrito |

Después, para comprobar el archivo ya hecho, unas 60 comprobaciones:

```
TERRITORIO=centro python3 sunplay/apps/gta-lima-city/herramientas/geo/verificar.py build/lima/datos/mundo.bin \
  --base build/lima/base_2.0.0/gp4/mundo.bin --ciudad build/lima/centro/ciudad.pkl
python3 sunplay/apps/gta-lima-city/herramientas/geo/cerros.py build/lima/datos/mundo.bin      # cuánto tapan los cerros
```
