#include "os/saves/saves.h"
#include <algorithm>
#include <cstring>
#include "os/base/json.h"
#include "os/base/sha256.h"
namespace sp {
static const char kRoot[] = "SunPlay/partidas", kBack[] = "SunPlay/respaldo", kSums[] = "/sumas.json", kHere[] = "/.aqui";
std::string Saves::dir(int p, const char* g) { return format("%s/p%d/%s", kRoot, p, g); }
std::string Saves::backupDir(int p, const char* g) { return format("%s/p%d/%s", kBack, p, g); }
bool Saves::writable(Volume& v, const std::string& d) {
  uint64_t total, free;
  if (!v.ready() || (v.space(total, free) && free < kRoom)) return false;
  const std::string f = d + "/prueba.tmp";
  const int h = v.open(f.c_str(), true);
  if (h < 0) return false;
  uint8_t a[512], b[512] = {};
  memset(a, 0x5A, sizeof a);
  bool ok = v.write(h, a, sizeof a);
  ok = v.close(h) && ok;
  if (const int r = ok ? v.open(f.c_str(), false) : -1; r >= 0) ok = v.read(r, 0, b, sizeof b) == (int32_t)sizeof b && !memcmp(a, b, sizeof a), v.close(r);
  else ok = false;
  v.remove(f.c_str());
  return ok;
}
Volume* Saves::home(const Settings& s, int gameSlot, int p, const char* g, bool* moved) {
  Volume *in = vols_.internal(), *own = gameSlot >= 0 ? &vols_.at(gameSlot) : nullptr;
  if (s.savesOn == 1 && own) return own;
  if (!in || !in->ready()) return own;
  if (!own || !own->ready()) return in;
  if (in == own) return in;
  const std::string d = dir(p, g), old = d + ".old";  // .old: un cambio de carpeta cortado, que arregla mend()
  if (own->size((d + kHere).c_str()) >= 0) return own;   // ya se pasaron
  if (in->isDir(d.c_str()) || in->isDir(old.c_str())) {
    mend(*in, p, g);
    if (writable(*in, d)) return in;
    // Hay partidas, pero ya no cabe otra: se copian a la unidad del juego y se sigue alli. Las de la interna se quedan como estan
    if (!own->isDir(d.c_str()) && !own->isDir(old.c_str())) {
      const std::string tmp = d + ".new";
      if (!removeTree(*own, tmp) || !copyTree(*in, d, *own, tmp) || !own->rename(tmp.c_str(), d.c_str())) return removeTree(*own, tmp), in;
    } else return in;                              // en las dos hay: no se mezcla nada; el juego avisara de que no puede guardar
    const int h = own->open((d + kHere).c_str(), true);
    if (h >= 0) own->write(h, "1", 1), own->close(h);
    if (moved) *moved = true;
    return own;
  }
  if (own->isDir(d.c_str()) || own->isDir(old.c_str())) return own;
  return in->mkdirs(d.c_str()) && writable(*in, d) ? in : own;
}
bool Saves::inherit(int gameSlot, int p, const char* g, const std::vector<Str<41>>& previous) {
  Volume* const at[2] = {vols_.internal(), gameSlot >= 0 ? &vols_.at(gameSlot) : nullptr};
  auto there = [&](const char* id) -> Volume* {
    for (Volume* v : at) if (v && v->ready() && (v->isDir(dir(p, id).c_str()) || v->isDir((dir(p, id) + ".old").c_str()))) return v;
    return nullptr;
  };
  if (previous.empty() || there(g)) return false;
  for (const auto& b : previous) {
    if (!there(b)) continue;
    // Si se pasaron de la interna a la del juego, las buenas son las de alli: lo dice la marca
    Volume* from = at[1] && at[1]->ready() && at[1]->size((dir(p, b) + kHere).c_str()) >= 0 ? at[1] : there(b);
    mend(*from, p, b);
    uint64_t need = kRoom, total, free;              // lo que ocupan, y sitio para que el juego siga guardando
    std::function<void(const std::string&, int)> walk = [&](const std::string& d, int depth) {
      std::vector<Entry> l;
      if (depth > 6 || !from->list(d.c_str(), l)) return;
      for (const Entry& e : l) if (e.dir) walk(d + "/" + e.name, depth + 1); else need += e.size + 4096;
    };
    walk(dir(p, b), 0);
    for (Volume* to : {from, at[1]}) {
      if (!to || !to->ready() || (to->space(total, free) && free < need)) continue;
      const std::string d = dir(p, g), tmp = d + ".new";
      if (removeTree(*to, tmp) && copyTree(*from, dir(p, b), *to, tmp) && to->rename(tmp.c_str(), d.c_str())) return true;
      removeTree(*to, tmp);
    }
    return false;                                  // no cabe en ningun sitio: el juego empieza de cero, y las de antes siguen donde estaban
  }
  return false;
}
void Saves::mend(Volume& v, int p, const char* g) {
  for (const std::string& d : {dir(p, g), backupDir(p, g)})
    if (!v.isDir(d.c_str()) && v.isDir((d + ".old").c_str())) v.rename((d + ".old").c_str(), d.c_str());
}
std::vector<SaveSet> Saves::list() {
  std::vector<SaveSet> out;
  for (int i = 0; i < Volumes::kMax; ++i) {
    Volume& v = vols_.at(i);
    std::vector<Entry> ps, gs, fs;
    if (!v.ready() || !v.list(kRoot, ps)) continue;
    for (const Entry& p : ps) {
      const int id = p.dir && (p.name[0] | 32) == 'p' ? atoi(p.name.c_str() + 1) : 0;
      if (id <= 0 || !v.list((std::string(kRoot) + "/" + p.name).c_str(), gs)) continue;
      for (const Entry& g : gs) {
        if (!g.dir || !safeId(g.name.c_str())) continue;
        SaveSet s;
        s.game = g.name.c_str(), s.profile = id, s.slot = i;
        std::function<void(const std::string&, int)> walk = [&](const std::string& d, int depth) {
          std::vector<Entry> l;
          if (depth > 6 || !v.list(d.c_str(), l)) return;
          for (const Entry& e : l) {
            if (e.dir) walk(d + "/" + e.name, depth + 1);
            else ++s.files, s.bytes += e.size, s.time = std::max(s.time, e.time);
          }
        };
        walk(dir(id, g.name.c_str()), 0);
        s.backup = v.isDir(backupDir(id, g.name.c_str()).c_str());
        if (s.files) out.push_back(s);
      }
    }
  }
  return out;
}
bool Saves::sums(Volume& v, const std::string& root, std::string& out) {
  std::vector<std::pair<std::string, std::string>> all;
  std::function<bool(const std::string&, int)> walk = [&](const std::string& rel, int depth) {
    std::vector<Entry> l;
    if (depth > 6 || !v.list((root + rel).c_str(), l)) return false;
    for (const Entry& e : l) {
      const std::string r = rel + "/" + e.name;
      uint8_t d[32];
      if (e.dir) {
        if (!walk(r, depth + 1)) return false;
      } else if (r != kSums && r != std::string(kSums) + ".bak" && r != std::string(kSums) + ".tmp") {
        if (!hashFile(v, root + r, d)) return false;
        all.emplace_back(r, hex(d, 32));
      }
    }
    return true;
  };
  if (!walk("", 0)) return false;
  std::sort(all.begin(), all.end());
  JsonWriter w;
  w.open();
  for (const auto& f : all) w.put(f.first.c_str(), f.second.c_str());
  w.close();
  out = w.text();
  return !all.empty();
}
Saves::Health Saves::check(Volume& v, int p, const char* g) {
  std::string want, back, now;
  if (!safeRead(v, backupDir(p, g) + kSums, want)) return Health::NoBackup;
  if (!sums(v, backupDir(p, g), back) || back != want) return Health::Damaged;
  return sums(v, dir(p, g), now) && now == want ? Health::Good : Health::Changed;
}
bool Saves::snapshot(Volume& v, int p, const char* g) {
  const std::string from = dir(p, g), to = backupDir(p, g), tmp = to + ".new", old = to + ".old";
  std::string now, had;
  if (!safeId(g) || !sums(v, from, now)) return false;  // no hay partidas que copiar
  mend(v, p, g);
  if (safeRead(v, to + kSums, had) && had == now) return true;
  std::string copy;
  if (!removeTree(v, tmp) || !copyTree(v, from, v, tmp) || !sums(v, tmp, copy) || copy != now || !safeWrite(v, tmp + kSums, now.data(), (uint32_t)now.size())) return removeTree(v, tmp), false;
  if (!removeTree(v, old) || (v.isDir(to.c_str()) && !v.rename(to.c_str(), old.c_str())) || !v.rename(tmp.c_str(), to.c_str())) return false;
  removeTree(v, old);
  return true;
}
bool Saves::restore(Volume& v, int p, const char* g, std::string& error) {
  const std::string to = dir(p, g), tmp = to + ".new", old = to + ".old";
  const Health h = check(v, p, g);
  if (!safeId(g) || h == Health::NoBackup) return error = L("No hay copia de seguridad.", "There is no backup."), false;
  if (h == Health::Damaged) return error = L("La copia de seguridad está dañada.", "The backup is damaged."), false;
  if (!removeTree(v, tmp) || !copyTree(v, backupDir(p, g), v, tmp)) return error = L("No se ha podido copiar.", "Copy failed."), false;
  safeRemove(v, tmp + kSums);
  if (!removeTree(v, old) || (v.isDir(to.c_str()) && !v.rename(to.c_str(), old.c_str())) || !v.rename(tmp.c_str(), to.c_str())) return error = L("No se ha podido copiar.", "Copy failed."), false;
  return removeTree(v, old);
}
bool Saves::exportTo(const SaveSet& s, int slot, std::string& error) {
  if (slot == s.slot || !safeId(s.game)) return error = L("Elige otra unidad.", "Choose another drive."), false;
  Volume &a = vols_.at(s.slot), &b = vols_.at(slot);
  const std::string d = dir(s.profile, s.game);
  // Si alli ya hay partidas de este juego, antes se guarda una copia de ellas.
  if (b.isDir(d.c_str())) snapshot(b, s.profile, s.game);
  if (!copyTree(a, d, b, d)) return error = L("No se han podido copiar las partidas.", "The saves could not be copied."), false;
  return true;
}
bool Saves::remove(const SaveSet& s) {
  Volume& v = vols_.at(s.slot);
  return safeId(s.game) && removeTree(v, dir(s.profile, s.game)) && removeTree(v, backupDir(s.profile, s.game));
}
}  // namespace sp
