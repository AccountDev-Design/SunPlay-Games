#include "game/storage/content.h"
#include <cstdio>
#include <cstring>
#include "gp4/pack.h"
namespace gp4 {
const char kDir[] = "gp4", kManifest[] = "gp4/contenido.man", kPackage[] = "GTARETRO.PKG";
static constexpr uint32_t kBuf = 32768;

const char* sizeText(uint64_t b, char* o, size_t n) {
  if (b >= 1000000000ull) snprintf(o, n, "%llu,%llu GB", (unsigned long long)(b / 1000000000ull), (unsigned long long)(b / 100000000ull % 10));
  else snprintf(o, n, "%llu MB", (unsigned long long)(b / 1000000ull));
  return o;
}
void Content::end(State s, const char* why) {
  snprintf(prog.text, sizeof prog.text, "%.79s", why);
  prog.state.store((uint8_t)s, std::memory_order_release);
}
uint32_t Content::sizeOf(const char* n) const {
  for (uint32_t i = 0; i < man.files; ++i)
    if (!strcmp(man.file[i].name, n)) return man.file[i].size;
  return 0;
}
uint32_t Content::bytes(const Manifest& m) const {
  uint32_t t = 0;
  for (uint32_t i = 0; i < m.files; ++i) t += m.file[i].size;
  return t;
}
bool Content::readMan(FileSystem& fs, const char* path, Manifest& m) {
  const int h = fs.open(path, false);
  if (h < 0) return false;
  Manifest t{};
  const bool ok = fs.read(h, 0, &t, sizeof t) == (int32_t)sizeof t;
  fs.close(h);
  if (!ok || t.magic != kManMagic || t.files < 1 || t.files > kMaxFiles) return false;
  const uint32_t c = t.crc;
  t.crc = 0;
  if (crc32((const uint8_t*)&t, sizeof t) != c) return false;
  t.crc = c;
  for (uint32_t i = 0; i < t.files; ++i) {  // nombres sencillos: nunca salir de gp4/
    t.file[i].name[sizeof t.file[i].name - 1] = 0;
    if (!t.file[i].name[0] || strpbrk(t.file[i].name, "/\\:")) return false;
  }
  m = t;
  return true;
}
bool Content::sum(FileSystem& fs, const char* path, uint32_t ofs, uint32_t size, uint32_t& crc) {
  if (!buf_ && !(buf_ = (uint8_t*)bigAlloc(kBuf))) return false;
  const int h = fs.open(path, false);
  if (h < 0) return false;
  crc = 0;
  bool ok = true;
  for (uint32_t o = 0; o < size && ok; o += kBuf) {
    const uint32_t n = size - o < kBuf ? size - o : kBuf;
    ok = !prog.cancel && fs.read(h, ofs + o, buf_, n) == (int32_t)n;
    if (ok) crc = crc32(buf_, n, crc);
    prog.done = prog.done + n;
  }
  fs.close(h);
  return ok;
}
void Content::check(FileSystem& fs, bool deep) {
  prog.state = (uint8_t)State::Working;
  prog.phase = 0, prog.done = 0, prog.total = 1, prog.file = -1, prog.cancel = false;
  if (!fs.present()) return end(State::NoDrive, "No hay ninguna unidad USB conectada.");
  man = Manifest{};
  if (fs.size(kManifest) < 0) return end(State::Missing, "La unidad no contiene el juego.");
  Manifest m;
  if (!readMan(fs, kManifest, m)) return end(State::Damaged, "La lista de archivos está dañada.");
  if (m.version != kContentVersion) {
    char t[80];
    snprintf(t, sizeof t, "El contenido es de la versión %u y hace falta la %u.", (unsigned)m.version, (unsigned)kContentVersion);
    return end(State::WrongVersion, t);
  }
  prog.files = (int)m.files, prog.total = deep ? bytes(m) : 1;
  for (uint32_t i = 0; i < m.files; ++i) {
    char p[64], t[80];
    snprintf(p, sizeof p, "%s/%s", kDir, m.file[i].name);
    prog.file = (int)i;
    const int64_t n = fs.size(p);
    if (n != (int64_t)m.file[i].size) {
      snprintf(t, sizeof t, n < 0 ? "Falta el archivo %s." : "%s no tiene el tamaño correcto.", m.file[i].name);
      return end(fs.present() ? State::Damaged : State::NoDrive, t);
    }
    if (!deep) continue;
    uint32_t c;
    if (!sum(fs, p, 0, m.file[i].size, c)) {
      if (prog.cancel) return end(State::Cancelled, "Comprobación cancelada.");
      snprintf(t, sizeof t, "No se puede leer %s.", m.file[i].name);
      return end(fs.present() ? State::Damaged : State::NoDrive, t);
    }
    if (c != m.file[i].crc) {
      snprintf(t, sizeof t, "%s está dañado: la suma no coincide.", m.file[i].name);
      return end(State::Damaged, t);
    }
  }
  man = m;
  end(State::Ready, "Instalación correcta.");
}
bool Content::findPackage(FileSystem& fs, uint32_t* n) {
  pkg = Manifest{};
  if (!fs.present() || !readMan(fs, kPackage, pkg)) return false;
  const uint32_t all = bytes(pkg);
  if (n) *n = all;
  if (pkg.version == kContentVersion && fs.size(kPackage) == (int64_t)all + (int64_t)sizeof(Manifest)) return true;
  pkg = Manifest{};
  return false;
}
void Content::install(FileSystem& from, FileSystem& to) {
  prog.state = (uint8_t)State::Working;
  prog.phase = 0, prog.done = 0, prog.total = 1, prog.file = -1, prog.cancel = false;
  if (!buf_ && !(buf_ = (uint8_t*)bigAlloc(kBuf))) return end(State::Error, "No hay memoria.");
  if (!findPackage(from)) return end(State::Missing, "No se encuentra un paquete GTARETRO.PKG válido.");
  const Manifest m = pkg;
  const uint32_t all = bytes(m);
  uint64_t total, free;
  if (!to.space(total, free)) return end(State::NoDrive, "No se puede leer la unidad de destino.");
  if (free < (uint64_t)all + 4000000) {
    char t[80], a[16], b[16];
    snprintf(t, sizeof t, "Hacen falta %s libres y solo hay %s.", sizeText((uint64_t)all + 4000000, a, sizeof a), sizeText(free, b, sizeof b));
    return end(State::Error, t);
  }
  if (!to.mkdir(kDir)) return end(State::Error, "No se puede crear la carpeta gp4 en la unidad.");
  prog.files = (int)m.files, prog.total = all * 2;
  char tmp[72], dst[64];
  const char* why = nullptr;
  uint32_t ofs = sizeof(Manifest);
  // 1. Copia a archivos temporales, 2. relee y compara cada uno, 3. los activa.
  for (uint32_t i = 0; i < m.files && !why; ++i) {
    const ManFile& f = m.file[i];
    snprintf(tmp, sizeof tmp, "%s/%s.nuevo", kDir, f.name);
    prog.file = (int)i, prog.phase = 1;
    const int in = from.open(kPackage, false);
    if (to.size(tmp) >= 0) to.remove(tmp);  // resto de una instalacion nuestra interrumpida
    const int out = in < 0 ? -1 : to.open(tmp, true);
    uint32_t c = 0;
    if (in < 0) why = "No se puede abrir el paquete.";
    else if (out < 0) why = "No se puede escribir en la unidad (¿protegida?).";
    for (uint32_t o = 0; o < f.size && !why; o += kBuf) {
      const uint32_t n = f.size - o < kBuf ? f.size - o : kBuf;
      if (prog.cancel) why = "Instalación cancelada.";
      else if (from.read(in, ofs + o, buf_, n) != (int32_t)n) why = "Error al leer el paquete.";
      else if (!to.write(out, buf_, n)) why = "Error al escribir en la unidad.";
      c = crc32(buf_, n, c);
      prog.done = prog.done + n;
    }
    if (in >= 0) from.close(in);
    if (out >= 0 && !to.close(out) && !why) why = "Error al terminar de escribir.";
    if (!why && c != f.crc) why = "El paquete está dañado: la suma no coincide.";
    if (!why) {
      prog.phase = 2;
      uint32_t r;
      if (!sum(to, tmp, 0, f.size, r) || r != f.crc) why = prog.cancel ? "Instalación cancelada." : "Lo escrito no coincide con el paquete.";
    }
    ofs += f.size;
  }
  if (why) {  // deja la unidad como estaba
    for (uint32_t i = 0; i < m.files; ++i) {
      snprintf(tmp, sizeof tmp, "%s/%s.nuevo", kDir, m.file[i].name);
      if (to.size(tmp) >= 0) to.remove(tmp);
    }
    return end(prog.cancel ? State::Cancelled : to.present() && from.present() ? State::Error : State::NoDrive, why);
  }
  prog.phase = 3;
  if (to.size(kManifest) >= 0) to.remove(kManifest);  // desde aqui y hasta el final no hay instalacion valida
  for (uint32_t i = 0; i < m.files; ++i) {
    snprintf(tmp, sizeof tmp, "%s/%s.nuevo", kDir, m.file[i].name);
    snprintf(dst, sizeof dst, "%s/%s", kDir, m.file[i].name);
    if (to.size(dst) >= 0) to.remove(dst);
    if (!to.rename(tmp, dst)) return end(State::Error, "No se pudo activar un archivo. Repite la instalación.");
  }
  const int h = to.open(kManifest, true);
  const bool ok = h >= 0 && to.write(h, &m, sizeof m);
  if ((h >= 0 && !to.close(h)) || !ok) return end(State::Error, "No se pudo guardar la lista de archivos.");
  man = m;
  end(State::Ready, "Instalación completa y verificada.");
}
bool Content::load(FileSystem& fs, const char* name, uint8_t* to, uint32_t n) {
  char p[64];
  snprintf(p, sizeof p, "%s/%s", kDir, name);
  const int h = fs.open(p, false);
  if (h < 0) return false;
  uint32_t c = 0;
  bool ok = true;
  for (uint32_t o = 0; o < n && ok; o += kBuf) {
    const uint32_t k = n - o < kBuf ? n - o : kBuf;
    ok = fs.read(h, o, to + o, k) == (int32_t)k;
    if (ok) c = crc32(to + o, k, c);
    prog.done = prog.done + k;
  }
  fs.close(h);
  for (uint32_t i = 0; i < man.files && ok; ++i)
    if (!strcmp(man.file[i].name, name)) ok = man.file[i].size != n || man.file[i].crc == c;
  return ok;
}
}  // namespace gp4
