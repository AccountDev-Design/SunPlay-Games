// Lo que se dice y lo que se lee: la voz y su subtitulo empiezan juntos, el subtitulo se puede leer, nadie pisa a nadie, y las frases no
// se repiten. Se juega con el juego completo y sonido de verdad.
//   prueba_dialogos RAIZ [parte] [CARPETA de imagenes y sonido]
#include <map>
#include <set>
#include "consola.h"
namespace gp4 { int partirPrueba(const char*, uint8_t*); }
static int gFail = 0;
static bool gVer = false;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0, double d = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c, d);
  printf("  %-4s %-66s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
struct Oido {                                    // mira cada imagen lo que se oye y lo que se lee
  Consola& C;
  Dialogo& D;
  struct Linea { std::string text; float t = 0; bool on = false, cortado = false; Prio prio = Prio::Charla; } r[2];
  struct Voz { bool on = false, sub = false; std::string text; float t = 0; Prio prio = Prio::Charla; } h[Dialogo::kHablas];
  int leidas = 0, cortas = 0, tarde = 0, antes = 0, solapes = 0, repes = 0, oidas = 0, mudas = 0, dobles = 0;
  float menos = 99, now = 0;
  std::map<std::string, float> cuando;
  std::set<std::string> textos;
  std::vector<std::string> diario;
  explicit Oido(Consola& c) : C(c), D(c.g.s->dialogo) { sil_ = D.stats.silencios; }
  void mira() {
    now += 1 / 30.f;
    int vivas = 0;
    for (int i = 0; i < Dialogo::kHablas; ++i) {
      const auto& q = D.h_[i];
      Voz& v = h[i];
      if (v.on && (!q.on || v.text != q.text)) v = Voz{};
      if (q.on && q.suena) {
        if (!v.on) {
          v.on = true, v.text = q.text, v.t = 0, v.prio = q.prio, ++oidas;
          if (const auto it = cuando.find(v.text); it != cuando.end() && now - it->second < 90 && q.prio < Prio::Policia) { ++repes; if (gVer) printf("     repite a los %.0f s: %s\n", now - it->second, q.text); }
          cuando[v.text] = now, textos.insert(v.text);
          char b[300];
          snprintf(b, sizeof b, "%6.1f  p%d %s%s", now, (int)q.prio, q.who ? (std::string(q.who) + ": ").c_str() : "", q.text);
          diario.push_back(b);
          if (gVer) puts(b);
          if (q.voz < 0) ++mudas;
        }
        v.t += 1 / 30.f, ++vivas;
      }
    }
    for (int i = 0; i < 2; ++i) {
      const auto& q = D.rotulo[i];
      Linea& l = r[i];
      if (l.on && (!q.on || l.text != q.text || q.t < l.t - .05f)) {   // ha terminado
        const float need = fminf(Dialogo::leer(l.text.c_str()), 99);
        bool mas = D.stats.silencios != sil_;    // lo ha quitado algo que importa mas, o alguien lo ha interrumpido
        for (const auto& k : D.rotulo) mas |= k.on && k.prio > l.prio;
        if (l.t < need - .1f && !mas && !l.cortado) { ++cortas; printf("     corto (%.2f de %.2f s): %s\n", l.t, need, l.text.c_str()); }
        menos = fminf(menos, l.cortado || mas ? menos : l.t), ++leidas, cortadas += l.cortado || mas;
        l = Linea{};
      }
      if (q.on) {
        if (!l.on) {
          l = Linea{}, l.on = true, l.text = q.text, l.prio = q.prio;
          bool suena = false;
          for (const auto& k : D.h_) suena |= k.on && k.suena && !strcmp(k.text, q.text);
          antes += !suena;
        }
        l.t = q.t, l.cortado = q.cortado;
      }
    }
    for (int i = 0; i < Dialogo::kHablas; ++i) {  // mientras se oye de cerca, se tiene que poder leer
      const auto& q = D.h_[i];
      if (!q.on || !q.suena || q.t < .1f) continue;
      bool on = false;
      for (const auto& k : D.rotulo) on |= k.on && k.habla == i;
      h[i].sub |= on;
      if (h[i].sub && !on && q.total - q.t > 1) { bool mas = false; for (const auto& k : D.rotulo) mas |= k.on && k.prio > q.prio; tarde += !mas; }
    }
    sil_ = D.stats.silencios;
    solapes += D.rotulo[0].on && D.rotulo[1].on && !strcmp(D.rotulo[0].text, D.rotulo[1].text);
    dobles += D.rotulo[0].on && D.rotulo[1].on;
  }
  int cortadas = 0, sil_ = 0;
  void frame(const Input& in, bool draw = false) { C.frame(in, draw), mira(); }
  void espera(float sec, bool draw = false) { for (int i = 0; i < (int)(sec * 30); ++i) frame({}, draw || i % 10 == 0); }
  void resumen(const char* que) {
    printf("  %s: %d frases oidas (%d distintas), %d subtitulos, el mas breve %.2f s; %d interrumpidos\n", que, oidas, (int)textos.size(), leidas, menos > 90 ? 0 : menos, cortadas);
    check(!cortas, "ningun subtitulo se va antes de poder leerlo", "%.0f", cortas);
    check(!antes && !tarde, "el subtitulo sale con la voz y no se va antes que ella", "%.0f sin voz, %.0f imagenes sin subtitulo", antes, tarde);
    check(!solapes, "no hay dos subtitulos iguales a la vez", "%.0f", solapes);
  }
};
static const char* gDir = nullptr;
static void foto(Consola& C, const char* name) {
  if (!gDir) return;
  char b[200];
  snprintf(b, sizeof b, "%s/%s.ppm", gDir, name), C.shot(b);
}
static void lugar(Consola& C, V3 p, float yaw, float hour, int seed = 3) {
  Game& g = C.g;
  g.newGame(), g.mis->reset(), g.go(Screen::Play);
  g.mis->abort(""), g.mis->giveUp(), g.mis->reset(), g.s->edad = 2, g.s->crece(2);
  g.s->start({p.x, vi::mundo->farTerrain(p.x, p.z) + 2, p.z}, yaw, hour, seed);
  g.s->weather.setSky(Sky::Clear, 9), g.s->weather.snap();
  C.settle();
}
static void wav(const std::vector<int16_t>& v, const char* name) {
  if (!gDir) return;
  char b[200];
  snprintf(b, sizeof b, "%s/%s.wav", gDir, name);
  FILE* f = fopen(b, "wb");
  const uint32_t n = (uint32_t)v.size() * 2, h[11] = {0x46464952, 36 + n, 0x45564157, 0x20746D66, 16, 1 | 1 << 16, 22050, 44100, 2 | 16 << 16, 0x61746164, n};
  fwrite(h, 1, 44, f), fwrite(v.data(), 2, v.size(), f), fclose(f);
}
static void calle(Consola& C) {
  puts("Tres paseos de tres minutos por San Carlos");
  Session& s = *C.g.s;
  float charlas = 0, turnos = 0, repes = 0, oidas = 0;
  for (int semilla : {3, 4, 5, 6, 7, 8}) {                // en uno solo manda demasiado con quien se tropieza: con doce semillas salen de 3 a 13 charlas, y 7 de media
    lugar(C, antes(2996, 231, 14220), 0, 12, semilla);
    Oido O(C);
    std::vector<int16_t> pcm;
    C.sink = &pcm;
    const auto t0 = s.dialogo.stats;
    int fotos = semilla == 3 ? 0 : 3;
    for (int f = 0; f < 30 * 180; ++f) {
      Input in;
      if ((f / 240) % 4 == 1) in.held |= 1u << A_FORWARD;
      if (f % 300 == 299) s.cam.yaw += .9f;
      O.frame(in, f % 6 == 0);
      if (fotos < 3 && s.dialogo.rotulo[0].on && s.dialogo.rotulo[0].t > .7f && f > 600 * (fotos + 1)) C.frame({}, true), foto(C, fotos == 0 ? "calle0" : fotos == 1 ? "calle1" : "calle2"), ++fotos;
    }
    C.sink = nullptr;
    if (semilla == 3) wav(pcm, "calle");
    O.resumen("calle");
    const auto& t = s.dialogo.stats;
    charlas += (float)(t.charlas - t0.charlas) / 6, turnos += (float)(t.turnos - t0.turnos) / 6, repes += (float)O.repes, oidas += (float)O.oidas;
    check(!O.mudas, "todo tiene su grabacion", "%.0f sin ella", O.mudas);
    double e = 0;
    int sat = 0;
    for (int16_t q : pcm) e += (double)q * q, sat += q > 32600 || q < -32600;
    check(sat < (int)pcm.size() / 2000, "la mezcla no satura", "%.0f muestras de %.0f; nivel %.0f", sat, (double)pcm.size(), sqrt(e / (double)pcm.size()));
  }
  check(charlas >= 5 && turnos >= 13, "la gente conversa", "%.1f conversaciones y %.0f turnos por paseo", charlas, turnos);
  check(repes <= oidas / 12, "sin frases repetidas en minuto y medio", "%.0f de %.0f", repes, oidas);
}
static void robo(Consola& C) {
  puts("Quitarle el coche a alguien");
  Session& s = *C.g.s;
  std::set<std::string> abre, todo;
  int tries = 0, done = 0, habla = 0, sube = 0, arranca = 0, testigos = 0, cortas = 0, tarde = 0;
  for (int seed = 0; seed < 8; ++seed) {
    lugar(C, antes(2996, 231, 14220), 0, 12, 40 + seed);
    int c = -1;
    for (int i = 0; i < 1500 && c < 0; ++i) {
      C.frame({}, i % 10 == 0);
      for (int k = 0; k < Vehicles::kMax; ++k)
        if (s.cars[k].mode == CarMode::Rail && s.cars[k].driver && !s.cars[k].police && s.cars[k].kind != CarKind::Bus && s.cars[k].kind != CarKind::Moto && flat(s.cars[k].p, s.player.p) < 60) c = k;
    }
    if (c < 0) continue;
    s.traffic.driver(c).pause = 60;
    C.wait(3);
    s.player.p = s.cars.door(c) + s.cars[c].side() * 1.0f;
    s.cam.reset(s.player.target()), s.cam.yaw = s.cars[c].yaw - .6f;
    C.wait(.2f);
    Oido O(C);
    if (!s.crime.startJack(c)) continue;
    ++tries;
    const size_t from = O.diario.size();
    int shots = 0;
    for (int i = 0; i < 400 && !s.player.driving(); ++i) {
      Input in;
      if (i % 20 == 0) in.pressed = 1u << A_USE;
      O.frame(in, true);
      if (seed < 3 && shots < 2 && s.dialogo.rotulo[0].on && s.dialogo.rotulo[0].t > .5f + shots) { char b[20]; snprintf(b, sizeof b, "robo%d%c", seed, 'a' + shots++); foto(C, b); }
      if (s.player.state == PState::Foot && i > 30) break;
    }
    done += s.player.driving();
    const bool mio = s.player.driving();
    for (int i = 0; i < 30 * 14; ++i) { Input in; if (mio && i > 60 && i < 200) in.held = 1u << A_FORWARD; O.frame(in, i % 5 == 0); }
    printf("   semilla %d (%s)\n", seed, mio ? "se lleva el coche" : "no lo consigue");
    int n = 0;
    for (size_t i = from; i < O.diario.size(); ++i) { const std::string& q = O.diario[i]; printf("     %s\n", q.c_str()); n += q.find("Conductor:") != std::string::npos; testigos += q.find("Conductor:") == std::string::npos && q.find(" p2 ") != std::string::npos; }
    habla += n >= 2, sube += s.crime.stats.jacks > 0 && n >= 3, arranca += n >= 4, cortas += O.cortas, tarde += O.tarde;
    for (const std::string& q : O.textos) todo.insert(q);
  }
  check(tries >= 6 && habla == tries, "el conductor no se queda callado", "%.0f robos, %.0f con dos frases o mas, %.0f con tres, %.0f con cuatro", tries, habla, sube, arranca);
  check((int)todo.size() > tries * 3, "cada uno reacciona a su manera", "%.0f frases distintas", (double)todo.size());
  check(!cortas && !tarde, "los subtitulos se pueden leer", "%.0f cortos, %.0f sin subtitulo", cortas, tarde);
  (void)testigos, (void)done;
}
static void policia(Consola& C) {
  puts("La policia: perseguido a pie, escondido y en calma");
  Session& s = *C.g.s;
  lugar(C, antes(2996, 231, 14220), 0, 22, 9);
  if (gVer) printf("pantalla %d, frames %d, moving %d ready %d stream.failed %d wanted.on %d\n", (int)C.g.screen, C.frames, s.moving(), s.ready(), s.stream.failed(), s.crime.on);
  Oido O(C);
  s.crime.wanted.set(2, s.player.pos());
  int radio = 0, fotos = 0;
  for (int f = 0; f < 30 * 150; ++f) {
    Input in;
    s.player.health = 100, s.crime.grab = 0, s.grace = 1;
    if (f % 300 < 200) in.held = 1u << A_FORWARD | 1u << A_RUN;
    if (f % 200 == 199) s.cam.yaw += 1.2f;
    if (!s.crime.wanted.stars()) s.crime.wanted.set(2, s.player.pos());
    if (gVer && f % 300 == 0) printf("   f %d pantalla %d estado %d p %.0f %.0f gente %d/%d coches %d/%d estrellas %d agentes %d hablas %d unidades %d multitud %d t %.1f hora %.2f policia a %.0f m, fase %d\n", f, (int)C.g.screen, (int)s.player.state, s.player.p.x, s.player.p.z, s.crowd.stats.active, s.crowd.limit, s.traffic.stats.active, s.traffic.limit, s.crime.wanted.stars(), s.crime.police.stats.officers, s.dialogo.stats.dichas, s.crime.police.stats.units, s.multitud.stats.all, s.time, s.weather.hour(), s.crime.police.closest(), (int)s.crime.wanted.phase);
    O.frame(in, f % 6 == 0);
    if (fotos < 2 && s.dialogo.rotulo[0].on && s.dialogo.rotulo[0].prio == Prio::Policia && s.dialogo.rotulo[0].t > .5f && f > 300 + 500 * fotos) C.frame({}, true), foto(C, fotos++ ? "policia1" : "policia0");
  }
  int poli = 0;
  for (const std::string& q : O.diario) poli += q.find("Policía:") != std::string::npos, radio += q.find("Central:") != std::string::npos;
  O.resumen("policia");
  check(poli >= 7 && radio >= 1, "dan ordenes, hablan entre ellos y con la central", "%.0f y %.0f", poli, radio);
  for (const std::string& q : O.diario) if (q.find("Polic") != std::string::npos || q.find("Central") != std::string::npos) printf("     %s\n", q.c_str());
}
static void historia(Consola& C) {
  puts("La historia no la pisa nadie");
  Game& g = C.g;
  Session& s = *g.s;
  lugar(C, antes(2996, 231, 14220), 0, 12, 5);
  Oido O(C);
  O.espera(20);
  // Una frase larga de la historia en medio de la calle
  static const char* const L = "¿Mateo Salazar? Soy Valeria. Colegio Fe y Alegría, tercera fila. Me copiabas en matemática.";
  g.mis->line = L, g.mis->speaker = "Valeria", g.mis->speakerPed = -1, g.mis->lineNew = true;   // como lo hace una mision
  O.frame({});
  const float dura = g.mis->lineT;
  check(fabsf(dura - (g.audio.length(L, character("Valeria").voice) + .35f)) < .05f, "dura lo que su voz", "%.2f s", dura);
  int on = 0, n = 0, otros = 0;
  for (int f = 0; f < (int)(dura * 30) - 4; ++f) {
    g.mis->line = L, g.mis->speaker = "Valeria", g.mis->lineT = 9;
    O.frame({}, f % 6 == 0);
    if (f < 4) continue;
    ++n, on += s.dialogo.rotulo[0].on && !strcmp(s.dialogo.rotulo[0].text, L);
    for (const auto& h : s.dialogo.h_) otros += h.on && h.suena && h.t < .05f && h.prio < Prio::Suceso;
    s.crime.voz(caso("choque"), s.dialogo.heroe(), nullptr);
    s.dialogo.calla(Prio::Charla);
  }
  check(!s.dialogo.sinVoz, "con su grabacion de siempre");
  check(on == n, "su subtitulo no se quita", "%.0f de %.0f imagenes", on, n);
  check(!otros, "la calle no empieza a hablar encima", "%.0f", otros);
}
// ---- Lo que es de cada uno: privado, de la calle o para el jugador ----
static bool escrito(const Dialogo& D) { return D.rotulo[0].on || D.rotulo[1].on; }
static bool ajeno(const Dialogo& D) {            // hay algo en pantalla que no se le ha dicho al jugador
  for (const auto& r : D.rotulo) if (r.on && r.habla >= 0 && !seEscribe(D.h_[r.habla].canal)) return true;
  return false;
}
// Se le acerca, espera a que salga el icono de hablar y pulsa la tecla
static bool habla(Consola& C, Oido& O, int i, const char* foto_) {
  Session& s = *C.g.s;
  const Ped& p = s.crowd.ped[i];
  const uint32_t id = p.id;
  const V3 f{sinF(p.yaw), 0, cosF(p.yaw)};
  s.player.p = p.p + f * 1.25f, s.player.yaw = p.yaw + PI, s.cam.reset(s.player.target());
  s.cam.yaw = p.yaw + PI + .7f;
  int antes = 0;
  for (int k = 0; k < 20; ++k) O.frame({}, true), antes += escrito(s.dialogo);
  if (!p.on || p.id != id || s.prompt().what != Do::Talk) return false;
  const int quien = s.prompt().id;
  Input in;
  in.held = in.pressed = 1u << A_USE;
  O.frame(in, true);
  bool sale = false, voz = false, boca = false, va = false;
  int dura = 0;
  std::string text, who;
  for (int k = 0; k < 30 * 14; ++k) {
    O.frame({}, true);
    const auto& r = s.dialogo.rotulo[0];
    if (r.on) {
      if (!sale) text = r.text, who = r.who ? r.who : "";
      sale = true, ++dura;
      if (r.habla >= 0) voz |= s.dialogo.h_[r.habla].voz >= 0, boca |= s.crowd.ped[quien].face.mouth > 0;
      if (dura == 25 && foto_) foto(C, foto_);
    } else if (sale) { va = true; break; }
  }
  printf("     %s: %s (%.1f s)\n", who.c_str(), text.c_str(), dura / 30.f);
  check(!antes, "antes de hablarle no hay nada escrito");
  check(sale && voz && boca, "al pulsar la tecla contesta: voz, boca y subtitulo");
  check(va, "y al acabar desaparece");
  return sale;
}
static void privado(Consola& C) {
  Session& s = *C.g.s;
  Dialogo& D = s.dialogo;
  puts("Vecinos: hablan entre ellos sin que se escriba, y contestan si se les habla");
  lugar(C, antes(2996, 231, 14220), 0, 12);
  Oido O(C);
  const auto a = D.stats;
  int fuera = 0, en = 0;
  for (int f = 0; f < 30 * 90; ++f) { Input in; if (f % 400 == 399) s.cam.yaw += 1; O.frame(in, f % 6 == 0), en += escrito(D), fuera += ajeno(D); }
  const int c0 = (int)Canal::Vecinos, cC = (int)Canal::Calle;
  check(D.stats.charlas - a.charlas >= 3 && D.stats.canal[c0] - a.canal[c0] >= 12, "conversan", "%.0f conversaciones, %.0f frases entre ellos, %.0f en voz alta", D.stats.charlas - a.charlas, D.stats.canal[c0] - a.canal[c0], D.stats.canal[cC] - a.canal[cC]);
  check(!en && !fuera, "y no se escribe ni una", "%.0f imagenes con texto en minuto y medio", en);
  int done = 0;
  for (int vez = 0; vez < 40 && done < 2; ++vez) {
    int b = -1;
    float bd = 40;
    for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& p = s.crowd.ped[i]; p.on && p.role == Role::Civil && p.folk >= 0 && p.talkable && p.calm() && (p.st == PedDo::Walk || p.st == PedDo::Idle || p.st == PedDo::Talk) && flat(p.p, s.player.p) < bd) bd = flat(p.p, s.player.p), b = i;
    if (b >= 0 && habla(C, O, b, done ? nullptr : "habla_vecino")) ++done; else O.espera(.7f);
  }
  check(done == 2, "dos vecinos han contestado");
  // Alejarse a media frase
  bool corta = false;
  for (int vez = 0; vez < 40 && !corta; ++vez) {
    const int n = s.crowd.nearest(s.player.p, 12);
    if (n < 0 || s.crowd.ped[n].role != Role::Civil) { O.espera(.5f); continue; }
    s.player.p = s.crowd.ped[n].p + V3{sinF(s.crowd.ped[n].yaw), 0, cosF(s.crowd.ped[n].yaw)} * 1.2f;
    O.espera(.3f, true);
    if (s.prompt().what != Do::Talk) continue;
    Input in;
    in.held = in.pressed = 1u << A_USE;
    O.frame(in, true);
    for (int k = 0; k < 60 && !(escrito(D) && D.rotulo[0].t > .4f); ++k) O.frame({}, true);
    if (!escrito(D) || !D.conversando()) continue;
    s.player.p = s.player.p + V3{sinF(s.cam.yaw), 0, cosF(s.cam.yaw)} * 9.f;
    for (int k = 0; k < 24; ++k) O.frame({}, true);
    corta = !escrito(D) && !D.conversando();
    break;
  }
  check(corta, "si el jugador se va, la conversacion y su texto terminan");
  O.resumen("conversar");

  puts("Un agente de ronda");
  bool agente = false;
  lugar(C, antes(4423, 271, 12390), 0, 11, 5);
  Oido A(C);
  for (int vez = 0; vez < 90 && !agente; ++vez) {
    const int cop = s.crime.police.nearest(s.player.pos(), 70);
    if (cop >= 0 && s.crowd.ped[cop].st == PedDo::Walk && habla(C, A, cop, "habla_policia")) agente = true; else A.espera(1);
  }
  check(agente, "contesta cuando se le habla");

  puts("La emisora de la policia");
  lugar(C, antes(2996, 231, 14220), 0, 15, 9);
  Oido E(C);
  const auto p0 = D.stats;
  int texto = 0, seVen = 0, noSeVen = 0, falsos = 0, distinto = 0, turnos = 0;
  std::vector<float> visto(Crowd::kMax, 99.f), oido(Police::kUnits, 99.f);
  s.crime.wanted.set(3, s.player.pos());
  for (int f = 0; f < 30 * 150; ++f) {
    Input in;
    s.player.health = 100, s.crime.grab = 0, s.grace = 1;
    if (f % 300 < 220) in.held = 1u << A_FORWARD | 1u << A_RUN;
    if (f % 170 == 169) s.cam.yaw += 1.3f;
    if (!s.crime.wanted.stars()) s.crime.wanted.set(3, s.player.pos());
    E.frame(in, f % 6 == 0);
    texto += escrito(D);
    if (!s.crime.wanted.stars() || s.inside() >= 0) continue;
    // El minimapa solo puede ensenar lo que se ve o se oye: se comprueba por otro camino
    const V3 e = s.cam.camera().eye;
    auto ve = [&](V3 q, float r) { return flat(e, q) < 112 && C.g.gfx()->visible(q, r + .5f) && s.col.ray(e, q) > .96f; };
    const Police& P = s.crime.police;
    for (int i = 0; i < Crowd::kMax; ++i) {
      if (!P.officer(i)) { visto[(size_t)i] = 99; continue; }
      visto[(size_t)i] = ve(s.crowd.ped[i].p + V3{0, 1.5f, 0}, 1) ? 0 : visto[(size_t)i] + 1 / 30.f;
      (P.percibido(i) ? seVen : noSeVen) += 1, falsos += P.percibido(i) && visto[(size_t)i] > 1.9f;
      // Quien no lo ve no sabe donde esta: cree lo que le han dicho
      if (!P.red.loVe(i) && P.seen()) ++turnos, distinto += flat(P.red.cree(i, s.crime.wanted.known), s.player.pos()) > .4f;
    }
    for (int u = 0; u < Police::kUnits; ++u) {
      const Unit& q = P.unit[u];
      if (q.st == Unit::St::Free || q.car < 0) { oido[(size_t)u] = 99; continue; }
      const Vehicle& c = s.cars[q.car];
      oido[(size_t)u] = ((c.lights & CL_SIREN) && flat(e, c.p) < 97) || ve(c.p + V3{0, 1.4f, 0}, 2.5f) ? 0 : oido[(size_t)u] + 1 / 30.f;
      (P.percibida(u) ? seVen : noSeVen) += 1, falsos += P.percibida(u) && oido[(size_t)u] > 1.9f;
    }
  }
  const auto r1 = s.crime.police.red.stats;
  const int cP = (int)Canal::Policial;
  check(r1.partes > 60 && r1.recibidos > 100, "se pasan informacion por dentro", "%.0f mensajes, %.0f veces recibidos; %.0f veces lo han visto, %.0f lo han perdido", r1.partes, r1.recibidos, r1.porTipo[Parte::Visto], r1.porTipo[Parte::Perdido]);
  // Segun cuanto corra el jugador sale entre el 47 y el 60 %; si se filtrara donde esta, saldria 0
  check(turnos > 50 && distinto > turnos / 3, "quien no lo ve solo sabe lo que le cuentan", "%.0f de %.0f veces creia que estaba en otro sitio", distinto, turnos);
  check(D.stats.canal[cP] - p0.canal[cP] >= 5, "a quien este al lado le llegan sus voces", "%.0f frases suyas oidas, %.0f ordenes y gritos en la calle", D.stats.canal[cP] - p0.canal[cP], D.stats.canal[cC] - p0.canal[cC]);
  check(!texto, "y nada de eso se escribe", "%.0f imagenes con texto en dos minutos y medio", texto);
  check(!falsos && noSeVen > 100, "el minimapa solo ensena a los agentes que se ven o se oyen", "%.0f si, %.0f no, %.0f de mas", seVen, noSeVen, falsos);
  // Aunque alguien se equivoque y lo pida escrito
  s.crime.police.clear(), s.crime.wanted.clear(), D.calla(Prio::Cine);
  int cop = -1;
  for (int k = 0; k < 40 && cop < 0; ++k) { cop = s.crowd.agent(Role::Police, officerLook(12, false), s.player.p + V3{sinF(s.cam.yaw), 0, cosF(s.cam.yaw)} * 3.f, 0); if (cop < 0) E.frame({}); }
  const Emisor quien = D.peaton(cop);
  int mal = 0, son = 0;
  for (const char* k : {"radio.pie", "radio.pide", "poli.companero", "poli.sospecha", "poli.persigue", "poli.pierde", "poli.charla", "radio.robo"}) {
    D.calla(Prio::Cine);
    son += D.dice(caso(k), quien, Canal::Jugador, Prio::Policia, 0, "Policía");
    s.crime.wanted.clear(), s.crime.arrest = CrimeSystem::Arrest::None;
    for (int f = 0; f < 20; ++f) E.frame({}), mal += escrito(D) || ajeno(D);
  }
  check(son >= 6 && !mal, "ni aunque se pida: lo interno no tiene por donde salir", "%.0f frases, %.0f imagenes con texto", son, mal);
  D.calla(Prio::Cine);
  check(D.central().k == Emisor::Emisora, "la central se oye por el aparato del agente que hay al lado");
  s.crowd.drop(s.crowd.ped[cop]);
  for (int i = 0; i < Crowd::kMax; ++i) if (s.crime.police.officer(i)) s.crowd.drop(s.crowd.ped[i]);
  for (int i = 0; i < Vehicles::kMax; ++i) if (s.cars[i].police) s.cars[i].police = 0;
  check(D.central().k == Emisor::Nadie && !D.dice(caso("central.busca"), D.central(), Canal::Policial, Prio::Policia), "y sin nadie de la policia cerca, no se oye");
  int priv = 0;
  for (int k = 0; k < (int)Canal::Jugador; ++k) priv += D.stats.escritas[k];
  check(!priv, "en toda la prueba, ninguna frase privada o de la calle escrita", "%.0f; al jugador, %.0f", priv, D.stats.escritas[(int)Canal::Jugador]);
}
static void largos() {
  puts("Frases largas: por partes de dos renglones");
  Dialogo::Rotulo r;
  snprintf(r.text, sizeof r.text, "%s", "Está bien, está bien. Respira. Yo respiro. Todos respiramos. Y cuando terminemos de respirar, me explicas por qué hay un caimán en la piscina del señor Ortega, que ya van dos veces este mes.");
  r.dura = Dialogo::leer(r.text), r.on = true;
  r.n = (uint8_t)partirPrueba(r.text, r.cut);
  int last = -1, back = 0;
  float at = 0, least = 99;
  std::string all;
  for (r.t = 0; r.t < r.dura; r.t += 1 / 30.f) {
    const int p = r.parte();
    back += p < last;
    if (p != last) {
      if (last >= 0) least = fminf(least, r.t - at);
      at = r.t, last = p;
      const int from = p ? r.cut[p - 1] + 1 : 0, to = p < r.n - 1 ? r.cut[p] : (int)strlen(r.text);
      printf("     %.1f s: %.*s\n", r.t, to - from, r.text + from);
      all += std::string(r.text + from, (size_t)(to - from)) + (p < r.n - 1 ? " " : "");
    }
  }
  check(r.n >= 2 && last == r.n - 1 && !back && all == r.text, "se lee entera y en orden", "%.0f partes, la mas corta %.1f s", r.n, least);
}
int main(int n, char** v) {
  if (n < 2) return puts("prueba_dialogos RAIZ [parte] [CARPETA]"), 1;
  static Consola C(v[1]);
  const int part = n > 2 ? atoi(v[2]) : -1;
  gDir = n > 3 ? v[3] : nullptr, gVer = getenv("VER") != nullptr;
  if (!C.begin()) return puts("no arranca"), 1;
  if (C.g.screen == Screen::Fatal) return printf("no arranca: %s\n", C.g.error), 1;
  const Bancos& B = C.g.s->dialogo.bancos;
  printf("%d bancos de voces, %d grabaciones, %u KB de memoria\n", B.abiertos(), B.frases(), B.bytes / 1024);
  if (part < 0 || part == 0) calle(C);
  if (part < 0 || part == 1) robo(C);
  if (part < 0 || part == 2) policia(C);
  if (part < 0 || part == 3) historia(C);
  if (part < 0 || part == 4) largos();
  if (part < 0 || part == 5) privado(C);
  puts(gFail ? "MAL" : "Dialogos: bien");
  return gFail != 0;
}
