#include "os/storage/safe.h"
#include <memory>
#include "os/base/crc.h"
#include "os/base/sha256.h"
namespace sp {
namespace {
constexpr uint32_t kMagic = 0x31465053, kBuf = 32768;  // "SPF1"
struct Head {
  uint32_t magic, seq, size, crc;  // crc: de seq, size y contenido
};
uint32_t sum(const Head& h, const void* p) { return crc32(p, h.size, crc32(&h.seq, 8)); }
bool readOne(Volume& v, const std::string& p, Head& h, std::string& out) {
  const int f = v.open(p.c_str(), false);
  if (f < 0) return false;
  bool ok = v.read(f, 0, &h, sizeof h) == (int32_t)sizeof h && h.magic == kMagic && h.size <= (1u << 20);
  if (ok) out.resize(h.size), ok = v.read(f, sizeof h, &out[0], h.size) == (int32_t)h.size && sum(h, out.data()) == h.crc;
  v.close(f);
  return ok;
}
struct Free { void operator()(void* p) const { memFree(p); } };
using Buffer = std::unique_ptr<uint8_t, Free>;
Buffer buffer() { return Buffer((uint8_t*)bigAlloc(kBuf, 64)); }
}  // namespace
bool safeRead(Volume& v, const std::string& path, std::string& out, bool* rec) {
  static const char* const kExt[] = {"", ".tmp", ".bak"};
  int from = -1;
  uint32_t seq = 0;
  for (int i = 0; i < 3; ++i) {
    Head h;
    std::string t;
    if (!readOne(v, path + kExt[i], h, t) || (from >= 0 && h.seq <= seq)) continue;
    from = i, seq = h.seq, out = std::move(t);
  }
  if (rec) *rec = from > 0;
  return from >= 0;
}
bool safeWrite(Volume& v, const std::string& path, const void* p, uint32_t n) {
  const std::string tmp = path + ".tmp", bak = path + ".bak";
  Head cur{}, t{};
  std::string old;
  const bool good = readOne(v, path, cur, old);
  uint32_t seq = good ? cur.seq : 0;
  // Resto de un corte: si es mas nuevo que el bueno se asciende; si no, se borra.
  auto promote = [&]() {
    if (good || readOne(v, path, cur, old)) {
      if (v.size(bak.c_str()) >= 0 && !v.remove(bak.c_str())) return false;
      if (!v.rename(path.c_str(), bak.c_str())) return false;
    } else if (v.size(path.c_str()) >= 0 && !v.remove(path.c_str()))
      return false;
    return v.rename(tmp.c_str(), path.c_str());
  };
  if (v.size(tmp.c_str()) >= 0) {
    if (readOne(v, tmp, t, old) && t.seq > seq) {
      seq = t.seq;
      if (!promote()) return false;
    } else if (!v.remove(tmp.c_str()))
      return false;
  }
  if (!seq && readOne(v, bak, t, old)) seq = t.seq;
  Head h{kMagic, seq + 1, n, 0};
  h.crc = sum(h, p);
  const int f = v.open(tmp.c_str(), true);
  if (f < 0) return false;
  bool ok = v.write(f, &h, sizeof h) && v.write(f, p, n);
  ok = v.close(f) && ok;
  if (!ok || !readOne(v, tmp, t, old) || t.crc != h.crc) return v.remove(tmp.c_str()), false;  // releer antes de confiar
  return promote();
}
void safeRemove(Volume& v, const std::string& p) {
  for (const char* e : {".tmp", ".bak", ""}) v.remove((p + e).c_str());
}
static bool wipe(Volume& v, const std::string& p, int depth) {
  std::vector<Entry> l;
  if (depth > 12 || !v.list(p.c_str(), l)) return false;
  for (const Entry& e : l) {
    const std::string q = p + "/" + e.name;
    if (e.dir ? !wipe(v, q, depth + 1) : !v.remove(q.c_str())) return false;
  }
  return v.remove(p.c_str());
}
bool removeTree(Volume& v, const std::string& p, bool any) {
  if (!any && (p.compare(0, 8, "SunPlay/") || p.size() < 9)) return false;
  if (p.empty() || p.find("..") != std::string::npos) return false;
  return !v.isDir(p.c_str()) ? v.ready() : wipe(v, p, 0);
}
uint64_t treeSize(Volume& v, const std::string& p) {
  std::vector<Entry> l;
  uint64_t n = 0;
  if (v.list(p.c_str(), l))
    for (const Entry& e : l) n += e.dir ? treeSize(v, p + "/" + e.name) : e.size;
  return n;
}
bool hashFile(Volume& v, const std::string& p, uint8_t out[32], const Progress& pr) {
  const Buffer b = buffer();
  const int f = b ? v.open(p.c_str(), false) : -1;
  if (f < 0) return false;
  Sha256 h;
  int32_t n;
  for (uint64_t o = 0; (n = v.read(f, o, b.get(), kBuf)) > 0; o += (uint32_t)n) {
    h.add(b.get(), (size_t)n);
    if (pr && !pr((uint32_t)n)) return v.close(f), false;
  }
  v.close(f);
  h.end(out);
  return n == 0;
}
bool copyFile(Volume& a, const std::string& from, Volume& b, const std::string& to, const Progress& pr) {
  if (&a == &b && from == to) return false;
  const Buffer m = buffer();
  const int f = m ? a.open(from.c_str(), false) : -1;
  if (f < 0) return false;
  const std::string tmp = to + ".copia";
  const int g = b.open(tmp.c_str(), true);
  if (g < 0) return a.close(f), false;
  Sha256 h;
  int32_t n = 0;
  bool ok = true;
  for (uint64_t o = 0; ok && (n = a.read(f, o, m.get(), kBuf)) > 0; o += (uint32_t)n) {
    h.add(m.get(), (size_t)n);
    ok = b.write(g, m.get(), (uint32_t)n) && (!pr || pr((uint32_t)n));
  }
  a.close(f);
  ok = b.close(g) && ok && n == 0;
  uint8_t x[32], y[32];
  h.end(x);
  if (!ok || !hashFile(b, tmp, y) || memcmp(x, y, 32)) return b.remove(tmp.c_str()), false;
  if (b.size(to.c_str()) >= 0 && !b.remove(to.c_str())) return false;
  return b.rename(tmp.c_str(), to.c_str());
}
bool copyTree(Volume& a, const std::string& from, Volume& b, const std::string& to, const Progress& pr) {
  if (&a == &b && (to + "/").compare(0, from.size() + 1, from + "/") == 0) return false;  // dentro de si misma
  std::vector<Entry> l;
  if (!a.list(from.c_str(), l) || !b.mkdirs(to.c_str())) return false;
  for (const Entry& e : l) {
    const std::string x = from + "/" + e.name, y = to + "/" + e.name;
    if (e.dir ? !copyTree(a, x, b, y, pr) : !copyFile(a, x, b, y, pr)) return false;
  }
  return true;
}
}  // namespace sp
