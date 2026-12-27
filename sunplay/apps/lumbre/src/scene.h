#pragma once
// Dibujo: ambiente (hora, niebla, lluvia), valle por niveles de detalle, objetos, personas, entidades, linterna y efectos.
#include "anim.h"
#include "gp4/pack.h"
#include "world.h"
#include <span>
namespace lb {
enum class Mood : uint8_t { Morning, Day, Dusk, Night, Fog, Storm, Shade, Past, Dawn, Count };   // Shade: la umbria aprieta. Past: 1989
extern const char* const kMoodName[(int)Mood::Count];
struct Spark { V3 p, v; float life, max, size, grow, fall; uint8_t cell, pal, a; bool on; };
enum class Puff : uint8_t { Smoke, Embers, Dust, Breath, Splash, Sparks, Shade, Motes, Flame };
class Scene {
 public:
  const char* begin();                               // lee comun.gp4 y reserva el motor
  Gfx& gfx() { return *gfx_; }
  Assets assets;
  uint16_t* color = nullptr;
  float detail = 1;                                  // 0,6..1,1: lo mueve el control de rendimiento
  // ---- Ambiente ----
  void mood(Mood m, float seconds);                  // cambia poco a poco; 0: de golpe
  Mood moodNow() const { return to_; }
  bool dark() const { return env_.night > .5f; }
  float night() const { return env_.night; }
  float rain = 0, rainWant = 0, wind = .3f, fogK = 1, fogWant = 1;   // fogK: estira (>1) o cierra (<1) la niebla
  uint8_t bright = 1;                                // 0 oscuro, 1 normal, 2 claro
  float power = 1;                                   // luces de las casas del pueblo (0: apagon)
  float flash = 0;                                   // relampago en curso
  void lightning() { flash = 1; }
  void update(float dt, bool still = false);         // reloj del ambiente y de los efectos
  float drawRange() const;                           // hasta donde hace falta tener sectores
  // ---- Una imagen ----
  void frame(const Camera& c, const V3& focus, int inside);
  void torch(const Torch& t, bool beam);             // despues de frame()
  void person(Who w, const M4& m, const Pose& p, const Face& f, float dist, bool shadow = true);
  void foe(Foe k, const M4& m, const Pose& p, float dist, float burn, float fade);
  void prop(Prop p, const M4& m, float dist = 0, int boost = 0);
  void item(Prop p, V3 at, float t);                 // cosa que se puede coger: gira y brilla
  void handTorch(const M4& m), cane(const M4& m);
  void sprite(Fx cell, FxPal pal, V3 base, float hw, float h, float light, bool depthFirst = false);   // light 0..1
  void lamp(V3 p, float r, float pw) { if (nextra_ < 8) extra_[nextra_++] = {p, r, pw}; }          // luz momentanea: bengala, relampago
  void shadow(V3 p, float r, float dark);
  void endFrame();
  // ---- Efectos ----
  void puff(Puff k, V3 p, int n = 6, V3 dir = {0, 0, 0});
  void clearFx() { for (Spark& s : fx_) s.on = false; }
  const Extra& extra() const { return *ex_; }
  bool visible(V3 p, float r) const { return gfx_->visible(p, r); }
  struct Stats { int sectors, props, trees, lamps, sprites; } stats{};

 private:
  Gfx* gfx_ = nullptr;
  const Extra* ex_ = nullptr;
  Environment env_, from_, target_;
  Mood to_ = Mood::Day;
  float blend_ = 1, blendT_ = 0, time_ = 0;
  Camera cam_;
  V3 look_;
  int inside_ = -1;
  const ObjSet *body_[W_COUNT], *head_[W_COUNT], *foe_[F_COUNT], *prop_[kProps], *torchSet_, *caneSet_, *beamSet_, *shadowSet_;
  static constexpr int kSprites = 900, kBatches = 14, kPoses = 26, kFx = 150;
  Sprite* spr_ = nullptr;
  int nspr_ = 0;
  struct Batch { Sprite s[70]; int n; Fx cell; FxPal pal; } *batch_ = nullptr;
  M4 (*pose_)[16] = nullptr;
  int npose_ = 0;
  uint16_t* shadowMap_ = nullptr;
  Lamp extra_[8];
  int nextra_ = 0;
  Spark* fxMem_ = nullptr;
  std::span<Spark> fx_;
  int nextFx_ = 0;
  Torch tor_;
  struct Caster { V3 a, b; float ra, rb; } cast_[90];
  int ncast_ = 0;
  void cast(V3 a, V3 b, float ra, float rb) { if (ncast_ < 90) cast_[ncast_++] = {a, b, ra, rb}; }
  void castBody(const M4& m, const Pose& p, const Skeleton& sk, float thick);
  void drawSector(int s, float d, bool in);
  void drawLamps();
  M4* keep(const M4* src, int n);
  static Environment preset(Mood m);
};
}  // namespace lb
