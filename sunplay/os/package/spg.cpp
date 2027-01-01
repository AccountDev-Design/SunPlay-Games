#include "os/package/spg.h"
#include <algorithm>
#include <memory>
#include "os/base/crc.h"
#include "os/base/json.h"
#include "os/base/sha256.h"
namespace sp {
const char kOsVersion[] = "1.0.0";
const uint8_t* officialKey = nullptr;
static constexpr uint32_t kBlock = 65536, kMaxManifest = 32768, kMaxFiles = 512;
#define BAD_PACKAGE L("El paquete está dañado.", "The package is damaged.")

const char* Manifest::parse(const std::string& text) {
  Json j;
  if (!Json::parse(text.data(), text.size(), j) || !j.isObject()) return BAD_PACKAGE;
  if (j["format"].integer() != 1) return L("El paquete usa un formato más nuevo.", "The package uses a newer format.");
  id = j["id"].str(), name = j["name"].str(), version = j["version"].str(), minOs = j["min_os"].str("1.0.0");
  developer = j["developer"].str(), description = j["description"].str();
  if (description.size() > 2000) description.resize(2000);
  if (strcmp(j["type"].str("game"), "game")) return L("No es un juego. SunPlay OS se actualiza desde un PC.", "Not a game. SunPlay OS is updated from a PC.");
  exec = j["exec"].str(), icon = j["icon"].str(), cover = j["cover"].str();
  const Json &r = j["requires"], &v = j["video"];
  psramKb = (uint32_t)std::clamp<int64_t>(r["psram_kb"].integer(), 0, 1 << 20), fastKb = (uint32_t)std::clamp<int64_t>(r["fast_kb"].integer(), 0, 1 << 20);
  keyboard = r["keyboard"].boolean(), mouse = r["mouse"].boolean();
  previous.clear();                                // nombres que tuvo antes: sus partidas siguen valiendo
  for (const Json& p : j["previous"].items()) if (previous.size() < 4 && safeId(p.str()) && strlen(p.str()) <= 40 && !id.is(p.str())) previous.emplace_back(p.str());
  videoW = (int)v["w"].integer(), videoH = (int)v["h"].integer(), videoSync = v["system_resolution"].boolean();
  if (!safeId(id) || name.empty() || version.empty() || strlen(j["id"].str()) > 40) return BAD_PACKAGE;
  if (strcmp(j["arch"].str(), "esp32p4") && strcmp(j["arch"].str(), "any")) return L("El paquete es para otro procesador.", "The package is for another processor.");
  if (!safePath(exec) || !safePath(icon) || !safePath(cover)) return BAD_PACKAGE;
  return nullptr;
}
const char* compatible(const Manifest& m) {
  if (compareVersions(kOsVersion, m.minOs) < 0) return L("Necesita una versión más nueva de SunPlay OS.", "It needs a newer SunPlay OS.");
  return nullptr;
}
void SpgReader::close() {
  if (f_ >= 0) v_->close(f_);
  f_ = -1;
}
const SpgEntry* SpgReader::find(const char* p) const {
  for (const SpgEntry& e : files)
    if (!strcmp(e.path, p)) return &e;
  return nullptr;
}
const char* SpgReader::open(Volume& v, const std::string& path) {
  close();
  v_ = &v, files.clear(), unpacked = 0, trust = Trust::Unsigned;
  const int64_t size = v.size(path.c_str());
  f_ = v.open(path.c_str(), false);
  const char* const gone = L("No se puede leer el paquete.", "The package cannot be read.");
  if (f_ < 0) return gone;
  SpgHeader h;
  if (v.read(f_, 0, &h, sizeof h) != (int32_t)sizeof h) return gone;
  if (memcmp(h.magic, "SPG1", 4)) return L("El archivo no es un paquete de SunPlay.", "The file is not a SunPlay package.");
  if (crc32(&h, 60) != h.crc) return BAD_PACKAGE;
  if (h.version != 1 || h.header != sizeof h) return L("El paquete usa un formato más nuevo.", "The package uses a newer format.");
  if (h.total > 0x7FFFFFFF) return L("El paquete pasa de 2 GB.", "The package is over 2 GB.");
  if ((int64_t)h.total != size) return L("El paquete está incompleto.", "The package is incomplete.");
  if (!h.manifest || h.manifest > kMaxManifest || !h.files || h.files > kMaxFiles || h.index != h.files * sizeof(SpgEntry) || (h.sign && h.sign != 136)) return BAD_PACKAGE;
  const uint64_t data = sizeof h + (uint64_t)h.manifest + h.index + h.sign;
  if (data > h.total) return BAD_PACKAGE;
  manifestText.resize(h.manifest), files.resize(h.files);
  if (v.read(f_, sizeof h, &manifestText[0], h.manifest) != (int32_t)h.manifest) return gone;
  if (v.read(f_, sizeof h + h.manifest, files.data(), h.index) != (int32_t)h.index) return gone;
  if (crc32(files.data(), h.index, crc32(manifestText.data(), h.manifest)) != h.meta) return BAD_PACKAGE;
  // Firma: "SPK1", 4 bytes, clave publica (64) y firma (64)
  if (h.sign) {
    uint8_t s[136], d[32];
    if (v.read(f_, sizeof h + h.manifest + h.index, s, sizeof s) != (int32_t)sizeof s) return gone;
    Sha256 x;
    x.add(&h, sizeof h), x.add(manifestText.data(), manifestText.size()), x.add(files.data(), h.index);
    x.end(d);
    if (memcmp(s, "SPK1\0\0\0\0", 8) || !verifyP256(s + 8, d, s + 72)) trust = Trust::Broken;
    else trust = officialKey && !memcmp(officialKey, s + 8, 64) ? Trust::Official : Trust::Unknown;
    if (trust == Trust::Broken) return L("La firma del paquete no es válida: alguien lo ha modificado.", "Invalid package signature: it has been modified.");
  }
  for (size_t i = 0; i < files.size(); ++i) {
    SpgEntry& e = files[i];
    if (memchr(e.path, 0, sizeof e.path) == nullptr || !safePath(e.path) || !strcasecmp(e.path, "instalado.json")) return L("El paquete contiene rutas no permitidas.", "The package has forbidden paths.");
    if (e.method > 1 || e.offset < data || e.offset > h.total || e.packed > h.total - e.offset || e.size > 0x7FFFFFFF || (!e.method && e.packed != e.size)) return BAD_PACKAGE;
    for (size_t k = 0; k < i; ++k)
      if (!strcasecmp(files[k].path, e.path)) return BAD_PACKAGE;  // FAT no distingue mayusculas
    unpacked += e.size;
  }
  if (const char* w = man.parse(manifestText)) return w;
  for (const char* p : {(const char*)man.exec, (const char*)man.icon, (const char*)man.cover})
    if (!find(p)) return BAD_PACKAGE;
  return nullptr;
}
SpgReader::Result SpgReader::extract(const SpgEntry& e, const std::function<bool(const uint8_t*, uint32_t)>& sink) {
  struct Free { void operator()(void* p) const { memFree(p); } };
  const std::unique_ptr<uint8_t, Free> in((uint8_t*)bigAlloc(kBlock + 1024, 64)), out((uint8_t*)bigAlloc(e.method ? kBlock : 64, 64));
  if (!in || !out) return Result::NoMemory;
  Sha256 h;
  uint64_t at = e.offset, done = 0;
  const uint64_t end = e.offset + e.packed;
  while (done < e.size) {
    const uint32_t n = (uint32_t)std::min<uint64_t>(kBlock, e.size - done);
    const uint8_t* p = in.get();
    if (!e.method) {
      if (v_->read(f_, at, in.get(), n) != (int32_t)n) return Result::ReadError;
      at += n;
    } else {
      uint32_t w;
      if (end - at < 4) return Result::Corrupt;
      if (v_->read(f_, at, &w, 4) != 4) return Result::ReadError;
      at += 4;
      const bool stored = w >> 31;
      w &= 0x7FFFFFFF;
      if (w > kBlock + 1024 || w > end - at || (stored && w != n)) return Result::Corrupt;
      if (v_->read(f_, at, in.get(), w) != (int32_t)w) return Result::ReadError;
      at += w;
      if (!stored) {
        if (!inflateBlock(in.get(), w, out.get(), n)) return Result::Corrupt;
        p = out.get();
      }
    }
    h.add(p, n);
    if (!sink(p, n)) return Result::Stopped;
    done += n;
  }
  uint8_t d[32];
  h.end(d);
  return at == end && !memcmp(d, e.sha, 32) ? Result::Ok : Result::Corrupt;
}
bool SpgReader::extractTo(const SpgEntry& e, std::string& o, uint32_t max) {
  o.clear();
  if (e.size > max) return false;
  return extract(e, [&](const uint8_t* p, uint32_t n) { return o.append((const char*)p, n), true; }) == Result::Ok;
}
}  // namespace sp
