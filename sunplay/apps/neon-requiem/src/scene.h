#pragma once
// Escena: recursos comunes, sectores que se construyen y sueltan alrededor de la camara, niveles de detalle,
// ocultacion y dibujo de personas, coches, objetos y efectos.
#include "architecture.h"
#include "arsenal.h"
#include "gp4/pose.h"
#include "props.h"
namespace nr {
enum class Sky : uint8_t { Night, Rain, Dusk, Fog, Count };
extern const char* const kSkyName[(int)Sky::Count];
struct Outfit { uint8_t body, skin, hair, top, bottom, shoe, glow; };  // glow: color luminoso de la faccion, desde MT_CYAN
struct CarView {
  Car kind;
  uint8_t paint, state;          // state: 0 bien, 1 tocado, 2 ardiendo, 3 restos
  bool lights, brakes, siren;
  float steer, spin, pitch, roll;
  float tiltP = 0, tiltR = 0;     // inclinacion del suelo, para las ruedas
};
class Scene {
 public:
  const char* begin(void (*progress)(int) = nullptr);  // lee comun.gp4 y prepara siluetas de toda la ciudad
  bool build();                    // tarea de fondo: construye lo que haga falta. false: nada pendiente
  bool warm(V3 at, int budget);    // en la pantalla de carga: construye alrededor de un punto. true: listo
  void environment(Sky s, float t, int budget);  // t: reloj, para el parpadeo de los neones
  void frame(const Camera& c, float dt);         // empieza la imagen y envia todo lo que no se mueve
  // Lo que se mueve. Se llama entre frame() y endFrame()
  void person(const M4& w, const Joints& j, const Outfit& o, int gun, bool flash = false);
  void car(const M4& w, const CarView& v);
  void gun(Gun g, const M4& w);
  void item(int kind, const M4& w);
  void shadow(V3 p, float yaw, float hw, float hl, float strength = 1);
  void beam(V3 a, V3 b, float w, Mt m);          // trazadora, haz o barra de luz
  void sprite(Fx cell, FxPal pal, V3 base, float hw, float h, float light);  // light 0..1
  void light(V3 p, float r, float power);        // luz momentanea: aclara a quien este cerca
  void endFrame();
  int glowAt(V3 p) const;                        // luz extra por farolas y destellos cercanos
  Gfx& gfx() { return *gfx_; }
  const Extra& extra() const { return *extra_; }
  Assets assets;
  uint16_t* color = nullptr;                     // imagen final; si es nula la reserva begin()
  float detail = 1;                              // 0,55..1,15: lo mueve el control automatico de rendimiento
  Sky sky = Sky::Night;
  bool occlude = true;                           // false: dibuja tambien lo tapado (pruebas)
  float haze = 1;                                // estira la niebla en las tomas aereas
  struct Stats { int near, details, props, hidden, pending, built, late; uint32_t textureBytes, meshBytes; } stats{};

 private:
  struct Prop1 { float x, y, z, s, c, scale; uint8_t kind, variant, pad[2]; };
  struct NearSlot {
    std::atomic<uint8_t> state{0};               // 0 libre, 1 pedido, 2 listo. Solo lecturas y escrituras simples: esta en PSRAM
    int16_t sector = -1;
    float urgency = 0;
    uint32_t used = 0;
    uint8_t* mem = nullptr;
    Mesh pave, ground;
    Mesh* bld = nullptr;
    Prop1* prop = nullptr;
    int nbld = 0, nprop = 0;
    bool hills = false;
  };
  struct DetailSlot {
    std::atomic<uint8_t> state{0};
    int16_t building = -1;
    float urgency = 0;
    uint32_t used = 0;
    uint8_t* mem = nullptr;
    Mesh mesh;
  };
  struct Batch { Sprite* s; int n; };
  static constexpr int kNear = 34, kDetail = 26, kPeopleDraw = 44, kBatches = 8, kBatchSprites = 96, kLights = 10;
  static constexpr uint32_t kNearBytes = 150 << 10, kDetailBytes = 88 << 10;
  bool buildOne();
  void drawSector(int s, float d);
  void drawBuildings(const int16_t* sector, int n);   // de cerca a lejos, saltando lo que tapan los de delante
  void drawBuilding(int id, const Mesh* close, float dist, int bottom);
  void buildNear(NearSlot& n);
  M4 place(const Building& b) const;
  Gfx* gfx_ = nullptr;
  const Extra* extra_ = nullptr;
  Mesher mesher_;
  Mesh *far_ = nullptr, *farBld_ = nullptr;
  uint32_t* bldOf_ = nullptr;                    // edificios por sector
  uint16_t* bldList_ = nullptr;
  NearSlot* near_ = nullptr;
  DetailSlot* detail_ = nullptr;
  int16_t nearOf_[kNumSectors];
  int8_t* detailOf_ = nullptr;
  const ObjSet *farPerson_ = nullptr, *people_[8], *cars_[kCars], *wheels_[3], *guns_[kGuns], *items_[6], *props_[(int)PropKind::Count][8];
  Pose* pose_ = nullptr;
  Recolor (*rc_)[8] = nullptr;
  int npose_ = 0;
  Mesh shadowDisc_, shadowBox_, pool_[4], bar_[8];
  uint8_t* smallMem_ = nullptr;
  Batch batch_[kBatches];
  struct Spark { V3 p; float r, power; } light_[kLights];
  int nlight_ = 0;
  struct Lamp { float x, y, z; } lampNear_[24];
  int nlamp_ = 0;
  // Horizonte: lo mas alto que tapan los edificios ya vistos, en cada columna de 4 puntos
  static constexpr int kCols = 80, kSeen = 700, kWalls = 96;
  struct Seen { float near; int16_t id, slot; } *seen_ = nullptr;   // slot: indice en el sector cercano, o -1
  struct Wall { float far; int16_t c0, c1; int16_t top[kCols]; } *wall_ = nullptr;
  static constexpr int kShades = 24;
  gp4::Gfx::Shade* shade_ = nullptr;             // los edificios mas cercanos: tapan lo que queda detras de sus fachadas
  bool silhouette(V3 base, V3 ax, V3 az, float h, int& c0, int& c1, int16_t* top) const;
  V3 right_, up_;
  float focal_ = 200;
  template <class F> void corners(V3 base, V3 ax, V3 az, float h, F&& f, bool& ok) const;
  Camera cam_;
  V3 look_{0, 0, 1};
  uint32_t frame_ = 1;
  float time_ = 0;
  Recolor sig_[2][3], cop_[2][2];
};
// Mano derecha en reposo -> arma: canon hacia delante y arriba hacia arriba cuando el brazo se levanta
M4 gunGrip();
}  // namespace nr
