# GTA Lima City: plan maestro

Lima Metropolitana y el Callao, 50 distritos, en un solo mapa a escala 1:1. Se construye por etapas. **Lo terminado no se vuelve a hacer:** cada etapa se cose a
la anterior y solo se rehacen los sectores por los que pasa la frontera común.

## Estado

| Etapa | Distritos | km² | Estado |
|---|---|---|---|
| 0 | San Juan de Lurigancho | 140 | **Construido** (1.0.0 y 1.1.0) |
| 1 | El Agustino, Santa Anita, Ate, Lurigancho-Chosica y Chaclacayo | 397 | **Construido** (2.0.0) |
| 2 Lima centro | Cercado de Lima, Rímac, La Victoria, San Luis, Breña, Jesús María, Lince, Pueblo Libre, Magdalena del Mar, San Miguel | 76 | Pendiente |
| 3 Lima moderna | San Borja, San Isidro, Miraflores, Surquillo, Barranco, Santiago de Surco, La Molina, Chorrillos | 157 | Pendiente |
| 4 Lima norte | Independencia, Los Olivos, San Martín de Porres, Comas, Carabayllo, Puente Piedra, Santa Rosa, Ancón | 869 | Pendiente |
| 5 Lima sur | San Juan de Miraflores, Villa María del Triunfo, Villa El Salvador, Pachacámac, Cieneguilla, Lurín, Punta Hermosa, Punta Negra, San Bartolo, Santa María del Mar, Pucusana | 1.063 | Pendiente |
| 6 Callao | Callao, Bellavista, Carmen de la Legua-Reynoso, La Perla, La Punta, Mi Perú, Ventanilla | 253 | Pendiente |

**Hechos: 6 de 50 distritos, 537 km².** Uno a uno, con su ubigeo: [`data/lima_distritos.csv`](data/lima_distritos.csv). Los km² son los del polígono de OpenStreetMap;
el del Callao incluye sus islas, y el del Cercado (22 km²) es la cifra oficial, porque el dato abierto lo mezcla con la región.

El orden sale de lo que toca a lo ya construido: la etapa 2 linda con San Juan de Lurigancho y El Agustino; la 3, con Ate y Santa Anita.

### Por qué está Chaclacayo

No estaba en tu lista de la etapa 1. Sin él, los 213 km de calles de Chosica quedaban aislados: la Carretera Central y la Ramiro Prialé lo cruzan de lado a lado y no
hay otro camino. Como la regla era no dejar distritos desconectados, entró como distrito de enlace, con el mismo nivel de detalle que los demás.

## Cómo se añade una etapa

1. En `herramientas/geo/territorios.py` se escribe el territorio nuevo: sus distritos, el recuadro que hay que descargar y la reja.
2. `generar.sh` descarga, limpia, **cose las calles cortadas en la frontera** y viste el territorio.
3. `mundo.py` copia las páginas de los territorios viejos byte a byte, hace las nuevas y rehace las de la frontera.
4. `verificar.py` comprueba que lo viejo está intacto, que todas las calles forman una red y que se llega de cualquier distrito a cualquier otro.
5. `cobertura.py` escribe el registro del distrito.

Ya ha funcionado una vez: de los 724 sectores de San Juan de Lurigancho, 671 son idénticos byte a byte y los otros 53 conservan sus 6.268 casas y sus calles.

## Qué está preparado para los 50, y qué no

| Parte | ¿Crece con la ciudad? | Para los 50 distritos |
|---|---|---|
| Páginas: suelo, casas, calles | No. Siempre se cargan las diez de alrededor | Lista |
| Índice, mapa y GPS de cerca | No. Hojas de 1,9 km, 480 KB como mucho | Lista |
| Raíz: avenidas, límites, nombres | **Sí.** 300 KB hoy | Con los 50 serán del orden de 1 MB. Habrá que partir la red de avenidas en dos niveles antes de la etapa 4 |
| Reja | Hoy, 92 × 56 sectores | La final, 148 × 224. El programa ya compila con ella; a partir de 65 km de lado, la raíz guarda posiciones cada 2 m |
| Archivo del mapa | Sí. 173 MB, 81 comprimidos | Del orden de 500 MB. Cabe en FAT32 y en la memoria USB |
| Paquete en GitHub | Sí | Un solo `.spg` en GitHub Releases, que admite hasta 2 GB (`sunplay/tools/publicar.py`) |

**Crecer hacia el norte y el oeste corre el origen.** Las coordenadas se cuentan desde la esquina noroeste, y las etapas 2, 4 y 6 pasan de ella. Hay que correrla un número entero de
cuadros de 8 sectores: el contenido de las páginas no cambia, pero las partidas guardan posiciones. Al abrir una partida anterior habrá que sumarles ese mismo desplazamiento. Está
previsto y **no está hecho**, porque en la etapa 1 no hacía falta.

## Qué se comprobará en cada distrito

Un distrito se da por construido cuando pasa todo esto, y no antes:

- Sus calles están unidas a las del resto: 97 % de sus cruces como mínimo, y lo suelto, explicado.
- Ninguna casa en medio de una calle, ninguna flotando, ninguna duplicada.
- Cada letrero, pegado a su edificio. Ningún nombre inventado.
- Cada puente apoya en algo y deja pasar por debajo.
- Lo que se carga cabe en memoria, medido en su zona más densa.
- Su registro está en `docs/data`.
