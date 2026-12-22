#pragma once
// Planos de camara sobre el mundo real del juego: introduccion y fondo de los menus.
#include "game/session.h"
namespace gp4 {
struct Shot {
  V3 eye0, at0, eye1, at1;   // y = metros sobre el suelo de ese punto
  float time, hour, fov;
  Sky sky;
  const char* text;          // rotulo durante el fundido previo
  uint8_t flags;             // 1: protagonista de pie en at0; 2: conduciendo
};
class Director {
 public:
  void play(const Shot* s, int n, bool loop);
  void stop(Session& s);
  // Coloca la camara. false cuando se acaban los planos.
  bool update(float dt, Session& s);
  void overlay(const Hud& h) const;  // bandas de cine, rotulos y fundidos
  bool showing() const { return phase_ == 1; }
  int index() const { return i_; }
  float shotTime() const { return t_; }
  bool bars = true;

 private:
  void load(Session& s);
  const Shot* s_ = nullptr;
  int n_ = 0, i_ = 0, phase_ = 0, warm_ = 0;
  bool loop_ = false;
  float t_ = 0, black_ = 1;
  V3 e0_, a0_, e1_, a1_;
};
class Intro {
 public:
  void start();
  // false al terminar. `skip`: el jugador pulsa algo.
  bool update(float dt, Session& s, bool skip);
  void overlay(const Hud& h) const;
  bool on3D() const { return part_ == 1 || part_ == 2; }
  enum Cue : uint8_t { None, Whoosh, Hit } cue = None;  // sonido que toca en este frame

 private:
  int part_ = 0;  // 0 logotipo, 1 ciudad, 2 titulo
  float t_ = 0;
  Director dir_;
};
void drawStudio(const Hud& h, float t);              // logotipo del estudio ficticio
void drawTitle(const Hud& h, int xc, int y, float t); // titulo del juego; t: 0..1 aparicion
extern const Shot kMenuShot[];
extern const int kMenuShots;
}  // namespace gp4
