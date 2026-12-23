#include "os/system/settings.h"
#include <algorithm>
#include "os/base/json.h"
namespace sp {
static const char kKey[] = "ajustes", kFile[] = "SunPlay/perfiles.json";
static int in(const Json& j, int lo, int hi, int def) { return j.type == Json::Number ? (int)std::clamp<int64_t>(j.integer(), lo, hi) : def; }
bool Settings::load(Hal& h) {
  std::string t(2048, 0);
  const int n = h.kvGet(kKey, &t[0], t.size());
  Json j;
  if (n <= 0 || !Json::parse(t.data(), (size_t)n, j)) return false;
  brightness = in(j["brightness"], 10, 100, 80), batteryFitted = j["battery"].boolean(), resolutionSync = j["res_sync"].boolean();
  savesOn = in(j["saves_on"], 0, 1, 0), utcOffset = in(j["utc"], -48, 56, 0), wifiOn = j["wifi"].boolean();
  ssid = j["ssid"].str(), pass = j["pass"].str(), storeUrl = j["store"].str(), updateUrl = j["update"].str();
  return true;
}
bool Settings::save(Hal& h) const {
  JsonWriter w;
  w.open().put("brightness", (int64_t)brightness).flag("battery", batteryFitted).flag("res_sync", resolutionSync).put("saves_on", (int64_t)savesOn).put("utc", (int64_t)utcOffset);
  w.flag("wifi", wifiOn).put("ssid", ssid).put("pass", pass).put("store", storeUrl).put("update", updateUrl).close();
  return h.kvSet(kKey, w.text().data(), w.text().size());
}
void Profiles::load() {
  Volume* v = vols_->internal();
  std::string t;
  Json j;
  if (!v || !safeRead(*v, kFile, t) || !Json::parse(t.data(), t.size(), j)) return;
  std::vector<Profile> l;
  for (const Json& p : j["profiles"].items()) {
    if ((int)l.size() == kMax) break;
    Profile x;
    x.id = in(p["id"], 1, 9999, 1), x.name = p["name"].str(), x.icon = in(p["icon"], 0, 5, 0), x.volume = in(p["volume"], 0, 100, 70);
    x.sounds = p["sounds"].boolean(true), x.reducedMotion = p["reduced"].boolean(), x.mouseSpeed = in(p["mouse"], 1, 10, 5), x.english = p["english"].boolean();
    for (const Json& g : p["history"].items())
      if (x.history.size() < 40) x.history.push_back({g["game"].str(), g["last"].integer(), (uint32_t)g["order"].integer(), (uint32_t)g["seconds"].integer(), (uint32_t)g["times"].integer()});
    if (!x.name.empty()) l.push_back(std::move(x));
  }
  if (l.empty()) return;
  list_ = std::move(l), active_ = 0;
  select(in(j["active"], 1, 9999, 1));
}
std::string Profiles::text() const {
  JsonWriter w;
  w.open().put("active", (int64_t)active().id).list("profiles");
  for (const Profile& p : list_) {
    w.open().put("id", (int64_t)p.id).put("name", p.name).put("icon", (int64_t)p.icon).put("volume", (int64_t)p.volume).flag("sounds", p.sounds).flag("reduced", p.reducedMotion);
    w.put("mouse", (int64_t)p.mouseSpeed).flag("english", p.english).list("history");
    for (const auto& g : p.history) w.open().put("game", g.game).put("last", g.last).put("order", (int64_t)g.order).put("seconds", (int64_t)g.seconds).put("times", (int64_t)g.times).close();
    w.close().close();
  }
  w.close().close();
  return w.text();
}
bool Profiles::store(const std::string& t) {
  Volume* v = vols_->internal();
  return v && v->ready() && v->mkdirs("SunPlay") && safeWrite(*v, kFile, t.data(), (uint32_t)t.size());
}
static bool goodName(const char* n) { return *n && *n != ' ' && strlen(n) < 24; }
bool Profiles::add(const char* n) {
  if (!goodName(n) || (int)list_.size() >= kMax) return false;
  Profile p;
  for (const Profile& q : list_) p.id = std::max(p.id, q.id + 1);
  p.name = n, p.icon = p.id % 6, p.english = active().english;
  list_.push_back(p);
  return true;
}
bool Profiles::rename(int id, const char* n) {
  if (!goodName(n)) return false;
  for (Profile& p : list_)
    if (p.id == id) return p.name = n, true;
  return false;
}
bool Profiles::remove(int id) {
  if (list_.size() < 2) return false;
  const int now = active().id;
  const size_t before = list_.size();
  list_.erase(std::remove_if(list_.begin(), list_.end(), [&](const Profile& p) { return p.id == id; }), list_.end());
  active_ = 0;
  select(now);
  return list_.size() < before;
}
bool Profiles::select(int id) {
  for (size_t i = 0; i < list_.size(); ++i)
    if (list_[i].id == id) return active_ = (int)i, englishUi = list_[i].english, true;
  return false;
}
void Profiles::played(const char* game, int64_t now, uint32_t s, bool launch) {
  Profile& p = active();
  Profile::Played* q = nullptr;
  uint32_t top = 0;
  for (auto& g : p.history) {
    top = std::max(top, g.order);
    if (g.game.is(game)) q = &g;
  }
  if (!q) p.history.push_back({game, 0, 0, 0, 0}), q = &p.history.back();
  q->order = top + 1, q->seconds += s, q->times += launch;
  if (now) q->last = now;
}
}  // namespace sp
