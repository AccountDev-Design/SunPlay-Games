# GTA San Juan de Lurigancho Stories: el mapa

El distrito entero, a escala 1:1, desde datos abiertos. **No se ha usado Google Maps ni Street View**, ni para copiar ni para calcar.

![Plano generado del distrito](img/gta_sjl_mapa.jpg)

## De dónde sale cada cosa

| Dato | Fuente | Versión | Licencia |
|---|---|---|---|
| Calles y cruces | Overture Maps, transporte (OpenStreetMap y algo de TomTom) | 2026-12-16.0 | ODbL 1.0 |
| Límite del distrito y barrios | Overture Maps, divisiones (OpenStreetMap y Esri Community Maps) | 2026-12-16.0 | ODbL 1.0 y CC BY 4.0 |
| Plantas de las casas | Overture Maps, edificios (Google Open Buildings, OpenStreetMap y Microsoft ML Buildings) | 2026-12-16.0 | ODbL 1.0 |
| Lugares | Overture Maps, lugares (Meta, Foursquare, Microsoft y otros) | 2026-12-16.0 | CDLA-Permissive 2.0 y Apache 2.0 |
| Parques, agua, torres, semáforos | Overture Maps, base (OpenStreetMap) | 2026-12-16.0 | ODbL 1.0 |
| Relieve | Copernicus DEM GLO-30 | Colección pública en AWS | Uso libre citando la fuente |

*Google Open Buildings* es un conjunto de datos publicado para reutilizarse; no tiene que ver con Google Maps.

Descargado el 31 de diciembre de 2026. Las calles se registraron entre 2012 y 2026; la mitad, en 2023. Proyección: UTM 18 Sur.

## Cuánto te puedes fiar

| Elemento | Confianza | Detalle |
|---|---|---|
| Forma del distrito | **Verificado** con la fuente | 140,5 km², contorno irregular. En el norte, el límite con Huarochirí está en discusión: se usa el de OpenStreetMap |
| Trazado de las calles | **Verificado** con la fuente | 1.833 km, con 1.507 nombres. 874 km tienen nombre; los otros 959 salen sin nombre, no con uno inventado |
| Línea 1: trazado, ocho estaciones, cola de vía y patio de Bayóvar | **Verificado** con la fuente | 10,66 km de viaducto dentro del distrito, y seis vías del patio. Difiere del dato 0,55 m como mucho |
| Dónde está cada casa y su tamaño | **Aproximado** | 275.600 edificios. Vistos desde satélite: algunos juntan varias casas, y 38.029 salen de partir esos. Se quitaron 2.057 duplicados, 27 que pisaban el corredor del tren y otros en medio de la calzada |
| Relieve | **Aproximado** | Un punto cada 30 m, suavizado y allanado bajo las calles. De 180 a 2.189 m |
| Ancho de las calles | **Estimado** | Medido entre fachadas, con límites por tipo de vía |
| Pisos, color, puertas, rejas, materiales | **Estimado** | Solo 577 edificios traen altura. El resto, según zona, pendiente y tamaño |
| Estaciones: largo, andenes y planta de la cubierta | **Verificado** con la fuente | Cada una con sus medidas. La altura, la curva de la cubierta y las escaleras son estimadas |
| Nombre y sitio de 7.465 establecimientos | **Según el dato** | Colegios, iglesias, comercios… con su nombre real en la fachada. El sitio dentro de la cuadra y el diseño del letrero son estimados |
| Aspecto de colegios, iglesias y mercados | **Estimado** | Están donde deben. La forma es genérica |
| Dibujo exacto de los cruces grandes | **Aproximado** | 2.005 nudos juntados en 1 por cruce, para que el tráfico no se atasque |
| Interiores | **Ficticio** | Ninguno copia un local real |
| Bodega Doña Julia, taller Quispe y los otros 46 locales donde se entra | **Ficticio** | Son de la historia, con nombres inventados |
| Fachada por fachada | **Pendiente** | Haría falta trabajo de campo o fotos con permiso |

**Reconocerás** la forma del valle, las avenidas, el viaducto, los barrios y los cerros llenos de casas. **No reconocerás** la fachada de tu casa: es
una aproximación con el tamaño y el sitio correctos.

## Cobertura

Todo se hace con el mismo proceso automático y con sus comprobaciones. Qué hay de cada calle, barrio y establecimiento, y qué falta:
[29 Registro de cobertura](29_gta_sjl_cobertura.md).

## Cómo cabe en la consola

Los 56 MB del mapa no se cargan nunca a la vez.

| Pieza | Tamaño | Cuándo está en memoria |
|---|---|---|
| Índice de todo el distrito: red del GPS, relieve de lejos, nombres | 760 KB | Siempre |
| Página de sector, 468 × 468 m | 195 KB la mayor, 61 KB la mediana | Las diez más cercanas |
| Página lejana: masas de edificios | 9 KB la mayor | Alrededor |
| Mallas de cada trozo de 117 m | Se construyen al acercarse | 32 de cerca, 16 con detalle, 256 lejanas |

Hay 724 sectores con contenido, de 1.452. De cerca, cada casa tiene puertas y ventanas; a media distancia, su volumen y color; a lo lejos, grupos de
casas como una sola pieza.

## Letreros

7.353 letreros de establecimientos, 11.192 placas de calle y 102 de estación, con letra suavizada. Se escriben en memoria al acercarse, uno por imagen, en 40
huecos de 128 × 16 puntos: guardarlos hechos ocuparía 38 MB. Se quedan fuera los nombres de personas particulares y los datos dudosos.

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

Se dibuja con líneas, no con una imagen: no se pixela a ningún aumento. Calles con sus curvas y su nombre, parques, agua, manzanas de casas de cerca, la Línea 1
con su patio y las estaciones. Sale de los mismos datos que el mundo: la línea se separa de la calle 0,29 m de mediana.

## Rehacerlo

```
sunplay/apps/gta-sjl-stories/herramientas/geo/generar.sh
```

Baja unos 210 MB la primera vez y tarda unos tres minutos. Pasos: `descargar.py` → `base.py` → `ciudad.py` → `mundo.py`.
`linea1.py` es el ferrocarril y `lugares.py`, los establecimientos. Después:

```
python3 sunplay/apps/gta-sjl-stories/herramientas/geo/verificar.py build/sjl/datos/mundo.bin   # comprueba el mapa ya hecho
python3 sunplay/apps/gta-sjl-stories/herramientas/geo/cobertura.py build/sjl/ciudad.pkl docs   # rehace el registro
```
