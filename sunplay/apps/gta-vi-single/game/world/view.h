#pragma once
// Dibujo del mundo: trozos, edificios, mobiliario, arboles y luces, con su nivel de detalle y sin lo que queda tapado.
// `lod` lo ajusta el medidor de rendimiento.
#include "game/world/collision.h"
#include "game/world/detalle.h"
#include "game/world/weather.h"
namespace gp4 {
constexpr int kMaxSprites = 900;
enum HaloColor : uint8_t { HC_WARM, HC_RED, HC_GREEN, HC_BLUE, HC_WHITE, HC_COUNT };
class WorldView {
 public:
  bool begin(const WorldData* w, Streamer* s, const Assets* common);
  struct Params {
    float lod = 1;        // 0,6 recorta distancias; 1,2 las amplia
    float night = 0, time = 0, rain = 0;
    float reach = 900;    // alcance de la vista (la niebla)
    bool interior = false;
  };
  void draw(Gfx& g, const Camera& c, const Params& p);
  void object(Gfx& g, const ObjSet& s, const M4& m, const M4* bones = nullptr, const Recolor* rc = nullptr, int nrc = 0, int boost = 0) const;
  void halo(V3 p, float size, float light, HaloColor c = HC_WARM);  // luz de faro, freno, sirena...
  void smoke(V3 p, float size, float light);
  void star(V3 p, float size, float light);              // destello de dibujos animados
  void recorta(Gfx& g) { g.trim(tree_.tex, 8, recorte_); }   // con las texturas ya puestas
  void lightPool(Gfx& g, V3 p, V3 n, float r);           // charco de luz en el suelo
  void shadow(Gfx& g, const ObjSet& s, V3 p, V3 n, float yaw, float scale = 1) const;
  void flush(Gfx& g);                                    // entrega los lotes de sprites
  void lampara(V3 p) { if (nearLamps_ < 24) lamp_[nearLamps_++] = p; else lamp_[23] = p; }   // otra luz que cuenta como farola en esta imagen: el foco de un helicoptero
  int lampBoost(V3 p) const;                             // luz de las farolas cercanas (0..80)
  void setSignals(const uint8_t* s) { signal_ = s; }     // color por brazo (0 rojo, 1 ambar, 2 verde), [cruce*8+brazo]
  // Un modelo por su nombre. Quien lo pide en cada imagen escribe siempre el mismo literal: con su direccion basta, sin volver a comparar letras
  const ObjSet* set(const char* n) const {
    for (const Nombre& m : nombre_) if (m.n == n) return m.o;
    const ObjSet* o = common_->find(n);
    return nombre_[nombreAt_++ % kNombres] = {n, o}, o;
  }
  const vi::Extra& extra() const { return *(const vi::Extra*)common_->extra(); }
  Streamer& stream() const { return *s_; }
  V3 eye() const { return cam_.eye; }
  // Cuanto detalle merece la pena: el ajuste, y lo que de verdad cabe en la pantalla. Con la mitad de puntos o con el angulo muy abierto, una
  // pieza se ve la mitad de grande y le sobra la mitad de triangulos; con teleobjetivo es al reves
  float lod() const { return p_.lod * fine_; }
  bool escaso() const { return p_.lod < .42f; }   // ni con el detalle automatico al minimo se llega a 30 imagenes por segundo
  float focal() const { return focal_; }
  float night() const { return p_.night; }
  struct Stats {
    int buildings = 0, props = 0, sprites = 0, sectors = 0, hidden = 0, details = 0, trees = 0;
  } stats;
  static constexpr int kNombres = 12;
  struct Nombre { const char* n; const ObjSet* o; };
  mutable Nombre nombre_[kNombres] = {};
  mutable uint32_t nombreAt_ = 0;
  mutable LodCount lods;        // vehiculos y personas dibujados en esta imagen, por nivel de detalle
  bool hideProp(int index);     // derribado por un coche: deja de dibujarse un rato
  bool hidden(int index) const;
  void clearHidden() { nhide_ = 0; }
  bool occlude = true;          // false: dibuja tambien lo tapado (pruebas)
  uint8_t shadowQ = 2, lightQ = 2;  // ajustes: 0 nada, 1 lo cercano, 2 todo
  bool particles = true;

 private:
  void sector(Gfx& g, int s, float d);
  void props(Gfx& g, int s, float d);
  void trees(Gfx& g, int s, const vi::NearSlot& n, float d);
  void buildings(Gfx& g, const int16_t* sub, const float* dist, int n);
  void building(Gfx& g, int id, const Mesh* close, float dist, int bottom);
  bool silhouette(V3 base, V3 ax, V3 az, float h, int& c0, int& c1, int16_t* top) const;
  const WorldData* w_ = nullptr;
  Streamer* s_ = nullptr;
  const Assets* common_ = nullptr;
  Camera cam_;
  Params p_;
  V3 fwd_, look_{0, 0, 1}, right_, up_;
  float focal_ = 200, fine_ = 1, step_ = 4;   // step_: ancho de cada columna del horizonte
  bool high_ = false;                            // la camara va por encima de un tablero
  int cols_ = 80, W_ = 320, H_ = 180;
  const ObjSet *prop_[(int)PropKind::Count] = {}, *pool_ = nullptr, *shTree_ = nullptr;
  struct Batch {  // sprites con una misma imagen
    int16_t tex, pal;
    int n, cap;
    Sprite* s;
  };
  uint8_t* recorte_ = nullptr;                    // filas pintadas del atlas de arboles
  Batch tree_{}, halo_[HC_COUNT]{}, smoke_{}, star_{};
  void push(Batch& b, V3 base, float hw, float h, float light, int cell = 0, int cells = 1);
  Recolor contRc_[4];
  const uint8_t* signal_ = nullptr;
  int hide_[24] = {};
  int nhide_ = 0;
  int16_t* signalArm_ = nullptr;  // por objeto de tipo semaforo: cruce*8 + brazo
  int nearLamps_ = 0;
  V3 lamp_[24];
  Mesh sea_;
  uint8_t* seaMem_ = nullptr;
  // Horizonte: lo mas alto que tapan los edificios ya vistos, en cada columna de 4 puntos
  static constexpr int kCols = GP4_PITCH / 4, kSeen = 900, kWalls = 96, kShades = 24;
  struct Seen { float near; int16_t id, slot; } *seen_ = nullptr;
  struct Wall { float far; int16_t c0, c1; int16_t top[kCols]; } *wall_ = nullptr;
  Gfx::Shade* shade_ = nullptr;
};
M4 onSlope(V3 p, V3 n, float yaw);  // apoyado en una pendiente
}  // namespace gp4
