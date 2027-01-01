#include "os/games/host.h"
#include <algorithm>
#include <cstring>
namespace sp {
static GameHost* H = nullptr;    // el juego en marcha; solo puede haber uno
struct GameHost::Block {
  Block *prev, *next;
  void* raw;
  uint32_t size, kind, magic, pad[2];
};
static constexpr uint32_t kMagic = 0x4B4C4253;
struct GameHost::Task {
  void (*fn)(void*);
  void* arg;
};
uint64_t GameHost::clock() const {
  Lock l(m_);
  return (stopAt_ ? stopAt_ : micros()) - t0_ - stopped_;
}
void GameHost::tell(int type, int arg) {
  Lock l(m_);
  ev_.push_back({type, arg});
}
// El juego pasa por aqui en cada imagen. En pausa se queda dentro, con su imagen ya terminada.
void GameHost::gate(const uint16_t* image) {
  if (state_ == State::Pausing) {
    {
      Lock l(m_);
      if (!stopAt_) stopAt_ = micros();
    }
    frozen_ = image;
    State s = State::Pausing;
    state_.compare_exchange_strong(s, State::Paused);
  }
  while (state_ == State::Paused) semTake(go_, 200);
  frozen_ = nullptr;
  if (state_ != State::Running) return;
  Lock l(m_);
  if (stopAt_) stopped_ += micros() - stopAt_, stopAt_ = 0;
}

// ---- Tabla de funciones -----------------------------------------------------------------
struct Api {
  static Volume* dir(int d, std::string& base) {
    if (d == SP_DIR_APP && H->game_.slot >= 0) return base = H->game_.dir() + "/", &H->sv_.vols->at(H->game_.slot);
    if (d == SP_DIR_SAVE && H->saveSlot_ >= 0) return base = H->saveDir_ + "/", &H->sv_.vols->at(H->saveSlot_);
    return nullptr;
  }
  // Ruta completa, si es valida y (para escribir) esta permitida
  static Volume* path(int d, const char* p, std::string& out, bool write) {
    if (!p || !safePath(p) || (write && d != SP_DIR_SAVE)) return nullptr;
    Volume* v = dir(d, out);
    if (v) out += p;
    return v;
  }
  static void log(int32_t l, const char* t) { logf("juego%s: %.200s", l == SP_LOG_ERROR ? " ERROR" : l == SP_LOG_WARN ? " aviso" : "", t); }
  static uint64_t clock() { return H->clock(); }
  static void sleep(uint32_t ms) { sleepMs(ms); }
  static void* alloc(uint32_t n, uint32_t al, int32_t kind) {
    if (n > (32u << 20) || al > 65536 || (al & (al - 1))) return nullptr;
    if (al < 16) al = 16;
    const bool fast = kind == SP_MEM_FAST;
    const size_t all = (size_t)n + al + sizeof(GameHost::Block);
    void* raw = fast ? fastAlloc(all) : bigAlloc(all);
    if (!raw) return logf("juego: sin memoria %s para %lu bytes", fast ? "interna" : "PSRAM", (unsigned long)n), nullptr;
    const uintptr_t u = ((uintptr_t)raw + sizeof(GameHost::Block) + al - 1) & ~(uintptr_t)(al - 1);
    auto* b = (GameHost::Block*)u - 1;
    b->raw = raw, b->size = n, b->kind = fast, b->magic = kMagic, b->prev = nullptr;
    Lock l(H->m_);
    b->next = H->blocks_;
    if (b->next) b->next->prev = b;
    H->blocks_ = b;
    (fast ? H->fast_ : H->big_) += n;
    return (void*)u;
  }
  static void release(void* p) {
    if (!p) return;
    auto* b = (GameHost::Block*)p - 1;
    {
      Lock l(H->m_);
      if (b->magic != kMagic) return (void)logf("juego: libera memoria que no es suya (%p)", p);
      b->magic = 0;
      (b->prev ? b->prev->next : H->blocks_) = b->next;
      if (b->next) b->next->prev = b->prev;
      (b->kind ? H->fast_ : H->big_) -= b->size;
    }
    memFree(b->raw);
  }
  static void* resize(void* p, uint32_t n) {
    if (!p) return alloc(n, 16, SP_MEM_BIG);
    const uint32_t old = ((GameHost::Block*)p - 1)->size;
    void* q = alloc(n, 16, SP_MEM_BIG);
    if (q) memcpy(q, p, old < n ? old : n), release(p);
    return q;
  }
  static void* arena(uint32_t* n) {
    uint32_t s = 0;
    void* p = H->sv_.hal->arena(s);
    if (p) memset(p, 0, s);
    if (n) *n = s;
    return p;
  }
  static void memInfo(SpMemInfo* o) {
    const Memory m = H->sv_.hal->memory();
    *o = {m.fastFree, m.fastMin, m.bigFree, m.bigMin};
  }
  static void task(void* a) {
    auto t = *(GameHost::Task*)a;
    release(a);
    t.fn(t.arg);
    --H->tasks_;
  }
  static void* taskStartApi(void (*fn)(void*), void* arg, const char* name, uint32_t stack, int32_t prio, int32_t core, bool big) {
    if (!fn || stack < 1024 || stack > (1u << 20)) return nullptr;
    auto* t = (GameHost::Task*)alloc(sizeof(GameHost::Task), 16, SP_MEM_BIG);
    if (!t) return nullptr;
    *t = {fn, arg};
    ++H->tasks_;
    // El sonido, por encima del dibujo; los archivos, por debajo. Nunca por encima de los controladores.
    const int pr = prio == SP_PRIO_AUDIO ? 12 : prio == SP_PRIO_GAME ? 5 : 3;
    if (taskStart(task, t, {name ? name : "juego", stack, pr, core < 0 || core > 1 ? -1 : (int)core, big})) return t;
    --H->tasks_;
    release(t);
    return nullptr;
  }
  static void* semNewApi(uint32_t max, uint32_t i) {
    void* s = semNew(max ? max : 1, i);
    Lock l(H->m_);
    if (s) H->sems_.push_back(s);
    return s;
  }
  static bool semTakeApi(void* s, uint32_t ms) { return s && semTake(s, ms); }
  static void semGiveApi(void* s) {
    if (s) semGive(s);
  }
  static void semFreeApi(void* s) {
    {
      Lock l(H->m_);
      auto i = std::find(H->sems_.begin(), H->sems_.end(), s);
      if (i == H->sems_.end()) return;
      H->sems_.erase(i);
    }
    semFree(s);
  }
  static bool dirReady(int32_t d) {
    std::string b;
    Volume* v = dir(d, b);
    return v && v->ready();
  }
  static int32_t open(int32_t d, const char* p, bool w) {
    std::string f;
    Volume* v = path(d, p, f, w);
    if (!v) return SP_ERR;
    if (!v->ready()) return SP_ERR_NODRIVE;
    int k = 0;
    {
      Lock l(H->m_);
      while (k < 16 && H->files_[k].dir >= 0) ++k;
      if (k == 16) return SP_ERR_BUSY;
      H->files_[k] = {d, -1};
    }
    const int h = v->open(f.c_str(), w);
    if (h < 0) return H->files_[k].dir = -1, SP_ERR;
    return H->files_[k].h = h, k;
  }
  static Volume* file(int32_t k, int& h) {
    std::string b;
    if (k < 0 || k >= 16 || H->files_[k].dir < 0) return nullptr;
    return h = H->files_[k].h, dir(H->files_[k].dir, b);
  }
  static int32_t read(int32_t k, uint32_t o, void* p, uint32_t n) {
    int h;
    Volume* v = file(k, h);
    return v ? v->read(h, o, p, n) : (int32_t)SP_ERR;
  }
  static bool write(int32_t k, const void* p, uint32_t n) {
    int h;
    Volume* v = file(k, h);
    return v && v->write(h, p, n);
  }
  static bool close(int32_t k) {
    int h;
    Volume* v = file(k, h);
    if (!v) return false;
    const bool ok = v->close(h);
    return H->files_[k].dir = -1, ok;
  }
  static int64_t size(int32_t d, const char* p) {
    std::string f;
    Volume* v = path(d, p, f, false);
    return v ? v->size(f.c_str()) : -1;
  }
  static bool rename(int32_t d, const char* a, const char* b) {
    std::string x, y;
    Volume *v = path(d, a, x, true), *w = path(d, b, y, true);
    return v && w && v->rename(x.c_str(), y.c_str());
  }
  static bool remove(int32_t d, const char* p) {
    std::string f;
    Volume* v = path(d, p, f, true);
    return v && v->remove(f.c_str());
  }
  static bool mkdir(int32_t d, const char* p) {
    std::string f;
    Volume* v = path(d, p, f, true);
    return v && v->mkdirs(f.c_str());
  }
  static int32_t list(int32_t d, const char* p, char (*names)[64], int32_t max) {
    std::string f;
    Volume* v = p && *p ? path(d, p, f, false) : dir(d, f);
    if (!v) return SP_ERR;
    if (!f.empty() && f.back() == '/') f.pop_back();
    std::vector<Entry> l;
    if (!v->list(f.c_str(), l)) return SP_ERR;
    int n = 0;
    for (const Entry& e : l)
      if (!e.dir && n < max && e.name.size() < 64) strcpy(names[n++], e.name.c_str());
    return n;
  }
  static bool space(int32_t d, uint64_t* t, uint64_t* f) {
    std::string b;
    Volume* v = dir(d, b);
    uint64_t x = 0, y = 0;
    const bool ok = v && v->space(x, y);
    return *t = x, *f = y, ok;
  }
  static bool key(const char* k, std::string& f) {
    char b[48];
    if (!k || !safeId(k)) return false;
    snprintf(b, sizeof b, "ajustes_%.30s.cfg", k);
    return f = H->saveDir_ + "/" + b, H->saveSlot_ >= 0;
  }
  static int32_t configLoad(const char* k, void* p, uint32_t n) {
    std::string f, t;
    if (!key(k, f)) return SP_ERR;
    if (!safeRead(H->sv_.vols->at(H->saveSlot_), f, t)) return SP_ERR_NOTHING;
    const uint32_t c = std::min<uint32_t>(n, (uint32_t)t.size());
    return memcpy(p, t.data(), c), (int32_t)c;
  }
  static bool configSave(const char* k, const void* p, uint32_t n) {
    std::string f;
    return n <= 4096 && key(k, f) && safeWrite(H->sv_.vols->at(H->saveSlot_), f, p, n);
  }
  static int32_t videoMode(const SpVideoMode* m) {
    if (!m || m->w < 64 || m->h < 64 || m->w > 800 || m->h > 480) return SP_ERR;
    H->vw_ = m->w, H->vh_ = m->h;
    return H->sv_.hal->setPace(m->pace < 1 ? 1 : m->pace > 4 ? 4 : m->pace), SP_OK;
  }
  static void present(const uint16_t* img) {
    H->gate(img);
    ++H->frames_;
    if (H->state_ == GameHost::State::Running) H->sv_.screen->show(img, H->vw_, H->vh_);
    else sleepMs(8);  // guardando o cerrando: el juego avanza sin ensenar nada
  }
  static void videoWait() {
    if (H->state_ == GameHost::State::Running || H->state_ == GameHost::State::Pausing) H->sv_.screen->wait();
  }
  static int32_t audioOpen(uint32_t r) { return H->sv_.audio->gameOpen(r) ? SP_OK : SP_ERR; }
  static bool audioWrite(const int16_t* p, uint32_t n) {
    while (H->state_ == GameHost::State::Paused) sleepMs(10);
    if (H->state_ == GameHost::State::Running) return H->sv_.audio->gameWrite(p, n);
    return sleepMs(1 + n / 24), true;  // callado, pero a su ritmo
  }
  static int32_t input(SpInput* o, int32_t max) {
    Lock l(H->m_);
    int n = 0;
    while (n < max && !H->in_.empty()) o[n++] = H->in_.front(), H->in_.pop_front();
    return n;
  }
  static bool poll(SpEvent* o) {
    Lock l(H->m_);
    if (H->ev_.empty()) return false;
    *o = H->ev_.front();
    return H->ev_.pop_front(), true;
  }
  static void ack(int32_t e, int32_t r) {
    if (e != SP_EV_SAVE) return;
    H->saveResult_ = r;
    GameHost::State s = GameHost::State::Saving;
    H->state_.compare_exchange_strong(s, GameHost::State::Pausing);
  }
};
static SpSystem sys;
static const SpApi api = {sizeof(SpApi), SP_API_MAJOR, SP_API_MINOR, &sys, Api::log, Api::clock, Api::sleep, Api::alloc, Api::resize, Api::release, Api::arena, Api::memInfo, Api::taskStartApi, Api::semNewApi, Api::semTakeApi,
                          Api::semGiveApi, Api::semFreeApi, taskLocal, Api::dirReady, Api::open, Api::read, Api::write, Api::close, Api::size, Api::rename, Api::remove, Api::mkdir, Api::list, Api::space, Api::configLoad,
                          Api::configSave, Api::videoMode, Api::present, Api::videoWait, Api::audioOpen, Api::audioWrite, Api::input, Api::poll, Api::ack};

// ---- Vida del juego ---------------------------------------------------------------------
std::string GameHost::launch(const Game& g, const Settings& cfg, const Profile& who) {
  if (active()) return L("Ya hay un juego abierto.", "A game is already open.");
  if (g.state != Game::State::Ready || g.slot < 0) return L("El juego no está disponible.", "The game is not available.");
  game_ = g, cfg_ = cfg, profile_ = who.id, profileName_ = who.name, moved_ = false;
  sv_.saves->inherit(g.slot, who.id, g.man.id, g.man.previous);
  Volume *v = &sv_.vols->at(g.slot), *s = sv_.saves->home(cfg, g.slot, who.id, g.man.id, &moved_);
  if (!s || !s->ready()) return L("No hay dónde guardar las partidas: no responde ni la memoria de la consola ni la unidad del juego.", "There is nowhere to store the saves: neither the console's memory nor the game's drive responds.");
  saveDir_ = Saves::dir(who.id, g.man.id), saveSlot_ = s->slot();
  sv_.saves->mend(*s, who.id, g.man.id);
  if (!s->mkdirs(saveDir_.c_str())) return L("No hay dónde guardar las partidas: las dos memorias están llenas o protegidas. Libera espacio en Almacenamiento.", "There is nowhere to store the saves: both drives are full or write-protected. Free some space in Storage.");
  const Memory m = sv_.hal->memory();
  short_ = m.fastFree < (uint64_t)g.man.fastKb << 10;
  if (m.bigFree < (uint64_t)g.man.psramKb << 10 || m.fastFree < (uint64_t)g.man.fastKb << 10)
    return format(L("No hay memoria: pide %lu KB y %lu KB internos; hay %lu y %lu.", "Not enough memory: needs %lu KB and %lu KB internal; %lu and %lu free."), (unsigned long)g.man.psramKb, (unsigned long)g.man.fastKb,
                  (unsigned long)(m.bigFree >> 10), (unsigned long)(m.fastFree >> 10));
  // Ejecutable
  struct Source : SpxSource {
    Volume* v;
    int h;
    bool read(uint32_t o, void* p, uint32_t n) override { return v->read(h, o, p, n) == (int32_t)n; }
  } src;
  const std::string path = g.dir() + "/" + (const char*)g.man.exec;
  const int64_t size = v->size(path.c_str());
  src.v = v, src.h = v->open(path.c_str(), false);
  if (src.h < 0) return L("No se puede leer el ejecutable.", "The executable cannot be read.");
  SpxHeader h{};
  entry_ = sv_.hal->nativeEntry(g.man.id);
  std::string falta;
  const char* e = src.read(0, &h, sizeof h) ? spxCheck(h, (uint32_t)size, entry_ ? (uint16_t)SPX_RV32IMAFC : sv_.hal->moduleMachine()) : L("No se puede leer el ejecutable.", "The executable cannot be read.");
  if (!e) {
    seg0_ = bigAlloc(h.seg[0].mem, SPX_PAGE), seg1_ = fastAlloc(h.seg[1].mem, SPX_PAGE);
    short_ = !seg1_;
    if (seg0_ && seg1_) e = spxLoad(src, h, seg0_, seg1_);
    else falta = format(L("No hay memoria para el juego: necesita %lu KB en la grande y %lu KB seguidos en la interna, y quedan %lu y %lu.", "Not enough memory for the game: it needs %lu KB of PSRAM and %lu KB of contiguous internal memory; %lu and %lu are free."), (unsigned long)(h.seg[0].mem >> 10), (unsigned long)(h.seg[1].mem >> 10), (unsigned long)(m.bigFree >> 10), (unsigned long)(m.fastFree >> 10)), e = falta.c_str();
  }
  v->close(src.h);
  auto drop = [&] { memFree(seg0_), memFree(seg1_), seg0_ = seg1_ = nullptr; };
  if (e) return drop(), e;
  if (!entry_) {
    sv_.hal->codeReady(seg0_, h.seg[0].mem), sv_.hal->codeReady(seg1_, h.seg[1].mem);
    entry_ = spxEntry(h, seg0_);
  }
  H = this;
  if (!go_) go_ = semNew(1, 0), over_ = semNew(1, 0);
  for (Open& f : files_) f = {-1, -1};
  in_.clear(), ev_.clear(), memset(down_, 0, sizeof down_), buttons_ = 0;
  frames_ = 0, tasks_ = 0, big_ = fast_ = 0, exit_ = 0, saveResult_ = 0;
  frozen_ = nullptr;
  t0_ = micros(), stopped_ = stopAt_ = 0, asked_ = 0;
  sys = {kOsVersion, game_.man.id, game_.man.version, profileName_, englishUi ? "en" : "es", 800, 480, (uint8_t)(cfg.resolutionSync && g.man.videoSync), {}};
  state_ = State::Running;
  if (!taskStart([](void* a) { ((GameHost*)a)->run(); }, this, {"juego", h.stack, 5, 0, false})) {
    state_ = State::Idle, short_ = true;
    return drop(), std::string(L("No hay memoria para el juego.", "Not enough memory for the game."));
  }
  return "";
}
void GameHost::run() {
  exit_ = ((int (*)(const SpApi*))entry_)(&api);
  for (int i = 0; i < 300 && tasks_ > 0; ++i) sleepMs(10);
  state_ = State::Ended;
  sv_.events->post(Ev::GameEnded, exit_);
}
void GameHost::pause() {
  if (state_ != State::Running) return;
  releaseInput();
  asked_ = micros();
  tell(SP_EV_PAUSE, 0);
  sv_.audio->gamePaused(true);
  state_ = State::Pausing;
}
void GameHost::resume() {
  if (state_ != State::Paused && state_ != State::Pausing) return;
  tell(SP_EV_RESUME, 0);
  asked_ = 0;
  sv_.audio->gamePaused(false);
  state_ = State::Running;
  semGive(go_);
}
bool GameHost::save() {
  if (state_ != State::Paused) return false;
  saveResult_ = SP_ERR_BUSY, asked_ = micros();
  tell(SP_EV_SAVE, 0);
  state_ = State::Saving;
  return semGive(go_), true;
}
void GameHost::quit() {
  if (!active() || state_ == State::Ended || state_ == State::Quitting) return;
  asked_ = micros();
  tell(SP_EV_QUIT, 0);
  state_ = State::Quitting;
  semGive(go_);
}
bool GameHost::stuck() const {
  const State s = state_;
  if (!asked_ || s == State::Paused || s == State::Running || s == State::Ended || s == State::Idle) return false;
  return micros() - asked_ > (s == State::Pausing ? 3000000u : 12000000u);
}
bool GameHost::finish() {
  if (state_ != State::Ended || tasks_ > 0) return false;
  sv_.screen->wait();
  sv_.audio->gameClose();
  for (Open& f : files_)
    if (f.dir >= 0) {
      std::string b;
      if (Volume* v = Api::dir(f.dir, b)) v->close(f.h);
      f.dir = -1;
    }
  if (blocks_ || !sems_.empty()) logf("juego: el sistema devuelve %lu KB y %u semaforos", (unsigned long)((big_ + fast_) >> 10), (unsigned)sems_.size());
  while (blocks_) Api::release(blocks_ + 1);
  for (void* s : sems_) semFree(s);
  sems_.clear();
  memFree(seg0_), memFree(seg1_), seg0_ = seg1_ = entry_ = nullptr;
  sv_.hal->setPace(1);
  state_ = State::Idle;
  return true;
}
void GameHost::input(const SpInput& e) {
  if (state_ != State::Running) return;
  Lock l(m_);
  if (e.type == SP_IN_KEY) {
    uint32_t& w = down_[e.code >> 5];
    w = e.down ? w | 1u << (e.code & 31) : w & ~(1u << (e.code & 31));
  }
  if (e.type == SP_IN_BUTTON && e.code < 32) buttons_ = e.down ? buttons_ | 1u << e.code : buttons_ & ~(1u << e.code);
  // El raton manda hasta mil avisos por segundo: los seguidos se suman.
  if ((e.type == SP_IN_MOVE || e.type == SP_IN_WHEEL) && !in_.empty() && in_.back().type == e.type && std::abs(in_.back().x + e.x) < 30000 && std::abs(in_.back().y + e.y) < 30000) {
    in_.back().x = (int16_t)(in_.back().x + e.x), in_.back().y = (int16_t)(in_.back().y + e.y);
    return;
  }
  if (in_.size() < 256) in_.push_back(e);
}
void GameHost::releaseInput() {
  Lock l(m_);
  for (int i = 0; i < 256; ++i)
    if (down_[i >> 5] >> (i & 31) & 1) in_.push_back({SP_IN_KEY, (uint8_t)i, 0, 0, 0, 0});
  for (int i = 0; i < 32; ++i)
    if (buttons_ >> i & 1) in_.push_back({SP_IN_BUTTON, (uint8_t)i, 0, 0, 0, 0});
  memset(down_, 0, sizeof down_), buttons_ = 0;
}
void GameHost::driveLost(int slot) {
  if (!active()) return;
  if (slot == game_.slot) tell(SP_EV_STORAGE_LOST, SP_DIR_APP);
  if (slot == saveSlot_) tell(SP_EV_STORAGE_LOST, SP_DIR_SAVE);
}
void GameHost::driveBack(int slot) {
  if (!active()) return;
  if (slot == game_.slot) tell(SP_EV_STORAGE_BACK, SP_DIR_APP);
  if (slot == saveSlot_) tell(SP_EV_STORAGE_BACK, SP_DIR_SAVE);
}
GameHost::Usage GameHost::usage() const { return {big_, fast_, (uint32_t)std::max(0, (int)tasks_), 0, frames_}; }
}  // namespace sp
