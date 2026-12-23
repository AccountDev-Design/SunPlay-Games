#include "os/system/recovery.h"
namespace sp {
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
}
void Recovery::clear(Hal& h) { h.kvErase(kCount); }
void Recovery::gameStarted(Hal& h, const char* id) { h.kvSet(kGame, id, strlen(id)); }
void Recovery::gameEnded(Hal& h) { h.kvErase(kGame); }
void Recovery::forceSafe(Hal& h) {
  const uint8_t y = 1;
  h.kvSet(kSafe, &y, 1);
}
}  // namespace sp
