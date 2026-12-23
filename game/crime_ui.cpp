// Pantalla del sistema de criminalidad: estrellas, avisos de combate y resultado de la detencion.
#include <cstdio>
#include "game/game.h"
namespace gp4 {
using namespace theme;
namespace {
constexpr uint8_t kStarArt[7] = {0b0001000, 0b0001000, 0b1111111, 0b0111110, 0b0011100, 0b0110110, 0b0100010};
void starAt(const Hud& h, int x, int y, uint16_t c) {
  for (int j = 0; j < 7; ++j)
    for (int i = 0; i < 7; ++i)
      if (kStarArt[j] >> (6 - i) & 1) h.fill(x + i, y + j, 1, 1, c);
}
}  // namespace

// `right`: altura libre en la columna derecha; la usa despues el nombre de la calle.
void Game::crimeHud(int& right) {
  const Session& S = *s;
  const CrimeSystem& C = S.crime;
  const Player& P = S.player;
  const int k = C.wanted.stars();
  if (C.flash > 0) {  // golpe recibido: solo los bordes, sin tapar la imagen
    const int a = (int)(C.flash * 20);
    h_.blend(0, 0, h_.w, 5, Red, a), h_.blend(0, h_.h - 5, h_.w, 5, Red, a);
    h_.blend(0, 5, 5, h_.h - 10, Red, a), h_.blend(h_.w - 5, 5, 5, h_.h - 10, Red, a);
  }
  if (k) {
    const bool lostSight = C.wanted.phase == Wanted::Phase::Search || C.wanted.phase == Wanted::Phase::Alert;
    const int x0 = h_.w - 7 - Wanted::kMax * 9 + 2;
    h_.blend(x0 - 3, right - 2, Wanted::kMax * 9 + 4, lostSight ? 14 : 11, Night, 18);
    for (int i = 0; i < Wanted::kMax; ++i) {
      const bool on = i < k, blink = lostSight && i == k - 1 && fmodf(time_, .6f) < .25f;
      starAt(h_, x0 + i * 9, right, on && !blink ? Gold : c565(74, 66, 96));
    }
    if (lostSight) ui.bar(x0 - 1, right + 9, Wanted::kMax * 9, 2, C.wanted.hidden(), Teal);  // lo que falta para perder una
    right += lostSight ? 15 : 12;
  }
  if (P.state == PState::Foot && C.gear && S.inside() < 0) {
    char b[40];
    if (C.gear >= G_PULSE) snprintf(b, sizeof b, "%s %d", CrimeSystem::gearName(C.gear), C.ammo);
    else snprintf(b, sizeof b, "%s", CrimeSystem::gearName(C.gear));
    const int w = textLen(b) * 6;
    h_.blend(h_.w - 12 - w, h_.h - 17, w + 8, 12, Night, 18);
    h_.text(h_.w - 8 - w, h_.h - 15, b, C.gear >= G_PULSE && C.ammo <= 0 ? Coral : White);
  }
  if (C.holds()) {
    if (C.arrest == CrimeSystem::Arrest::Taken) {
      h_.blend(0, 58, h_.w, 30, Night, 22);
      h_.fill(0, 58, h_.w, 1, Coral), h_.fill(0, 87, h_.w, 1, Coral);
      h_.textC(161, 66, "DETENIDO", Night, 2), h_.textC(160, 65, "DETENIDO", Coral, 2);
    }
  } else if (C.grab > .02f) {
    h_.blend(108, 118, 104, 20, Night, 22);
    h_.textC(160, 121, "¡Te agarran! Corre", fmodf(time_, .4f) < .2f ? White : Coral);
    ui.bar(114, 131, 92, 3, C.grab, Red);
  } else if (P.jacking() && P.atDoor())
    h_.textC(160, 121, "Insiste con la misma tecla", White);
}

void Game::scrBusted() {
  char b[64];
  ui.panel(50, 26, 220, 128, "Comisaría");
  h_.textC(160, 46, "TE HAN DETENIDO", Coral, 2);
  int y = 70;
  auto row = [&](const char* k, const char* v, uint16_t c = White) {
    h_.text(64, y, k, Dim), h_.text(256 - textLen(v) * 6, y, v, c);
    y += 11;
  };
  snprintf(b, sizeof b, "%d", bust_.crimes), row("Infracciones", b);
  row("Nivel de búsqueda", "", Gold);
  for (int i = 0; i < Wanted::kMax; ++i) starAt(h_, 256 - (Wanted::kMax - i) * 9 + 2, y - 11, i < bust_.stars ? Gold : c565(74, 66, 96));
  row("Tiempo detenido", "6 horas");
  row("Equipo retirado", bust_.gear ? CrimeSystem::gearName(bust_.gear) : "nada");
  row("Dinero", "sin cambios", Green);
  if (s->moving() || t_ < 1.2f) return;
  h_.textC(160, 140, "Intro: salir a la calle", fmodf(time_, 1) < .7f ? White : Dim);
  if (ui.ok() || in_.hit(A_USE) || ui.any()) go(Screen::Play), autosave("detenido");
}
}  // namespace gp4
