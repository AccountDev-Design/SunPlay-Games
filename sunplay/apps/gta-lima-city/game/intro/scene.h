#pragma once
// Las 32 cinematicas de la historia de Mateo, con el propio juego: planos sobre el distrito real, figurantes con gestos y frases con voz. Tambien la
// presentacion del arranque y el fondo del menu. Se saltan con ESC, sin rotulo que lo recuerde en pantalla (esta en Ayuda).
#include "game/audio/audio.h"
#include "game/session.h"
namespace gp4 {
struct Take {
  V3 eye0, at0, eye1, at1;             // metros desde el sitio; y sobre el suelo de ese punto. z: hacia fuera de la puerta, x: a su izquierda
  float time, fov;
  int8_t actor;                        // quien habla (figurante), o -1
  const char* line;                    // frase, o nullptr
  const char* place;                   // cambia de sitio; nullptr: sigue donde estaba
  float hour;                          // < 0: sigue
  uint8_t modo;                        // TM_*
};
enum TakeModo : uint8_t { TM_AUTO = 1, TM_PARA = 2, TM_LLORA = 4 };   // TM_AUTO: camara en el sistema del coche de la escena (x: izquierda, z: delante). TM_PARA: el coche se detiene
struct Actor {
  const char* who;
  float x, z, yaw;                     // yaw: respecto al sitio; 0 mira hacia fuera
  Anim anim;
  int8_t last = 99, first = 0;         // planos en los que sale
  int8_t asiento = -1;                 // 0 conduce, 1 a su lado, 2 y 3 detras: va en el coche de la escena. -2: de pie, delante del coche
};
struct SceneDef {
  const char* place;
  bool indoor;                         // dentro del local: coordenadas de la sala
  float hour;
  Sky sky;
  const char *over, *title;            // cartela al empezar: "CAPÍTULO 2", "Sociedad limitada"
  const Actor* actor;
  int nactor;
  const Take* take;
  int ntake;
  Track music;
  const char* ruta;                    // si hay coche: hacia donde va
  int coche;                           // clase | pintura << 8 | (modelo + 1) << 16
  const char *cierre, *cierre2;        // cartela sobre el ultimo plano
};
extern const SceneDef kScene[];
extern const int kScenes;
const char* sceneName(int i);          // para la galeria
class ScenePlayer {
 public:
  void start(int id, Session& s);
  bool update(float dt, Session& s, bool skip);  // false al terminar
  void overlay(const Hud& h) const;
  bool playing() const { return id_ >= 0; }
  int id() const { return id_; }
  int take() const { return i_; }
  bool showing() const { return phase_ == 1; }
  float black() const { return black_; }
  // Para la voz y los subtitulos
  const char *who = nullptr, *line = nullptr;
  bool lineNew = false;
  float hold = 0;                      // la voz alarga el plano hasta acabar la frase
  int speaker = -1;                    // peaton (exterior) o figurante de la sala (interior)
  const char *over = nullptr, *title = nullptr;
  float titleT = 0;
  const char *cierre = nullptr, *cierre2 = nullptr;   // sobre el ultimo plano, desde que se pide
  float cierreT = -1;

 private:
  void place(Session& s, const char* name);
  void cast(Session& s);
  void auto_(Session& s);              // pone el coche de la escena en la calle, con los suyos dentro
  void finish(Session& s);
  V3 world(V3 p) const { return {o_.x + c_ * p.x + n_ * p.z, p.y, o_.z - n_ * p.x + c_ * p.z}; }
  int id_ = -1, i_ = 0, phase_ = 0, warm_ = 0, ped_[6] = {-1, -1, -1, -1, -1, -1};
  float t_ = 0, black_ = 1, c_ = 1, n_ = 0, yaw_ = 0, hourWas_ = 0;
  Sky skyWas_ = Sky::Clear;
  int car_ = -1, estaba_ = -1;
  bool inside_ = false, wasInside_ = false;
  int poi_ = -1;
  V3 o_, home_;
  float homeYaw_ = 0;
  V3 e0_, a0_, e1_, a1_;
};
// Fondo del menu principal: camara lenta sobre la bahia
class MenuView {
 public:
  void start(Session& s);
  void update(float dt, Session& s);

 private:
  float t_ = 0;
};
}  // namespace gp4
