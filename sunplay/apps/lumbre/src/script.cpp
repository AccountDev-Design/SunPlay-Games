#include "script.h"
#include <cstdio>
namespace lb {
static inline float F(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static uint32_t whoHash(int w) { static uint32_t h[W_COUNT]; if (!h[0]) for (int i = 0; i < W_COUNT; ++i) h[i] = nameHash(kCast[i].id); return h[w]; }

static uint8_t* block(int i, uint32_t magic, const char** err) {
  CampHead h;
  *err = "campana.bin no es de esta versión";
  if (!host->read(false, "campana.bin", 0, &h, sizeof h) || h.magic != 0x3143424C || h.version != 1 || i > kEpisodes) return nullptr;
  uint8_t *z = (uint8_t*)host->big(h.ep[i].packed + 4), *o = (uint8_t*)host->big(h.ep[i].size + 4);
  *err = "no se puede leer campana.bin";
  const bool ok = z && o && host->read(false, "campana.bin", h.ep[i].ofs, z, h.ep[i].packed) && inflate(z, h.ep[i].packed, o, h.ep[i].size) && crc32(o, h.ep[i].size) == h.ep[i].crc && *(uint32_t*)o == magic;
  if (z) host->drop(z);
  if (!ok) { if (o) host->drop(o); return nullptr; }
  return *err = nullptr, o;
}
const char* Script::openBook() {
  const char* e = nullptr;
  if (!(book_ = block(kEpisodes, 0x4B4F4F42, &e))) return e;
  bh_ = (const BookHead*)book_, doc_ = (const BookDoc*)(book_ + bh_->oDoc), docs = (int)bh_->ndoc, names = (int)bh_->nname;
  return nullptr;
}
const char* Script::load(int n) {
  if (n == episode && ep_) return nullptr;
  const char* e = nullptr;
  uint8_t* b = block(n, 0x44495045, &e);
  if (!b) return e;
  if (ep_) host->drop(ep_);
  ep_ = b, eh_ = (const EpHead*)b, code_ = (const uint32_t*)(b + eh_->oCode), episode = n;
  return nullptr;
}
void Script::reset() {
  for (Thread& t : th_) t = Thread{};
  for (Thing& t : thing) t = Thing{};
  for (Zone& z : zone) z = Zone{};
  stage = Stage{}, stage.fade = 1, shot_ = ShotPlan{}, waveAt_ = 0;
}
uint32_t Script::find(uint32_t s) const { const EpScene* q = (const EpScene*)(ep_ + eh_->oScene); for (uint32_t i = 0; i < eh_->nscene; ++i) if (q[i].name == s) return q[i].pc; return 0xFFFFFFFF; }
Thread* Script::spawn(uint32_t s) {
  if (!s) return nullptr;
  const uint32_t pc = find(s);
  if (pc == 0xFFFFFFFF) return ++errors, nullptr;
  for (Thread& t : th_) if (t.on && t.scene == s) return &t;                   // la misma escena no corre dos veces a la vez
  for (Thread& t : th_) if (!t.on) return t = Thread{}, t.on = true, t.pc = pc, t.scene = s, &t;
  return ++errors, nullptr;
}
void Script::startEpisode() { stage.loading = false; spawn(nameHash("inicio")); }
bool Script::startPoint(int id) {
  const EpPoint* q = (const EpPoint*)(ep_ + eh_->oPoint);
  for (uint32_t i = 0; i < eh_->npoint; ++i) if ((int)q[i].id == id) { stage.loading = true; Thread& t = th_[0]; t = Thread{}, t.on = true, t.pc = q[i].pc, t.scene = 1; return true; }
  return false;
}
bool Script::target(uint32_t h, float dy, V3& o, float* yaw) const {
  for (const Person& q : cast->who) if (q.on && whoHash(q.who) == h) { o = cast->headOf(q) + V3{0, dy > -90 ? dy : 0, 0}; if (yaw) *yaw = q.yaw; return true; }
  for (const FoeInst& f : cast->foes) if (f.on && h == f.id) { o = f.p + V3{0, dy > -90 ? dy : 1.5f, 0}; if (yaw) *yaw = f.yaw; return true; }
  if (const Place* p = world->place(h)) { o = {p->x, p->y + (dy > -90 ? dy : 1.1f), p->z}; if (yaw) *yaw = p->yaw; return true; }
  return false;
}
bool Script::place(uint32_t h, float dy, V3& p, float& yaw) { const Place* q = world->place(h); if (!q) return ++errors, false; p = {q->x, q->y + (dy > -90 ? dy : 0), q->z}, yaw = q->yaw; return true; }
Thing* Script::addThing() { for (Thing& t : thing) if (!t.on) return t = Thing{}, t.on = true, &t; return ++errors, &thing[47]; }
void Script::collect(int i) { if (i < 0 || i >= kNames) return; if (!(prog->names >> i & 1)) { prog->names |= 1u << i; stage.gotName = i, stage.gotNameT = 0; } }
void Script::endCine() { stage.cine = false, stage.control = true, shot_.op = Op::Count, stage.line = nullptr, stage.sign = nullptr; if (!cast->dead) cast->grace = 2; }

bool Script::exec(Thread& t, bool fast) {
  const uint32_t w = code_[t.pc], n = w >> 8, *a = code_ + t.pc + 1;
  const Op op = (Op)(w & 255);
  const uint32_t next = t.pc + 1 + n;
  auto go = [&] { t.pc = next, t.wait = 0, t.need = 0; return true; };
  auto jump = [&](uint32_t s) { const uint32_t pc = find(s); if (pc == 0xFFFFFFFF) { ++errors; t.on = false; return false; } t.pc = pc, t.wait = 0; return true; };
  auto waitFor = [&](bool done) { return done || fast ? go() : false; };
  auto timed = [&](float s) { if (fast || t.wait >= s) return go(); return false; };
  auto person = [&](uint32_t k) { Person* q = cast->find((Who)k); if (!q) ++errors; return q; };
  V3 p, q;
  float yaw = 0;
  switch (op) {
    case Op::FIN: if (t.cine) endCine(); t.on = false; return false;
    case Op::ESPERA: return timed(F(a[0]));
    case Op::VE: return jump(a[0]);
    case Op::LLAMA: if (t.depth < 4) t.back[t.depth++] = next; else ++errors; return jump(a[0]);
    case Op::REGRESA: if (!t.depth) { t.on = false; return false; } t.pc = t.back[--t.depth], t.wait = 0; return true;
    case Op::LANZA: spawn(a[0]); return go();
    case Op::PARA: for (Thread& o : th_) if (&o != &t && o.on && o.scene == a[0]) o.on = false; return go();
    case Op::SALTA: t.pc = a[0]; return true;
    case Op::SI_BANDERA: if (prog->flag((int)a[0]) == (a[1] != 0)) { t.pc = a[2]; return true; } return go();       // a[1]: negada
    case Op::SI_VAR: if ((prog->vars[a[0] % kVars] >= (int)a[1]) == (a[2] != 0)) { t.pc = a[3]; return true; } return go();
    case Op::SI_CERCA: { Person* o = person(a[0]); bool in = false; if (o && place(a[1], F(a[2]), p, yaw)) in = dist2(o->p, p) < F(a[3]) * F(a[3]); if (in == (a[4] != 0)) { t.pc = a[5]; return true; } return go(); }
    case Op::SI_CARGA: if (stage.loading == (a[0] != 0)) { t.pc = a[1]; return true; } return go();
    case Op::SI_NOMBRES: if ((__builtin_popcount(prog->names) >= (int)a[0]) == (a[1] != 0)) { t.pc = a[2]; return true; } return go();
    case Op::PON: prog->set((int)a[0], true); return go();
    case Op::QUITA: prog->set((int)a[0], false); return go();
    case Op::SUMA: prog->vars[a[0] % kVars] = (int16_t)(prog->vars[a[0] % kVars] + (int)a[1]); return go();
    case Op::FIJA: prog->vars[a[0] % kVars] = (int16_t)(int)a[1]; return go();
    // Las esperas de juego no se saltan nunca: solo existen fuera de las escenas
    case Op::ESPERA_BANDERA: return prog->flag((int)a[0]) ? go() : false;
    case Op::ESPERA_VAR: return prog->vars[a[0] % kVars] >= (int)a[1] ? go() : false;
    case Op::ESPERA_CERCA: case Op::ESPERA_LEJOS: { Person* o = cast->find((Who)a[0]); if (!o || !place(a[1], F(a[2]), p, yaw)) return go(); const bool in = dist2(o->p, p) < F(a[3]) * F(a[3]) && fabsf(o->p.y - p.y) < 6; return waitFor(in == (op == Op::ESPERA_CERCA)); }
    case Op::ESPERA_VOZ: return waitFor(stage.lineT <= 0);
    case Op::ESPERA_LLEGA: { Person* o = cast->find((Who)a[0]); return waitFor(!o || o->arrived || t.wait > 40); }
    case Op::ESPERA_ENTES: return cast->threats() <= (int)a[0] ? go() : false;
    case Op::ESPERA_DESHECHAS: return cast->dissolved >= (int)a[0] ? go() : false;
    case Op::ESPERA_USA: for (Thing& o : thing) if (o.name == a[0] && o.used) return o.used = false, go(); return false;
    case Op::ESPERA_LUZ: return cast->safe >= F(a[0]) ? go() : false;
    case Op::ESPERA_APAGADA: return !cast->lit ? go() : false;
    // ---- Escenas ----
    case Op::CINE: t.cine = true, stage.cine = true, stage.skippable = a[0] != 0, stage.control = false, stage.cineT = 0, stage.skipHint = 4; cast->focus = 0, cast->me().arrived = true; cast->me().wantYaw = 99; snd->hush(); return go();
    case Op::FIN_CINE: t.cine = false, endCine(); return go();
    case Op::PLANO: case Op::PLANO_HOMBRO: case Op::PLANO_DOS: case Op::PLANO_FIJO: case Op::PLANO_VIAJE:
      if (!fast) {
        ShotPlan s; s.op = op;
        if (op == Op::PLANO) { s.a = a[0], s.ha = F(a[1]); for (int i = 0; i < 8; ++i) s.x[i] = F(a[2 + i]); }                                                // dist ang alto fov dur dist2 ang2 alto2
        else if (op == Op::PLANO_HOMBRO) s.a = a[0], s.ha = F(a[1]), s.b = a[2], s.hb = F(a[3]), s.x[0] = F(a[4]), s.x[1] = F(a[5]);
        else if (op == Op::PLANO_DOS) s.a = a[0], s.ha = F(a[1]), s.b = a[2], s.hb = F(a[3]), s.x[0] = F(a[4]), s.x[1] = F(a[5]), s.x[2] = F(a[6]);
        else if (op == Op::PLANO_FIJO) s.a = a[0], s.ha = F(a[1]), s.b = a[2], s.hb = F(a[3]), s.x[0] = F(a[4]);
        else s.a = a[0], s.ha = F(a[1]), s.b = a[2], s.hb = F(a[3]), s.x[0] = F(a[4]), s.c = a[5], s.hc = F(a[6]), s.d = a[7] ? a[7] : a[5], s.hd = a[7] ? F(a[8]) : F(a[6]), s.x[1] = F(a[9]);
        shot_ = s;
      }
      return go();
    case Op::FUNDE: stage.fadeTo = 1, stage.fadeRate = 1 / maxF2(F(a[0]), .01f); if (fast) { stage.fade = 1; return go(); } return timed(F(a[0]));
    case Op::ABRE: stage.fadeTo = 0, stage.fadeRate = 1 / maxF2(F(a[0]), .01f); if (fast) stage.fade = stage.fade > 0 ? .6f : 0; return go();
    case Op::BLANCO: stage.white = 1, stage.whiteTo = 0; (void)a; return go();
    case Op::TITULO: if (!fast) stage.title = str(a[0]), stage.sub = str(a[1]), stage.titleT = 0; return go();
    case Op::LETRERO: if (!fast) stage.sign = str(a[0]), stage.signT = 0, stage.signMax = F(a[1]); return go();
    // ---- Personas ----
    case Op::ACTOR: if (place(a[1], F(a[2]), p, yaw)) { p = cast->beside(p, yaw, cast->find((Who)a[0])); Person& o = cast->spawn((Who)a[0], p, yaw); o.hold = (Gest)a[3], o.scripted = true, o.seated = false, o.nstop = 0, rigGesture(o.rig, o.hold), o.rig.mixG = 1; if (o.hold == Gest::Sit || o.hold == Gest::SitTalk) o.seated = true; } return go();
    case Op::SIENTA: if (place(a[1], F(a[2]), p, yaw)) { Person& o = cast->spawn((Who)a[0], p, yaw); o.hold = (Gest)a[3], o.seated = true, o.seatY = o.p.y, rigGesture(o.rig, o.hold), o.rig.mixG = 1; } return go();
    case Op::QUITA_ACTOR: cast->remove((Who)a[0]); return go();
    case Op::VA: case Op::CORRE: if (Person* o = person(a[0])) if (place(a[1], F(a[2]), p, yaw)) { p = cast->beside(p, yaw, o); if (fast) { cast->warp(*o, p, yaw); if (o == &cast->me()) cast->camYaw = yaw; } else cast->walkTo(*o, p, op == Op::CORRE, yaw); } return go();
    case Op::MIRA: if (Person* o = person(a[0])) { o->lookWho = -1; for (int i = 0; i < Cast::kPeople; ++i) if (cast->who[i].on && whoHash(cast->who[i].who) == a[1]) o->lookWho = i; if (o->lookWho < 0) { if (target(a[1], F(a[2]), p)) o->lookWho = -2, o->lookAt = p; else ++errors; } } return go();
    case Op::MIRA_NADA: if (Person* o = person(a[0])) o->lookWho = -1; return go();
    case Op::GIRA: if (Person* o = person(a[0])) { if (target(a[1], F(a[2]), p)) { o->wantYaw = yawTo(o->p, p); if (fast) o->yaw = o->wantYaw; } else ++errors; } return go();
    case Op::GESTO: if (Person* o = person(a[0])) { const Gest g = (Gest)a[1]; if (gestLength(g) <= 0) o->hold = g; if (!fast || gestLength(g) <= 0) rigGesture(o->rig, g); if (fast) o->rig.mixG = 1; if (g == Gest::None) o->seated = false; } return go();
    case Op::ANIMO: if (Person* o = person(a[0])) o->rig.mood = F(a[1]); return go();
    case Op::GUION: if (Person* o = person(a[0])) o->scripted = a[1] != 0; return go();
    case Op::RUTINA: if (Person* o = person(a[0])) { const EpRoutine* r = (const EpRoutine*)(ep_ + eh_->oRoutine); const EpStop* s = (const EpStop*)(ep_ + eh_->oStop); o->nstop = 0; for (uint32_t i = 0; i < eh_->nroutine; ++i) if (r[i].name == a[1]) for (uint32_t k = 0; k < r[i].count && k < 8; ++k) o->stop[o->nstop++] = {s[r[i].first + k].place, (Gest)s[r[i].first + k].gest, s[r[i].first + k].secs}; if (!o->nstop) ++errors; o->at = o->nstop - 1, o->scripted = false, o->waitT = 1.5f * hash01(a[0], 5), o->state = Npc::Waiting, o->follow = -1; } return go();
    case Op::SIGUE: if (Person* o = person(a[0])) o->follow = a[1] ? 0 : -1, o->scripted = a[1] == 0, o->state = a[1] ? Npc::Following : Npc::Idle, o->arrived = true, o->hold = Gest::None, o->seated = false; return go();
    case Op::ESCONDE: if (Person* o = person(a[0])) o->hidden = a[1] != 0; return go();
    case Op::HABLAR: { for (Thing& o : thing) if (o.on && o.kind == 5 && o.person == (int)a[0]) o.on = false; if (a[1]) { Thing* o = addThing(); o->kind = 5, o->person = (int8_t)a[0], o->scene = a[1], o->prompt = a[2] == 0xFFFFFFFF ? "Hablar" : str(a[2]), o->name = whoHash((int)a[0]); } return go(); }
    case Op::JUGADOR: if (place(a[0], F(a[1]), p, yaw)) { Person& o = cast->me(); if (!o.on) cast->spawn(o.who, p, yaw); o.hold = Gest::None, o.seated = false, rigGesture(o.rig, Gest::None), o.lookWho = -1; cast->warp(o, cast->beside(p, yaw, &o), yaw); } return go();
    case Op::PROTAGONISTA: { Person& o = cast->me(); const V3 at = o.p; const float y = o.yaw; o = Person{}, o.who = (Who)a[0], o.on = true; cast->warp(o, at, y); return go(); }
    case Op::CONTROL: stage.control = a[0] != 0; if (stage.control) cast->me().lookWho = -1; return go();
    case Op::DI: case Op::PIENSA: {
      const bool di = op == Op::DI;
      const uint32_t* b = di ? a + 1 : a;
      if (fast) return go();
      if (!t.need) {
        const char* s = str(b[1]);
        const float voice = snd->say((int)b[0]), dur = (voice > 0 ? voice : .9f + .058f * (float)textLen(s)) + .22f;
        stage.line = s, stage.lineT = dur, stage.lineMax = dur, stage.speaker = di ? (int)a[0] : -1, t.need = 1, t.wait = 0;
        if (di) if (Person* o = cast->find((Who)a[0])) { o->talkT = dur; if (a[3] != 0xFFFFFFFF) rigGesture(o->rig, (Gest)a[3]); else if (o->rig.gest == Gest::None && !o->seated && o != &cast->me()) rigGesture(o->rig, Gest::Talk); else if (o->rig.gest == Gest::Sit) rigGesture(o->rig, Gest::SitTalk); }
        return false;
      }
      if (t.wait < stage.lineMax && stage.line == str(b[1]) && stage.lineT > 0) return false;
      if (di) if (Person* o = cast->find((Who)a[0])) { o->talkT = 0, o->rig.talk = 0; if (o->rig.gest != o->hold && gestLength(o->rig.gest) <= 0) rigGesture(o->rig, o->hold); }
      return go();
    }
    case Op::NOTA: if (!fast) stage.hint = str(a[0]), stage.hintT = F(a[1]); return go();
    case Op::OBJETIVO: stage.goal = str(a[0]), stage.goalT = 0, stage.goalDone = false, stage.hasGoalAt = a[1] != 0; if (a[1]) { if (target(a[1], F(a[2]), p)) stage.goalAt = p; else ++errors; } if (!stage.loading) snd->ui(SFX_GOAL, .6f); return go();
    case Op::CUMPLIDO: stage.goalDone = true, stage.goalT = 0, stage.hasGoalAt = false; return go();
    case Op::PUNTO: if (!stage.loading) stage.savePoint = (int)a[0], stage.saveText = str(a[1]); return go();
    // ---- Ambiente ----
    case Op::HORA: sc->mood((Mood)a[0], fast || stage.loading ? 0 : F(a[1])); return go();
    case Op::LLUVIA: sc->rainWant = F(a[0]); if (stage.loading || fast) sc->rain = sc->rainWant; return go();
    case Op::NIEBLA: sc->fogWant = F(a[0]); if (stage.loading || fast || stage.fade > .95f) sc->fogK = sc->fogWant; return go();
    case Op::RAYO: if (!fast) sc->lightning(), snd->ui(SFX_THUNDER, .8f), cast->scare(cast->me().p, 30, 1.4f); return go();
    case Op::TIEMBLA: if (!fast) cast->shake = F(a[0]), snd->ui(SFX_RUMBLE, minF2(1, F(a[0]) + .3f)), cast->scare(cast->me().p, 30, 1.8f); return go();
    case Op::PUEBLO: sc->power = F(a[0]), world->group(LG_VILLAGE, F(a[0]) > .5f); return go();
    case Op::GRUPO: world->group((int)a[0], a[1] != 0); return go();
    case Op::LUZ: { const int i = world->lampOf(a[0]); if (i < 0) ++errors; else { if (world->lamp[i].on != (a[1] != 0) && !fast && !stage.loading) snd->at(SFX_SWITCH, {world->lamp[i].def.x, world->lamp[i].def.y, world->lamp[i].def.z}, .7f); world->lamp[i].on = a[1] != 0; } return go(); }
    case Op::PUERTA: { const int i = world->doorOf(a[0]); if (i < 0) ++errors; else { const bool m = world->door[i].def.kind == (int)Prop::DOOR2; if (world->door[i].state != (int)a[1] && !fast && !stage.loading) snd->at(m ? SFX_METAL_DOOR : a[1] == 1 ? SFX_DOOR_OPEN : SFX_DOOR_CLOSE, world->door[i].c, .9f); world->setDoor(i, (int)a[1], fast || stage.loading); } return go(); }
    case Op::VIENTO: sc->wind = F(a[0]); return go();
    case Op::POLILLAS: cast->swarmWant = F(a[0]); if (F(a[0]) > 0) cast->swarmAt = cast->me().p + V3{4, 3, 4}, snd->ui(SFX_MOTHS, .8f); return go();
    // ---- Cosas y zonas ----
    case Op::COSA: if (place(a[2], F(a[3]), p, yaw)) { Thing* o = nullptr; for (Thing& k : thing) if (k.on && k.name == a[0]) o = &k; if (!o) o = addThing(); *o = Thing{}, o->on = true, o->name = a[0], o->prop = (Prop)a[1], o->p = p, o->yaw = yaw, o->prompt = str(a[4]), o->scene = a[5]; } return go();
    case Op::QUITA_COSA: for (Thing& o : thing) if (o.on && o.name == a[0]) o.on = false; return go();
    case Op::OBJETO: if (!prog->flag((int)a[4]) && place(a[1], F(a[2]), p, yaw)) { Thing* o = addThing(); o->prop = (Prop)a[0], o->p = p, o->yaw = yaw, o->flag = (int16_t)a[4], o->value = (int16_t)a[3], o->kind = o->prop == Prop::BATTERY ? 1 : 2, o->prompt = o->kind == 1 ? "Coger pilas" : "Coger bengalas"; } return go();
    case Op::DOCUMENTO: if (place(a[1], F(a[2]), p, yaw)) { Thing* o = addThing(); o->prop = (prog->docs >> a[0] & 1) ? Prop::PAGE : Prop::DOC, o->p = p, o->yaw = yaw, o->kind = 3, o->value = (int16_t)a[0], o->prompt = "Leer"; } return go();
    case Op::NOMBRE: if (!(prog->names >> a[0] & 1) && place(a[1], F(a[2]), p, yaw)) { Thing* o = addThing(); o->prop = Prop::PLATE, o->p = p, o->yaw = yaw, o->kind = 4, o->value = (int16_t)a[0], o->prompt = "Leer el nombre"; } return go();
    case Op::ZONA: if (place(a[1], F(a[2]), p, yaw)) { Zone* z = nullptr; for (Zone& k : zone) if (k.on && k.name == a[0]) z = &k; if (!z) for (Zone& k : zone) if (!k.on) { z = &k; break; } if (z) *z = {true, a[5] != 0, a[0], a[4], p, F(a[3])}; else ++errors; } return go();
    case Op::QUITA_ZONA: for (Zone& z : zone) if (z.name == a[0]) z.on = false; return go();
    case Op::LIMPIA: for (Thing& o : thing) o.on = false; for (Zone& z : zone) z.on = false; for (FoeInst& f : cast->foes) f.on = false; return go();
    // ---- Entidades ----
    case Op::ENTE: if (place(a[2], F(a[3]), p, yaw)) cast->spawnFoe((int)a[0], (Foe)a[1], p, yaw, (FoeState)a[4]); return go();
    case Op::QUITA_ENTE: if (FoeInst* f = cast->foe((int)a[0])) { sc->puff(Puff::Shade, f->p + V3{0, 1, 0}, 14); f->on = false; } return go();
    case Op::QUITA_ENTES: for (FoeInst& f : cast->foes) if (f.on) { sc->puff(Puff::Shade, f.p + V3{0, 1, 0}, 8); f.on = false; } return go();
    case Op::OLEADA:   // aparecen alrededor de un sitio, donde se pueda andar y a ser posible sin verlos salir
      if (place(a[2], F(a[3]), p, yaw)) for (int i = 0; i < (int)a[1]; ++i) {
        const float r0 = F(a[4]);
        V3 best = p; float bs = -1e9f;
        for (int k = 0; k < 14; ++k) { const float an = hash01((uint32_t)(waveAt_ * 37 + i), (uint32_t)k + 3) * 2 * PI, r = r0 * (.75f + .5f * hash01((uint32_t)(waveAt_ + i), (uint32_t)k + 90)); V3 c = p + V3{sinF(an) * r, 0, cosF(an) * r}; if (!world->nearest(c, 2.5f)) continue; const float ddd = sqrtf(dist2(c, cast->me().p)); float sco = -fabsf(ddd - r0) + (world->lightAt(c) > .25f ? -20.f : 0) + (sc->visible(c + V3{0, 1, 0}, 1) ? -3.f : 0); for (const FoeInst& f : cast->foes) if (f.on && dist2(f.p, c) < 9) sco -= 6; if (sco > bs) bs = sco, best = c; }
        cast->spawnFoe(40 + (waveAt_ + i) % 200, (Foe)a[0], best, yawTo(best, cast->me().p), FoeState::Rise);
      }
      waveAt_ += (int)a[1];
      return go();
    case Op::PUEDE_NOMBRAR: cast->canName = a[0] != 0, prog->canName = a[0] != 0; return go();
    // ---- Equipo ----
    case Op::LINTERNA: cast->pack.torch = a[0] != 0; if (!a[0]) cast->lit = false; return go();
    case Op::ENCIENDE: cast->lit = a[0] != 0 && cast->pack.torch; return go();
    case Op::PILAS: cast->pack.spares = (int)a[0]; return go();
    case Op::BENGALAS: cast->pack.flares = (int)a[0]; return go();
    case Op::BATERIA: cast->pack.battery = F(a[0]); return go();
    case Op::TEMPLE: cast->calm = F(a[0]); return go();
    case Op::REVIVE: cast->dissolved = 0; return go();
    // ---- Sonido y pantallas ----
    case Op::MUSICA: snd->music((int)a[0], F(a[1])); return go();
    case Op::SUENA: if (!fast) { if (a[2] && target(a[2], F(a[3]), p)) snd->at((int)a[0], p, F(a[1])); else snd->ui((int)a[0], F(a[1])); } return go();
    case Op::AMBIENTE: stage.ambience = (int)a[0], stage.ambienceVol = F(a[1]); return go();
    case Op::CUADRO: if (prog->flag((int)a[0])) return go(); if (!stage.board.on) { Board& b = stage.board; b = Board{}, b.on = true, b.flag = (int)a[0], b.want = F(a[7]); for (int i = 0; i < 6; ++i) b.load[i] = F(a[1 + i]); stage.control = false; } return false;
    case Op::CAPITULO: stage.nextEpisode = (int)a[0]; return go();
    case Op::CREDITOS: stage.credits = true; return go();
    case Op::LEE: stage.readDoc = (int)a[0]; prog->docs |= 1u << a[0]; return go();
    default: ++errors; t.on = false; return false;
  }
}
void Script::step(float dt) {
  Stage& s = stage;
  // Avance de lo que se ve en pantalla
  if (s.fade != s.fadeTo) s.fade = approach(s.fade, s.fadeTo, dt * s.fadeRate);
  s.white = approach(s.white, s.whiteTo, dt * .8f), s.bars = approach(s.bars, s.cine ? 1.f : 0.f, dt * 3);
  if (s.title && (s.titleT += dt) > 6.5f) s.title = nullptr;
  if (s.sign && (s.signT += dt) > s.signMax) s.sign = nullptr;
  if (s.hintT > 0) s.hintT -= dt; else s.hint = nullptr;
  s.goalT += dt, s.gotNameT += dt, s.skipHint -= dt;
  if (s.goalDone && s.goalT > 2.5f) s.goal = nullptr, s.goalDone = false;
  if (s.lineT > 0) { s.lineT -= dt; if (s.lineT <= 0) s.line = nullptr; }
  if (s.cine) s.cineT += dt;
  shot_.t += dt;
  if (s.speaker >= 0 && s.line) { if (Person* o = cast->find((Who)s.speaker)) o->rig.talk = snd->talking() ? snd->voiceLevel() : .35f + .3f * sinF(s.lineT * 17) * sinF(s.lineT * 5.3f); }
  for (Thread& t : th_) {
    if (!t.on) continue;
    t.wait += dt;
    for (int n = 0; n < 400 && t.on && exec(t, false); ++n) {}
  }
  if (s.loading) { bool busy = false; for (const Thread& t : th_) busy |= t.on && t.scene == 1 && t.wait == 0; if (!busy) s.loading = false; }
  // Cosas de las personas: las siguen
  for (Thing& t : thing) if (t.on && t.kind == 5) { if (Person* o = cast->find((Who)t.person)) t.p = o->p + V3{0, 1.2f, 0}; else t.on = false; }
  if (s.control && !cast->dead) {
    const V3 p = cast->me().p;
    for (Zone& z : zone) if (z.on && dist2(z.p, p) < z.r * z.r && fabsf(z.p.y - p.y) < 6) { if (z.once) z.on = false; spawn(z.scene); if (stage.cine) break; }
  }
}
void Script::skip() {
  if (!canSkip()) return;
  snd->hush(), stage.line = nullptr, stage.lineT = 0, stage.title = nullptr, stage.white = 0;
  for (Thread& t : th_) if (t.on && t.cine) { for (int n = 0; n < 4000 && t.on && t.cine; ++n) if (!exec(t, true)) { if (t.on) ++errors; break; } }
}
Thing* Script::reachable(V3 p, float yaw) const {
  const Thing* best = nullptr;
  float bd = 1e9f;
  for (const Thing& t : thing) {
    if (!t.on || !t.prompt) continue;
    const float dx = t.p.x - p.x, dz = t.p.z - p.z, d = sqrtf(dx * dx + dz * dz), reach = t.kind == 5 ? 3.0f : t.prop == Prop::Count ? 1.7f : 1.75f;
    if (d > reach || fabsf(t.p.y - p.y) > 2.4f) continue;
    const float off = d > .4f ? fabsf(wrap(atan2f(dx, dz) - yaw)) : 0;
    if (off > 1.35f) continue;
    const float v = d + off * .6f + (t.kind == 3 && (prog->docs >> t.value & 1) ? 2.f : 0) - (t.kind == 0 ? .3f : t.kind != 5 ? .5f : 0);   // un papel ya leido no tapa lo demas, ni una persona lo que hay a sus pies
    if (v < bd) bd = v, best = &t;
  }
  return const_cast<Thing*>(best);
}
void Script::use(Thing& t) {
  rigGesture(cast->me().rig, Gest::Use);
  t.used = true;
  switch (t.kind) {
    case 1: ++cast->pack.spares, prog->set(t.flag, true), ++prog->items, t.on = false, snd->ui(SFX_PICK, .8f); stage.hint = "Pilas de repuesto +1", stage.hintT = 2.5f; break;
    case 2: cast->pack.flares = (int)minF2(6, (float)(cast->pack.flares + t.value)), prog->set(t.flag, true), ++prog->items, t.on = false, snd->ui(SFX_PICK, .8f); stage.hint = "Bengala: pulsa Q para encenderla", stage.hintT = 3; break;
    case 3: prog->docs |= 1u << t.value, stage.readDoc = t.value, t.prop = Prop::PAGE, snd->ui(SFX_PAGE, .8f); break;
    case 4: collect(t.value), t.on = false, snd->ui(SFX_NAME, .8f); break;
    default: spawn(t.scene); break;
  }
}
// ---- Cuadro electrico: encender los interruptores justos -----------------------------------------------------------------------
void Script::boardInput(const Menu& m) {
  Board& b = stage.board;
  if (m.left || m.right) b.pick = (b.pick + (m.right ? 1 : 5)) % 6, snd->ui(SFX_UI_MOVE, .6f);
  if (m.moved && m.y > 60 && m.y < 140) { const int k = (m.x - 52) / 36; if (m.x >= 52 && k < 6) b.pick = k; }
  if (m.back) { b.on = false, stage.control = true; for (Thread& t : th_) if (t.on && (Op)(code_[t.pc] & 255) == Op::CUADRO) t.on = false; return; }
  if (!(m.ok || m.up || m.down || (m.click && m.y > 60 && m.y < 140))) return;
  b.sw[b.pick] = !b.sw[b.pick], snd->ui(SFX_BREAKER, .9f);
  float sum = 0;
  for (int i = 0; i < 6; ++i) sum += b.sw[i] ? b.load[i] : 0;
  if (sum > b.want + .01f) { for (bool& s : b.sw) s = false; b.shake = 1, snd->ui(SFX_SPARK, 1); }
  else if (fabsf(sum - b.want) < .01f) b.on = false, prog->set(b.flag, true), stage.control = true, snd->ui(SFX_HUM, .8f);
}
// ---- Camara de las escenas ------------------------------------------------------------------------------------------------------------
bool Script::camera(Shot& s, float dt) {
  if (!stage.cine || shot_.op == Op::Count) return false;
  const ShotPlan& p = shot_;
  V3 a{}, b{};
  float ya = 0, yb = 0;
  handheld_ += dt;
  const float* x = p.x;
  switch (p.op) {
    case Op::PLANO: {   // alrededor de alguien: angulo 0 = de frente
      if (!target(p.a, p.ha, a, &ya)) return false;
      const float k = x[4] > 0 && x[5] >= 0 ? ease(p.t / x[4]) : 0, d = mix(x[0], x[5] >= 0 ? x[5] : x[0], k), an = ya + mix(x[1], x[5] >= 0 ? x[6] : x[1], k) * PI / 180, h = mix(x[2], x[5] >= 0 ? x[7] : x[2], k);
      if (shotYaw_ > 90 || p.t < dt * 1.5f) shotYaw_ = ya;   // el plano no gira si el personaje se vuelve
      const float an2 = an - ya + shotYaw_;
      s.eye = a + V3{sinF(an2) * d, h, cosF(an2) * d}, s.at = a, s.fov = x[3];
      break;
    }
    case Op::PLANO_HOMBRO: {
      if (!target(p.a, p.ha, a, &ya) || !target(p.b, p.hb, b, &yb)) return false;
      const float y = yawTo(a, b);
      s.eye = a - fwd(y) * .85f + rgt(y) * (.42f * x[1]) + V3{0, .12f, 0}, s.at = b + V3{0, -.04f, 0}, s.fov = x[0];
      break;
    }
    case Op::PLANO_DOS: {
      if (!target(p.a, p.ha, a, &ya) || !target(p.b, p.hb, b, &yb)) return false;
      const V3 m = (a + b) * .5f;
      const float y = yawTo(a, b) + PI / 2 + x[0] * PI / 180;
      s.eye = m + V3{sinF(y) * x[1], .10f, cosF(y) * x[1]}, s.at = m + V3{0, -.12f, 0}, s.fov = x[2];
      break;
    }
    case Op::PLANO_FIJO: { const Place* q = world->place(p.a); if (!q || !target(p.b, p.hb, b)) return false; s.eye = {q->x, q->y + (p.ha > -90 ? p.ha : 1.6f), q->z}, s.at = b, s.fov = x[0]; break; }
    default: {
      const Place *q = world->place(p.a), *r = world->place(p.b);
      V3 c, d;
      if (!q || !r || !target(p.c, p.hc, c) || !target(p.d, p.hd, d)) return false;
      const float k = ease(p.t / maxF2(x[0], .1f)) * .6f + .4f * clampf(p.t / maxF2(x[0], .1f), 0, 1);
      s.eye = lerp({q->x, q->y + (p.ha > -90 ? p.ha : 1.6f), q->z}, {r->x, r->y + (p.hb > -90 ? p.hb : 1.6f), r->z}, k), s.at = lerp(c, d, k), s.fov = x[1];
    }
  }
  // Nunca detras de una pared ni bajo el suelo
  if (p.op != Op::PLANO_VIAJE && p.op != Op::PLANO_FIJO) { const float k = world->ray(s.at, s.eye, .16f); if (k < 1) s.eye = lerp(s.at, s.eye, maxF2(k, .22f)); }
  const float g = world->floor(s.eye.x, s.eye.z, s.eye.y) + .25f;
  if (s.eye.y < g && s.eye.y > g - 3) s.eye.y = g;
  const float n = .010f + .10f * cast->shake;                                  // pulso de quien sostiene la camara
  s.eye = s.eye + V3{sinF(handheld_ * .9f), sinF(handheld_ * 1.27f + 1), cosF(handheld_ * .73f)} * n * .5f, s.at = s.at + V3{sinF(handheld_ * 1.1f + 2), sinF(handheld_ * .83f), 0} * n + V3{0, cast->shake * .12f * sinF(handheld_ * 41), 0};
  return true;
}
}  // namespace lb
