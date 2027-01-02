#pragma once
// Formato de mundo.bin para GTA LIMA CITY. Sustituye al de GTA VI TSE: mismos nombres para la jugabilidad, otra forma de guardarlo.
//
//   ciudad     escala 1:1 en UTM 18 Sur. x: este, z: sur, desde la esquina noroeste de la reja. Sectores de 468 m, y cada uno en 4 x 4 trozos de 117 m
//   raiz       lo unico que esta siempre en memoria: donde esta cada hoja, la red principal, los locales de la historia, los limites y el plano general
//   hojas      el indice de 4 x 4 sectores (1,9 km): donde esta cada pagina, todas sus calles para el GPS y el mapa, barrios, rotulos, parques. Se cargan las de
//              alrededor del jugador, las del destino y las que ensena el mapa. Por eso la memoria no crece con la ciudad: da igual un distrito que cincuenta
//   paginas    lo demas viaja con su sector: suelo, alturas, calles, casas, mobiliario, aparcamiento, viaducto y puentes. Se leen y se sueltan al andar
//   lejos      de cada sector, 2 KB: relieve cada 39 m, que hay y las masas de casas. Es lo que se ve a mas de 200 m
//
// Fuera de las paginas cargadas no hay calles de verdad. Los numeros de cruce, tramo, objeto y casa llevan dentro el hueco de su pagina y no cambian mientras esta
// cargada (world_data.h). Lo escribe herramientas/geo/mundo.py.
#include <cstdint>
namespace gp4 {
constexpr uint32_t kWorldMagic = 0x314D494C;  // "LIM1"
constexpr uint32_t kWorldVersion = 5;
constexpr int32_t kOrigenE = 267288, kOrigenN = 8688600;                           // esquina noroeste de la reja, UTM 18 Sur (EPSG:32718)
// Con San Martin de Porres la reja nace 24 sectores mas al oeste que en la 1.0 a la 2.0. Una posicion de entonces -partidas guardadas, sitios escritos a mano- es ahora
// la misma mas `kCorrido` metros. Es un numero entero de cuadros de poblacion (kTorus): cada sector conserva sus vecinos y sus plazas
constexpr int32_t kOrigenPrimero = 278520;
constexpr float kCorrido = (float)(kOrigenPrimero - kOrigenE);
#ifndef GP4_REJA                                                                  // al compilar una prueba de otra reja: -DGP4_REJA=148,224
#define GP4_REJA 116, 104
#endif
constexpr int kReja[2] = {GP4_REJA}, kBigX = kReja[0], kBigZ = kReja[1], kBig = kBigX * kBigZ;                        // sectores que se leen de la unidad
constexpr float kBigSize = 468.f;
constexpr int kSectorsX = kBigX * 4, kSectorsZ = kBigZ * 4, kSectors = kSectorsX * kSectorsZ;   // trozos: su numero no cabe en 16 bits
constexpr float kSectorSize = 117.f, kWorldW = kBigX * kBigSize, kWorldD = kBigZ * kBigSize;
// La raiz guarda posiciones en 16 bits: metros enteros mientras la reja no pase de 65 km de lado, y de dos en dos metros con los 50 distritos (69 x 105 km)
constexpr float kUnidad = kWorldW < 65535 && kWorldD < 65535 ? 1.f : 2.f;
static_assert(kWorldW < 65535 * kUnidad && kWorldD < 65535 * kUnidad);
struct Metro { uint16_t v; constexpr operator float() const { return (float)v * kUnidad; } };
constexpr int kHoja = 4, kHojasX = (kBigX + kHoja - 1) / kHoja, kHojasZ = (kBigZ + kHoja - 1) / kHoja, kHojas = kHojasX * kHojasZ;
constexpr float kHojaSize = kHoja * kBigSize;
// El plano general va por filas: u16 ancho, alto; u16 principio de cada fila, y uno mas; y tandas de un byte: color << 5 | puntos - 1
constexpr float kMapScale = 48.f, kPlanoScale = 96.f;                             // fondo del mapa (relieve y mancha urbana): el de las hojas y el general, en metros por punto

// ---- Raiz ----
enum WSection { WS_HOJA, WS_POI, WS_PLACE, WS_STR, WS_MAP, WS_RAIL, WS_STATION, WS_VIA, WS_DISTRITO, WS_POLI, WS_PUNTO, WS_MNODE, WS_MEDGE, WS_MPT, WS_MFIRST, WS_MADJ, WS_BARRIO, WS_PIEZA, WS_MAYOR, WS_COUNT };
struct WSec { uint32_t ofs, n; };
struct WHeader {
  uint32_t magic, version, indexSize, indexCrc, fileSize, maxSector, nsec, maxFar;
  uint32_t maxHoja; int32_t origenE, origenN; uint32_t bigX, bigZ, maxNode, nstreet, maxObra;
  WSec sec[WS_COUNT];
};
static_assert(sizeof(WHeader) == 64 + 8 * WS_COUNT, "WHeader");
struct WChunk { uint32_t ofs, size, crc; };                                       // tambien cada entrada de WS_HOJA
struct WPage {
  WChunk near;                     // size 0: fuera de la ciudad construida, no hay
  uint32_t farOfs, farSize;        // farSize: bytes | masas << 16
  uint16_t farCrc; int16_t baseY;  // cota de referencia del sector, en metros
};
static_assert(sizeof(WPage) == 24, "WPage");
struct WDistrito { uint32_t name; Metro x, z; uint16_t hectareas; uint8_t etapa, hecho; };   // x, z: metros, donde va su nombre. Los 50; `hecho`: construido
static_assert(sizeof(WDistrito) == 12, "WDistrito");
struct WBarrio { uint32_t name; Metro x, z; uint16_t peso; uint8_t distrito, pad; };   // centro en metros; peso: trozos de 117 m que ocupa. El 0 no es ninguno
static_assert(sizeof(WBarrio) == 12, "WBarrio");
// Red principal: avenidas, colectoras y lo justo para llegar a todas partes, con los cruces intermedios quitados
struct WMNode { Metro x, z; uint16_t hoja, local; };   // y que cruce es en su hoja
struct WMEdge {                  // len: metros; pts, npt: primero en WS_MPT y cuantos; n: tramos que resume; vel: velocidad media, en octavos de m/s. flags: los de WGEdge
  uint16_t a, b, len, name, pts;
  uint8_t flags, npt, n, vel;
  uint32_t coste() const { return (uint32_t)len * 80u / (vel ? vel : 1u) + 12u * n; }   // decimas de segundo en coche
};
struct WMPt { Metro x, z; };                            // contornos: WS_PUNTO
struct WMPaso { int8_t x, z; };                          // WS_MPT: las curvas de la red principal, de dos en dos metros, cada punto desde el anterior y el primero desde el cruce `a`
constexpr float kPasoRed = 2;
static_assert(sizeof(WMNode) == 8 && sizeof(WMEdge) == 14 && sizeof(WMPt) == 4 && sizeof(WMPaso) == 2);

// ---- Hoja: coordenadas en 1/16 m desde su centro ----
enum HPart { HP_SECTOR, HP_ZONE, HP_HOOD, HP_DIST, HP_MAP, HP_NODE, HP_GHOST, HP_FIRST, HP_ADJ, HP_EDGE, HP_CURVA, HP_MAIN, HP_LUGAR, HP_POLI, HP_PUNTO, HP_STREET, HP_BARRIO, HP_STR, HP_COUNT };
constexpr int kHojaMapa = 39, kHojaSubs = kHoja * 4;                               // puntos del fondo y trozos de 117 m por lado
struct WGNode { int16_t x, z; };
struct WGEdge { uint16_t a, b, len, name; uint8_t flags, speed; };   // a, b: de la hoja; len, speed: octavos; name: en HP_STREET. flags: 1 sentido unico de a hacia b, 2 avenida, 4 colectora, <<3 media calzada en medios metros
static_assert(sizeof(WGEdge) == 10, "WGEdge");
// Los cruces detras de HP_GHOST son los del otro lado de la raya: que hoja (0..8, 4 es esta) << 12 | que numero tienen alli
struct WGMain { uint16_t local, main; };
struct WCalle { uint16_t id, texto; };            // id: el de PEdge::name; texto: en HP_STR
// HP_HOOD y HP_DIST: por trozo de 117 m, el barrio (numero en HP_BARRIO, que da el de la raiz) y el distrito (numero en WS_DISTRITO + 1; 0, ninguno)
static_assert(sizeof(WGNode) == 4 && sizeof(WGMain) == 4 && sizeof(WCalle) == 4);
struct WPoi {
  uint32_t name, type;             // en WS_STR
  int32_t building, interior;      // building: sector * 4096 + numero dentro de su pagina
  float x, y, z, yaw;              // delante de la puerta, mirando al edificio
};
struct WPlace { uint32_t name; float x, y, z; };
struct WRail { float x, z, y, s; };                                                // eje del viaducto de la Linea 1, cada 24 m
// Cada estacion con sus medidas de verdad. largo: el de la cubierta, centrada en s; anden: centro del anden respecto a s, y su largo; der, izq: de donde a donde
// llega la cubierta a cada lado del eje, en metros (izquierda, positiva, yendo al sur)
// corre: desde que x se cuentan las piezas de su obra. estilo: 0, las de Bayovar a Arriola; las demas, cada una el suyo (vi::kPinta). tipo: 1, andenes a ras de suelo
struct WStation { uint32_t name; float x, y, z, s, largo, anden, landen, der0, der1, izq0, izq1, corre; uint8_t estilo, tipo; uint16_t pad; };
static_assert(sizeof(WStation) == 56, "WStation");
constexpr int kEstaciones = 32;
// Donde esta la obra de cada estacion (WPieza), que no va en la raiz: se carga al acercarse. Siempre se sabe hasta donde llega y donde estan sus entradas de la calle
struct WObra { uint32_t ofs, size, crc; float r, boca[4][2]; uint16_t nboca, pad; };   // boca: x, z en los ejes de la estacion
static_assert(sizeof(WObra) == 52, "WObra");
// La obra de cada estacion, pieza a pieza (herramientas/geo/estaciones.py): x hacia el norte por la via y z hacia la izquierda yendo al sur, desde el centro de su cubierta; y
// desde el carril; todo en 1/256 m. En una escalera, y0 es la altura en x0 e y1 en x1 (o en z0 y z1, con el bit 0 de dato). Las de una estacion van seguidas y por tipo
struct WPieza { int16_t x0, x1, z0, z1, y0, y1; uint8_t estacion, tipo, dato, pad; };
// Puente en voladizo: metro del eje de sus cuatro apoyos; canto de la viga sobre los dos del centro, en medio del vano y en las puntas
struct WMayor { uint32_t name; float s[4], pilar, centro, punta; };
static_assert(sizeof(WPieza) == 16 && sizeof(WMayor) == 32);
struct WLugar { int16_t x, z; uint16_t texto; uint8_t clase, pad; };
struct WCurva { uint16_t tramo; int8_t ax, az, bx, bz; };   // los dos codos de un tramo, contados desde el primer y el segundo tercio de la recta, en 0,75 m
struct WPoli { uint32_t primero; uint16_t n, clase; };      // contorno. En una hoja: 1 parque, 2 loza, 3 plaza, 4 colegio, 5 rio, 6 patio de maniobras, 7 chacra. En la raiz: numero del distrito + 1, o 255, el rio
struct WPunto { int16_t x, z; };                            // en la raiz, WMPt
static_assert(sizeof(WLugar) == 8 && sizeof(WCurva) == 6 && sizeof(WPoli) == 8 && sizeof(WPunto) == 4);
// Clase de un letrero: su color, y su icono en el mapa. El mismo orden que en herramientas/geo/lugares.py
enum Clase : uint8_t { CL_TIENDA, CL_COMIDA, CL_MERCADO, CL_FARMACIA, CL_BANCO, CL_SALUD, CL_COLEGIO, CL_TEMPLO, CL_HOTEL, CL_GRIFO, CL_TALLER, CL_BELLEZA, CL_OCIO, CL_INSTITUCION, CL_SERVICIO, CL_SUPER, CL_CALLE, CL_ESTACION, CL_COUNT };

// ---- Pagina de un sector: posiciones desde su esquina y alturas desde su cota ----
enum WPart { WP_CELL, WP_HEIGHT, WP_GV, WP_GPART, WP_GPARTOF, WP_IDX, WP_NODE, WP_ARM, WP_EDGE, WP_PT, WP_PROP, WP_PROPOF, WP_SPOT, WP_SPOTOF, WP_CASA, WP_CASAOF, WP_BIN, WP_BINOF, WP_DECK, WP_LETRERO, WP_TEXTO, WP_COUNT };
#pragma pack(push, 1)
struct PNode { int16_t x, z, y; uint8_t r8, type, narms, pad; uint16_t firstArm; };  // x, z, y: 1/32 m
struct PEdge {
  uint8_t a, cls;
  uint16_t b;                      // sector vecino (0..8, 4 el mismo) << 12 | cruce
  uint8_t oneway, lanes, zone, hw16, sw16, kerb, trimA8, trimB8;
  uint16_t name, firstPt;
  uint8_t npt, speed8, dirt, pad;
};
struct PPt { int16_t x, z, y; };
struct PProp { int16_t x, z, y; uint8_t kind, yaw, scale, variant; };              // 1/64 m
struct PSpot { int16_t x, z, y; uint16_t yaw; };
struct PCasa {
  int16_t x, z, y;                 // 1/64 m: centro de la planta y cota de la planta baja
  uint16_t yaw;                    // 65536 = vuelta: la fachada mira hacia (sen, cos)
  uint8_t w, d, floors, style;     // w, d: cuartos de metro; con el bit 7 de floors, metros
  uint8_t look, sign;              // look: acabado | planta baja << 3; sign: local, numero + 1
  uint16_t seed;
};
struct PLetrero {                  // 1/64 m: centro del borde de abajo. w16: 1/16 m; h64: 1/64 m
  int16_t x, z, y;
  uint16_t yaw;
  uint8_t w16, h64, clase, flags;  // flags: 1 se lee por las dos caras, 2 va en un poste
  uint16_t texto, pad;             // en WP_TEXTO
};
#pragma pack(pop)
static_assert(sizeof(PLetrero) == 16, "PLetrero");
static_assert(sizeof(PNode) == 12 && sizeof(PEdge) == 20 && sizeof(PPt) == 6 && sizeof(PProp) == 10 && sizeof(PSpot) == 8 && sizeof(PCasa) == 16);
// Pagina lejana: 13 x 13 alturas (1/8 m), 12 x 12 clases de suelo y las masas
struct PMasa { uint16_t x, z; int16_t y; uint16_t yaw; uint8_t w2, d2, h4, look; };   // x, z: 1/64 m; y: 1/8 m; w2, d2: medios metros; h4: cuartos
static_assert(sizeof(PMasa) == 12, "PMasa");
// Detras de las masas, las avenidas y colectoras en tramos rectos: x, z en 1/64 m desde la esquina; y en 1/8 m; hw8: media calzada en octavos; firme: 0 avenida, 1 calle, 2 trocha
#pragma pack(push, 1)
struct PVia { int16_t x0, z0, x1, z1, y0, y1; uint8_t hw8, firme; };
#pragma pack(pop)
static_assert(sizeof(PVia) == 14, "PVia");
constexpr int kFarH = 13, kFarG = 12, kFarHead = kFarH * kFarH * 2 + kFarG * kFarG;

// ---- Como lo ve la jugabilidad ----
enum WNodeType : uint8_t { WN_PLAIN, WN_SIGNAL, WN_STOP, WN_RING };
struct WNode {
  float x, y, z, r;
  uint8_t type, narms;             // narms: brazos cuya calle esta cargada
  uint16_t firstArm;               // en `arm`: tramo*2 + extremo (0 = el tramo nace aqui)
};
enum WClass : uint8_t { WC_AVENUE, WC_STREET, WC_RURAL, WC_RING, WC_HIGHWAY, WC_RAMP };
struct WEdge {
  uint16_t a, b;
  uint8_t cls, oneway, lanes, zone;  // carriles por sentido
  float hw, sw, trimA, trimB, len, speed, spA, spB;
  uint8_t special, kerb;             // kerb: con vereda levantada
  uint16_t npt;                      // 0: hueco sin tramo
  uint32_t name, firstPt;
};
struct WPt { float x, y, z, s; };
struct WProp { float x, y, z; uint8_t kind, yaw, scale, variant; };   // yaw: 256 = vuelta; scale: 64 = 1
struct WSpot { float x, y, z, yaw; };
constexpr float kPropUnit = 1;

// Parque de vehiculos y padron: gente y coches de "los alrededores". Cada uno tiene su sitio en un cuadro de 8 x 8 sectores que se repite por todo el
// distrito: al alejarse 1,9 km, su lugar lo toma otra persona, con otra semilla (game/npc/folk). Vienen en poblacion.bin
constexpr int kTorus = 8;
constexpr float kTorusSize = kTorus * kBigSize;
struct WCar {
  uint16_t model;      // en coches.bin
  uint8_t paint, zone;
  uint16_t at;         // casilla del cuadro (6 bits) << 10 | sitio dentro de ella
  uint8_t moving, dir; // 0 tiene plaza en la calle, 1 trabaja en la calle, 2 duerme en un garaje
  uint16_t s;
  uint16_t driver;     // vecino: siempre el mismo, y de nadie mas
  uint32_t plate;
};
static_assert(sizeof(WCar) == 16, "WCar");
struct WFolk {
  uint32_t seed;       // aspecto, voz y caracter
  uint16_t home, work; // puntos del cuadro: x en 8 bits, z en 8 (14,6 m). work 0xFFFF: no trabaja en un sitio fijo
  uint16_t fun;        // punto del cuadro donde pasa el tiempo libre
  uint8_t zone, job;
  uint16_t first, last;
};
static_assert(sizeof(WFolk) == 16, "WFolk");
enum class HouseRole : uint8_t { Alone, Parent, Child, Partner, Sibling, Grandparent, Flatmate };
enum class GroupKind : uint8_t { Family, Kin, Friends, Work, Study, Neighbours, Regulars, Count };
struct WSocial {
  uint16_t car, house;
  uint16_t bond;
  uint8_t age, role;
  uint8_t flat, last2;
  uint8_t nbond, habits;
};
static_assert(sizeof(WSocial) == 12, "WSocial");
struct WGroup {
  uint8_t kind, n;
  uint16_t first;
  uint16_t spot;       // punto del cuadro donde se ven
  uint8_t type, days;  // type: 0 al aire libre, 1 en un local, 2 en casa o en el trabajo
  uint8_t hour, len;
  uint16_t elders;
};
static_assert(sizeof(WGroup) == 12, "WGroup");
struct WInteriorData {
  float w, d, h;
  uint32_t nbox, nspot, oBox, oSpot;  // InteriorBox (4 float) e InteriorSpot
};
enum GroundMat : uint8_t {
  GM_ROAD4, GM_ROAD2, GM_RURAL, GM_RINGROAD, GM_CROSSWALK, GM_ASPHALT, GM_SIDEWALK, GM_GRASS, GM_DIRT, GM_ROCK, GM_SAND, GM_PAVING, GM_CONCRETE,
  GM_PARKING, GM_WATER, GM_CURB, GM_WALLROCK, GM_WALLCONC, GM_DECKSIDE, GM_TUNNELWALL, GM_TUNNELLIGHT, GM_FIELD, GM_WOOD, GM_COURT, GM_PATH,
  GM_RAIL, GM_FOREST, GM_COUNT
};
// Las mismas diez zonas que usa la simulacion de GTA VI TSE, con otro significado:
//   DOWNTOWN centro comercial y mercados   FINANCIAL ejes mas llenos (Proceres, Wiesse, Canto Grande)   RESIDENTIAL urbanizaciones
//   SUBURB laderas y asentamientos         INDUSTRIAL Zarate y talleres      MOUNTAIN cerro     WATER ribera del Rimac     PARK parques
enum WZone : uint8_t { WZ_DOWNTOWN, WZ_FINANCIAL, WZ_RESIDENTIAL, WZ_SUBURB, WZ_BEACH, WZ_INDUSTRIAL, WZ_FOREST, WZ_MOUNTAIN, WZ_WATER, WZ_PARK, WZ_COUNT };
}  // namespace gp4
