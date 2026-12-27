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
#ifdef GP4_LUZ
  float ambGain = 1, sunGain = 1;            // de noche, la luna modela dentro de la zona de sombra y no gasta la de las lamparas
  float flash = 0;                           // relampago: claridad que se suma a todo, 0..1
#endif
};
#ifdef GP4_LUZ  // Luces moviles. Solo LUMBRE las usa; sin definirla, el motor es el de siempre
struct Lamp {          // luz puntual: aclara los vertices que alcanza
  V3 p;
  float r, power;      // alcance en metros; 1 = tan clara como el sol
};
struct Torch {         // linterna: se calcula cada 8 pixeles, con sombras
  bool on = false;
  V3 p, dir{0, 0, 1};
  float tanOut = .42f, power = 1, range = 30;
  int step = 8;        // 16: la mitad de calculos, bordes algo mas suaves
};
#endif

struct Sprite {  // imagen siempre de cara a la camara: arboles lejanos, humo, halos
  V3 base;       // centro de la base
  float hw, h;   // media anchura y altura, en metros
  uint8_t light, cell, cells, pad;  // luz 0..255; celda de un atlas horizontal
};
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
};

// Triangulo listo para rellenar. Vertices ordenados de arriba a abajo.
struct STri {
  int16_t x[3], y[3];  // 1/16 de pixel
  float iw[3];         // 1/w
  int16_t uv[3][2];
  uint8_t l[3];  // luz: nivel*8
  uint8_t info;  // bits 0-2 nivel de mip, bit 3 perspectiva
#ifdef GP4_LUZ
  uint8_t f[3], pad;  // cuanto mira cada vertice hacia la linterna
#endif
};
#ifdef GP4_LUZ
static_assert(sizeof(STri) == 44, "STri debe ocupar 44 bytes");
#else
static_assert(sizeof(STri) == 40, "STri debe ocupar 40 bytes");
#endif

struct GfxBuffers {           // los aporta quien llama (SRAM interna en la placa)
  uint16_t* color = nullptr;  // imagen final, W*H (puede cambiar en cada frame)
  uint16_t* work = nullptr;   // workSize(H) elementos: color y profundidad de trabajo
  uint16_t* lut = nullptr;    // npal * 64 * 32
  STri* tris = nullptr;
  int maxTris = 0;
  uint8_t* scratch = nullptr;  // kScratch bytes por nucleo
  void* tables = nullptr;      // Gfx::tablesSize() bytes, alineado a 4 (puede ir en PSRAM)
};

class Gfx {
 public:
#ifndef GP4_PITCH
#define GP4_PITCH 320  // ancho maximo de la imagen interna
#endif
  static constexpr int kPitch = GP4_PITCH;
  static constexpr int workSize(int h) { return 2 * kPitch * h; }
  static constexpr int kMaxW = kPitch, kMaxH = 320;
  static constexpr int kMaxObjects = 1024, kMaxRuns = 4096, kCores = 2;
  static constexpr int kScratch = 256 * 16;
  static constexpr size_t tablesSize() { return kMaxObjects * (sizeof(Object) + 2) + kMaxRuns * sizeof(Run) + 8; }

  bool begin(int w, int h, const TexBank& bank, const GfxBuffers& b, int strips = 6);
  // Recalcula tablas de luz. `budget` = paletas por llamada (0 = todas): permite
  // repartir un cambio de luz entre varios frames sin tirones.
  void setEnvironment(const Environment& e, int budget = 0);
  uint32_t envSerial() const { return serial_; }  // cambia cuando hay que reiluminar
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
  void balance(float late) { half_ -= late * .22f, half_ = half_ < .15f ? .15f : half_ > .85f ? .85f : half_, cut(); }
  // Como draw(), con la distancia para ordenar ya calculada. `bottom`: desde esa fila hacia abajo el objeto
  // esta tapado por otros que se dibujan antes, y no se rellena.
  void drawAbove(const Mesh& m, const M4& world, float dist, int bottom) {
    const int n = nobj_;
    draw(m, world);
    if (nobj_ > n) obj_[n].dist = dist, obj_[n].bottom = (int16_t)(bottom < 0 ? 0 : bottom > 16000 ? 16000 : bottom);
  }
#endif
#ifdef GP4_LUZ
  // Entre beginFrame() y endScene(). `mem`: kShadowMap^2 valores; debe durar hasta terminar raster()
  static constexpr int kShadowMap = 64, kMaxLamps = 20;
  void lamp(const Lamp& l) { if (nlamp_ < kMaxLamps && l.power > .01f) lamp_[nlamp_++] = l; }
  void torch(const Torch& t, uint16_t* mem);
  void torchCaster(V3 a, V3 b, float ra, float rb);   // capsula que da sombra a la luz de la linterna
  void crop(int top, int bottom) { top_ = top, bottom_ = bottom; }   // bandas de cine: fuera de [top, bottom) no se dibuja
#endif
  // Lote de imagenes con una misma textura. `s` debe vivir hasta terminar geometry().
  void sprites(const Sprite* s, int n, int tex, int pal, uint8_t flags, float dist);
  void occluder(const Occluder& o);  // antes de endScene()
#ifdef GP4_NEON
  // Edificio cuya silueta ya esta calculada: por columna de 4 pixeles, desde que fila tapa. Tapa lo que queda detras de
  // todas sus caras visibles, aunque este pegado a el; por eso sirve tambien el edificio que se tiene al lado.
  struct Shade {
    int16_t top[80];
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
  };
  struct Run {  // triangulos de un grupo, con un unico material
    const STri* tri;
    const uint16_t* lut;
    const uint8_t* texels;
    const Tex8* tex;
    int16_t y0, y1;
    uint16_t n;
    uint8_t flags, alpha;
#ifdef GP4_LUZ
    uint8_t torch;
#endif
  };
  struct Core {
    int used = 0, cap = 0;
    STri* tris = nullptr;
    GfxStats st;
  };
  void processObject(const Object& o, Core& c, uint8_t* scratch);
  void processSprites(const Object& o, Core& c);
  bool hidden(const Object& o) const;
#ifdef GP4_NEON
  bool covered(V3 c, float r, float up, float half) const;   // cilindro de radio r, que sube `up` y baja `half` desde c
#endif
  void addOccluder(const Occluder& o);
  void skySprites(int y0, int y1);
  void prepareSky();
  void resolve(int y0, int y1);
  void rasterRun(const Run& r, int y0, int y1);

  int W_ = 0, H_ = 0, strips_ = 6;
#ifdef GP4_LUZ
 public:
  struct TorchView {           // linterna en coordenadas de la camara, lista para el relleno
    float a[3], b[3], c[3];    // cada eje de la luz = w * (k0 + k1 * x + k2 * y) - k3
    float a3, b3, c3, zs, inv; // inv = 1 / tanOut
    const float* att;          // intensidad segun la distancia
    float attK;
    const uint16_t* shadow;
    int step;                  // cada cuantos pixeles se calcula la luz: 8, o 16 si hace falta tiempo
  };
 private:
  Lamp lamp_[kMaxLamps];
  int nlamp_ = 0, top_ = 0, bottom_ = 1 << 14;
  Torch torch_;
  TorchView tv_;
  V3 tr_, tu_;                 // ejes de la linterna en el mundo
  uint16_t* shadowMap_ = nullptr;
  float att_[129];
  bool torchHits(V3 c, float r) const;
#endif
#ifdef GP4_NEON
  int16_t cut_[17];              // donde empieza cada franja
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
  std::atomic<int> nextObj_{0}, taken_{0}, fromTop_{0}, fromBottom_{0};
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
  struct {
    float dist;
    int16_t top[kOccW];
  } occ_[kMaxOcc];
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
