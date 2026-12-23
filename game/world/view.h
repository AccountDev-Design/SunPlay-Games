#pragma once
// Dibujo del mundo: elige que sectores, edificios y objetos entran en la imagen y con
// que detalle. Todo por distancia; `lod` lo ajusta el medidor de rendimiento.
#include "game/world/collision.h"
#include "game/world/weather.h"
namespace gp4 {
constexpr int kMaxSprites = 1400;
enum HaloColor : uint8_t { HC_WARM, HC_RED, HC_GREEN, HC_BLUE, HC_WHITE, HC_COUNT };
class WorldView {
 public:
  bool begin(const WorldData* w, const Streamer* s, const Assets* common);
  struct Params {
    float lod = 1;        // 0,6 recorta distancias; 1,2 las amplia
    float night = 0, time = 0, rain = 0;
    bool interior = false;
  };
  void draw(Gfx& g, const Camera& c, const Params& p);
  // Objetos sueltos (coches, personas...) con su nivel de detalle.
  void object(Gfx& g, const ObjSet& s, const M4& m, const M4* bones = nullptr, const Recolor* rc = nullptr, int nrc = 0, int boost = 0) const;
  void halo(V3 p, float size, float light, HaloColor c = HC_WARM);  // luz de faro, freno, sirena...
  void smoke(V3 p, float size, float light);
  void star(V3 p, float size, float light);              // destello de dibujos animados
  void lightPool(Gfx& g, V3 p, V3 n, float r);           // charco de luz en el suelo
  void shadow(Gfx& g, const ObjSet& s, V3 p, V3 n, float yaw, float scale = 1) const;
  void flush(Gfx& g);                                    // entrega los lotes de sprites
  int lampBoost(V3 p) const;                             // luz de las farolas cercanas (0..80)
  void setSignals(const uint8_t* s) { signal_ = s; }     // color por brazo (0 rojo, 1 ambar, 2 verde), [cruce*8+brazo]
  const ObjSet* set(const char* n) const { return common_->find(n); }
  V3 eye() const { return cam_.eye; }
  float lod() const { return p_.lod; }
  float night() const { return p_.night; }
  struct Stats {
    int buildings = 0, props = 0, sprites = 0, sectors = 0;
  } stats;
  bool hideProp(int index);     // derribado por un coche: deja de dibujarse un rato
  bool hidden(int index) const;
  void clearHidden() { nhide_ = 0; }

 private:
  void sector(Gfx& g, int s, float d);
  void props(Gfx& g, int s);
  const WorldData* w_ = nullptr;
  const Streamer* s_ = nullptr;
  const Assets* common_ = nullptr;
  Camera cam_;
  Params p_;
  V3 fwd_;
  const ObjSet *prop_[(int)PropKind::Count] = {}, *pool_ = nullptr, *shTree_ = nullptr, *lights_ = nullptr;
  struct Batch {  // sprites con una misma imagen
    int16_t tex, pal;
    int n, cap;
    Sprite* s;
  };
  Batch tree_{}, halo_[HC_COUNT]{}, smoke_{}, star_{};
  void push(Batch& b, V3 base, float hw, float h, float light, int cell = 0, int cells = 1);
  Recolor contRc_[4];
  const uint8_t* signal_ = nullptr;
  int hide_[24] = {};
  int nhide_ = 0;
  int16_t* signalArm_ = nullptr;  // por objeto de tipo semaforo: cruce*8 + brazo
  int nearLamps_ = 0;
  V3 lamp_[24];
};
M4 onSlope(V3 p, V3 n, float yaw);  // apoyado en una pendiente
}  // namespace gp4
