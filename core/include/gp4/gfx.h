#pragma once
// Motor de dibujo por software de GTA Retro P4.
//
// Un frame pasa por tres etapas, y las dos primeras se reparten entre nucleos:
//
//   1. geometry(): descarta grupos invisibles, transforma vertices, ilumina y
//      deja triangulos de pantalla de 40 bytes en una lista por nucleo.
//   2. raster():   la imagen se divide en franjas horizontales. Un nucleo empieza
//      por arriba y el otro por abajo hasta encontrarse: el reparto se equilibra
//      solo. Cada franja dibuja opacos (de cerca a lejos), luego translucidos, y
//      termina con cielo + niebla.
//   3. El resultado queda en color[] listo para la pantalla.
//
// Garantia de limpieza: la resolucion de cielo/niebla escribe TODOS los pixeles
// sin geometria y deja la profundidad a cero para el frame siguiente. No existe
// ningun pixel que pueda conservar restos de un frame anterior.
//
// El recorrido de tramos (bordes analiticos, perspectiva por segmentos y eleccion
// de mip por cociente de areas) sigue las ideas de a3d (Apache-2.0); ver NOTICE.
#include <atomic>
#include "gp4/mesh.h"
namespace gp4 {

struct Environment {             // luz y atmosfera de un momento del dia
  V3 sunDir{.45f, .8f, .42f};    // hacia el sol
  V3 sun{1.02f, .97f, .86f};     // color de la luz directa
  V3 ambient{.44f, .50f, .60f};  // color de la sombra
  V3 fog{.72f, .80f, .88f};      // color del horizonte
  V3 zenith{.24f, .47f, .80f};   // color del cielo en lo alto
  V3 cloud{1.f, 1.f, 1.f};
  float fogStart = 60, fogEnd = 420, fogMax = 1.f, cloudCover = .45f;
  float night = 0;                           // 0 dia .. 1 noche: farolas, neones y ventanas
  float glow[kGlowGroups] = {1, 1, 1, 1};    // cuantas ventanas siguen encendidas, por grupo
  float wet = 0;                             // 0 seco .. 1 mojado
  V3 discDir{0, -1, 0}, disc{1, .95f, .8f};  // sol o luna visible en el cielo
  float discR = 0, stars = 0;                // radio en radianes (0 = no se dibuja)
};

struct Sprite {  // imagen siempre de cara a la camara: arboles lejanos, humo, halos
  V3 base;       // centro de la base
  float hw, h;   // media anchura y altura, en metros
  uint8_t light, cell, cells, pad;  // luz 0..255; celda de un atlas horizontal
};
#ifdef GP4_TILES
// Gente y coches lejanos de GTA VI The Single Edition: una imagen de frente con los colores de cada uno.
// Dibujo: las filas, una detras de otra; de cada una, desde que columna hasta cual hay algo pintado y sus puntos (indice * 2, o kHole).
struct Cell {
  uint8_t w, h;
  const uint8_t* rows() const { return (const uint8_t*)this + 2; }
  static const uint8_t* next(const uint8_t* q) { return q + 2 + (q[1] > q[0] ? q[1] - q[0] : 0); }
};
struct Figure {
  V3 base;             // centro de los pies
  float hw, h;         // media anchura y altura de la imagen entera, en metros
  const Cell* cell;
  const uint16_t* lut; // sus colores, ya con la luz
  bool flip;
};
struct Stamp {         // figura lista para rellenar
  int16_t x0, x1, y0, y1;
  uint16_t z;
  bool flip;
  const Cell* cell;
  const uint16_t* lut;
  uint32_t v0, dv;
  int32_t du;
  float inv;           // puntos de pantalla por columna
};
#endif
struct Occluder {  // caja maciza (edificio) que tapa lo que hay detras
  V3 c;            // centro de la base
  float hx, hz, h, ux, uz;
};

struct Camera {
  V3 eye, at;
  float fovY = 55, zNear = .4f, zFar = 420;
  M4 view() const { return lookAt(eye, at); }
};

struct Recolor {
  uint16_t from, to;
};  // cambia una paleta por otra al dibujar (pintura, ropa)

struct GfxStats {
  int objects = 0, objectsCulled = 0;
  int clusters = 0, clustersCulled = 0;
  int trisIn = 0, trisOut = 0, trisDropped = 0, verts = 0;
  int occluded = 0;
#ifdef GP4_TILES
  int figures = 0;     // gente y coches lejanos que se han pintado
#endif
};

// Triangulo listo para rellenar. Vertices ordenados de arriba a abajo.
struct STri {
  int16_t x[3], y[3];  // 1/16 de pixel
  float iw[3];         // 1/w
  int16_t uv[3][2];
  uint8_t l[3];  // luz: nivel*8
  uint8_t info;  // bits 0-2 nivel de mip, bit 3 perspectiva
};
static_assert(sizeof(STri) == 40, "STri debe ocupar 40 bytes");
#ifdef GP4_VI
// Dos triangulos seguidos que son las dos mitades de una cara plana: ocupan el sitio de los dos y se pintan de una vez, con una sola preparacion y un
// solo tramo por fila. Pared, suelo, chapa o ropa: en la calle, mas de la mitad de lo que se pinta es asi
struct SQuad {
  int16_t x[4], y[4];  // en orden alrededor: 0, el de mas arriba; de ahi hacia delante se baja por la derecha, y hacia atras por la izquierda
  float iw[4];
  uint8_t l[4];
  uint8_t bajo, pad[2];  // cual es el de mas abajo
  uint8_t info;          // en el mismo sitio que en STri, con el bit 4 puesto
  int16_t uv[4][2];
  int16_t x0, x1;        // lo que ocupa
  float cerca;           // el mayor 1/w
};
static_assert(sizeof(SQuad) <= 2 * sizeof(STri) && __builtin_offsetof(SQuad, info) == __builtin_offsetof(STri, info), "un cuadrilatero ocupa dos triangulos");
constexpr uint8_t kCuatro = 16;
#endif

struct GfxBuffers {           // los aporta quien llama (SRAM interna en la placa)
  uint16_t* color = nullptr;  // imagen final, W*H (puede cambiar en cada frame)
  uint16_t* work = nullptr;   // workSize(H) elementos: color y profundidad de trabajo
  uint16_t* lut = nullptr;    // npal * 64 * 32
#ifdef GP4_TILES
  uint32_t lutBlocks = 0;     // cuantas tablas de 64 * 32 caben ahi
#endif
  STri* tris = nullptr;
  int maxTris = 0;
  uint8_t* scratch = nullptr;  // kScratch bytes por nucleo
  void* tables = nullptr;      // Gfx::tablesSize() bytes, alineado a 4 (puede ir en PSRAM)
};

#ifdef GP4_TILES
extern int gfxMipBias;          // calidad de texturas: medios niveles de mas (0 = nitidas). Solo lo usa GTA VI The Single Edition
#endif
class Gfx {
 public:
#ifndef GP4_SKY_ROWS
#define GP4_SKY_ROWS 64    // filas del panorama de nubes, de 1024 puntos de ancho
#endif
#ifndef GP4_PITCH
#define GP4_PITCH 320  // ancho maximo de la imagen interna
#endif
  static constexpr int kPitch = GP4_PITCH;
#ifdef GP4_TILES
  // Relleno por ventanas: cada nucleo trabaja en GP4_TILES filas de memoria interna y no en la imagen entera. Con el mismo
  // bloque de 225 KB que ocupan 320x180 caben imagenes de hasta 480x320. Solo lo usa GTA VI The Single Edition.
  static constexpr int workSize(int) { return 2 * kPitch * GP4_TILES * 2; }
  // Entre dos imagenes, sin pedir memoria. La imagen sale a w x h, la resolucion de todo el juego: encima va la interfaz. `pairs`: por dentro de las
  // piezas, una textura por cada 2x2 puntos
  bool resize(int w, int h, bool pairs = false);
  static constexpr int kOutW = 800, kOutH = 480;
  // Ampliacion a la pantalla por programa, con la imagen entera ya terminada. `pantalla`: bloque de 800x480 que la lleva en sus ultimos W*H puntos.
  //   for (bool q = g.ola(pantalla); q; q = g.ola()) amplia(0) y amplia(1), cada uno en su nucleo
  bool ola(uint16_t* pantalla = nullptr);
  void amplia(int core);
  struct Scale { int16_t w, h; uint8_t from, to; };   // cada `from` puntos se convierten en `to`
  static constexpr int kScales = 7;
  static constexpr Scale kScale[kScales] = {{320, 192, 2, 5}, {360, 216, 9, 20}, {400, 240, 1, 2}, {480, 288, 3, 5}, {600, 360, 3, 4}, {640, 384, 4, 5}, {800, 480, 1, 1}};
  void veil(uint16_t color, int a) { if (a > veilNext_) veilNext_ = a, veilColor_ = color; }   // color sobre toda la imagen siguiente; a: 0..32
  static constexpr int kBlocksX = (kPitch + 15) / 16, kBlocksY = (GP4_TILES + 7) / 8;
  void figures(const Figure* f, int n, float dist);   // `f` debe vivir hasta terminar geometry()
  const uint16_t* palette(int pal) const { return buf_.lut + lutAt_[pal]; }   // [nivel * kColors + color]; con un solo color, el 0
  static constexpr int kMaxPal = 512;
  // Arranque anticipado: puestos los edificios (que deciden lo que queda tapado), el otro nucleo ya puede ir transformando objetos mientras
  // este sigue anadiendo los demas. Quien tenga dos nucleos pone aqui como avisarlo; si no hay nadie, todo se hace despues de endScene()
  void (*onOpen)() = nullptr;
  void open() { if (onOpen) onOpen(); }
#ifdef GP4_VI
  // Una imagen puede seguir pintandose en el otro nucleo mientras se simula la siguiente (game/opt/bucle). Antes de cambiar algo que el relleno lee,
  // como las tablas de luz, el cielo o la medida, hay que dejarla acabada: quien reparte el trabajo lo hace aqui
  void (*onToca)() = nullptr;
  void toca() { if (onToca) onToca(); }
#else
  void toca() {}
#endif
#else
  static constexpr int workSize(int h) { return 2 * kPitch * h; }
#endif
#ifdef GP4_TILES
  static constexpr int kMaxW = kPitch, kMaxH = 480;
#else
  static constexpr int kMaxW = kPitch, kMaxH = 320;
#endif
  #ifndef GP4_MAX_OBJECTS
#define GP4_MAX_OBJECTS 1024
#define GP4_MAX_RUNS 4096
#endif
  static constexpr int kMaxObjects = GP4_MAX_OBJECTS, kMaxRuns = GP4_MAX_RUNS, kCores = 2;
  static constexpr int kScratch = 256 * 16;
#ifdef GP4_TILES
  static constexpr size_t tablesSize() { return kMaxObjects * (sizeof(Object) + 2) + kMaxRuns * (sizeof(Run) + 2) + 16 + kMaxPal * 4; }
#else
  static constexpr size_t tablesSize() { return kMaxObjects * (sizeof(Object) + 2) + kMaxRuns * sizeof(Run) + 8; }
#endif

  bool begin(int w, int h, const TexBank& bank, const GfxBuffers& b, int strips = 6);
  // Recalcula tablas de luz. `budget` = paletas por llamada (0 = todas): permite
  // repartir un cambio de luz entre varios frames sin tirones.
  void setEnvironment(const Environment& e, int budget = 0);
  uint32_t envSerial() const { return serial_; }  // cambia cuando hay que reiluminar
#ifdef GP4_TILES
  // Hasta cuanto se comparte la lectura de textura entre dos puntos vecinos: 0, nunca; .5, donde un punto de textura ocupa dos o mas de la imagen; 1, al limite
  void grueso(float k) { grueso_ = 65536 * k; }
#endif
  bool relighting() const { return relit_ < (int)bank_.npal; }
  void continueRelight(int budget);

  void beginFrame(const Camera& c);
  // `bones`: matrices reposo->pose si la malla tiene esqueleto. `last`: suelo y
  // terreno, que se dibujan al final porque casi siempre estan tapados.
  // `boost`: luz extra (farolas cercanas) sumada al sombreado del objeto.
  void draw(const Mesh& m, const M4& world, const M4* bones = nullptr, bool last = false, const Recolor* rc = nullptr,
            int nrc = 0, int boost = 0);
#ifdef GP4_NEON  // opciones que solo usa NEON REQUIEM; sin definirla, el motor es el de siempre
  void trim(int tex, int cells, uint8_t* mem);   // `mem`: 4 * filas * celdas bytes, y debe durar
  // Tras cada imagen: cuanto acabo el nucleo 0 despues del 1, respecto a lo que duro el dibujo (-1..1). Cada nucleo tiene
  // una franja grande, que apenas repite triangulos, y entre medias hay unas finas para el que acabe antes
#ifdef GP4_TILES
  void fogRange(float start, float end) { env_.fogStart = start, env_.fogEnd = end; }  // la bruma, sin tocar la luz
  void balance(float) {}   // las franjas del centro ya son finas
#else
  void balance(float late) { half_ -= late * .22f, half_ = half_ < .15f ? .15f : half_ > .85f ? .85f : half_, cut(); }
#endif
  // Como draw(), con la distancia para ordenar ya calculada. `bottom`: desde esa fila hacia abajo el objeto
  // esta tapado por otros que se dibujan antes, y no se rellena.
  void drawAbove(const Mesh& m, const M4& world, float dist, int bottom) {
    const int n = nobj_;
    draw(m, world);
    if (nobj_ > n) obj_[n].dist = dist, obj_[n].bottom = (int16_t)(bottom < 0 ? 0 : bottom > 16000 ? 16000 : bottom);
  }
#endif
  // Lote de imagenes con una misma textura. `s` debe vivir hasta terminar geometry().
  void sprites(const Sprite* s, int n, int tex, int pal, uint8_t flags, float dist);
  void occluder(const Occluder& o);  // antes de endScene()
#ifdef GP4_NEON
  // Edificio cuya silueta ya esta calculada: por columna de 4 pixeles, desde que fila tapa. Tapa lo que queda detras de
  // todas sus caras visibles, aunque este pegado a el; por eso sirve tambien el edificio que se tiene al lado.
  struct Shade {
    int16_t top[GP4_PITCH / 4];
    float x, z, ux, uz, hx, hz;   // caja en planta: centro, eje X y medidas a cada lado
    int8_t sx, sz;                // cara visible en cada eje: 1, -1 o 0
    void look(V3 eye) { const float a = (eye.x - x) * ux + (eye.z - z) * uz, b = (eye.z - z) * ux - (eye.x - x) * uz; sx = a > hx ? 1 : a < -hx ? -1 : 0, sz = b > hz ? 1 : b < -hz ? -1 : 0; }
    // Un objeto de centro (px, pz) que ocupa ra y rb a cada lado en los ejes de la caja
    bool behind(float px, float pz, float ra, float rb) const {
      const float a = (px - x) * ux + (pz - z) * uz, b = (pz - z) * ux - (px - x) * uz;
      if ((sx && (float)sx * a + ra > hx) || (sz && (float)sz * b + rb > hz)) return false;
      return a > hx || a < -hx || b > hz || b < -hz;   // y no esta dentro
    }
  };
  void occluder(const Shade& s) { if (nshade_ < kMaxOcc) shade_[nshade_++] = &s; }   // `s` debe vivir hasta endScene()
#endif
  void setScroll(float u, float v) { scrollU_ = (int)(u * kUvOne), scrollV_ = (int)(v * kUvOne); }
  // Tablas de luz de las paletas propias de un sector: kColors*kLevels por paleta.
  void lightPalettes(const Palette* p, int n, uint16_t* lut) const;
  const Environment& environment() const { return env_; }
  void endScene();  // ordena; despues, geometry() y raster() en cada nucleo
  void geometry(int core);
#if defined(GP4_VI) && defined(GP4_TILES)
  void ordena() { collect(); }                   // que se pinta y en que orden. A partir de aqui el relleno ya no consulta ningun modelo: se pueden cambiar
#endif
  void raster(int core);
  void renderSingle() {
    endScene();
    geometry(0);
    geometry(1);
    raster(0);
  }

  bool visible(V3 worldCenter, float r) const;
  GfxStats stats() const;
  int width() const { return W_; }
  int height() const { return H_; }
  uint16_t* pixels() const { return buf_.color; }
  void setColorTarget(uint16_t* c) { buf_.color = c; }

 private:
  struct Object {
    const Mesh* m;
    M4 world;
    const M4* bones;
    float dist;
    const Recolor* rc;
    const Sprite* spr;
    uint16_t firstRun, nspr;
    int16_t tex, pal;
    uint8_t nrc, boost, flags;
#ifdef GP4_NEON
    int16_t bottom;
#endif
#ifdef GP4_TILES
    bool fig;          // `spr` apunta a figuras
#endif
  };
  struct Run {  // triangulos de un grupo, con un unico material
    const STri* tri;
    const uint16_t* lut;
    const uint8_t* texels;
    const Tex8* tex;
    int16_t y0, y1;
    uint16_t n;
    uint8_t flags, alpha;
  };
  struct Core {
    int used = 0, cap = 0;
    STri* tris = nullptr;
    GfxStats st;
  };
  void processObject(const Object& o, Core& c, uint8_t* scratch);
  void processSprites(const Object& o, Core& c);
#ifdef GP4_TILES
  void processFigures(const Object& o, Core& c);
  void stamp(const Stamp& s, int y0, int y1, uint16_t* work);
  int work_(const uint16_t* w, int y0) const { return w + y0 * 2 * kPitch - buf_.work >= (ptrdiff_t)GP4_TILES * 2 * kPitch; }   // de que nucleo es esa ventana
  uint16_t hz_[kCores][kBlocksX * kBlocksY];   // profundidad ya garantizada en cada bloque de 16x8 de la franja en curso
  uint32_t used_[kCores][GP4_TILES / 2];       // por cada dos filas, un bit por cada 32 puntos: donde ya se ha pintado algo. Lo demas esta vacio
  uint32_t* lutAt_ = nullptr;                  // donde esta la tabla de luz de cada paleta; las de un solo color van juntas
  static constexpr int kFocos = 128;              // tonos: los 32 de la luz y lo que sale de sumar varias
  uint32_t suma_[kCores][kFocos * 2] = {};        // los de la ultima luz sin textura, listos para sumar de dos en dos puntos
  int16_t foco_[kCores][GP4_TILES / 2][2];        // charcos de luz pendientes: que bloques de cada pareja de filas
  bool focos_[kCores] = {};
  void enfoca(int core, int y0, uint16_t* work);
  const uint16_t* sumaDe_[kCores] = {};
  float grueso_ = 0;
  int farRun_[2] = {};                         // donde empieza, en list_, lo que esta a mas de 40 y de 130 m
  uint16_t* list_ = nullptr;                   // tandas con algo que pintar, de cerca a lejos
  int nlist_ = 0;
  void collect();
  std::atomic<int> ready_{0}, triNext_{0}, listed_{0};   // objetos ya terminados de anadir; triangulos repartidos; lista: 0 sin hacer, 1 haciendose, 2 lista
  std::atomic<bool> closed_{true};
  // Los triangulos se piden por bloques: cada nucleo gasta los que necesite. Una pieza pide sitio para el peor caso y luego ocupa la mitad;
  // con bloques pequenos se perdia tanto que con 6.000 triangulos ya no cabian mas de los 11.000 reservados y desaparecia media multitud
  static constexpr int kChunk = 1024;
  void room(Core& c, int n) {
    if (c.cap - c.used >= n) return;
    const int want = triNext_.load(std::memory_order_relaxed) < buf_.maxTris / 2 ? kChunk * 2 : kChunk, k = n > want ? n : want;   // grandes al principio; al final, que no quede medio bloque sin usar
    const int at = triNext_.fetch_add(k, std::memory_order_relaxed), left = buf_.maxTris - at;
    c.tris = buf_.tris + (left > 0 ? at : 0), c.used = 0, c.cap = left <= 0 ? 0 : left < k ? left : k;
  }
  void closeBlocks(int core, int y0, int y1, const uint16_t* work, float dist);
  template <bool VEIL> void output(int y0, int y1, uint16_t* work);
  void resolveVeil(int y0, int y1, uint16_t* work);
  const Scale* scale_ = kScale + 2;
  uint16_t* grande_ = nullptr;                   // ampliacion en marcha: donde, trozos hechos, hasta cual llega esta ola y el siguiente por repartir
  int hecho_ = 0, tope_ = 0;
  std::atomic<int> trozo_{0};
  bool pairs_ = false;
  int veil_ = 0, veilNext_ = 0;
  uint16_t veilColor_ = 0, veilNow_ = 0;
#endif
  bool hidden(const Object& o) const;
#ifdef GP4_NEON
#ifdef GP4_TILES
 public:
#endif
  bool covered(V3 c, float r, float up, float half) const;   // cilindro de radio r, que sube `up` y baja `half` desde c
#ifdef GP4_TILES
 private:
#endif
#endif
  void addOccluder(const Occluder& o);
#ifdef GP4_TILES
#define GP4_WARG , uint16_t* work   // ventana del nucleo, corrida para que la fila `y` de la imagen sea work + y * 2 * kPitch
#define GP4_WPASS , work
#define GP4_WORK work
#else
#define GP4_WARG
#define GP4_WPASS
#define GP4_WORK buf_.work
#endif
  void skySprites(int y0, int y1 GP4_WARG);
  void prepareSky();
  void resolve(int y0, int y1 GP4_WARG);
  void rasterRun(const Run& r, int y0, int y1 GP4_WARG);

  int W_ = 0, H_ = 0, strips_ = 6;
#ifdef GP4_NEON
#ifdef GP4_TILES
  int16_t cut_[25];              // donde empieza cada franja
#else
  int16_t cut_[17];
#endif
  float half_ = .5f;             // reparto entre los dos nucleos: parte de la imagen que toca al 0
  void cut();
  uint8_t* trim_ = nullptr;      // recorte de las imagenes sueltas, por nivel, fila y celda
  const Tex8* trimTex_ = nullptr;
  int trimCells_ = 1, trimAt_[5] = {-1, -1, -1, -1, -1};
#endif
  TexBank bank_;
  GfxBuffers buf_;
  Environment env_;
  int relit_ = 0;
  uint32_t serial_ = 0;
  Environment litEnv_, skyEnv_;  // con que luz se calcularon las paletas y el cielo
  Camera cam_;
  M4 view_;
  float vp_[12];
  float planes_[5][4];  // 5 planos: cerca, izq, der, arriba, abajo

  float halfW_ = 0, halfH_ = 0, focal_ = 0, zScale_ = 0;
  Object* obj_ = nullptr;
  uint16_t* order_ = nullptr;
  int nobj_ = 0, nrun_ = 0;
  Run* run_ = nullptr;
  Core core_[kCores];
#ifdef GP4_TILES
  std::atomic<int> nextObj_{0}, taken_{0};
  uint8_t seq_[24] = {};                         // en que orden se reparten las franjas
  uint32_t cost_[24] = {};                       // ciclos que costo cada una en la imagen anterior
  void strip(int core, int s, const uint16_t* other, int nother);
#else
  std::atomic<int> nextObj_{0}, taken_{0}, fromTop_{0}, fromBottom_{0};
#endif
  uint32_t fogMul_[33];
  uint8_t fogTab_[1024];
  int fogMaxZ_ = 0, fogShift_ = 0;
  alignas(4) uint16_t skyCol_[kMaxW];
  int skyYaw_ = 0;  // columna del panorama de nubes
  struct SkyRow {
    const uint16_t* lut[2];
    const uint8_t* tex;
    uint16_t flat;
  } skyRow_[kMaxH];
  uint16_t skyLut_[kLevels * kColors];
  int scrollU_ = 0, scrollV_ = 0;
  // Horizonte de oclusion: por columna, altura de pantalla tapada y a que distancia.
  static constexpr int kOccStep = 4, kOccW = kMaxW / kOccStep, kMaxOcc = 24;
#ifdef GP4_TILES
 public:
  int occStep() const { return W_ > 480 ? 8 : 4; }   // ancho de cada columna del horizonte: a mas resolucion, las mismas columnas y no el doble
 private:
#else
  static constexpr int occStep() { return kOccStep; }
#endif
  struct {
    float dist;
    int16_t top[kOccW];
#ifdef GP4_TILES
  } occ_[1];         // aqui los edificios traen su silueta hecha (Shade)
#else
  } occ_[kMaxOcc];
#endif
  int nocc_ = 0;
#ifdef GP4_NEON
  const Shade* shade_[kMaxOcc];
  int nshade_ = 0;
#endif
  struct Dot {
    int16_t x, y, r;
    uint16_t color;
  } dot_[72];
  int ndot_ = 0;
  GfxStats total_;
};
}  // namespace gp4
