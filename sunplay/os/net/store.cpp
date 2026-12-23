#include "os/net/store.h"
#include <algorithm>
#include <memory>
#include "os/base/json.h"
#include "os/base/sha256.h"
namespace sp {
static const char kDir[] = "SunPlay/descargas";
std::string Store::resolve(const std::string& base, const std::string& r) {
  auto web = [](const std::string& u) { return !u.compare(0, 8, "https://") || !u.compare(0, 7, "http://"); };
  if (r.size() > 400 || r.find_first_of(" \r\n\t\"<>\\") != std::string::npos) return "";
  if (web(r)) return r;
  if (r.empty() || !web(base) || r.find("://") != std::string::npos || r.find("..") != std::string::npos) return "";
  const size_t host = base.find("//") + 2, first = base.find('/', host);
  if (r[0] == '/') return base.substr(0, first) + r;
  const size_t q = base.find('?'), last = base.rfind('/', q);
  return (last < host ? base + "/" : base.substr(0, last + 1)) + r;
}
static bool item(const Json& g, const std::string& base, StoreItem& o, bool system) {
  JsonWriter w;  // el catalogo repite los datos del manifiesto: se validan igual que los de un paquete
  w.open().put("format", (int64_t)1).put("type", system ? "system" : "game").put("id", g["id"].str("sunplay-os")).put("name", g["name"].str("SunPlay OS")).put("version", g["version"].str());
  w.put("developer", g["developer"].str()).put("description", g["description"].str()).put("min_os", g["min_os"].str("1.0.0")).put("arch", g["arch"].str("esp32p4"));
  w.put("exec", "x").put("icon", "x").put("cover", "x").put("firmware", "x").close();
  uint8_t d[32];
  o.sha = g["sha256"].str(), o.size = (uint64_t)std::max<int64_t>(0, g["size"].integer()), o.unpacked = (uint64_t)std::max<int64_t>(0, g["unpacked"].integer());
  o.url = Store::resolve(base, g["url"].str()), o.cover = Store::resolve(base, g["cover"].str());
  return !o.man.parse(w.text()) && !o.url.empty() && o.size > 64 && o.size <= 0x7FFFFFFF && unhex(o.sha, d, 32);
}
bool Store::parse(const std::string& t, const std::string& base, Catalog& c) {
  Json j;
  if (!Json::parse(t.data(), t.size(), j) || j["format"].integer() != 1) return false;
  c.games.clear(), c.system = StoreItem{};
  for (const Json& g : j["games"].items()) {
    StoreItem i;
    if (c.games.size() < 100 && item(g, base, i, false)) c.games.push_back(std::move(i));
  }
  if (j["system"].isObject()) {
    StoreItem i;
    if (item(j["system"], base, i, true)) c.system = std::move(i);
  }
  return true;
}
static std::string httpWhy(int s) {
  if (s == 404) return L("El servidor no tiene ese archivo (404).", "The server does not have that file (404).");
  return format(L("El servidor ha respondido con el error %d.", "The server answered with error %d."), s);
}
std::string Store::get(const std::string& url, std::string& body, uint32_t max) {
  std::string e;
  const std::unique_ptr<HttpBody> h(hal_.httpGet(url.c_str(), 0, e));
  if (!h) return e;
  if (h->status != 200) return httpWhy(h->status);
  body.clear();
  char b[1024];
  int n;
  while ((n = h->read(b, sizeof b)) > 0)
    if (body.append(b, (size_t)n).size() > max) return L("La respuesta del servidor es demasiado grande.", "The server response is too big.");
  return n < 0 ? std::string(L("Se ha cortado la conexión.", "The connection was lost.")) : "";
}
void Store::refresh(const std::string& url, bool online) {
  auto set = [&](Catalog::State s, std::string e = {}) {
    {
      Lock l(m_);
      c_.state = s, c_.error = std::move(e), c_.from = url;
    }
    ev_.post(Ev::StoreChanged);
  };
  if (resolve("", url).empty()) return set(Catalog::State::NoServer);
  if (!online) return set(Catalog::State::Offline);
  set(Catalog::State::Loading);
  std::string body, e = get(url, body, 200000);
  Catalog c;
  if (!e.empty()) return set(Catalog::State::Failed, e);
  if (!parse(body, url, c)) return set(Catalog::State::Failed, L("El catálogo del servidor no es válido.", "The server catalog is not valid."));
  {
    Lock l(m_);
    c_.games = std::move(c.games), c_.system = std::move(c.system);
  }
  set(Catalog::State::Ready);
  Lock l(m_);
  if (!c_.system.url.empty() && compareVersions(c_.system.man.version, kOsVersion) > 0) ev_.post(Ev::UpdateFound, 0, (const char*)c_.system.man.version);
}

static std::string part(const StoreItem& i) { return format("%s/%s-%.10s.part", kDir, (const char*)i.man.id, (const char*)i.sha); }  // otra version tiene otra suma: no se mezclan
uint64_t Downloader::partial(Volume& v, const StoreItem& i) { return (uint64_t)std::max<int64_t>(0, v.size(part(i).c_str())); }
void Downloader::discard(Volume& v, const StoreItem& i) { v.remove(part(i).c_str()); }
std::string Downloader::fetch(const StoreItem& i, int slot, JobState& s, std::string& path) {
  auto fail = [&](std::string w) { return s.step = s.cancel ? JobState::Cancelled : JobState::Failed, s.cancel ? std::string(L("Descarga cancelada.", "Download cancelled.")) : w; };
  Volume& v = vols_.at(slot);
  s.cancel = false, s.start(JobState::Downloading, i.size);
  const std::string p = part(i);
  uint64_t have = partial(v, i), total, free;
  if (have > i.size) v.remove(p.c_str()), have = 0;
  if (!v.space(total, free)) return fail(L("La unidad no está conectada.", "The drive is not connected."));
  if (free < i.size - have + (2 << 20)) return fail(format(L("Hacen falta %s y hay %s.", "It needs %s and there is %s."), sizeText(i.size - have + (2 << 20)).c_str(), sizeText(free).c_str()));
  if (!v.mkdirs(kDir)) return fail(L("No se puede escribir en la unidad de destino.", "The destination drive cannot be written."));
  struct Free { void operator()(void* q) const { memFree(q); } };
  constexpr uint32_t kBuf = 32768;
  const std::unique_ptr<uint8_t, Free> buf((uint8_t*)bigAlloc(kBuf, 64));
  if (!buf) return fail(L("No hay memoria.", "Out of memory."));
  int tries = 0;
  std::string why;
  while (have < i.size) {
    while (s.pause && !s.cancel) sleepMs(50);
    if (s.cancel) return discard(v, i), fail("");
    const std::unique_ptr<HttpBody> h(hal_.httpGet(i.url.c_str(), have, why));
    const uint64_t before = have;
    if (h && have && h->status == 200) v.remove(p.c_str()), have = 0;  // el servidor no sabe continuar: desde el principio
    if (h && h->status != 200 && h->status != 206) return fail(httpWhy(h->status));
    if (h) {
      const int f = v.append(p.c_str());
      if (f < 0) return fail(L("No se puede escribir en la unidad de destino.", "The destination drive cannot be written."));
      const uint64_t t0 = micros(), from = have;
      uint64_t synced = have;
      int n = 0;
      bool ok = true;
      while (ok && have < i.size && !s.cancel && !s.pause && (n = h->read(buf.get(), (int)std::min<uint64_t>(kBuf, i.size - have))) > 0) {
        ok = v.write(f, buf.get(), (uint32_t)n);
        have += (uint32_t)n, s.doneKb = (uint32_t)(have >> 10);
        if (const uint64_t dt = micros() - t0; dt > 500000) s.rateKb = (uint32_t)(((have - from) * 1000000 / dt) >> 10);
        if (have - synced > (4u << 20)) v.sync(f), synced = have;
      }
      ok = v.close(f) && ok;
      if (!ok) return fail(v.ready() ? L("Error al escribir en la unidad de destino.", "Error writing to the destination drive.") : L("Se ha desconectado la unidad de destino.", "The destination drive was disconnected."));
      if (n <= 0 && have < i.size) why = L("Se ha cortado la conexión.", "The connection was lost.");
    }
    if (have >= i.size || s.pause || s.cancel) continue;
    tries = have > before ? 1 : tries + 1;  // mientras avance, se insiste
    if (tries > 4) return fail(why);
    for (int k = 0; k < 10 * tries && !s.cancel; ++k) sleepMs(100);
  }
  s.start(JobState::Verifying, i.size);
  uint8_t d[32], want[32];
  uint64_t done = 0;
  unhex(i.sha, want, 32);
  if (!hashFile(v, p, d, [&](uint64_t n) { return done += n, s.doneKb = (uint32_t)(done >> 10), !s.cancel; })) return fail(L("No se puede leer lo descargado.", "The download cannot be read."));
  if (memcmp(d, want, 32)) return discard(v, i), fail(L("La descarga no coincide con el original y se ha borrado. Vuelve a intentarlo.", "The download does not match the original and was deleted. Try again."));
  return path = p, "";
}
}  // namespace sp
