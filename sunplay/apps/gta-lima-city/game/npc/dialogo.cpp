#include "game/npc/dialogo.h"
#include <cstdio>
#include <cstring>
#include "game/gameplay/missions.h"
#include "game/session.h"
#include "game/ui/ui.h"
namespace gp4 {
using namespace theme;
namespace {
float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
int letras(const char* s) { int n = 0; for (; *s; ++s) n += (*s & 0xC0) != 0x80; return n; }
constexpr float kRango[(int)Tono::Count] = {24, 28, 30, 24, 24, 26, 40, 40, 60, 44, 46, 17};   // hasta donde se oye
constexpr float kMin = 1.35f;                    // lo menos que dura un subtitulo
constexpr float kCorro = 5.5f;                   // hasta donde sigue una conversacion con el jugador
// Lo que la policia se dice a si misma. Da igual quien lo pida y con que canal: por aqui no sale nada escrito
constexpr bool interno(uint32_t c) {
  for (uint32_t k : {caso("radio.pide"), caso("radio.pie"), caso("radio.coche"), caso("radio.sospecha"), caso("radio.robo"), caso("radio.detenido"), caso("radio.perdido"), caso("radio.herido"), caso("central.responde"), caso("central.robo"),
                     caso("central.busca"), caso("central.calma"), caso("poli.sospecha"), caso("poli.companero"), caso("poli.companero.responde"), caso("poli.charla"), caso("poli.charla.responde"), caso("poli.persigue"), caso("poli.pierde")})
    if (k == c) return true;
  return false;
}
}  // namespace
float Dialogo::leer(const char* t) { return fmaxf(kMin, .75f + .052f * (float)letras(t)); }

// ---- Quien habla ----------------------------------------------------------------------------------------------------------------
Emisor Dialogo::peaton(int i) const {
  Emisor e;
  if (i < 0 || i >= Crowd::kMax || !s_->crowd.ped[i].on) return e;
  const Ped& p = s_->crowd.ped[i];
  e.k = Emisor::Peaton, e.id = (int16_t)i, e.folk = p.folk, e.uid = p.id;
  if (p.role == Role::Police || p.role == Role::Special) e.perfil = (int8_t)(p.role == Role::Special ? 14 : femaleBody(p.look.body) ? 13 : p.badge & 1 ? 12 : 14), e.tono = .97f + .06f * vi::hash01(p.badge, 0x51);
  else if (p.folk >= 0) e.perfil = (int8_t)s_->crowd.folk.perfil(p.folk), e.tono = s_->crowd.folk.pitch(p.folk);
  else e.perfil = (int8_t)(femaleBody(p.look.body) ? p.id % 4 : 6 + p.id % 4), e.tono = .96f + .08f * vi::hash01(p.id, 0x52);
  return e;
}
Emisor Dialogo::multitud(int i) const {
  Emisor e;
  if (!s_->multitud.g || s_->multitud.g[i].folk < 0) return e;
  e.k = Emisor::Multitud, e.id = (int16_t)i, e.folk = s_->multitud.g[i].folk;
  e.perfil = (int8_t)s_->crowd.folk.perfil(e.folk), e.tono = s_->crowd.folk.pitch(e.folk);
  return e;
}
Emisor Dialogo::conductor(int c) const {
  Emisor e;
  if (c < 0 || !s_->cars[c].driver) return e;
  const Vehicle& v = s_->cars[c];
  e.k = Emisor::Coche, e.id = (int16_t)c, e.folk = (int16_t)s_->traffic.folkOf(c);
  if (v.police) e.perfil = (int8_t)(12 + v.driver % 3), e.tono = 1, e.folk = -1;
  else if (e.folk >= 0) e.perfil = (int8_t)s_->crowd.folk.perfil(e.folk), e.tono = s_->crowd.folk.pitch(e.folk);
  else e.perfil = (int8_t)(femaleBody(s_->driverLook(c).body) ? v.driver % 4 : 6 + v.driver % 4);
  return e;
}
Emisor Dialogo::copiloto(int c) const {
  Emisor e;
  if (c < 0 || !s_->cars[c].mate || s_->cars[c].con < 0) return e;
  e.k = Emisor::Copiloto, e.id = (int16_t)c, e.folk = s_->cars[c].con;
  e.perfil = (int8_t)s_->crowd.folk.perfil(e.folk), e.tono = s_->crowd.folk.pitch(e.folk);
  return e;
}
Emisor Dialogo::sala(int i) const {
  Emisor e;
  if (i < 0 || i >= s_->nroom) return e;
  e.k = Emisor::Sala, e.id = (int16_t)i, e.folk = s_->room[i].folk;
  if (e.folk >= 0) e.perfil = (int8_t)s_->crowd.folk.perfil(e.folk), e.tono = s_->crowd.folk.pitch(e.folk);
  else if (s_->room[i].cop) e.perfil = (int8_t)(12 + i % 3);
  else e.perfil = femaleBody(s_->room[i].look.body) ? 1 : 7;
  return e;
}
Emisor Dialogo::central() const {
  Emisor e;
  const V3 P = s_->player.pos();
  float bd = 24;
  for (int i = 0; i < Crowd::kMax; ++i)
    if (const Ped& p = s_->crowd.ped[i]; s_->crime.police.officer(i) && p.up()) if (const float d = flat(p.p, P); d < bd) bd = d, e.k = Emisor::Emisora, e.id = (int16_t)i, e.uid = p.id;
  for (int i = 0; i < Vehicles::kMax; ++i)
    if (const Vehicle& c = s_->cars[i]; c.mode != CarMode::None && c.police && c.driver) if (const float d = flat(c.p, P); d < bd) bd = d, e.k = Emisor::EmisoraCoche, e.id = (int16_t)i, e.uid = 0;
  e.perfil = 15;
  return e;
}
Emisor Dialogo::aire(int h) const {
  Emisor e;
  if (s_->crime.police.aire[h].on()) e.k = Emisor::Aire, e.id = (int16_t)h, e.perfil = (int8_t)(12 + h * 2), e.tono = 1.02f - .05f * (float)h;
  return e;
}
Emisor Dialogo::actor(int i) const { return i >= 0 && s_->crowd.ped[i].on ? peaton(i) : radio(0); }
bool Dialogo::resuelve(Emisor& e, V3& at) {
  Crowd& C = s_->crowd;
  auto follow = [&](int folk) {                  // ha salido del coche, o ha cambiado de nivel: es el mismo
    if (folk < 0) return false;
    if (const int i = C.folk.memo[folk].slot; i >= 0) { const Emisor n = peaton(i); e.k = n.k, e.id = n.id, e.uid = n.uid; return n.k != Emisor::Nadie; }
    if (C.folk.vida[folk].cuerpo == 2) for (int i = 0; i < Multitud::kMax; ++i) if (s_->multitud.g[i].folk == folk) { e.k = Emisor::Multitud, e.id = (int16_t)i; return true; }
    return false;
  };
  for (int go = 0; go < 2; ++go) switch (e.k) {
      case Emisor::Nadie: return false;
      case Emisor::Peaton:
        if (const Ped& p = C.ped[e.id]; p.on && p.id == e.uid && p.st != PedDo::Aboard) return at = p.p + V3{0, 1.5f, 0}, true;
        if (!follow(e.folk)) return false;
        break;
      case Emisor::Multitud:
        if (s_->multitud.g[e.id].folk == e.folk) return at = s_->multitud.g[e.id].p + V3{0, 1.5f, 0}, true;
        if (!follow(e.folk)) return false;
        break;
      case Emisor::Coche: case Emisor::Copiloto: {
        const Vehicle& c = s_->cars[e.id];
        const bool in = c.mode != CarMode::None && (e.k == Emisor::Coche ? c.driver && (e.folk < 0 || s_->traffic.folkOf(e.id) == e.folk) : c.mate && c.con == e.folk);
        if (in) return at = c.p + V3{0, 1.2f, 0}, true;
        if (!follow(e.folk)) return false;
        break;
      }
      case Emisor::Sala: return at = s_->room[e.id < s_->nroom ? e.id : 0].p + V3{0, 1.5f, 0}, e.id < s_->nroom && !s_->room[e.id].gone;
      case Emisor::Heroe: return at = s_->player.p + V3{0, 1.5f, 0}, true;
      case Emisor::Lejos: return at = s_->cam.camera().eye, true;
      case Emisor::Emisora: { const Ped& p = C.ped[e.id]; return at = p.p + V3{0, 1.2f, 0}, p.on && p.id == e.uid; }   // si quien lleva el aparato se va, con el
      case Emisor::Aire: { const Helicoptero& a = s_->crime.police.aire[e.id & 1]; return at = a.p, a.on(); }
      case Emisor::EmisoraCoche: { const Vehicle& c = s_->cars[e.id]; return at = c.p + V3{0, 1.1f, 0}, c.mode != CarMode::None && c.police; }
    }
  return false;
}
void Dialogo::gesto(const Emisor& e, float t) {
  if (e.k == Emisor::Peaton) s_->crowd.ped[e.id].voz = t;
  else if (e.k == Emisor::Multitud) s_->multitud.g[e.id].voz = t;
}

// ---- Decir ----------------------------------------------------------------------------------------------------------------------
static bool mismo(const Emisor& a, const Emisor& b) { return a.folk >= 0 && b.folk >= 0 ? a.folk == b.folk : a.k == b.k && a.id == b.id && a.uid == b.uid; }   // aunque haya salido del coche
bool Dialogo::habla(const Emisor& e) const {
  for (const Habla& h : h_) if (h.on && mismo(h.e, e)) return true;
  return false;
}
bool Dialogo::hablando(Prio p) const {
  for (const Habla& h : h_) if (h.on && h.prio >= p) return true;
  return false;
}
int Dialogo::nueva(const Emisor& e, Prio p) {
  int calle = 0, k = -1;
  for (int i = 0; i < kHablas; ++i) {
    Habla& h = h_[i];
    if (!h.on) { if (k < 0) k = i; continue; }
    const bool same = e.k != Emisor::Lejos && mismo(h.e, e);
    if (same || (p >= Prio::Historia && h.prio == p)) {   // nadie dice dos cosas a la vez
      if (h.prio > p || (h.prio == p && p < Prio::Historia && h.suena && h.t < h.total * .8f)) return -1;
      corta(i), k = i;
      return k;
    }
    if (h.prio >= Prio::Historia && p < Prio::Suceso) return -1;   // la historia no se tapa con charla
    calle += h.prio <= Prio::Calle;
  }
  if (p <= Prio::Calle && calle >= 2) return ++stats.sinSitio, -1;   // dos conversaciones ajenas a la vez, como mucho
  if (k < 0) {
    for (int i = 0; i < kHablas; ++i) if (h_[i].prio < p && (k < 0 || h_[i].prio < h_[k].prio)) k = i;
    if (k < 0) return ++stats.sinSitio, -1;
    corta(k);
  }
  return k;
}
int Dialogo::empieza(const Bancos::Toma& t, const Emisor& e, Canal c, Prio p, const char* who) {
  if (!t) return -1;
  const int k = nueva(e, p);
  if (k < 0) return -1;
  Habla& h = h_[k];
  h = Habla{};
  h.on = h.espera = true, h.e = e, h.who = who, h.p = t.pista(), h.canal = c, h.prio = p;
  snprintf(h.text, sizeof h.text, "%s", bancos.text(t));
  const int tono = t.f->tono % (int)Tono::Count;
  h.radio = tono == (int)Tono::Radio, h.close = e.k == Emisor::Lejos || e.k == Emisor::Heroe, h.tono = e.tono, h.range = kRango[tono];
  h.gain = h.close && h.radio ? .55f : 1;
  ultima = h.total = (float)h.p.ms * .001f / h.tono;
  ++stats.dichas;
  return k;
}
bool Dialogo::dice(uint32_t c, const Emisor& e, Canal k, Prio p, float delay, const char* who) {
  if (e.k == Emisor::Nadie) return false;        // la central sin nadie de la policia cerca: el mensaje corre por su red, pero aqui no suena
  if (interno(c)) k = Canal::Policial;
  if (delay > 0) {
    Pendiente* w = nullptr;
    for (Pendiente& q : cola_) if (!q.caso) w = &q;
    if (w) *w = {c, e, k, p, delay, who};
    return w;
  }
  Emisor q = e;
  V3 at;
  if (!resuelve(q, at)) return false;
  if (q.k != Emisor::Lejos && q.k != Emisor::Sala && flat(at, s_->cam.camera().eye) > 60) return false;
  return empieza(bancos.pick(c, q.perfil, rng_.u(), p <= Prio::Calle ? 150.f : 0.f), q, k, p, who) >= 0;
}
bool Dialogo::fija(const char* text, const char* who, int voice, const Emisor& e, Prio p, bool close, bool radio) {
  const int k = nueva(e, p);
  if (k < 0) return false;
  Habla& h = h_[k];
  h = Habla{};
  h.on = h.espera = true, h.e = e, h.who = who, h.canal = p >= Prio::Historia ? Canal::Historia : Canal::Jugador, h.prio = p, h.close = close, h.radio = radio, h.range = 34;
  snprintf(h.text, sizeof h.text, "%s", text);
  if (a_) h.p = a_->track(text, voice);
  if (!h.p.ms) ++sinVoz, sinVozTexto = text;
  h.total = h.p.ms ? (float)h.p.ms * .001f : 1.2f + .055f * (float)letras(text);
  ++stats.dichas;
  return true;
}
void Dialogo::corta(int k) {                     // la voz y el subtitulo, a la vez
  Habla& h = h_[k];
  if (!h.on) return;
  if (h.voz >= 0 && a_) a_->hush(h.voz);
  for (Rotulo& r : rotulo) if (r.on && r.habla == k) {
    if (r.t < r.dura) ++stats.cortados;
    r.oye = false, r.habla = -1, r.cortado = true, r.dura = fminf(r.dura, fmaxf(r.t + .15f, .6f));
  }
  gesto(h.e, 0);
  h.on = false;
}
void Dialogo::calla(Prio hasta) {
  for (int i = 0; i < kHablas; ++i) if (h_[i].on && h_[i].prio <= hasta) corta(i);
  for (Pendiente& q : cola_) if (q.p <= hasta) q.caso = 0;
  for (Charla& c : charla_) c.on = false;
  if (hasta >= Prio::Cine) { ++stats.silencios; for (Rotulo& r : rotulo) r = Rotulo{}; }
}
void Dialogo::solo(Prio p) { for (int i = 0; i < kHablas; ++i) if (h_[i].on && h_[i].prio == p) corta(i); }

// ---- Subtitulos -----------------------------------------------------------------------------------------------------------------
// Reparte el texto en partes de dos renglones, cortando donde respira la frase
static int partir(const char* s, int most, uint8_t cut[6]) {
  const int all = (int)strlen(s);
  int n = 0, at = 0;
  while (at < all && n < 5) {
    int i = at, letters = 0, last = -1, soft = -1;
    for (; i < all; ++i) {
      if ((s[i] & 0xC0) != 0x80 && ++letters > most) break;
      if (s[i] == ' ' && i > at) {
        soft = i;
        if (strchr(".!?;:,", s[i - 1]) && letters > most * 2 / 5) last = i;
      }
    }
    if (i >= all) break;
    const int c = last > 0 ? last : soft > 0 ? soft : i;
    cut[n++] = (uint8_t)(c > 255 ? 255 : c), at = c + 1;
  }
  return n + 1;
}
int partirPrueba(const char* s, uint8_t* cut) { return partir(s, 88, *(uint8_t(*)[6])cut); }
int Dialogo::Rotulo::parte() const {             // cada parte dura lo que ocupa
  const int all = (int)strlen(text);
  if (n <= 1 || !all) return 0;
  const float k = t / fmaxf(dura, .1f) * (float)all;
  int p = 0;
  while (p < n - 1 && k > (float)cut[p]) ++p;
  return p;
}
void Dialogo::rotula(int k) {                    // el unico sitio por el que algo llega a la pantalla
  const Habla& h = h_[k];
  if (!seEscribe(h.canal)) return;
  int at = -1;
  if (h.prio >= Prio::Historia) at = 0, rotulo[1] = Rotulo{};
  else {
    for (const Rotulo& r : rotulo) if (r.on && r.prio >= Prio::Historia) return;
    for (int i = 0; i < 2 && at < 0; ++i) if (!rotulo[i].on) at = i;
    if (at < 0) {                                // los dos ocupados: solo cede el que importa menos, y despues de haberse podido leer
      const int w = rotulo[0].prio != rotulo[1].prio ? (rotulo[0].prio < rotulo[1].prio ? 0 : 1) : rotulo[0].t > rotulo[1].t ? 0 : 1;
      if (rotulo[w].prio >= h.prio || rotulo[w].t < (h.prio >= Prio::Suceso ? .8f : kMin)) return;
      at = w, ++stats.cortados;
    }
  }
  Rotulo& r = rotulo[at];
  r = Rotulo{};
  memcpy(r.text, h.text, sizeof r.text);
  r.who = h.who, r.prio = h.prio, r.radio = h.radio, r.on = r.oye = true, r.habla = (int8_t)k, r.tinta = (uint8_t)(h.e.folk >= 0 ? h.e.folk & 1 : 0);
  r.n = (uint8_t)partir(r.text, grande ? 68 : 88, r.cut);
  r.dura = fmaxf(leer(r.text), h.total + .35f), r.t = h.t;
  if (!h_[k].sub) ++stats.escritas[(int)h.canal];
  h_[k].sub = true, ++stats.rotulos;
}
void Dialogo::draw(Art& art, bool big, bool back, bool film) const {
  const FontId f = big ? F_HEAD : F_TEXT;
  const float most = 214, line = art.line(f), row = line * 2 + 17;   // entre el minimapa y los botones
  float techo = 1e9f;                            // hasta donde llega el de abajo: si ocupa tres renglones, el otro sube
  for (int i = 0; i < 2; ++i) {
    const Rotulo& r = rotulo[i];
    if (!r.on) continue;
    char b[232];
    const int p = r.parte(), from = p ? r.cut[p - 1] + 1 : 0, to = p < r.n - 1 ? r.cut[p] : (int)strlen(r.text);
    snprintf(b, sizeof b, "%.*s", to - from, r.text + from);
    const int a = (int)(32 * fminf(1, fminf(r.t * 9 + .35f, (r.dura - r.t) * 6 + .2f)));
    // Con dos renglones, parecidos de largo: una palabra suelta debajo se lee peor
    const float all = art.width(b, f), full = art.wrap(0, 0, most, b, White, f, true, 32, true);
    float w = fminf(most, all);
    const float h = full;
    for (float k = all > most ? all / ceilf(all / most) + 6 : most; k < most; k += 10) {
      if (art.wrap(0, 0, k, b, White, f, true, 32, true) > full + .1f) continue;
      w = k;
      break;
    }
    const float y = fminf((film ? 210.f : 226.f) - (float)i * row, techo) - h, bw = fmaxf(w, r.who ? art.width(r.who) + 24 : 0);
    techo = y - (r.who ? 17 : 6);
    if (back && !film) art.round(200 - bw / 2 - 6, y - 3 - (r.who ? 11 : 0), bw + 12, h + 6 + (r.who ? 11 : 0), Night, a >= 32 ? 16 : a / 2);
    if (r.who) art.textC(200, y - 11, r.who, r.radio ? Teal : Coral, F_TEXT, a);
    if (r.radio) art.iconHalf(200 - art.width(r.who ? r.who : "") / 2 - 9, y - 5, I_PHONE, Teal);
    if (!back || film) art.wrap(200 - w / 2 + .9f, y + .9f, w + .5f, b, 0, f, true, a);   // sobre la caja oscura no hace falta sombra
    art.wrap(200 - w / 2, y, w + .5f, b, r.tinta && r.prio < Prio::Suceso ? Sand : White, f, true, a);
  }
}

// ---- Cada imagen ----------------------------------------------------------------------------------------------------------------
int Dialogo::vozMateo() const { return character(s_->edad == 0 ? "Mateo niño" : s_->edad == 1 ? "Mateo joven" : "Mateo").voice; }
void Dialogo::update(float dt, bool calle) {
  time_ += dt, bancos.ahora = time_;
  for (Hecho& q : hecho_) q.t = fmaxf(0, q.t - dt);
  for (Rotulo& r : rotulo) {
    if (!r.on) continue;
    r.t += dt;
    if (r.t >= r.dura && !r.oye) { if (r.habla >= -1 && r.dura >= kMin) stats.menos = fminf(stats.menos, r.t); r.on = false; }
    else if (r.t >= r.dura) r.dura = r.t + .05f;  // aun se oye: no se va antes que la voz
  }
  for (Pendiente& q : cola_) {
    if (!q.caso || (q.t -= dt) > 0) continue;
    bool wait = q.t > -3;                        // si aun esta diciendo lo anterior, espera un poco a que termine
    if (wait) {
      wait = false;
      for (const Habla& h : h_) wait |= h.on && (mismo(h.e, q.e) || (q.p >= Prio::Policia && h.prio == q.p && h.radio));
    }
    if (wait) continue;
    const Pendiente w = q;
    q.caso = 0;
    if (calle || w.p >= Prio::Suceso) dice(w.caso, w.e, w.k, w.p, 0, w.who);
  }
  const V3 ear = s_->cam.camera().eye;
  const bool car = s_->player.car() >= 0;
  int now = 0;
  for (int i = 0; i < kHablas; ++i) {
    Habla& h = h_[i];
    if (!h.on) continue;
    V3 at;
    if (!resuelve(h.e, at)) { corta(i); continue; }
    const float d = h.close ? 0 : flat(at, ear);
    if (d > h.range + 8) { corta(i); continue; }
    h.t += dt;
    if (h.espera) {
      const int k = a_ && h.p.ms ? a_->say(h.p, at, h.close, h.tono, h.radio, (int)h.prio, h.range, h.gain * (car && h.prio <= Prio::Trato && !h.close ? .6f : 1)) : -1;
      if (k >= 0) h.voz = k, h.espera = false, h.t = 0;
      else if (k == -1) { if (h.p.ms && a_ && !h.close) { h.on = false; continue; } h.espera = false, h.t = 0; }   // sin grabacion: al menos se lee
      else if (h.t > 1) { if (h.prio < Prio::Trato) { h.on = false, ++stats.sinSitio; continue; } h.espera = false, h.t = 0; }
      if (h.espera) continue;
    }
    if (!h.suena && (h.voz < 0 || a_->sounds(h.voz) || h.t > .5f || !a_->saying(h.voz))) {   // empieza a oirse: ahora sale el subtitulo
      h.suena = true, h.t = 0, ++stats.canal[(int)h.canal];
      rotula(i);
    }
    if (h.sub && h.total - h.t > .9f) {          // otra voz le quito el renglon y ya ha terminado: lo recupera
      bool on = false;
      for (const Rotulo& r : rotulo) on |= r.on && r.habla == i;
      if (!on && (!rotulo[0].on || !rotulo[1].on)) rotula(i);
    }
    ++now;
    if (h.voz >= 0) a_->moveVoice(h.voz, at);
    const uint8_t m = h.voz >= 0 ? a_->mouth(h.voz) : h.suena ? (uint8_t)(1 + (int)(time_ * 9 + (float)i) % 4) : (uint8_t)0;
    if (h.e.k == Emisor::Peaton) s_->crowd.ped[h.e.id].face.mouth = m;
    else if (h.e.k == Emisor::Sala) s_->room[h.e.id].face.mouth = m;
    else if (h.e.k == Emisor::Heroe) s_->player.face.mouth = m;
    gesto(h.e, .35f);
    if (h.suena && (h.voz >= 0 ? !a_->saying(h.voz) : h.t >= h.total)) {
      h.on = false;
      for (Rotulo& r : rotulo) if (r.on && r.habla == i) r.oye = false, r.habla = -1;
      if (h.e.k == Emisor::Peaton) s_->crowd.ped[h.e.id].face.mouth = 0;
    }
  }
  stats.simultaneas = now > stats.simultaneas ? now : stats.simultaneas;
  conversacion(dt);
  if (!calle) { for (Charla& c : charla_) c.on = false; return; }
  charlas(dt), murmullos(dt), bocinas(dt), agentes(dt);
}

// Si el jugador se aleja o se va en coche, la conversacion ha terminado: la frase a medias se corta, y su texto con ella
void Dialogo::conversacion(float dt) {
  if (con_.k == Emisor::Nadie) return;
  V3 at;
  conT_ = habla(con_) ? 0 : conT_ + dt;
  const bool aqui = resuelve(con_, at) && s_->player.car() < 0 && s_->inside() < 0;
  if (aqui && flat(at, s_->player.p) < kCorro && conT_ < 6) return;
  for (int i = 0; i < kHablas; ++i) if (h_[i].on && h_[i].canal == Canal::Jugador && h_[i].prio == Prio::Heroe && mismo(h_[i].e, con_)) corta(i);
  con_ = Emisor{};
}
// ---- La calle -------------------------------------------------------------------------------------------------------------------
bool Dialogo::reciente(int f) const {
  for (const Hecho& q : hecho_) if (q.folk == f && q.t > 0) return true;
  return false;
}
void Dialogo::anota(int f, float t) {
  Hecho* w = hecho_;
  for (Hecho& q : hecho_) { if (q.folk == f) { q.t = fmaxf(q.t, t); return; } if (q.t < w->t) w = &q; }
  *w = {(int16_t)f, t};
}
Trato Dialogo::trato(int a, int b) const {
  switch (s_->crowd.folk.relation(a, b)) {
    case Bond::Partner: return Trato::Pareja;
    case Bond::Parent: case Bond::Child: case Bond::Sibling: case Bond::Grandparent: case Bond::Grandchild: case Bond::Relative: return Trato::Familia;
    case Bond::Coworker: return Trato::Trabajo;
    case Bond::None: return Trato::Todos;
    default: return Trato::Amigos;
  }
}
Lugar Dialogo::lugar(V3 p) const {
  const float h = s_->weather.hour();
  const int z = s_->world->zoneAt(p.x, p.z);
  if (s_->weather.rain() > .4f) return Lugar::Lluvia;
  if (z == WZ_PARK || z == WZ_FOREST || z == WZ_MOUNTAIN) return Lugar::Parque;
  if (z == WZ_BEACH && rng_.s & 1) return Lugar::Playa;
  if (h > 21 || h < 6) return Lugar::Noche;
  return Lugar::Calle;
}
void Dialogo::charlas(float dt) {
  const V3 ear = s_->cam.camera().eye;
  int on = 0;
  for (Charla& c : charla_) {
    if (!c.on) continue;
    ++on, c.t += dt;
    if (c.habla >= 0) {                          // espera a que acabe el turno
      if (h_[c.habla].on && h_[c.habla].prio == Prio::Charla) continue;
      c.habla = -1, c.gap = rng_.r(.12f, .5f);
    }
    if ((c.gap -= dt) > 0) continue;
    const Bancos::Toma t = bancos.turno(c.banco, c.dlg, c.turno, c.a.perfil, c.b.perfil);
    V3 at;
    Emisor& e = t && t.f->lado ? c.b : c.a;
    const int k = t && resuelve(e, at) && flat(at, ear) < 30 ? empieza(t, e, Canal::Vecinos, Prio::Charla, nullptr) : -1;
    if (k < 0) {                                 // se ha terminado, o se han alejado
      c.on = false, buscaT_ = fmaxf(buscaT_, rng_.r(3.5f, 8));   // un respiro antes de la siguiente
      const float rest = rng_.r(20, 50);
      anota(c.a.folk, rest), anota(c.b.folk, rest);
      continue;
    }
    c.habla = k, ++c.turno, ++stats.turnos;
  }
  if ((buscaT_ -= dt) > 0) return;
  buscaT_ = on ? rng_.r(4, 8) : rng_.r(.8f, 2);
  if (on >= 2 || hablando(Prio::Suceso) || (s_->player.car() >= 0 && fabsf(s_->player.speed()) > 6)) return;
  // La pareja mas cercana de quienes ya estan juntos
  const Crowd& C = s_->crowd;
  Emisor A, B;
  float bd = on ? 13.f : 19.f;                   // la segunda, solo si esta al lado
  auto prueba = [&](const Emisor& a, const Emisor& b, V3 p) {
    const float d = flat(p, ear) + rng_.r(0, 5);
    if (d >= bd || a.folk < 0 || b.folk < 0 || reciente(a.folk) || reciente(b.folk) || habla(a) || habla(b)) return;
    for (const Charla& c : charla_) if (c.on && (c.a.folk == a.folk || c.b.folk == a.folk || c.a.folk == b.folk || c.b.folk == b.folk)) return;
    bd = d, A = a, B = b;
  };
  auto quieto = [](const Ped& p) { return p.on && p.role == Role::Civil && p.folk >= 0 && p.foe == kNobody && p.calm() && p.st != PedDo::Dodge && !p.jog; };
  for (int i = 0; i < Crowd::kMax; ++i) {
    const Ped& p = C.ped[i];
    if (!quieto(p)) continue;
    if (p.lead >= 0 && p.rank == 1 && quieto(C.ped[p.lead])) { const bool first = rng_.u() & 1; prueba(peaton(first ? i : p.lead), peaton(first ? p.lead : i), p.p); }
    else if (p.st == PedDo::Talk && p.mate > i && quieto(C.ped[p.mate])) prueba(peaton(i), peaton(p.mate), p.p);
  }
  if (C.supplied())
    for (int i = 0; i < Multitud::kMax; ++i) {
      const auto& q = s_->multitud.g[i];
      if (q.folk < 0 || q.lead < 0 || q.rank != 1 || q.st == Multitud::St::Run || flat(q.p, ear) > bd) continue;
      const bool first = rng_.u() & 1;
      prueba(multitud(first ? i : q.lead), multitud(first ? q.lead : i), q.p);
    }
  if (A.k == Emisor::Nadie || A.folk == B.folk) return;
  V3 at;
  resuelve(A, at);
  int banco = 0, dlg = bancos.charla(trato(A.folk, B.folk), lugar(at), A.perfil, B.perfil, rng_.u(), banco, 240);
  if (!dlg) { const Emisor q = A; A = B, B = q; dlg = bancos.charla(trato(A.folk, B.folk), lugar(at), A.perfil, B.perfil, rng_.u(), banco, 240); }
  if (!dlg) { anota(A.folk, 6); return; }
  for (Charla& c : charla_) if (!c.on) { c = Charla{}; c.on = true, c.a = A, c.b = B, c.banco = banco, c.dlg = dlg, ++stats.charlas; break; }
}
static uint32_t motivo(int why) {
  switch (why) {
    case Multitud::Escaparate: return caso("escaparate");
    case Multitud::Autobus: return caso("esperar.bus");
    case Multitud::Telefono: return caso("telefono");
    case Multitud::Fila: return caso("esperar.fila");
    case Multitud::Publico: return caso("publico");
    case Multitud::Artista: return caso("artista");
    default: return 0;
  }
}
void Dialogo::murmullos(float dt) {
  if ((murmuraT_ -= dt) > 0) return;
  murmuraT_ = rng_.r(3, 8);
  if (hablando(Prio::Suceso) || (s_->player.car() >= 0 && fabsf(s_->player.speed()) > 4)) return;
  const V3 ear = s_->cam.camera().eye;
  const Crowd& C = s_->crowd;
  // Alguien al azar de los que tiene cerca, y lo que le toca decir por lo que esta haciendo
  Emisor E;
  uint32_t que = 0;
  int n = 0;
  const float hour = s_->weather.hour();
  auto cand = [&](const Emisor& e, uint32_t c) { if (c && e.k != Emisor::Nadie && !habla(e) && !reciente(e.folk) && rng_.i(++n) == 0) E = e, que = c; };
  auto ambiente = [&](V3 p) -> uint32_t {        // de lo que habla cualquiera
    const uint32_t r = rng_.u() % 100;
    switch (lugar(p)) {
      case Lugar::Lluvia: return r < 45 ? caso("lluvia") : 0;
      case Lugar::Playa: return r < 40 ? caso("playa") : 0;
      case Lugar::Parque: return r < 35 ? caso("parque") : 0;
      case Lugar::Noche: return r < 22 ? caso("noche") : 0;
      default: return r < 5 && hour > 11 && hour < 17 ? caso("calor") : 0;
    }
  };
  for (int i = 0; i < Crowd::kMax; ++i) {
    const Ped& p = C.ped[i];
    if (!p.on || p.folk < 0 || p.role != Role::Civil || !p.calm() || p.foe != kNobody || flat(p.p, ear) > 14) continue;
    const bool nino = p.party && p.lead >= 0 && C.ped[p.lead].on && trato(p.folk, C.ped[p.lead].folk) == Trato::Familia;
    cand(peaton(i), p.why && p.why != Multitud::Suelo ? motivo(p.why) : p.gear == G_PHONE && (p.st == PedDo::Idle || p.st == PedDo::Roam) ? caso("telefono") : p.st == PedDo::Idle && p.waited && !p.party ? caso("esperar.alguien") : p.st == PedDo::BusWait ? caso("esperar.bus") : (p.st == PedDo::WaitCross || p.st == PedDo::Cross) ? (nino ? caso("familia.cuida") : p.st == PedDo::WaitCross && rng_.f() < .4f ? caso("esperar") : 0) : ambiente(p.p));
  }
  if (C.supplied())
    for (int i = 0; i < Multitud::kMax; ++i) {
      const auto& q = s_->multitud.g[i];
      if (q.folk < 0 || flat(q.p, ear) > 16) continue;
      cand(multitud(i), q.st == Multitud::St::Stand ? motivo(q.why) : q.st == Multitud::St::Wait ? caso("esperar") : q.st == Multitud::St::Run ? 0 : ambiente(q.p));
    }
  if (int a, b; s_->multitud.hola(a, b)) {        // dos conocidos que se cruzan
    const Emisor x = multitud(a), y = multitud(b);
    if (x.k != Emisor::Nadie && y.k != Emisor::Nadie && flat(s_->multitud.g[a].p, ear) < 24 && dice(caso("saludo.amigo"), x, Canal::Vecinos, Prio::Calle)) dice(caso("saludo.respuesta"), y, Canal::Vecinos, Prio::Calle, 1.3f);
  }
  if (que && dice(que, E, Canal::Vecinos, Prio::Calle)) anota(E.folk, que == caso("telefono") ? rng_.r(4, 9) : rng_.r(14, 40));
}
// Algo grave acaba de pasar: gritan los mas cercanos, y un momento despues alguien lo comenta
void Dialogo::suceso(V3 at, float radius) {
  if (time_ - sucesoT_ < 3) return;
  sucesoT_ = time_;
  const V3 ear = s_->cam.camera().eye;
  const Crowd& C = s_->crowd;
  Emisor e[4];
  float d[4] = {1e9f, 1e9f, 1e9f, 1e9f};
  auto cand = [&](const Emisor& q, V3 p) {
    if (q.folk < 0 || flat(p, at) > radius || flat(p, ear) > 30) return;
    const float k = flat(p, ear) + rng_.r(0, 9);
    for (int i = 0; i < 4; ++i) if (k < d[i]) { for (int j = 3; j > i; --j) d[j] = d[j - 1], e[j] = e[j - 1]; d[i] = k, e[i] = q; return; }
  };
  for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& p = C.ped[i]; p.up() && p.role == Role::Civil && p.st != PedDo::Scripted && p.foe == kNobody) cand(peaton(i), p.p);
  if (C.supplied()) for (int i = 0; i < Multitud::kMax; ++i) if (const auto& q = s_->multitud.g[i]; q.folk >= 0) cand(multitud(i), q.p);
  dice(caso("susto"), e[0], Canal::Calle, Prio::Trato, rng_.r(.15f, .4f)), dice(rng_.f() < .5f ? caso("susto") : caso("huida"), e[1], Canal::Calle, Prio::Trato, rng_.r(.8f, 1.5f));
  dice(golpe ? caso("testigo.choque") : caso("testigo"), e[2], Canal::Calle, Prio::Calle, rng_.r(3.2f, 4.6f)), dice(caso("llama"), e[3], Canal::Calle, Prio::Calle, rng_.r(5.5f, 7));
  if (golpe) if (const int cop = s_->crime.police.nearest(at, 30); cop >= 0) dice(caso("poli.accidente"), peaton(cop), Canal::Calle, Prio::Policia, 2.6f, "Policía"), dice(caso("radio.herido"), peaton(cop), Canal::Policial, Prio::Policia, 6, "Policía");
  golpe = false;
}
Emisor Dialogo::cercano(V3 at, float r, int menos) const {
  Emisor e;
  for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& p = s_->crowd.ped[i]; p.up() && p.role == Role::Civil && p.folk >= 0 && p.folk != menos && p.foe == kNobody && p.st != PedDo::Scripted) if (const float d = flat(p.p, at); d < r && !habla(peaton(i))) r = d, e = peaton(i);
  if (s_->crowd.supplied()) for (int i = 0; i < Multitud::kMax; ++i) if (const auto& q = s_->multitud.g[i]; q.folk >= 0 && q.folk != menos) if (const float d = flat(q.p, at); d < r) r = d, e = multitud(i);
  return e;
}
// Conductores que pierden la paciencia con el jugador delante
void Dialogo::bocinas(float dt) {
  if ((bocinaT_ -= dt) > 0) return;
  bocinaT_ = .6f;
  const V3 P = s_->player.pos();
  for (int i = 0; i < Vehicles::kMax; ++i) {
    const Vehicle& c = s_->cars[i];
    const Driver& d = s_->traffic.driver(i);
    if (c.mode != CarMode::Rail || !c.driver || c.police || !d.on || i == s_->player.car() || d.blocked < 3 || !c.horn) continue;
    const V3 r = P - c.p;
    const float al = r.x * sinF(c.yaw) + r.z * cosF(c.yaw);
    if (al < 0 || al > 11 || fabsf(r.x * cosF(c.yaw) - r.z * sinF(c.yaw)) > 2.2f) continue;   // lo tiene justo delante
    if (dice(s_->player.car() >= 0 ? caso("bocina") : caso("atraviesa"), conductor(i), Canal::Calle, Prio::Trato)) { bocinaT_ = rng_.r(5, 10); return; }
  }
}
void Dialogo::agentes(float dt) {
  CrimeSystem& K = s_->crime;
  const int stars = K.wanted.stars();
  const V3 P = s_->player.pos();
  agenteT_ -= dt, radioT_ -= dt;
  const bool caza = K.wanted.phase == Wanted::Phase::Pursuit;
  if (agenteT_ > 0 && (radioT_ > 0 || !stars)) return;
  int a = -1, b = -1;
  float da = 36;
  for (int i = 0; i < Crowd::kMax; ++i) if (K.police.officer(i) && s_->crowd.ped[i].up()) if (const float d = flat(s_->crowd.ped[i].p, P); d < da) da = d, a = i;
  for (int i = 0; i < Crowd::kMax && a >= 0; ++i) if (i != a && K.police.officer(i) && s_->crowd.ped[i].up() && flat(s_->crowd.ped[i].p, s_->crowd.ped[a].p) < 14) b = i;
  int patrulla = -1;
  float dp = 40;
  for (int i = 0; i < Vehicles::kMax; ++i) if (const Vehicle& c = s_->cars[i]; c.mode != CarMode::None && c.police && c.driver) if (const float d = flat(c.p, P); d < dp) dp = d, patrulla = i;
  if (K.holds()) return;                         // con el detenido, cada frase llega cuando toca
  if (stars && radioT_ <= 0) {                   // la radio: piden apoyo, y la central contesta
    radioT_ = rng_.r(11, 19);
    const Emisor e = a >= 0 ? peaton(a) : patrulla >= 0 ? conductor(patrulla) : Emisor{};
    // Se oye lo que de verdad acaban de decirse por su red (game/crime/radio), si hay alguien cerca para oirlo
    Parte q;
    const bool hay = K.police.red.porDecir(q);
    const uint32_t c = !caza || (hay && q.que == Parte::Perdido) ? caso("radio.perdido") : (hay && q.que == Parte::Apoyo) || rng_.f() < .3f ? caso("radio.pide") : (hay ? q.coche : s_->player.car() >= 0) ? caso("radio.coche") : caso("radio.pie");
    if (e.k != Emisor::Nadie && dice(c, e, Canal::Policial, Prio::Policia, 0, "Policía")) dice(caza ? caso("central.responde") : caso("central.busca"), central(), Canal::Policial, Prio::Policia, 3.4f, "Central");
    return;
  }
  if (agenteT_ > 0) return;
  agenteT_ = stars ? rng_.r(3.2f, 5.6f) : rng_.r(8, 18);
  if (hablando(Prio::Policia)) { agenteT_ = 1; return; }
  if (a < 0) {
    if (stars && patrulla >= 0 && caza && s_->player.car() >= 0) dice(K.robado() ? caso("poli.robo") : caso("poli.alto.firme"), conductor(patrulla), Canal::Calle, Prio::Policia, 0, "Policía");
    return;
  }
  const Emisor A = peaton(a);
  if (!stars) {
    if (b >= 0 && rng_.f() < .55f) { if (dice(rng_.f() < .6f ? caso("poli.charla") : caso("poli.sospecha"), A, Canal::Policial, Prio::Policia, 0, "Policía")) dice(caso("poli.charla.responde"), peaton(b), Canal::Policial, Prio::Policia, 2.6f, "Policía"); return; }
    // A la gente que pasa, que tambien le contesta
    int who = -1;
    float d = 6;
    for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& p = s_->crowd.ped[i]; p.on && p.role == Role::Civil && p.folk >= 0 && p.calm() && flat(p.p, s_->crowd.ped[a].p) < d) d = flat(p.p, s_->crowd.ped[a].p), who = i;
    const float hora = s_->weather.hour();
    if (dice(hora > 21 || hora < 5 ? caso("poli.noche") : caso("poli.calma"), A, Canal::Calle, Prio::Policia, 0, "Policía") && who >= 0) dice(caso("ciudadano.policia"), peaton(who), Canal::Calle, Prio::Trato, 2.3f), s_->crowd.ped[a].gaze = 0;
    return;
  }
  const bool foot = s_->player.car() < 0;
  if (!caza || !foot || da > 30) fase_ = 0;
  if (!caza) {                                   // no saben donde esta
    if (dice(rng_.f() < .6f ? caso("poli.pierde") : caso("poli.companero"), A, Canal::Policial, Prio::Policia, 0, "Policía") && b >= 0) dice(caso("poli.companero.responde"), peaton(b), Canal::Policial, Prio::Policia, 2.4f, "Policía");
  } else if (foot && da < 15) {                  // cara a cara: ordenes, y entre medias al companero y a los curiosos
    static constexpr uint32_t K[3][6] = {{caso("poli.alto"), caso("poli.alto"), caso("poli.companero"), caso("poli.alto.firme"), caso("poli.gente"), caso("poli.manos")},
                                         {caso("poli.alto.firme"), caso("poli.manos"), caso("poli.companero"), caso("poli.alto.firme"), caso("poli.gente"), caso("poli.ultimo")},
                                         {caso("poli.ultimo"), caso("poli.manos"), caso("poli.alto.firme"), caso("poli.companero"), caso("poli.ultimo"), caso("poli.gente")}};
    const uint32_t q = K[stars == 1 ? 0 : stars < 4 ? 1 : 2][fase_++ % 6];
    if (dice(q, A, Canal::Calle, Prio::Policia, 0, s_->crowd.ped[a].role == Role::Special ? "Unidad especial" : "Policía") && q == caso("poli.companero") && b >= 0) dice(caso("poli.companero.responde"), peaton(b), Canal::Policial, Prio::Policia, 1.9f, "Policía");
    agenteT_ += .5f * (float)(fase_ < 8 ? fase_ : 8);   // cuanto mas dura, menos insisten
  }
  else if (foot) {
    if (dice(rng_.f() < .6f ? caso("poli.persigue") : caso("poli.companero"), A, Canal::Policial, Prio::Policia, 0, "Policía") && b >= 0 && rng_.f() < .6f) dice(caso("poli.companero.responde"), peaton(b), Canal::Policial, Prio::Policia, 1.9f, "Policía");
  } else
    dice(K.robado() ? caso("poli.robo") : rng_.f() < .4f ? caso("poli.gente") : caso("poli.alto.firme"), A, Canal::Calle, Prio::Policia, 0, "Policía");
}
}  // namespace gp4
