// Menus: principal, modos, armeria, tienda, operadores, ajustes, mochila, mapa y resultados.
#include <algorithm>
#include <cstdio>
#include "colors.h"
#include "game.h"
namespace nr {
Row& Game::row(const char* t, const char* v, uint16_t c, bool off) {
  Row& r = rows_[std::min(nrow_, 25)];
  if (nrow_ < 26) ++nrow_;
  snprintf(r.text, sizeof r.text, "%s", t), snprintf(r.value, sizeof r.value, "%s", v), r.color = c ? c : C_TEXT, r.off = off;
  return r;
}
void Game::title(const char* t, const char* sub) {
  h_.blend(0, 0, kW, 20, rgb(8, 6, 24), 24);
  h_.text(10, 6, t, C_CYAN), h_.fill(0, 20, kW, 1, C_PINK), h_.fill(10, 17, textLen(t) * 6, 1, C_PINK);
  if (sub[0]) h_.text(kW - 10 - textLen(sub) * 6, 6, sub, C_GOLD);
}
void Game::footer(const char* t) { h_.blend(0, kH - 12, kW, 12, rgb(8, 6, 24), 24), h_.text(6, kH - 9, t, C_DIM); }
void Game::wrapText(int x, int y, int w, const char* t, uint16_t c, int step) {  // corta por palabras
  char b[64];
  const int most = std::min(w / 6, 60);
  while (*t) {
    int n = 0, cut = 0, i = 0;
    const char* s = t;
    while (*s && n < most) { if (*s == ' ') cut = (int)(s - t); utf8Next(s), ++n; }
    i = !*s ? (int)(s - t) : cut ? cut : (int)(s - t);
    snprintf(b, sizeof b, "%.*s", std::min(i, 62), t);
    h_.text(x, y, b, c), y += step, t += i;
    while (*t == ' ') ++t;
  }
}
// Lista con teclado, raton, rueda y tactil. Devuelve la fila elegida, o -1; delta_ = -1/+1 con izquierda y derecha
int Game::list(int x, int y, int w, int rows, int step) {
  delta_ = 0;
  if (!nrow_) return -1;
  const int before = focus_;
  auto skip = [&](int d) { for (int k = 0; k < nrow_; ++k) { focus_ = (focus_ + d + nrow_) % nrow_; if (!rows_[focus_].off || rows_[focus_].value[0]) break; } };
  focus_ = std::clamp(focus_, 0, nrow_ - 1);
  if (wait_ < 0) {
    if (m_.up) skip(-1);
    if (m_.down) skip(1);
  }
  if (focus_ < scroll_) scroll_ = focus_;
  if (focus_ >= scroll_ + rows) scroll_ = focus_ - rows + 1;
  if (m_.wheel && nrow_ > rows) scroll_ = std::clamp(scroll_ - m_.wheel, 0, nrow_ - rows), focus_ = std::clamp(focus_, scroll_, scroll_ + rows - 1);
  int hover = -1;
  if (m_.x >= x && m_.x < x + w && m_.y >= y && m_.y < y + std::min(rows, nrow_) * step) hover = scroll_ + (m_.y - y) / step;
  if (hover >= nrow_) hover = -1;
  if (m_.moved && hover >= 0 && wait_ < 0) focus_ = hover;
  if (focus_ != before) audio.ui(SFX_MOVE, .4f);
  for (int i = scroll_; i < nrow_ && i < scroll_ + rows; ++i) {
    const Row& r = rows_[i];
    const int Y = y + (i - scroll_) * step;
    const bool on = i == focus_;
    if (on) h_.blend(x, Y, w, step - 1, C_PINK, 11), h_.fill(x, Y, 2, step - 1, C_PINK);
    h_.text(x + 6, Y + (step - 8) / 2 + 1, r.text, r.off ? C_DIM : on ? 0xFFFF : r.color);
    if (r.value[0]) h_.text(x + w - 4 - textLen(r.value) * 6, Y + (step - 8) / 2 + 1, r.value, on ? C_CYAN : r.off ? C_DIM : C_TEXT);
  }
  if (nrow_ > rows) { const int H = rows * step; h_.fill(x + w + 2, y, 2, H, rgb(40, 36, 70)), h_.fill(x + w + 2, y + H * scroll_ / nrow_, 2, std::max(4, H * rows / nrow_), C_CYAN); }
  if (wait_ >= 0) return -1;
  delta_ = m_.right - m_.left;
  const bool pick = m_.ok || (m_.click && hover == focus_ && hover >= 0);
  if (!pick) return -1;
  if (rows_[focus_].off) return audio.ui(SFX_DENY, .5f), -1;
  return audio.ui(SFX_OK, .5f), focus_;
}
void Game::gunStats(Gun g, int x, int y) {
  const GunInfo& I = kGun[(int)g];
  static const char* const CLS[(int)GunClass::Count] = {"Cuerpo a cuerpo", "Pistola", "Revólver", "Subfusil", "Fusil", "Precisión", "Escopeta", "Energía"};
  h_.blend(x - 5, y - 4, 133, 78, rgb(8, 8, 24), 22);
  h_.text(x, y, I.name, kRarityColor[I.rarity]), h_.text(x, y + 9, CLS[(int)I.cls], C_DIM), h_.text(x + 124 - textLen(kRarity[I.rarity]) * 6, y, kRarity[I.rarity], kRarityColor[I.rarity]);
  auto stat = [&](int k, const char* n, float v, float most, const char* t) { const int Y = y + 21 + k * 9; h_.text(x, Y, n, C_DIM), bar(x + 57, Y + 2, 36, 3, v / most, C_CYAN), h_.text(x + 124 - textLen(t) * 6, Y, t, C_TEXT); };
  char t[24];
  snprintf(t, sizeof t, I.pellets > 1 ? "%.0fx%d" : "%.1f", (double)I.damage, I.pellets), stat(0, "Daño", I.damage * I.pellets, 45, t);
  snprintf(t, sizeof t, "%d", I.rpm), stat(1, "Cadencia", I.rpm, 1100, t);
  if (I.cls == GunClass::Melee) return;
  snprintf(t, sizeof t, "%d m", (int)I.range), stat(2, "Alcance", sqrtf(I.range), 20, t);
  snprintf(t, sizeof t, "%.0f%%", (double)(100 / (1 + I.spread * .35f))), stat(3, "Precisión", 1 / (1 + I.spread * .35f), 1, t);
  snprintf(t, sizeof t, "%d", I.mag), stat(4, "Cargador", I.mag, 50, t);
  h_.text(x, y + 66, "Munición", C_DIM), h_.text(x + 124 - textLen(kAmmo[(int)I.ammo].name) * 6, y + 66, kAmmo[(int)I.ammo].name, C_TEXT);
}
void Game::benchTable() {
  const bool done = benchAt_ >= 6;
  if (!done) {
    h_.blend(0, 0, kW, 20, rgb(8, 6, 24), 24), h_.printf(10, 6, C_CYAN, "Midiendo con %d NPC", kBenchCount(std::max(0, benchAt_))), bar(200, 8, 110, 4, ((float)std::max(0, benchAt_) + clampf(benchT_ / 18, 0, 1)) / 6, C_PINK);
    return footer("No toques nada   Esc: cancelar");
  }
  h_.dim(0, 0, kW, kH), title("RENDIMIENTO EN ESTA CONSOLA");
  static const char* const H[7] = {"NPC", "FPS", "ms", "peor", "IA ms", "tarde", "RAM KB"};
  panel(6, 26, 308, 100, C_CYAN);
  for (int c = 0; c < 7; ++c) h_.text(14 + c * 43, 31, H[c], C_DIM);
  int best = 0;
  for (int i = 0; i < 6; ++i) {
    const BenchRow& r = bench_[i];
    const bool ok = r.fps > 29.3f && r.late < 5;
    const int y = 44 + i * 13;
    const uint16_t k = ok ? C_GREEN : r.fps > 27 ? C_GOLD : C_RED;
    if (ok) best = r.npcs;
    h_.printf(14, y, C_TEXT, "%d", r.npcs), h_.printf(57, y, k, "%.1f", (double)r.fps), h_.printf(100, y, C_TEXT, "%.1f", (double)r.busy), h_.printf(143, y, C_TEXT, "%.0f", (double)r.worst), h_.printf(186, y, C_TEXT, "%.2f", (double)r.ai), h_.printf(229, y, k, "%.0f%%", (double)r.late), h_.printf(272, y, C_TEXT, "%lu", (unsigned long)(r.fastMin >> 10));
  }
  if (best) h_.printf(12, 132, C_GREEN, "Aguanta %d NPC a 30 imágenes por segundo", best);
  else h_.text(12, 132, "No llega a 30 imágenes con ninguna cantidad", C_RED);
  h_.text(12, 144, "Guardado en medicion.csv, con tus partidas", C_DIM);
  footer("Esc: volver");
}
static const char* onOff(bool b) { return b ? "Sí" : "No"; }
void Game::menus() {
  char t[128], v[24];
  Profile& P = profile;
  nrow_ = 0;
  const bool back = m_.back && wait_ < 0 && t_ > .12f;
  auto leave = [&](Screen s) { audio.ui(SFX_BACK, .5f), open(s); };
  auto cycle = [&](int& k, int n) { if (delta_) k = (k + delta_ + n) % n, audio.ui(SFX_MOVE, .4f); };
  switch (screen) {
    case Screen::Main: {
      h_.blend(0, 0, 146, kH, rgb(8, 6, 24), 17);
      const bool flick = hash01(ran / 3, 8) < .03f;
      for (int d = 2; d >= 0; --d) h_.text(12 + (d == 2), 14 + (d == 2), "NEON", d ? rgb(20, 90, 120) : flick ? rgb(40, 120, 140) : C_CYAN, 4), h_.text(12 + (d == 2), 44 + (d == 2), "REQUIEM", d ? rgb(110, 20, 80) : C_PINK, 3);
      h_.fill(12, 69, 122, 1, C_VIOLET);
      if (hasMatch_) row("CONTINUAR", "", C_GREEN);
      row("PLAY"), row("ARMORY"), row("SHOP"), row("OPERATORS"), row("SETTINGS"), row("CREDITS"), row("SALIR", "", C_DIM);
      const int n = list(10, 74, 126, 8, 12) + !hasMatch_;
      snprintf(t, sizeof t, "%s  ·  %lu NC", kOperator[P.op].name, (unsigned long)P.credits);
      h_.text(kW - 8 - textLen(t) * 6, kH - 10, t, C_GOLD);
      switch (n) { case 0: if (hasMatch_ && focus_ == 0) continueMatch(); break; case 1: open(Screen::Mode); break; case 2: open(Screen::Armory); break; case 3: open(Screen::Shop); break; case 4: open(Screen::Operators); break; case 5: open(Screen::Settings); break; case 6: open(Screen::Credits); break; case 7: quit = true; break; default: break; }
      break;
    }
    case Screen::Mode: {
      title("ELIGE MODO");
      static const char* const D[(int)Mode::Count] = {"Escuadrones rivales por toda la ciudad y un campo que se cierra. Gana el último en pie.", "Oleadas sin fin. Cada una, más dura que la anterior.", "La campaña: seis operaciones encadenadas en los seis distritos.", "Un combate contra REQUIEM-0 y los suyos. Se abre al completar la campaña.", "Tres minutos, una arena y un marcador. Encadena eliminaciones."};
      const bool boss = P.missions == 63 || P.bossDone;
      for (int i = 0; i < (int)Mode::Count; ++i) row(kModeName[i], "", 0, i == (int)Mode::Boss && !boss);
      panel(6, 28, 168, 5 * 18 + 6, C_CYAN);
      const int n = list(10, 32, 160, 5, 18);
      panel(180, 28, 134, 96, C_VIOLET);
      wrapText(186, 34, 124, D[focus_], C_TEXT);
      if (focus_ == 1) snprintf(t, sizeof t, "Récord: oleada %lu", (unsigned long)P.bestWave), h_.text(186, 110, t, C_GOLD);
      if (focus_ == 4) snprintf(t, sizeof t, "Récord: %lu pts", (unsigned long)P.bestArena), h_.text(186, 110, t, C_GOLD);
      if (focus_ == 2) snprintf(t, sizeof t, "Completadas: %d de 6", __builtin_popcount(P.missions)), h_.text(186, 110, t, C_GOLD);
      if (n >= 0) { pick_.mode = (Mode)n, pick_.level = (Level)std::min<int>(P.lastLevel, 4), pick_.squad = std::min<uint8_t>(P.lastSquad, 3), pick_.district = (int8_t)(P.lastDistrict - 1), pick_.sky = (Sky)(P.lastSky % (int)Sky::Count); open(n == (int)Mode::Tactical ? Screen::Mission : Screen::Setup); }
      footer("Intro: elegir   Esc: volver");
      if (back) leave(Screen::Main);
      break;
    }
    case Screen::Mission: {
      title("TACTICAL OPERATIONS");
      for (int i = 0; i < kMissions; ++i) snprintf(t, sizeof t, "%d. %s", i + 1, kMission[i].name), row(t, P.missions >> i & 1 ? "HECHA" : "", P.missions >> i & 1 ? C_GREEN : 0, i && !(P.missions >> (i - 1) & 1));
      panel(6, 28, 160, 6 * 16 + 6, C_CYAN);
      const int n = list(10, 32, 152, 6, 16);
      const Mission& M = kMission[std::clamp(focus_, 0, kMissions - 1)];
      panel(172, 28, 142, 102, C_VIOLET);
      wrapText(178, 34, 132, M.brief, C_TEXT);
      h_.text(178, 104, kDistrictName[M.step[0].where], C_CYAN), h_.printf(178, 115, C_GOLD, "%d NC", M.pay);
      if (n >= 0) pick_.mission = (uint8_t)n, open(Screen::Setup);
      footer("Intro: elegir   Esc: volver");
      if (back) leave(Screen::Mode);
      break;
    }
    case Screen::Setup: {
      title(kModeName[(int)pick_.mode]);
      static const char* const SQ[4] = {"Solo", "Dúo", "Trío", "Escuadra"};
      static const char* const LV[5] = {"Los rivales tardan en verte y avisan tarde.", "Conducta equilibrada.", "Se cubren, rodean y comparten lo que ven.", "Coordinados, precisos y con buen equipo.", "Reaccionan al instante y no dan tregua."};
      const bool place = pick_.mode == Mode::LastSquad || pick_.mode == Mode::Endless || pick_.mode == Mode::Arena;
      row("Distrito", !place ? (pick_.mode == Mode::Boss ? "Neo Central" : kDistrictName[kMission[pick_.mission].step[0].where]) : pick_.district < 0 ? "Al azar" : kDistrictName[pick_.district], 0, !place);
      row("Dificultad", kLevelName[(int)pick_.level]), row("Escuadrón", SQ[pick_.squad]), row("Cielo", kSkyName[(int)pick_.sky]);
      snprintf(v, sizeof v, "Preset %d", P.current + 1), row("Equipo", v), row("EMPEZAR", "", C_GREEN);
      panel(6, 28, 200, 6 * 16 + 6, C_CYAN);
      const int n = list(10, 32, 192, 6, 16);
      int k;
      if (focus_ == 0 && place) k = pick_.district + 1, cycle(k, 7), pick_.district = (int8_t)(k - 1);
      if (focus_ == 1) k = (int)pick_.level, cycle(k, 5), pick_.level = (Level)k;
      if (focus_ == 2) k = pick_.squad, cycle(k, 4), pick_.squad = (uint8_t)k;
      if (focus_ == 3) k = (int)pick_.sky, cycle(k, (int)Sky::Count), pick_.sky = (Sky)k;
      if (focus_ == 4) k = P.current, cycle(k, 3), P.current = (uint8_t)k;
      const Loadout l = P.kit(P.current);
      panel(212, 28, 102, 102, C_VIOLET);
      for (int i = 0; i < 2; ++i) if (l.gun[i]) icon((Gun)l.gun[i], 238, 34 + i * 30, C_TEXT), h_.textC(262, 50 + i * 30, kGun[l.gun[i]].name, kRarityColor[kGun[l.gun[i]].rarity]);
      for (int i = 0; i < SLOT_COUNT; ++i) h_.fill(222 + i * 22, 96, 18, 4, kTierColor[l.tier[i]]);
      h_.printf(220, 106, C_GREEN, "+%d", l.meds), h_.printf(250, 106, C_PINK, "!%d", l.stims);
      if (focus_ == 1) wrapText(12, 136, 300, LV[(int)pick_.level], C_DIM);
      if (n >= 0) { if (n == 5) startMatch(pick_); else if (n == 4) open(Screen::Armory); else rows_[0].off = false, delta_ = 1; }
      footer("Izq / der: cambiar   Intro: aceptar   Esc: volver");
      if (back) leave(pick_.mode == Mode::Tactical ? Screen::Mission : Screen::Mode);
      break;
    }
    case Screen::Armory: {
      snprintf(t, sizeof t, "PRESET %d", P.current + 1), title("ARMORY", t);
      Preset& p = P.preset[P.current];
      snprintf(v, sizeof v, "< %d >", P.current + 1), row("Preset", v);
      row("Principal", p.gun[0] ? kGun[p.gun[0]].name : "-"), row("Secundaria", p.gun[1] ? kGun[p.gun[1]].name : "-"), row("Cuerpo a cuerpo", kGun[p.melee].name);
      for (int i = 0; i < SLOT_COUNT; ++i) row(kSlot[i], kTier[std::min(p.tier[i], P.tier[i])], std::min(p.tier[i], P.tier[i]) ? kTierColor[std::min(p.tier[i], P.tier[i])] : 0);
      snprintf(v, sizeof v, "%d", p.meds), row("Botiquines", v), snprintf(v, sizeof v, "%d", p.stims), row("Estimulantes", v);
      panel(6, 26, 174, 10 * 12 + 6, C_CYAN);
      const int n = list(10, 29, 166, 10, 12);
      int k;
      if (focus_ == 0) k = P.current, cycle(k, 3), P.current = (uint8_t)k;
      if (focus_ >= 4 && focus_ < 8) { k = std::min(p.tier[focus_ - 4], P.tier[focus_ - 4]), cycle(k, P.tier[focus_ - 4] + 1), p.tier[focus_ - 4] = (uint8_t)k; }
      if (focus_ == 8) k = p.meds, cycle(k, 4), p.meds = (uint8_t)k;
      if (focus_ == 9) k = p.stims, cycle(k, 3), p.stims = (uint8_t)k;
      sel_ = focus_ == 1 ? p.gun[0] : focus_ == 2 ? p.gun[1] : focus_ == 3 ? p.melee : 0;
      if (sel_) gunStats((Gun)sel_, 190, 92);
      if (focus_ >= 4 && focus_ < 8) { const int q = std::min(p.tier[focus_ - 4], P.tier[focus_ - 4]); snprintf(t, sizeof t, "Detiene el %d %% del daño que recibe esa zona. Se gasta: %d puntos.", (int)(kGuard[q] * 100), kPlate[q] / (focus_ == 4 ? 1 : 2)); h_.blend(182, 98, 134, 60, rgb(8, 8, 24), 22), wrapText(188, 104, 126, q ? t : "Sin protección en esta zona.", C_TEXT); }
      if (n >= 1 && n <= 3) slot_ = n - 1, open(Screen::PickGun);
      footer("Intro: arma   Izq / der: cambiar   Esc: volver");
      if (back) P.save(), leave(Screen::Main);
      break;
    }
    case Screen::PickGun: {
      title(slot_ == 2 ? "CUERPO A CUERPO" : slot_ ? "SECUNDARIA" : "PRINCIPAL", "ARMERÍA");
      Preset& p = P.preset[P.current];
      int id[kGuns], n = 0;
      for (int i = 0; i < kGuns; ++i) if ((kGun[i].cls == GunClass::Melee) == (slot_ == 2) && P.owns((Gun)i)) id[n++] = i;
      for (int i = 0; i < n; ++i) row(kGun[id[i]].name, (slot_ < 2 ? p.gun[slot_] : p.melee) == id[i] ? "PUESTA" : "", kRarityColor[kGun[id[i]].rarity]);
      panel(6, 26, 168, 11 * 12 + 4, C_CYAN);
      const int k = list(10, 28, 156, 11, 12);
      sel_ = n ? id[std::clamp(focus_, 0, n - 1)] : 0;
      if (sel_) gunStats((Gun)sel_, 190, 92);
      if (k >= 0) { if (slot_ < 2) { if (p.gun[!slot_] == id[k]) p.gun[!slot_] = p.gun[slot_]; p.gun[slot_] = (uint8_t)id[k]; } else p.melee = (uint8_t)id[k]; P.save(), open(Screen::Armory); }
      footer("Intro: equipar   Esc: volver");
      if (back) leave(Screen::Armory);
      break;
    }
    case Screen::Shop: {
      snprintf(t, sizeof t, "%lu NC", (unsigned long)P.credits), title("SHOP", t);
      static const char* const TAB[3] = {"ARMAS", "ARMADURAS", "OPERADORES"};
      if (m_.tab || (m_.left && t_ > .1f) || m_.right) tab_ = (tab_ + (m_.left ? 2 : 1)) % 3, focus_ = scroll_ = 0, audio.ui(SFX_MOVE, .4f);
      for (int i = 0; i < 3; ++i) { const int x = 8 + i * 72; if (m_.click && m_.y > 22 && m_.y < 36 && m_.x >= x && m_.x < x + 68) tab_ = i, focus_ = scroll_ = 0; h_.blend(x, 24, 68, 11, i == tab_ ? C_PINK : rgb(30, 26, 60), i == tab_ ? 16 : 22), h_.textC(x + 34, 26, TAB[i], i == tab_ ? 0xFFFF : C_DIM); }
      int id[kGuns], n = 0, price = 0;
      bool own = false;
      if (tab_ == 0) { for (int i = 1; i < kGuns; ++i) id[n++] = i; std::sort(id, id + n, [](int a, int b) { return kGun[a].price < kGun[b].price; }); for (int i = 0; i < n; ++i) snprintf(v, sizeof v, "%d", kGun[id[i]].price), row(kGun[id[i]].name, P.owns((Gun)id[i]) ? "TUYA" : v, kRarityColor[kGun[id[i]].rarity]); }
      if (tab_ == 1) for (int s = 0; s < SLOT_COUNT; ++s) for (int k = 1; k < 6; ++k) { snprintf(t, sizeof t, "%s %s", kSlot[s], kTier[k]); snprintf(v, sizeof v, "%d", kArmorPrice[k] / (s ? 2 : 1)); row(t, P.tier[s] >= k ? "TUYA" : v, kTierColor[k], P.tier[s] < k - 1); }
      if (tab_ == 2) for (int i = 0; i < kOperators; ++i) snprintf(v, sizeof v, "%d", kOperator[i].price), row(kOperator[i].name, P.operators >> i & 1 ? "TUYO" : v);
      panel(6, 38, 168, 10 * 12 + 4, C_CYAN);
      const int k = list(10, 40, 156, 10, 12);
      sel_ = tab_ == 0 && n ? id[std::clamp(focus_, 0, n - 1)] : 0;
      if (tab_ == 0 && sel_) gunStats((Gun)sel_, 190, 92), price = kGun[sel_].price, own = P.owns((Gun)sel_);
      if (tab_ == 1) { const int s = focus_ / 5, q = focus_ % 5 + 1; price = kArmorPrice[q] / (s ? 2 : 1), own = P.tier[s] >= q; snprintf(t, sizeof t, "%s nivel %d. Detiene el %d %% del daño y aguanta %d puntos. Ayuda, pero nadie es invencible.", kSlot[s], q, (int)(kGuard[q] * 100), kPlate[q] / (s ? 2 : 1)); h_.blend(182, 54, 134, 100, rgb(8, 8, 24), 22), wrapText(188, 60, 126, t, C_TEXT); if (s == 2) wrapText(188, 124, 126, "Recarga más rápida y menos retroceso.", C_GREEN); if (s == 3) wrapText(188, 124, 126, "Más velocidad y pasos silenciosos.", C_GREEN); }
      if (tab_ == 2) price = kOperator[focus_].price, own = P.operators >> focus_ & 1, h_.blend(182, 54, 134, 60, rgb(8, 8, 24), 22), wrapText(188, 60, 126, kOperator[focus_].story, C_TEXT);
      if (k >= 0) {
        if (own) toast("Ya es tuyo");
        else if (P.credits < (uint32_t)price) audio.ui(SFX_DENY, .7f), toast("Te faltan %lu NC", (unsigned long)((uint32_t)price - P.credits));
        else { P.credits -= (uint32_t)price; if (tab_ == 0) P.guns |= 1u << sel_; if (tab_ == 1) P.tier[k / 5] = (uint8_t)(k % 5 + 1); if (tab_ == 2) P.operators |= 1u << k; audio.ui(SFX_BUY, .8f), P.save(), toast("Comprado"); }
      }
      footer("Izq / der: sección   Intro: comprar   Esc: volver");
      if (back) leave(Screen::Main);
      break;
    }
    case Screen::Operators: {
      title("OPERATORS");
      for (int i = 0; i < kOperators; ++i) row(kOperator[i].name, P.op == i ? "ACTIVO" : P.operators >> i & 1 ? "" : "BLOQUEADO", P.operators >> i & 1 ? 0 : C_DIM);
      panel(6, 26, 130, 10 * 12 + 4, C_CYAN);
      const int k = list(10, 28, 122, 10, 12);
      h_.blend(138, 138, 180, 28, rgb(8, 8, 24), 20), wrapText(142, 142, 172, kOperator[std::clamp(focus_, 0, kOperators - 1)].story, C_TEXT);
      if (k >= 0) { if (P.operators >> k & 1) P.op = (uint8_t)k, P.save(); else audio.ui(SFX_DENY, .6f), toast("Se consigue en SHOP"); }
      footer("Todos juegan igual   Intro: elegir   Esc: volver");
      if (back) leave(Screen::Main);
      break;
    }
    case Screen::Settings: {
      title("SETTINGS");
      Settings& S = settings;
      row("Controles"), row("Probar teclado y ratón");
      snprintf(v, sizeof v, "%d", S.binds.sensitivity), row("Sensibilidad", v), snprintf(v, sizeof v, "%d", S.binds.aimSensitivity), row("Sensibilidad al apuntar", v);
      row("Invertir eje vertical", onOff(S.binds.invertY)), row("Invertir eje horizontal", onOff(S.binds.invertX)), row("Apuntar: alternar", onOff(S.binds.toggleAim)), row("Agacharse: alternar", onOff(S.binds.toggleCrouch)), row("Correr: alternar", onOff(S.binds.toggleSprint));
      snprintf(v, sizeof v, "%d", S.music), row("Música", v), snprintf(v, sizeof v, "%d", S.sfx), row("Efectos", v), row("Altavoz", S.speaker ? "Consola" : "Externo");
      static const char* const DT[4] = {"Automático", "Bajo", "Medio", "Alto"};
      row("Detalle", DT[S.detail & 3]), snprintf(v, sizeof v, "%d", S.npcs), row("Población", v), row("Diálogos en pantalla", onOff(S.subtitles)), row("Sacudida de cámara", onOff(S.shake)), row("Medidor de rendimiento", onOff(S.meter)), row("Ver la introducción"), row("Medir rendimiento (2 min)"), row("Restablecer controles", "", C_GOLD);
      panel(30, 26, 260, 11 * 12 + 4, C_CYAN);
      const int n = list(34, 28, 246, 11, 12);
      auto num = [&](uint8_t& x, int a, int b) { if (delta_) x = (uint8_t)std::clamp(x + delta_, a, b), audio.ui(SFX_MOVE, .4f), applySettings(); };
      auto flip = [&](uint8_t& x) { if (delta_ || n >= 0) x = !x, audio.ui(SFX_MOVE, .4f), applySettings(); };
      switch (focus_) {
        case 0: if (n >= 0) open(Screen::Controls); break;
        case 1: if (n >= 0) open(Screen::Test); break;
        case 2: num(S.binds.sensitivity, 1, 40); break; case 3: num(S.binds.aimSensitivity, 1, 40); break;
        case 4: flip(S.binds.invertY); break; case 5: flip(S.binds.invertX); break; case 6: flip(S.binds.toggleAim); break; case 7: flip(S.binds.toggleCrouch); break; case 8: flip(S.binds.toggleSprint); break;
        case 9: num(S.music, 0, 10); break; case 10: num(S.sfx, 0, 10); break; case 11: flip(S.speaker); break;
        case 12: { const int d = delta_ ? delta_ : n >= 0; if (d) S.detail = (uint8_t)((S.detail + d + 4) & 3), applySettings(); break; }
        case 13: { static const uint16_t N[7] = {50, 100, 200, 400, 700, 800, 900}; if (delta_) { int k = 0; while (k < 6 && N[k] < S.npcs) ++k; S.npcs = N[std::clamp(k + delta_, 0, 6)]; } break; }
        case 14: flip(S.subtitles); break; case 15: flip(S.shake); break; case 16: flip(S.meter); break;
        case 17: if (n >= 0) open(Screen::Intro); break;
        case 18: if (n >= 0 && !wasPlaying_) open(Screen::Bench); else if (n >= 0) toast("Termina antes la partida"); break;
        case 19: if (n >= 0) S.binds.defaults(), applySettings(), toast("Controles de fábrica"); break;
        default: break;
      }
      footer("Izq / der: cambiar   Esc: guardar y volver");
      if (back && screen == Screen::Settings) { if (!S.save()) toast("No se ha podido guardar"); leave(wasPlaying_ ? Screen::Pause : Screen::Main); }
      break;
    }
    case Screen::Controls: {
      title("CONTROLES");
      Binds& B = settings.binds;
      for (int i = 0; i < kActions; ++i) { char a[16]; snprintf(a, sizeof a, "%s", keyName(B.key[i][0])); if (B.key[i][1]) snprintf(v, sizeof v, "%s / %s", a, keyName(B.key[i][1])); else snprintf(v, sizeof v, "%s", a); row(kActionName[i], wait_ == i ? "pulsa una tecla..." : v); }
      panel(20, 26, 280, 11 * 12 + 4, C_CYAN);
      if (wait_ >= 0) {
        const uint8_t k = m_.raw;
        if (k == K_ESC && wait_ != (int)Action::Pause) wait_ = -1;
        else if (k && t_ > .15f) {
          for (int a = 0; a < kActions; ++a) for (uint8_t& q : B.key[a]) if (q == k && a != wait_) q = 0;  // una tecla, una accion
          B.key[wait_][0] = k;
          if (!B.key[(int)Action::Pause][0]) B.key[(int)Action::Pause][0] = K_ESC;
          wait_ = -1, applySettings(), audio.ui(SFX_OK, .5f), t_ = 0;
        }
      }
      const int n = list(24, 28, 266, 11, 12);
      if (n >= 0 && t_ > .15f) wait_ = n, t_ = 0;
      footer(wait_ >= 0 ? "Pulsa una tecla o un botón   Esc: cancelar" : "Intro: cambiar   Esc: volver");
      if (back && t_ > .2f) settings.save(), leave(Screen::Settings);
      break;
    }
    case Screen::Test: {
      title("PRUEBA DE MANDOS");
      panel(10, 26, 300, 130, C_CYAN);
      h_.text(18, 32, input.hasKeyboard ? "Teclado: conectado" : "Teclado: no detectado", input.hasKeyboard ? C_GREEN : C_RED), h_.text(170, 32, input.hasMouse ? "Ratón: conectado" : "Ratón: no detectado", input.hasMouse ? C_GREEN : C_RED);
      int x = 18, y = 48, held = 0;
      for (int k = 4; k < 256; ++k) if (input.down((uint8_t)k)) { const char* s = keyName((uint8_t)k); const int L = textLen(s) * 6 + 6; if (x + L > 300) x = 18, y += 14; if (y < 90) h_.fill(x, y, L, 11, C_PINK), h_.text(x + 3, y + 2, s, 0xFFFF); x += L + 3, ++held; }
      if (!held) h_.text(18, 50, "Pulsa teclas y botones a la vez", C_DIM);
      h_.printf(18, 98, C_TEXT, "Teclas a la vez: %d", held), h_.printf(18, 108, C_TEXT, "Cambios leídos: %lu", (unsigned long)input.latency.events), h_.printf(18, 118, C_TEXT, "Movimientos: %lu", (unsigned long)input.latency.moves);
      h_.printf(18, 132, C_CYAN, "Latencia en el juego: %.0f ms (máx. %.0f)", (double)input.latency.mean, (double)input.latency.worst);
      h_.text(18, 143, "Desde que se lee el evento hasta que sale la imagen", C_DIM);
      h_.fill(m_.x - 4, m_.y, 9, 1, C_CYAN), h_.fill(m_.x, m_.y - 4, 1, 9, C_CYAN);
      { float a = 0, b = 0; input.look(a, b, false); }
      footer("Mantén Esc para volver");
      if (input.down(K_ESC)) { if ((shot_ += kFrame) > .5f) shot_ = 0, leave(Screen::Settings); } else shot_ = 0;
      break;
    }
    case Screen::Bench: {
      benchTable();
      if (back) world.attract = false, leave(Screen::Settings);
      break;
    }
    case Screen::Credits: {
      h_.dim(0, 0, kW, kH);
      static const char* const L[26] = {"NEON REQUIEM", "", "Un juego para SunPlay Games", "", "DISEÑO, CÓDIGO, ARTE Y SONIDO", "Creado para esta consola,", "sin recursos de terceros", "", "MOTOR", "gp4, por software, 320 x 180", "", "CIUDAD", "2000 x 2000 metros", "1288 edificios, ninguno repetido", "59 km de calles", "", "BANDA SONORA", "Sintetizada nota a nota", "", "GRACIAS A", "Quien apaga la luz", "y sigue jugando", "", "", "La ciudad no duerme.", "Tú deberías."};
      const float o = t_ * 13;
      for (int i = 0; i < 26; ++i) { const int y = kH - (int)o + i * 14; if (y > -10 && y < kH) h_.textC(kW / 2, y, L[i], i == 0 ? C_PINK : (L[i][0] >= 'A' && L[i][0] <= 'Z' && L[i][1] >= 'A' && L[i][1] <= 'Z') ? C_CYAN : C_TEXT, i == 0 ? 2 : 1); }
      if (back || m_.ok || (m_.click && t_ > .5f) || o > kH + 26 * 14) leave(Screen::Main);
      break;
    }
    case Screen::Pause: {
      h_.dim(0, 0, kW, kH);
      title("PAUSA", kModeName[(int)world.rules.mode]);
      row("REANUDAR", "", C_GREEN), row("Ajustes"), row("Guardar y salir al menú"), row("Abandonar la partida", "", C_RED);
      panel(80, 44, 160, 4 * 16 + 8, C_CYAN);
      const int n = list(84, 48, 152, 4, 16);
      if (world.goal.text[0]) h_.textC(kW / 2, 126, world.goal.text, C_CYAN);
      snprintf(t, sizeof t, "Eliminaciones %d   Daño %d   %d:%02d", world.me().kills, (int)world.me().dealt, (int)world.now / 60, (int)world.now % 60), h_.textC(kW / 2, 138, t, C_DIM);
      if (n == 0 || back) open(Screen::Play);
      else if (n == 1) open(Screen::Settings);
      else if (n == 2) { const int r = saveNow(); if (r < 0) toast("No se ha podido guardar"); else wasPlaying_ = false, open(Screen::Main), toast("Partida guardada"); }
      else if (n == 3) world.finish(false), finishMatch(), open(Screen::Results);
      break;
    }
    case Screen::Bag: {
      Actor& a = world.me();
      h_.blend(0, 0, kW, kH, rgb(6, 4, 20), 18), title("INVENTARIO", world.nameOf(0));
      auto& mine = lines_[0];
      auto& other = lines_[1];
      uint8_t im[26], io[26];
      const int nm = world.bagLines(a.bag, mine, im), no = world.nearBag >= 0 ? world.bagLines(world.bag_[world.nearBag].l, other, io) : 0;
      panel(6, 26, 150, 136, C_VIOLET), h_.text(12, 30, "LLEVAS", C_DIM);
      for (int i = 0; i < std::min(nm, 11); ++i) h_.text(12, 42 + i * 10, mine[i], im[i] < 3 ? C_CYAN : im[i] >= 20 && im[i] < 24 ? C_GOLD : C_TEXT);
      panel(162, 26, 152, 136, C_CYAN);
      if (!no) h_.text(168, 30, "NADA CERCA", C_DIM), wrapText(168, 46, 140, "Acércate a una caja o a lo que deja un caído para ver lo que llevaba.", C_DIM), focus_ = 0;
      else {
        h_.text(168, 30, world.bag_[world.nearBag].kind ? "LO QUE LLEVABA" : "CAJA DE EQUIPO", C_DIM);
        for (int i = 0; i < no; ++i) row(other[i], "", io[i] < 3 ? C_CYAN : 0);
        const int k = list(165, 41, 142, 11, 10);
        if (k >= 0) world.take(world.nearBag, io[k]);
      }
      if (m_.raw == 0x1B) world.dropGun(a.bag.cur);                        // X
      footer("Intro: recoger   X: soltar arma   Tab: cerrar");
      if (back || m_.tab || !a.alive) open(Screen::Play);
      break;
    }
    case Screen::Map: {
      h_.blend(0, 0, kW, kH, rgb(6, 4, 20), 26);
      bigMap(6, 8, 164);
      const Actor& a = world.a_[world.follow];
      h_.text(178, 10, kDistrictName[(int)city->district(a.p.x, a.p.z)], C_CYAN);
      { float s; const int e = city->nearestEdge(a.p, &s); if (e >= 0) wrapText(178, 22, 136, city->text(city->edge_[e].name), C_TEXT); }
      wrapText(178, 46, 136, world.goal.text, C_GOLD);
      snprintf(t, sizeof t, "Vivos %d  Equipos %d", world.operatorsLeft, world.teamsLeft);
      if (world.rules.mode == Mode::LastSquad) h_.text(178, 80, t, C_TEXT);
      h_.fill(178, 98, 5, 5, C_GREEN), h_.text(187, 97, "Tu escuadrón", C_DIM), h_.fill(178, 108, 5, 5, C_CYAN), h_.text(187, 107, "Objetivo", C_DIM), h_.fill(178, 118, 5, 5, C_PINK), h_.text(187, 117, "Campo Réquiem", C_DIM), h_.fill(178, 128, 5, 5, 0xFFFF), h_.text(187, 127, "Próximo campo", C_DIM);
      footer("");
      h_.text(178, 158, "M o Esc: volver", C_DIM);
      if (back || m_.raw == input.binds.key[(int)Action::Map][0] || !world.me().alive) open(Screen::Play);
      break;
    }
    case Screen::Results: {
      h_.dim(0, 0, kW, kH);
      const World& w = world;
      const bool won = w.outcome == Outcome::Won;
      title("RESULTADOS", kModeName[(int)w.rules.mode]);
      h_.textC(kW / 2, 28, won ? "VICTORIA" : "FIN DE LA PARTIDA", won ? C_CYAN : C_PINK, 2);
      panel(50, 50, 220, 88, C_VIOLET);
      auto stat = [&](int k, const char* n, const char* s) { h_.text(58, 56 + k * 11, n, C_DIM), h_.text(262 - textLen(s) * 6, 56 + k * 11, s, C_TEXT); };
      snprintf(t, sizeof t, "%d", w.me().kills), stat(0, "Eliminaciones", t), snprintf(t, sizeof t, "%d", (int)w.me().dealt), stat(1, "Daño causado", t);
      snprintf(t, sizeof t, "%d %%", w.stats.shots ? w.stats.shotsHit * 100 / w.stats.shots : 0), stat(2, "Precisión", t), snprintf(t, sizeof t, "%d:%02d", (int)w.now / 60, (int)w.now % 60), stat(3, "Tiempo", t);
      if (w.rules.mode == Mode::LastSquad) snprintf(t, sizeof t, won ? "1" : "%d", std::max(2, w.teamsLeft)), stat(4, "Puesto", t);
      if (w.rules.mode == Mode::Endless) snprintf(t, sizeof t, "%d", w.wave), stat(4, "Oleada", t);
      if (w.rules.mode == Mode::Arena) snprintf(t, sizeof t, "%d", w.score), stat(4, "Puntos", t);
      if (w.rules.mode == Mode::Tactical) stat(4, "Operación", kMission[w.rules.mission % kMissions].name);
      snprintf(t, sizeof t, "+%d NC", w.earned + w.me().bag.credits), h_.text(58, 124, "GANADO", C_GOLD), h_.text(262 - textLen(t) * 6, 124, t, C_GOLD);
      row(won ? "CONTINUAR" : "REINTENTAR"), row("Menú principal");
      const int n = list(90, 144, 140, 2, 12);
      if (n < 0) break;
      const Rules again = w.rules;
      const bool finale = won && w.rules.mode == Mode::Boss;
      if (finale) { open(Screen::Ending); break; }
      if (n == 1) { open(Screen::Main); break; }
      if (won && again.mode == Mode::Tactical) open(P.missions == 63 ? Screen::Mode : Screen::Mission);
      else if (won) open(Screen::Mode);
      else { Rules r = again; r.district = (int8_t)(P.lastDistrict - 1); startMatch(r); }
      break;
    }
    case Screen::Intro:
    case Screen::Ending: {
      h_.fill(0, 0, kW, 18, 0), h_.fill(0, kH - 30, kW, 30, 0);
      const Shot2Text x = cineText();
      const int a = music_ < .5f || music_ > x.sec - .5f ? 0 : 1;
      if (a) h_.textC(kW / 2, kH - 25, x.a, C_TEXT), h_.textC(kW / 2, kH - 13, x.b, C_DIM);
      if (screen == Screen::Intro && sel_ == 5) { h_.textC(kW / 2 + 1, 61, "NEON", rgb(20, 90, 120), 5), h_.textC(kW / 2, 60, "NEON", C_CYAN, 5), h_.textC(kW / 2 + 1, 101, "REQUIEM", rgb(110, 20, 80), 4), h_.textC(kW / 2, 100, "REQUIEM", C_PINK, 4); }
      if (t_ < 4) h_.text(kW - 92, 6, "Espacio: saltar", C_DIM);
      const float edge = std::min(music_, x.sec - music_);
      if (edge < .35f) h_.blend(0, 18, kW, kH - 48, 0, (int)(32 * (1 - edge / .35f)));
      break;
    }
    default: break;
  }
  if (screen != Screen::Intro && screen != Screen::Ending && screen != Screen::Test && screen != Screen::Load) {  // puntero
    const int x = m_.x, y = m_.y;
    for (int i = 0; i < 7; ++i) h_.fill(x, y + i, 1 + i * 2 / 3, 1, i ? 0xFFFF : C_CYAN);
  }
}
void Game::overlay() {
  if (screen == Screen::Load) {
    static const char* const S[8] = {"Ajustes", "Ciudad", "Edificios y modelos", "Sonido", "Población", "Mapa", "Encendiendo los neones", "Calles"};
    h_.fill(0, 0, kW, kH, rgb(6, 4, 18));
    h_.textC(kW / 2, 48, "NEON", C_CYAN, 4), h_.textC(kW / 2, 84, "REQUIEM", C_PINK, 3);
    bar(80, 126, 160, 4, (float)std::min(stage_, 8) / 8, C_CYAN), h_.textC(kW / 2, 138, S[std::min(stage_, 7)], C_DIM);
    return;
  }
  if (screen == Screen::Error) {
    h_.fill(0, 0, kW, kH, rgb(20, 4, 14));
    h_.textC(kW / 2, 40, "No se puede iniciar", C_PINK, 2), h_.textC(kW / 2, 74, error, C_TEXT);
    wrapText(30, 100, 260, "Comprueba que la unidad sigue conectada. Si se repite, vuelve a copiar el paquete e instálalo de nuevo.", C_DIM), h_.textC(kW / 2, 150, "Esc: salir", C_CYAN);
    return;
  }
  if (screen == Screen::Play) hud();
  else menus();
  if (settings.meter && screen != Screen::Intro) meter();
  if (toast_ > 0) { const int L = textLen(toastText_) * 6; h_.fill(kW / 2 - L / 2 - 6, kH - 30, L + 12, 14, rgb(16, 12, 40)), h_.frame(kW / 2 - L / 2 - 6, kH - 30, L + 12, 14, C_CYAN), h_.textC(kW / 2, kH - 27, toastText_, 0xFFFF); }
}
}  // namespace nr
