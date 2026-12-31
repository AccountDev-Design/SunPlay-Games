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
| Trazado de las calles | **Verificado** con la fuente | 1.833 km. El 39 % de los tramos tiene nombre; los demás salen sin nombre, no con uno inventado |
| Línea 1: trazado y ocho estaciones | **Verificado** con la fuente | De Bayóvar a Caja de Agua, 10,3 km de viaducto |
| Dónde está cada casa y su tamaño | **Aproximado** | 277.651 edificios. Vistos desde satélite: algunos juntan varias casas, y 38.045 salen de partir esos |
| Relieve | **Aproximado** | Un punto cada 30 m, suavizado y allanado bajo las calles. De 180 a 2.189 m |
| Ancho de las calles | **Estimado** | Medido entre fachadas, con límites por tipo de vía |
| Pisos, color, puertas, rejas, materiales | **Estimado** | Solo 577 edificios traen altura. El resto, según zona, pendiente y tamaño |
| Aspecto de estaciones, colegios y mercados | **Estimado** | Están donde deben. La forma es genérica |
| Dibujo exacto de los cruces grandes | **Aproximado** | 2.011 nudos juntados en 1 por cruce, para que el tráfico no se atasque |
| Interiores | **Ficticio** | Ninguno copia un local real |
| Bodega Doña Julia, taller Quispe y los otros 46 locales | **Ficticio** | Nombres inventados, sobre edificios de la zona. No se usan marcas |
| Fachada por fachada | **Pendiente** | Haría falta trabajo de campo o fotos con permiso |

**Reconocerás** la forma del valle, las avenidas, el viaducto, los barrios y los cerros llenos de casas. **No reconocerás** la fachada de tu casa: es
una aproximación con el tamaño y el sitio correctos.

## Progreso por zonas

Todas están hechas con el mismo proceso automático. Ninguna está retocada casa por casa.

| Zona | Calles, relieve y casas | Edificios revisados a mano |
|---|---|---|
| Bayóvar, Huáscar, Arriba Perú, Canto Grande | Hecho | Solo los sitios de la historia |
| San Carlos, Los Jardines, Caja de Agua, Zárate | Hecho | Solo las estaciones |
| Mangomarca, Campoy | Hecho | No |
| José Carlos Mariátegui, 10 de Octubre, Cruz de Motupe | Hecho | No |
| Jicamarca y quebradas del norte | Hecho | No. Es donde los datos son más viejos |

## Cómo cabe en la consola

Los 56 MB del mapa no se cargan nunca a la vez.

| Pieza | Tamaño | Cuándo está en memoria |
|---|---|---|
| Índice de todo el distrito: red del GPS, relieve de lejos, nombres | 768 KB | Siempre |
| Página de sector, 468 × 468 m | 192 KB la mayor, 61 KB la mediana | Las diez más cercanas |
| Página lejana: masas de edificios | 9 KB la mayor | Alrededor |
| Mallas de cada trozo de 117 m | Se construyen al acercarse | 32 de cerca, 16 con detalle, 256 lejanas |

Hay 724 sectores con contenido, de 1.452. De cerca, cada casa tiene puertas y ventanas; a media distancia, su volumen y color; a lo lejos, grupos de
casas como una sola pieza.

## Línea 1

Viaducto, columnas, ocho estaciones con andenes, techo, escaleras y pasarela, y trenes de cinco coches. Se viaja por dos soles desde el pie de la
escalera de cualquier estación, sentado junto a la ventana, con pasajeros dentro. **No se puede** subir al andén caminando ni recorrer el tren a pie: se entra
desde la calle y se aparece dentro.

## Rehacerlo

```
sunplay/apps/gta-sjl-stories/herramientas/geo/generar.sh
```

Baja unos 210 MB la primera vez y tarda unos dos minutos y medio. Pasos: `descargar.py` → `base.py` → `ciudad.py` → `mundo.py`.
