#include "os/system/update.h"
namespace sp {
std::string Updater::install(int slot, const std::string& path, JobState& s, bool older) {
  auto fail = [&](std::string w) { return s.step = s.cancel ? JobState::Cancelled : JobState::Failed, s.cancel ? std::string(L("Actualización cancelada.", "Update cancelled.")) : w; };
  s.cancel = false, s.start(JobState::Checking, 0);
  SpgReader r;
  if (const char* e = r.open(vols_.at(slot), path)) return fail(e);
  if (!r.man.system || !r.man.id.is("sunplay-os")) return fail(L("El paquete no es una actualización de SunPlay OS.", "The package is not a SunPlay OS update."));
  if (officialKey && r.trust != Trust::Official) return fail(L("La actualización no está firmada por SunPlay.", "The update is not signed by SunPlay."));
  if (!older && compareVersions(r.man.version, kOsVersion) < 0) return fail(L("Es una versión anterior a la instalada.", "It is older than the installed version."));
  const SpgEntry* f = r.find(r.man.firmware);
  if (!f || f->size > hal_.updateRoom()) return fail(L("La actualización no cabe en la memoria del sistema.", "The update does not fit in system memory."));
  // Se comprueba entera antes de borrar la copia antigua.
  s.start(JobState::Verifying, f->size);
  uint64_t done = 0;
  auto step = [&](uint32_t n) { return done += n, s.doneKb = (uint32_t)(done >> 10), !s.cancel; };
  if (r.extract(*f, [&](const uint8_t*, uint32_t n) { return step(n); }) != SpgReader::Result::Ok) return fail(L("El paquete está dañado.", "The package is damaged."));
  s.start(JobState::Copying, f->size), done = 0;
  if (!hal_.updateBegin((uint32_t)f->size)) return fail(L("No se puede preparar la memoria del sistema.", "System memory cannot be prepared."));
  const auto res = r.extract(*f, [&](const uint8_t* p, uint32_t n) { return hal_.updateWrite(p, n) && step(n); });
  std::string e;
  if (res != SpgReader::Result::Ok) return hal_.updateAbort(), fail(L("La actualización se ha interrumpido. Sigue la versión actual.", "The update was interrupted. The current version stays."));
  s.step = JobState::Finishing;
  if (!hal_.updateFinish(e)) return fail(e);
  s.step = JobState::Done;
  return "";
}
static const char kCount[] = "arranques", kGame[] = "juego_activo", kSafe[] = "recuperar";
Recovery::Report Recovery::boot(Hal& h) {
  Report r;
  uint8_t n = 0, safe = 0;
  char g[41] = "";
  h.kvGet(kCount, &n, 1), h.kvGet(kSafe, &safe, 1);
  if (h.kvGet(kGame, g, sizeof g - 1) > 0) r.game = g, h.kvErase(kGame);
  const BootReason why = h.bootReason();
  const bool bad = why == BootReason::Crash || why == BootReason::Watchdog;
  if (!r.game.empty() && bad) {
    r.gameCrashed = true, n = 0;
    r.note = L("El juego falló y la consola se ha reiniciado. Las partidas guardadas siguen en su sitio.", "The game crashed and the console restarted. Your saves are safe.");
  } else if (why == BootReason::Brownout)
    r.note = L("La consola se apagó por falta de corriente. Usa una fuente de 5 V y 2 A o más.", "The console shut down for lack of power. Use a 5 V supply of 2 A or more.");
  else if (bad)
    r.note = L("El sistema se reinició por un error.", "The system restarted after an error.");
  if (bad)
    if (const std::string c = h.crashReport(); !c.empty()) r.note += "\n" + c;
  if (why == BootReason::Restart || why == BootReason::Brownout) n = n ? n - 1 : 0;  // no es un arranque fallido del sistema
  n = n < 200 ? n + 1 : n;
  h.kvSet(kCount, &n, 1);
  if (safe || n > kLimit) r.mode = Mode::Safe;
  h.kvErase(kSafe);
  return r;
}
void Recovery::stable(Hal& h) {
  if (done_) return;
  done_ = true;
  clear(h);
  if (h.pendingConfirm()) h.confirm();  // la version nueva funciona: ya no se vuelve a la anterior
}
void Recovery::clear(Hal& h) { h.kvErase(kCount); }
void Recovery::gameStarted(Hal& h, const char* id) { h.kvSet(kGame, id, strlen(id)); }
void Recovery::gameEnded(Hal& h) { h.kvErase(kGame); }
void Recovery::forceSafe(Hal& h) {
  const uint8_t y = 1;
  h.kvSet(kSafe, &y, 1);
}
}  // namespace sp
