// Informacion en partida: vida, armas, mira, mapas, avisos, dialogos, lluvia y medidor de rendimiento.
#include <algorithm>
#include <cstdio>
#include "game.h"
#include "colors.h"
namespace nr {
void Game::panel(int x, int y, int w, int h, uint16_t edge) {  // esquinas biseladas y borde fino
  h_.blend(x, y, w, h, rgb(8, 8, 24), 25);
  h_.fill(x + 3, y, w - 6, 1, edge), h_.fill(x + 3, y + h - 1, w - 6, 1, edge), h_.fill(x, y + 3, 1, h - 6, edge), h_.fill(x + w - 1, y + 3, 1, h - 6, edge);
  h_.line(x, y + 3, x + 3, y, edge), h_.line(x + w - 4, y + h - 1, x + w - 1, y + h - 4, edge);
}
void Game::bar(int x, int y, int w, int h, float k, uint16_t c) {
  h_.fill(x, y, w, h, rgb(24, 24, 44));
  h_.fill(x, y, (int)((float)w * clampf(k, 0, 1) + .5f), h, c);
}
void Game::icon(Gun g, int x, int y, uint16_t c) {
  const auto& b = scene3d.extra().icon[(int)g & 31];
  for (int j = 0; j < kIconH; ++j)
    for (int i = 0; i < kIconW; ++i)
      if (b[j][i >> 3] >> (7 - (i & 7)) & 1 && (unsigned)(x + i) < (unsigned)kW && (unsigned)(y + j) < (unsigned)kH) px_[(y + j) * kW + x + i] = c;
}
void Game::rain() {
  if (world.rules.sky != Sky::Rain) return;
  const uint8_t c = city->cell(cam_.eye.x, cam_.eye.z);
  if (c == G_BUILDING || (world.a_[world.follow].p.z < 200 && cam_.eye.x > 840 && cam_.eye.x < 1000 && cam_.eye.y < 90)) return;
  const int slant = (int)(sinF(yaw_ * 2) * 2);
  for (int i = 0; i < 70; ++i) {
    const uint32_t h = hash((uint32_t)i, 91);
    const float v = 240 + (float)(h & 127), y = fmodf(world.now * v + (float)(h >> 8 & 511), 210) - 15;
    const int x = (int)((h >> 17) % 330 + (int)(yaw_ * 160)) % 330, L = 5 + (h & 3);
    for (int k = 0; k < L; ++k) {
      const int X = (x + 330) % 330 - 5 + slant * k / 5, Y = (int)y + k;
      if ((unsigned)X < (unsigned)kW && (unsigned)Y < (unsigned)kH) { uint16_t& p = px_[Y * kW + X]; p = (uint16_t)(((p >> 1) & 0x7BEF) + ((C_TEXT >> 2) & 0x39E7)); }
    }
  }
}
void Game::crosshair() {
  const World& w = world;
  const Actor& a = w.me();
  if (!a.alive || w.follow || a.car >= 0 || w.outcome != Outcome::Playing) return;
  const GunInfo& g = kGun[(int)a.bag.held()];
  const int X = kW / 2, Y = kH / 2;
  if (a.aiming && g.scope && a.reload <= 0 && zoom_ > .8f) {  // visor
    if (g.cls == GunClass::Sniper) {
      for (int y = 0; y < kH; ++y) { const float d = (float)(y - Y), q = 82.f * 82.f - d * d; const int hw = q > 0 ? (int)sqrtf(q) : 0; h_.fill(0, y, X - hw, 1, 0), h_.fill(X + hw, y, kW - X - hw, 1, 0); }
      h_.fill(X - 82, Y, 70, 1, 0x0841), h_.fill(X + 12, Y, 70, 1, 0x0841), h_.fill(X, Y - 82, 1, 70, 0x0841), h_.fill(X, Y + 12, 1, 70, 0x0841);
    } else h_.frame(X - 34, Y - 26, 69, 53, C_CYAN);
    h_.fill(X, Y, 1, 1, C_RED), h_.fill(X - 4, Y, 3, 1, C_RED), h_.fill(X + 2, Y, 3, 1, C_RED);
  } else {
    const float s = g.spread * (a.aiming ? 1 : 2.6f) * (a.crouch ? .75f : 1) * (1 + a.speed * .22f) * (1 + a.kick * .5f);
    const int r = std::clamp((int)(2 + s * 2.4f), 2, 22);
    const uint16_t c = a.reload > 0 ? C_DIM : C_TEXT;
    h_.fill(X - r - 4, Y, 4, 1, c), h_.fill(X + r + 1, Y, 4, 1, c), h_.fill(X, Y - r - 4, 1, 4, c), h_.fill(X, Y + r + 1, 1, 4, c), h_.fill(X, Y, 1, 1, C_CYAN);
  }
  if (w.hitMark > 0) { const uint16_t c = w.headMark > 0 ? C_GOLD : 0xFFFF; for (int k = 3; k < 7; ++k) for (int q = 0; q < 4; ++q) h_.fill(X + (q & 1 ? k : -k), Y + (q & 2 ? k : -k), 1, 1, c); }
  if (a.reload > 0) { bar(X - 16, Y + 16, 32, 2, 1 - a.reload / g.reload, C_CYAN); }
}
static uint16_t mapColor(uint8_t g) {
  static const uint16_t C[16] = {rgb(18, 34, 30), rgb(40, 38, 48), rgb(62, 66, 96), rgb(80, 86, 120), rgb(40, 40, 62), rgb(32, 30, 52), rgb(16, 48, 38), rgb(38, 28, 38), rgb(36, 34, 46), rgb(8, 22, 60), rgb(92, 40, 110), rgb(88, 78, 60)};
  return C[g & 15];
}
void Game::miniMap(int x, int y, int r) {
  const World& w = world;
  const Actor& a = w.a_[w.follow];
  const float z = a.car >= 0 ? 4.2f : 2.6f;  // metros por punto
  const auto [s, c] = sinCos(yaw_);
  // Arriba es hacia donde miras
  for (int j = -r; j <= r; ++j)
    for (int i = -r; i <= r; ++i) {
      if (i * i + j * j > r * r) continue;
      const float f = (float)-j * z, l = (float)-i * z, X = a.p.x + s * f + c * l, Z = a.p.z + c * f - s * l;
      const int u = (int)(X * .25f), v = (int)(Z * .25f);
      uint16_t k = (unsigned)u < 512 && (unsigned)v < 512 ? mapColor(small_[v * 512 + u]) : 0;
      if (w.rules.mode == Mode::LastSquad || w.rules.mode == Mode::Arena) {
        const float dx = X - w.zone.x, dz = Z - w.zone.z, d = dx * dx + dz * dz, R = w.zone.r;
        if (d > R * R) k = (uint16_t)(((k >> 1) & 0x7BEF) + rgb(70, 0, 50));
        if (fabsf(d - R * R) < 2 * R * z * 1.2f) k = C_PINK;
        const float ex = X - w.zone.tx, ez = Z - w.zone.tz, e = ex * ex + ez * ez, T = w.zone.tr;
        if (T < R && fabsf(e - T * T) < 2 * T * z) k = 0xFFFF;
      }
      px_[(y + j) * kW + x + i] = k;
    }
  auto dot_ = [&](V3 p, uint16_t k, int q, bool clampIt) {
    const float dx = p.x - a.p.x, dz = p.z - a.p.z;
    float f = (dx * s + dz * c) / z, l = (dx * c - dz * s) / z;
    const float d = sqrtf(f * f + l * l), m = (float)r - 2;
    if (d > m) { if (!clampIt) return; f *= m / d, l *= m / d; }
    h_.fill(x - (int)lroundf(l) - q / 2, y - (int)lroundf(f) - q / 2, q, q, k);
  };
  for (int i = 0; i < kMaxBags; ++i) if (w.bag_[i].used && dist2(w.bag_[i].p, a.p) < 1600) dot_(w.bag_[i].p, C_GOLD, 1, false);
  // Solo lo que tu equipo ve o acaba de disparar cerca: el mapa tampoco es adivino
  for (int k = 0; k < w.nNear; ++k) { const int i = w.near_[k]; const Actor& e = w.a_[i]; if (i && e.alive && w.enemies(0, i) && (w.now - e.shotT < 1.5f || w.a_[w.follow].target == i)) dot_(e.p, C_RED, 2, false); }
  if (a.squad >= 0) for (int k = 0; k < w.sq_[a.squad].n; ++k) { const int i = w.sq_[a.squad].m[k]; if (i != w.follow && w.a_[i].alive) dot_(w.a_[i].p, C_GREEN, 3, true); }
  if (w.goal.active && w.goal.kind != OB_NONE) dot_(w.goal.p, C_CYAN, 4, true);
  if (w.boss >= 0 && w.a_[w.boss].alive) dot_(w.a_[w.boss].p, C_PINK, 4, true);
  if (w.rules.mode == Mode::LastSquad && !w.inZone(a.p)) dot_({w.zone.x, 0, w.zone.z}, 0xFFFF, 3, true);
  h_.fill(x, y - 2, 1, 5, 0xFFFF), h_.fill(x - 1, y, 3, 1, 0xFFFF);
  for (int i = 0; i < 40; ++i) { const float t = (float)i * .15708f; const int X = x + (int)lroundf(sinF(t) * (float)r), Y = y + (int)lroundf(cosF(t) * (float)r); px_[Y * kW + X] = C_CYAN; }
}
void Game::bigMap(int x, int y, int s) {
  const World& w = world;
  for (int j = 0; j < s; ++j) for (int i = 0; i < s; ++i) px_[(y + j) * kW + x + i] = mapColor(small_[j * 512 / s * 512 + i * 512 / s]);
  const float k = (float)s / kWorld;
  auto ring = [&](float X, float Z, float R, uint16_t c) { for (int i = 0; i < 220; ++i) { const float t = (float)i * .02856f; const int u = (int)((X + sinF(t) * R) * k), v = (int)((Z + cosF(t) * R) * k); if ((unsigned)u < (unsigned)s && (unsigned)v < (unsigned)s) px_[(y + v) * kW + x + u] = c; } };
  if (w.rules.mode == Mode::LastSquad) ring(w.zone.x, w.zone.z, w.zone.r, C_PINK), ring(w.zone.tx, w.zone.tz, w.zone.tr, 0xFFFF);
  auto at = [&](V3 p, uint16_t c, int q) { h_.fill(x + (int)(p.x * k) - q / 2, y + (int)(p.z * k) - q / 2, q, q, c); };
  if (w.goal.active && w.goal.kind != OB_NONE) at(w.goal.p, C_CYAN, 5);
  const Actor& a = w.a_[w.follow];
  if (a.squad >= 0) for (int q = 0; q < w.sq_[a.squad].n; ++q) if (w.a_[w.sq_[a.squad].m[q]].alive) at(w.a_[w.sq_[a.squad].m[q]].p, C_GREEN, 3);
  const V3 f = fwd(yaw_);
  const int px = x + (int)(a.p.x * k), pz = y + (int)(a.p.z * k);
  h_.line(px, pz, px + (int)(f.x * 7), pz + (int)(f.z * 7), 0xFFFF), h_.fill(px - 1, pz - 1, 3, 3, 0xFFFF);
  h_.frame(x - 1, y - 1, s + 2, s + 2, C_CYAN);
}
void Game::hud() {
  World& w = world;
  const Actor& a = w.a_[w.follow];
  char t[96];
  rain();
  if (w.hurtFlash > 0) {  // de donde viene el golpe
    const int k = (int)(w.hurtFlash * 60);
    h_.blend(0, 0, kW, 5, C_RED, k), h_.blend(0, kH - 5, kW, 5, C_RED, k), h_.blend(0, 5, 5, kH - 10, C_RED, k), h_.blend(kW - 5, 5, 5, kH - 10, C_RED, k);
    const float d = wrap(w.hurtDir - yaw_);
    const int X = kW / 2 - (int)(sinF(d) * 52), Y = kH / 2 - (int)(cosF(d) * 52);
    h_.fill(X - 3, Y - 3, 7, 7, C_RED);
  }
  if (a.alive && a.hp < 28 && w.follow == 0) {  // malherido: los bordes laten en rojo, mas cuanto menos vida. Tenir la pantalla entera costaba 5 ms por imagen
    const float beat = (.55f + .45f * sinF(w.now * 5)) * (1.35f - a.hp * .02f);
    for (int k = 0; k < 6; ++k) if (const int q = (int)((15 - 2.4f * (float)k) * beat); q > 0) h_.blend(0, k * 3, kW, 3, C_RED, q), h_.blend(0, kH - k * 3 - 3, kW, 3, C_RED, q);
    for (int k = 0; k < 3; ++k) if (const int q = (int)((14 - 4.5f * (float)k) * beat); q > 0) h_.blend(k * 6, 18, 6, kH - 36, C_RED, q), h_.blend(kW - k * 6 - 6, 18, 6, kH - 36, C_RED, q);
  }
  crosshair();
  miniMap(27, 27, 24);
  // Vida y armadura
  const int hp = (int)ceilf(maxF2(0, a.hp));
  panel(3, kH - 25, 84, 22, hp < 30 ? C_RED : C_CYAN);
  snprintf(t, sizeof t, "%d", hp);
  h_.text(8, kH - 21, t, hp < 30 ? C_RED : 0xFFFF, 2);
  bar(47, kH - 20, 35, 4, a.hp / 100, hp < 30 ? C_RED : hp < 60 ? C_GOLD : C_GREEN);
  for (int i = 0; i < SLOT_COUNT; ++i) { const int m = kPlate[a.bag.tier[i] % 6] / (i ? 2 : 1); bar(47 + i * 9, kH - 13, 8, 3, m ? (float)a.bag.plate[i] / (float)m : 0, kTierColor[a.bag.tier[i] % 6]); }
  snprintf(t, sizeof t, "+%d", a.bag.meds);
  h_.text(90, kH - 12, t, C_GREEN);
  if (a.bag.stims) snprintf(t, sizeof t, "!%d", a.bag.stims), h_.text(106, kH - 12, t, C_PINK);
  if (a.act == Act::Heal && w.follow == 0 && a.heal > 0) { h_.textC(kW / 2, kH / 2 + 24, "Curando", C_GREEN); bar(kW / 2 - 24, kH / 2 + 34, 48, 3, 1 - a.heal / 2.6f, C_GREEN); }
  // Vehiculo o arma
  if (a.car >= 0) {
    const Vehicle& c = w.car_[a.car];
    const CarInfo& I = kCar[(int)c.kind];
    panel(kW - 107, kH - 34, 104, 31, c.fuse > 0 ? C_RED : C_CYAN);
    snprintf(t, sizeof t, "%d", (int)(fabsf(c.speed) * 3.6f));
    h_.text(kW - 8 - textLen(t) * 12 - 24, kH - 30, t, 0xFFFF, 2), h_.text(kW - 30, kH - 24, "km/h", C_DIM);
    h_.text(kW - 103, kH - 14, I.name, C_TEXT), bar(kW - 103, kH - 30, 26, 4, c.hp / I.hp, c.hp < I.hp * .35f ? C_RED : C_GREEN);
    if (c.fuse > 0 && (int)(w.now * 6) & 1) h_.textC(kW / 2, 62, "¡VEHÍCULO EN LLAMAS!", C_RED);
  } else {
    const GunInfo& g = kGun[(int)a.bag.held()];
    panel(kW - 92, kH - 34, 89, 31, kRarityColor[g.rarity]);
    icon(a.bag.held(), kW - 88, kH - 31, C_TEXT);
    h_.text(kW - 88, kH - 14, g.name, C_TEXT);
    if (g.cls != GunClass::Melee) {
      const int m = a.bag.mag[a.bag.cur & 1];
      snprintf(t, sizeof t, "%d", m);
      h_.text(kW - 8 - textLen(t) * 12, kH - 31, t, m <= g.mag / 5 ? C_RED : 0xFFFF, 2);
      snprintf(t, sizeof t, "/%d", a.bag.ammo[(int)g.ammo]);
      if (textLen(g.name) < 11) h_.text(kW - 8 - textLen(t) * 6, kH - 14, t, C_DIM);
    }
  }
  // Cabecera: rivales, zona, oleada, tiempo
  const auto& z = w.zone;
  if (w.rules.mode == Mode::LastSquad) {
    h_.blend(kW / 2 - 66, 1, 132, 21, rgb(8, 8, 24), 18);
    snprintf(t, sizeof t, "EQUIPOS %d  VIVOS %d", w.teamsLeft, w.operatorsLeft);
    h_.textC(kW / 2, 4, t, C_TEXT);
    const float left = z.t < z.wait ? z.wait - z.t : z.shrink + z.wait - z.t;
    snprintf(t, sizeof t, z.t < z.wait ? "ZONA %d:%02d" : "CERRANDO %d:%02d", (int)left / 60, (int)left % 60);
    h_.textC(kW / 2, 13, t, z.t < z.wait ? C_DIM : C_PINK);
    if (!w.inZone(a.p) && a.alive && (int)(w.now * 3) & 1) h_.textC(kW / 2, 24, "FUERA DEL CAMPO", C_RED);
  } else if (w.rules.mode == Mode::Endless) { h_.blend(kW / 2 - 40, 1, 80, 21, rgb(8, 8, 24), 18); snprintf(t, sizeof t, "OLEADA %d", w.wave); h_.textC(kW / 2, 4, t, C_PINK), h_.printf(kW / 2 - 20, 13, C_DIM, "%d pts", w.score); }
  else if (w.rules.mode == Mode::Arena) { snprintf(t, sizeof t, "%d:%02d", (int)w.arenaT / 60, (int)w.arenaT % 60); h_.textC(kW / 2, 3, t, w.arenaT < 20 ? C_RED : 0xFFFF, 2); snprintf(t, sizeof t, "%d pts  x%d", w.score, std::min(w.streak, 10)); h_.textC(kW / 2, 20, t, C_GOLD); }
  else if (w.rules.mode == Mode::Boss && w.boss >= 0) { h_.textC(kW / 2, 4, "REQUIEM-0", C_PINK), bar(kW / 2 - 60, 14, 120, 4, w.a_[w.boss].hp / 900, C_PINK); }
  if (w.goal.active && w.goal.kind != OB_NONE) {
    { const int L = std::max(60, textLen(w.goal.text) * 6 + 8); h_.blend(kW / 2 - L / 2, 1, L, 21, rgb(8, 8, 24), 18); }
    h_.textC(kW / 2, 4, w.goal.text, C_CYAN);
    const float d = sqrtf(dist2(a.p, w.goal.p));
    if (w.goal.need > 0) snprintf(t, sizeof t, w.goal.kind == OB_HACK ? "%d %%" : "%d / %d", w.goal.have, w.goal.need);
    else snprintf(t, sizeof t, "%d m", (int)d);
    h_.textC(kW / 2, 13, t, C_TEXT);
    // Marcador en pantalla
    const V3 e = w.goal.p + V3{0, 2.2f, 0} - cam_.eye, f = norm(cam_.at - cam_.eye), r = norm(cross(f, V3{0, 1, 0})), u = cross(r, f);
    const float q = dot(e, f), k = 90 / tanf(cam_.fovY * PI / 360);
    if (q > 1 && w.goal.kind != OB_HOLD) { const int X = kW / 2 + (int)(dot(e, r) / q * k), Y = kH / 2 - (int)(dot(e, u) / q * k); if (X > 6 && X < kW - 6 && Y > 26 && Y < kH - 40) h_.line(X - 3, Y, X, Y - 3, C_CYAN), h_.line(X, Y - 3, X + 3, Y, C_CYAN), h_.line(X + 3, Y, X, Y + 3, C_CYAN), h_.line(X, Y + 3, X - 3, Y, C_CYAN); }
  }
  // Escuadron
  if (a.squad >= 0 && !w.attract)
    for (int k = 0, y = 57; k < 4 && k < w.sq_[w.me().squad].size; ++k) {
      if (k >= w.sq_[w.me().squad].n) break;
      const int i = w.sq_[w.me().squad].m[k];
      if (i == w.follow || !i) continue;
      const Actor& m = w.a_[i];
      h_.text(5, y, w.nameOf(i), m.alive ? C_TEXT : C_DIM), bar(5, y + 9, 36, 2, m.hp / 100, m.hp < 35 ? C_RED : C_GREEN);
      if (m.act == Act::Fight) h_.text(44, y, "!", C_RED);
      y += 14;
    }
  // Avisos
  for (int i = 0, y = 4; i < w.nfeed; ++i) { const float age = w.now - w.feed_[i].t; if (age > 5.5f) continue; const int L = textLen(w.feed_[i].text) * 6; if (L < 200) h_.blend(kW - 6 - L, y - 1, L + 3, 9, 0, 14), h_.text(kW - 4 - L, y, w.feed_[i].text, w.feed_[i].color); y += 10; }
  h_.printf(kW - 60, kH - 43, C_GOLD, "%5d NC", w.earned + w.me().bag.credits);
  // Que hace la tecla de usar
  t[0] = 0;
  if (w.prompt[0]) snprintf(t, sizeof t, "[%s] %s", keyName(input.binds.key[(int)Action::Use][0]), w.prompt);
  else if (w.follow == 0 && a.car < 0 && w.nearBag >= 0) { char q[24]; snprintf(q, sizeof q, "%s", keyName(input.binds.key[(int)Action::Bag][0])); snprintf(t, sizeof t, "[%s] Recoger lo útil  [%s] Ver todo", keyName(input.binds.key[(int)Action::Use][0]), q); }
  else if (w.follow == 0 && a.car < 0 && w.nearCar >= 0) snprintf(t, sizeof t, "[%s] %s", keyName(input.binds.key[(int)Action::Vehicle][0]), kCar[(int)w.car_[w.nearCar].kind].name);
  if (t[0] && a.alive) { const int L = textLen(t) * 6; h_.blend(kW / 2 - L / 2 - 3, kH - 56, L + 6, 11, 0, 18), h_.textC(kW / 2, kH - 54, t, 0xFFFF); }
  // Dialogos
  if (settings.subtitles && w.now - w.subT < 3.4f && w.subtitle[0]) {
    snprintf(t, sizeof t, "%s: ", w.subName);
    const int L = (textLen(t) + textLen(w.subtitle)) * 6, x = kW / 2 - L / 2;
    if (L < kW - 6) h_.blend(x - 3, kH - 68, L + 6, 10, 0, 18), h_.text(x, kH - 67, t, C_CYAN), h_.text(x + textLen(t) * 6, kH - 67, w.subtitle, C_TEXT);
    else h_.blend(4, kH - 77, kW - 8, 19, 0, 18), h_.text(8, kH - 76, t, C_CYAN), h_.textC(kW / 2, kH - 67, w.subtitle, C_TEXT);
  }
  if (w.follow && !w.me().alive) { snprintf(t, sizeof t, "ESPECTADOR: %s", w.nameOf(w.follow)); h_.textC(kW / 2, 36, t, C_GOLD); snprintf(t, sizeof t, "%s · %s", kMindName[(int)a.mind], kActName[(int)a.act]); h_.textC(kW / 2, 46, t, C_DIM); }
  if (w.outcome != Outcome::Playing) {
    const float k = minF2(1, (w.now - w.endT) * .8f);
    h_.blend(0, 66, kW, 46, 0, (int)(22 * k));
    h_.textC(kW / 2, 74, w.outcome == Outcome::Won ? "VICTORIA" : w.rules.mode == Mode::Endless ? "FIN DE LA RESISTENCIA" : "ELIMINADO", w.outcome == Outcome::Won ? C_CYAN : C_PINK, 3 - (w.rules.mode == Mode::Endless && w.outcome != Outcome::Won));
    h_.textC(kW / 2, 100, kModeName[(int)w.rules.mode], C_DIM);
  }
  if (!input.hasKeyboard || !input.hasMouse) h_.textC(kW / 2, 118, !input.hasKeyboard ? "Teclado desconectado" : "Ratón desconectado", C_GOLD);
}
void Game::meter() {
  const MemoryInfo m = host->memory();
  const auto& s = world.stats;
  const GfxStats g = scene3d.gfx().stats();
  h_.blend(kW - 128, 44, 126, 88, 0, 26);
  int y = 46;
  auto line = [&](uint16_t c, const char* f, auto... v) { char t[48]; snprintf(t, sizeof t, f, v...); h_.text(kW - 125, y, t, c), y += 8; };
  line(perf.fps > 29 ? C_GREEN : C_RED, "FPS %.1f CPU %.0f%%", (double)perf.fps, (double)(perf.busy() * 3));
  line(C_TEXT, "log%.1f geo%.1f ras%.1f", (double)perf.ms[0], (double)perf.ms[2], (double)perf.ms[3]);
  line(C_TEXT, "prep%.1f hud%.1f IA%.2f", (double)perf.ms[1], (double)perf.ms[4], (double)world.cost());
  line(C_TEXT, "tri %d obj %d", g.trisOut, g.objects - g.objectsCulled - g.occluded);
  line(C_TEXT, "NPC %d/%d/%d", s.near, s.mid, s.far);
  line(C_TEXT, "rayos %d coches %d", s.rays, s.drivers);
  line(C_TEXT, "RAM %u (min %u) KB", (unsigned)(m.fastFree >> 10), (unsigned)(m.fastMin >> 10));
  line(C_TEXT, "PSRAM libre %u KB", (unsigned)(m.bigFree >> 10));
  line(C_TEXT, "tex %u son %u KB", (unsigned)(scene3d.stats.textureBytes >> 10), (unsigned)(audio.bytes >> 10));
  line(C_CYAN, "entrada %.0f (max %.0f) ms", (double)input.latency.mean, (double)input.latency.worst);
  line(C_DIM, "detalle %.2f voces %d", (double)scene3d.detail, audio.active);
}
}  // namespace nr
