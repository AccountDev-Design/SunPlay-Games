#include "os/games/installer.h"
#include "os/base/json.h"
#include "os/base/sha256.h"
namespace sp {
static constexpr uint64_t kMargin = 4u << 20;       // tablas de FAT, recibo y partidas
static constexpr uint32_t kCluster = 32768;         // cada archivo puede desperdiciar un bloque
DestinationCheck Installer::check(const Package& p, int slot) {
  DestinationCheck c;
  Volume& v = vols_.at(slot);
  c.need = p.unpacked + (v.info().kind == DriveKind::Internal ? 256 << 10 : kMargin + 16 * kCluster);
  uint64_t total;
  if (!v.ready()) c.why = L("La unidad no está conectada.", "The drive is not connected.");
  else if (!v.space(total, c.free)) c.why = L("No se puede leer el espacio libre.", "Free space cannot be read.");
  else if (c.free < c.need) c.why = format(L("Hacen falta %s y hay %s.", "It needs %s and there is %s."), sizeText(c.need).c_str(), sizeText(c.free).c_str());
  else c.ok = true;
  return c;
}
std::string Installer::install(const Package& p, int slot, JobState& s) {
  auto fail = [&](std::string why) {
    s.step = s.cancel ? JobState::Cancelled : JobState::Failed;
    return s.cancel ? std::string(L("Instalación cancelada.", "Install cancelled.")) : why;
  };
  s.cancel = false;
  s.start(JobState::Checking, 0);
  Volume &from = vols_.at(p.slot), &to = vols_.at(slot);
  SpgReader r;
  if (const char* e = r.open(from, p.path)) return fail(e);  // otra vez: la unidad puede haber cambiado
  if (r.man.system) return fail(L("Es una actualización del sistema, no un juego.", "It is a system update, not a game."));
  if (const char* e = compatible(r.man)) return fail(e);
  const std::string dir = std::string(kGames) + "/" + (const char*)r.man.id, tmp = dir + ".new", old = dir + ".old";
  Library::repair(to);
  if (!removeTree(to, tmp)) return fail(L("No se puede escribir en la unidad de destino.", "The destination drive cannot be written."));
  Package now = p;
  now.unpacked = r.unpacked;
  const DestinationCheck c = check(now, slot);
  if (!c.ok) return fail(c.why);
  const auto drive = [&] {
    return std::string(!to.ready() ? L("Se ha desconectado la unidad de destino.", "The destination drive was disconnected.") : !from.ready() ? L("Se ha desconectado la unidad del paquete.", "The package drive was disconnected.") : "");
  };
  auto undo = [&](std::string why) {
    const std::string d = drive();
    if (to.ready()) removeTree(to, tmp);  // si no esta, lo hara repair() cuando vuelva
    return fail(d.empty() ? why : d);
  };
  s.start(JobState::Copying, r.unpacked);
  uint64_t done = 0, t0 = micros();
  auto progress = [&](uint32_t n) {
    done += n;
    s.doneKb = (uint32_t)(done >> 10);
    if (const uint64_t dt = micros() - t0; dt > 300000) s.rateKb = (uint32_t)((done * 1000000 / dt) >> 10);
    while (s.pause && !s.cancel) sleepMs(50);
    return !s.cancel;
  };
  if (!to.mkdirs(tmp.c_str())) return undo(L("No se puede escribir en la unidad de destino.", "The destination drive cannot be written."));
  for (const SpgEntry& e : r.files) {
    const std::string path = tmp + "/" + e.path;
    if (const size_t k = path.rfind('/'); k > tmp.size() && !to.mkdirs(path.substr(0, k).c_str())) return undo(L("No se puede escribir en la unidad de destino.", "The destination drive cannot be written."));
    const int f = to.open(path.c_str(), true);
    if (f < 0) return undo(L("No se puede escribir en la unidad de destino.", "The destination drive cannot be written."));
    bool wrote = true;
    const auto res = r.extract(e, [&](const uint8_t* q, uint32_t n) { return (wrote = to.write(f, q, n)) && progress(n); });
    const bool closed = to.close(f);
    if (!wrote || (res == SpgReader::Result::Ok && !closed)) return undo(L("Error al escribir en la unidad de destino.", "Error writing to the destination drive."));
    if (res == SpgReader::Result::Corrupt) return undo(format(L("El paquete está dañado (%s).", "The package is damaged (%s)."), e.path));
    if (res != SpgReader::Result::Ok) return undo(L("No se puede leer el paquete.", "The package cannot be read."));
  }
  // Lo escrito se vuelve a leer: una memoria defectuosa se descubre ahora y no a mitad de partida.
  s.start(JobState::Verifying, r.unpacked), done = 0, t0 = micros();
  JsonWriter w;
  w.open().put("manifest", r.manifestText.c_str()).put("bytes", (int64_t)r.unpacked).put("trust", (int64_t)r.trust).list("files");
  for (const SpgEntry& e : r.files) {
    uint8_t d[32];
    if (!hashFile(to, tmp + "/" + e.path, d, [&](uint64_t n) { return progress((uint32_t)n); }) || memcmp(d, e.sha, 32))
      return undo(format(L("La copia de %s no coincide: la unidad puede estar dañada.", "The copy of %s does not match: the drive may be failing."), e.path));
    w.open().put("path", e.path).put("size", (int64_t)e.size).put("sha", hex(e.sha, 32).c_str()).close();
  }
  w.close().close();
  s.step = JobState::Finishing;
  if (!safeWrite(to, tmp + "/" + kReceipt, w.text().data(), (uint32_t)w.text().size())) return undo(L("Error al escribir en la unidad de destino.", "Error writing to the destination drive."));
  // Desde aqui, un corte lo termina repair(): el recibo dice que la copia nueva esta completa.
  if (!removeTree(to, old) || (to.isDir(dir.c_str()) && !to.rename(dir.c_str(), old.c_str())) || !to.rename(tmp.c_str(), dir.c_str())) {
    const std::string d = drive();
    return fail(d.empty() ? L("Error al terminar la instalación.", "Error finishing the install.") : d);
  }
  removeTree(to, old);
  lib_.scan(slot);
  s.step = JobState::Done;
  return "";
}
}  // namespace sp
