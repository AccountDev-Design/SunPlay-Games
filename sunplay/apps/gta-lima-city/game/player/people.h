#pragma once
// Personas: aspecto (cuerpo + colores), animacion con mezcla y dibujo. Lo comparten el
// protagonista, los peatones y los personajes de las misiones.
#include "game/world/view.h"
#include "game/arsenal/forge.h"
#include "game/arsenal/hold.h"
#include "game/player/gestures.h"
namespace gp4 {
struct Look {
  uint8_t body = 0, top = 0, bottom = 0, hair = 0, skin = 0, shoe = 0;  // colores: 0 = original
  float height = 1;
};
Look randomLook(uint32_t seed);
Look officerLook(uint32_t badge, bool special);  // el mismo agente dentro y fuera del coche
Look folkLook(uint32_t seed, bool elder);  // vecino del padron: siempre el mismo
inline bool femaleBody(int body) { return body < 24 ? body & 1 : body == 29 || body == 31 || body == 33; }
// Cara de un personaje cercano. Ojos: 0 abiertos, 1 izquierda, 2 derecha, 3 abajo, 4 entornados, 5 cerrados, 6 sorpresa, 7 enfado.
// Boca: 0 cerrada, 1 a, 2 e, 3 o, 4 m, 5 sonrisa, 6 triste, 7 f.
struct Face {
  uint8_t eye = 0, mouth = 0;
  float turn = 0, tilt = 0;  // giro de cabeza: hacia donde mira
};

enum Gear : uint8_t { G_NONE, G_BATON, G_PULSE, G_BURST, G_PHONE, G_CUFFS,
                      G_BAG, G_PAD, G_CUP, G_FOOD, G_REMOTE, G_CASH, G_LOOT, G_COUNT };  // lo que se ve en las manos: equipo de fantasia y objetos de cada gesto. Desde kFirstArm, las armas de game/arsenal
static_assert(G_COUNT <= kFirstArm);
// Estado de animacion. Un cambio de gesto se funde en 0,2 s, y los pies no dependen de ese fundido: cada uno sabe en que punto
// del suelo esta apoyado y se queda ahi hasta que le toca dar el paso. Quien mueve el cuerpo llama antes a track().
struct Body {
  Joints cur, from;
  float phase = 0, t = 0, fade = 1;  // phase: 2*PI = dos pasos
  Anim anim = Anim::Idle;
  rig::Style style;
  uint32_t seed = 0;                 // de aqui salen sus manias
  bool stepped = false;              // un pie acaba de tocar el suelo
  bool visto = true;                 // si no esta en pantalla, lleva la cuenta de los pasos pero no dobla las piernas...
  void apoya(float dt);              // ...hasta que haga falta: los pies, en su sitio
  bool pendiente = false;
  float kneel_ = 0, run_ = 0;
  bool fixed_ = false;
  Hold hold;                         // arma que lleva a dos manos
  void set(Anim a) {
    if (a == anim) return;
    from = cur;
    anim = a;
    fade = t = 0;
  }
  void restart(Anim a) { anim = Anim::Count_, set(a); }  // el mismo gesto otra vez, desde el principio
  void track(V3 p, float yaw, float dt, V3 n = {0, 1, 0});  // donde esta el cuerpo ahora y la normal del suelo
  void update(float dt, float speed, float steer = 0);  // speed: m/s en Move
  void pose(const Joints& j, float dt);  // postura puesta desde fuera (subir a un vehiculo)
  void land(float speed);            // cae al suelo: las piernas amortiguan
  void shift(V3 d);                  // el origen del cuerpo cambia de sitio sin que se note
  void settle() { known = false; }   // aparece en otro lugar
  void carga(V3 d, float a) { last = last + d, lastYaw += a; }   // lo lleva un tren: el suelo que pisa se ha movido con el
  bool over() const { return t >= gestureTime(anim); }

  struct Leg {
    V3 at{0, 0, -.02f};              // punto de apoyo, en el espacio del cuerpo; y = altura si va por el aire
    V3 off, a;
    float yaw = 0, pitch = 0, ya = 0, w = 1, w0 = 0, offP = 0;
    bool down = true;
  } leg[2];

 private:
  void walk(float dt, float speed, float go, Joints& g);
  void stand(float dt, const V3* goal, const float* yaw);
  V3 last, way{0, 0, 1};
  float lastYaw = 0, went = 0, pace = 0, push = 0, turn = 0, dip = 0, dipV = 0, lag = 0, slow = 0, legFade = 1, cyc = 0, gx = 0, gz = 0, wait = 0;
  bool known = false, tracked = false, gaiting = false;
  friend class People;
};
rig::Style styleOf(const Look& l, bool elder);
uint8_t inHand(const Body& b, uint8_t gear);  // lo que se le ve en la mano: el objeto propio del gesto manda

class People {
 public:
  static constexpr int kCivil = 24, kMateo = 24, kJoven = 25, kPolice = 26, kSpecial = 27, kNino = 28, kBodies = 34;   // Mateo, en sus tres edades
  bool begin(const Assets* common);
  // m: pies en el suelo, mirando a +Z. `slot` guarda los huesos hasta acabar el frame.
  void draw(Gfx& g, const WorldView& w, const Look& l, const Joints& j, const M4& m, int boost = 0, bool shadow = true, uint8_t gear = 0, const Face* face = nullptr, float grip = 0, uint8_t back = 0);  // grip: Hold::grip; back: arma a la espalda
  const Mesh* weapon(int gear, float d = 0) { return forge.mesh(gear, d > 7); }
  Forge forge;
  void shade(Gfx& g, const WorldView& w, V3 p, const Collision* c) const;   // sombra en el suelo de quien esta en el aire o tumbado
  void held(Gfx& g, const WorldView& w, uint8_t gear, int boost);  // otro objeto en las manos de la ultima persona dibujada
  struct Tonos { uint16_t piel0, piel, camisa0, camisa; };   // colores de base de esas dos piezas y los de esta persona
  Tonos tonos(const Look& l) const;
  bool simple = false;                                      // el siguiente draw(), con menos detalle
  void palettes(const Look& l, uint16_t pals[8]) const;     // las de esa persona, por FigPart (game/world/figuras.h)
  float faceRange = 9;       // hasta donde se dibujan ojos y boca (ajustes)
  void beginFrame() { n_ = 0, forge.frame(); }

 private:
  static constexpr int kPool = 52;
  const ObjSet *set_[kBodies] = {}, *shadow_ = nullptr, *gear_[G_COUNT] = {};
  const ObjSet *eye_[8] = {}, *mouth_[8] = {};
  const vi::Extra* x_ = nullptr;
  Pose pose_[kPool];
  Recolor rc_[kPool][6];
  int n_ = 0;
  M4 last_;
  bool drawn_ = false;
};
}  // namespace gp4
