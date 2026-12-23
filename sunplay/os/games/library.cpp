#include "os/games/library.h"
#include <algorithm>
#include <memory>
#include <strings.h>
#include "os/base/json.h"
#include "os/base/sha256.h"
namespace sp {
const char kGames[] = "SunPlay/juegos", kReceipt[] = "instalado.json";
static const char kKnown[] = "SunPlay/biblioteca.json";

bool Library::readReceipt(Volume& v, const std::string& dir, Game& g, std::vector<InstalledFile>* files) {
  std::string t;
  Json j;
  if (!safeRead(v, dir + "/" + kReceipt, t) || !Json::parse(t.data(), t.size(), j)) return false;
  if (g.man.parse(j["manifest"].str())) return false;
  g.bytes = (uint64_t)j["bytes"].integer(), g.trust = (Trust)std::clamp<int64_t>(j["trust"].integer(), 0, 2);
  if (files) {
    files->clear();
    for (const Json& f : j["files"].items()) {
      if (!safePath(f["path"].str())) return false;
      files->push_back({f["path"].str(), (uint64_t)f["size"].integer(), f["sha"].str()});
    }
  }
  return true;
}
std::string Library::repair(Volume& v) {
  std::vector<Entry> l;
  std::string said;
  if (!v.list(kGames, l)) return said;
  auto ends = [](const std::string& s, const char* e) { return s.size() > 4 && !strcasecmp(s.c_str() + s.size() - 4, e); };
  for (const Entry& e : l)
    if (e.dir && ends(e.name, ".del")) removeTree(v, std::string(kGames) + "/" + e.name);
  for (const Entry& e : l) {
    if (!e.dir || (!ends(e.name, ".new") && !ends(e.name, ".old"))) continue;
    const std::string id = e.name.substr(0, e.name.size() - 4), dir = std::string(kGames) + "/" + id, tmp = std::string(kGames) + "/" + e.name;
    Game g;
    if (!safeId(id.c_str())) continue;
    if (ends(e.name, ".new")) {
      // Con recibo, la copia estaba completa: solo faltaba cambiarla por la anterior.
      if (readReceipt(v, tmp, g, nullptr) && g.man.id.is(id.c_str())) {
        if (v.isDir(dir.c_str())) removeTree(v, dir + ".old"), v.rename(dir.c_str(), (dir + ".old").c_str());
        if (!v.isDir(dir.c_str()) && v.rename(tmp.c_str(), dir.c_str())) said = format(L("Instalación de %s terminada tras una interrupción.", "Interrupted install of %s completed."), (const char*)g.man.name);
      } else if (removeTree(v, tmp))
        said = format(L("La instalación de %s se cortó. Vuelve a instalarlo.", "The install of %s was interrupted. Install it again."), id.c_str());
    }
  }
  if (v.list(kGames, l))
    for (const Entry& e : l) {
      if (!e.dir || !ends(e.name, ".old")) continue;
      const std::string id = e.name.substr(0, e.name.size() - 4), dir = std::string(kGames) + "/" + id, old = std::string(kGames) + "/" + e.name;
      Game g;
      if (!safeId(id.c_str())) continue;
      if (readReceipt(v, dir, g, nullptr)) removeTree(v, old);
      else if (!v.isDir(dir.c_str())) v.rename(old.c_str(), dir.c_str());
    }
  return said;
}
std::string Library::verify(const Game& g, bool deep, const Progress& p) {
  if (g.slot < 0) return "?";
  Volume& v = vols_->at(g.slot);
  Game r;
  std::vector<InstalledFile> f;
  if (!readReceipt(v, g.dir(), r, &f)) return kReceipt;
  for (const InstalledFile& x : f) {
    const std::string q = g.dir() + "/" + x.path;
    if (v.size(q.c_str()) != (int64_t)x.size) return x.path;
    if (!deep) continue;
    uint8_t d[32], want[32];
    if (!unhex(x.sha, want, 32) || !hashFile(v, q, d, p) || memcmp(d, want, 32)) return x.path;
  }
  return "";
}
void Library::scan(int slot) {
  Volume& v = vols_->at(slot);
  if (!v.ready()) return;
  const std::string said = repair(v);
  if (!said.empty()) ev_->post(Ev::Note, 2, said);
  std::vector<Game> found;
  std::vector<Entry> l;
  if (v.list(kGames, l))
    for (const Entry& e : l) {
      Game g;
      if (!e.dir || !safeId(e.name.c_str())) continue;
      g.slot = slot, g.serial = v.info().serial, g.driveBytes = v.info().bytes, g.drive = v.info().name;
      const bool ok = readReceipt(v, std::string(kGames) + "/" + e.name, g, nullptr) && !strcasecmp(g.man.id, e.name.c_str());
      if (!ok) {
        g.man = Manifest{}, g.man.id = e.name.c_str(), g.man.name = e.name.c_str(), g.state = Game::State::Damaged;
      } else if (compatible(g.man)) g.state = Game::State::TooNew;
      else if (!verify(g, false).empty()) g.state = Game::State::Damaged;
      found.push_back(std::move(g));
    }
  std::vector<Package> pk;
  for (const char* d : {"", "SunPlay", "SunPlay/paquetes"}) {
    if (!v.list(d, l)) continue;
    for (const Entry& e : l) {
      if (e.dir || e.name.size() < 5 || e.name[0] == '.' || strcasecmp(e.name.c_str() + e.name.size() - 4, ".spg") || pk.size() >= 40) continue;
      const std::string path = std::string(d) + (*d ? "/" : "") + e.name;
      SpgReader r;
      const char* why = r.open(v, path);
      if (!why) why = compatible(r.man);
      if (why && r.man.name.empty()) r.man.name = e.name.c_str();
      pk.push_back({r.man, slot, path, e.size, r.unpacked, r.trust, why ? why : ""});
    }
  }
  if (!v.ready()) return;
  {
    Lock k(m_);
    games_.erase(std::remove_if(games_.begin(), games_.end(), [&](const Game& g) { return g.serial == v.info().serial && g.driveBytes == v.info().bytes; }), games_.end());
    games_.insert(games_.end(), found.begin(), found.end());
    pkgs_.erase(std::remove_if(pkgs_.begin(), pkgs_.end(), [&](const Package& p) { return p.slot == slot; }), pkgs_.end());
    pkgs_.insert(pkgs_.end(), pk.begin(), pk.end());
  }
  save();
  ev_->post(Ev::LibraryChanged, slot), ev_->post(Ev::PackagesChanged, slot, pk.empty() ? "" : (const char*)pk[0].man.name);
}
void Library::rescan() {
  for (int i = 0; i < Volumes::kMax; ++i) scan(i);
}
void Library::driveLost(int slot) {
  Lock k(m_);
  for (Game& g : games_)
    if (g.slot == slot) g.state = Game::State::Unavailable;
  pkgs_.erase(std::remove_if(pkgs_.begin(), pkgs_.end(), [&](const Package& p) { return p.slot == slot; }), pkgs_.end());
}
std::vector<Game> Library::games() const {
  Lock k(m_);
  return games_;
}
std::vector<Package> Library::packages() const {
  Lock k(m_);
  return pkgs_;
}
bool Library::find(const char* id, Game& out) const {
  Lock k(m_);
  bool any = false;
  for (const Game& g : games_)
    if (g.man.id.is(id) && (!any || (out.state != Game::State::Ready && g.state == Game::State::Ready))) out = g, any = true;
  return any;
}
bool Library::uninstall(const Game& g, std::string& error) {
  if (g.slot < 0 || !vols_->at(g.slot).ready()) return error = L("Conecta la unidad donde está instalado.", "Connect the drive where it is installed."), false;
  Volume& v = vols_->at(g.slot);
  if (!safeId(g.man.id)) return false;
  // Primero deja de estar "instalado": un corte a medias no deja un juego roto en la biblioteca.
  safeRemove(v, g.dir() + "/" + kReceipt);
  const std::string gone = g.dir() + ".del";
  removeTree(v, gone);
  if (!removeTree(v, v.rename(g.dir().c_str(), gone.c_str()) ? gone : g.dir())) return error = L("No se han podido borrar todos los archivos.", "Some files could not be deleted."), false;
  forget(g.man.id, g.serial);
  return true;
}
void Library::forget(const char* id, uint32_t serial) {
  {
    Lock k(m_);
    games_.erase(std::remove_if(games_.begin(), games_.end(), [&](const Game& g) { return g.man.id.is(id) && g.serial == serial; }), games_.end());
  }
  save();
  ev_->post(Ev::LibraryChanged);
}
void Library::save() {
  Volume* v = vols_->internal();
  if (!v || !v->ready()) return;
  JsonWriter w;
  w.open().list("games");
  for (const Game& g : games()) {
    if (g.slot >= 0 && vols_->at(g.slot).info().kind == DriveKind::Internal) continue;
    w.open().put("id", g.man.id).put("name", g.man.name).put("version", g.man.version).put("developer", g.man.developer).put("serial", (int64_t)g.serial).put("bytes", (int64_t)g.driveBytes).put("drive", g.drive).put("size", (int64_t)g.bytes).close();
  }
  w.close().close();
  std::string old;
  if (safeRead(*v, kKnown, old) && old == w.text()) return;  // no gastar la Flash sin motivo
  v->mkdirs("SunPlay"), safeWrite(*v, kKnown, w.text().data(), (uint32_t)w.text().size());
}
void Library::load() {
  Volume* v = vols_->internal();
  std::string t;
  Json j;
  if (!v || !safeRead(*v, kKnown, t) || !Json::parse(t.data(), t.size(), j)) return;
  Lock k(m_);
  for (const Json& g : j["games"].items()) {
    Game x;
    x.man.id = g["id"].str(), x.man.name = g["name"].str(), x.man.version = g["version"].str(), x.man.developer = g["developer"].str();
    x.serial = (uint32_t)g["serial"].integer(), x.driveBytes = (uint64_t)g["bytes"].integer(), x.drive = g["drive"].str(), x.bytes = (uint64_t)g["size"].integer();
    x.state = Game::State::Unavailable;
    bool have = false;
    for (const Game& o : games_) have |= o.serial == x.serial && o.driveBytes == x.driveBytes;
    if (!have && safeId(x.man.id)) games_.push_back(x);
  }
}
}  // namespace sp
