// Informacion en pantalla durante la partida: minimapa, mapa completo, avisos y rendimiento.
#include "gp4/math.h"
#include <cstdio>
#include <cstring>
#include "game/game.h"
namespace gp4 {
using namespace theme;
namespace {
enum Icon : uint8_t { IC_GAS, IC_HOME, IC_MARKET, IC_CLOTHES, IC_CAFE, IC_FOOD, IC_GARAGE, IC_DEALER, IC_HOSPITAL, IC_POLICE, IC_BANK, IC_GYM, IC_TAXI, IC_STORY, IC_TARGET, IC_CAR, IC_COUNT };
struct IconArt {
  const char* type;
  uint16_t color;
  uint8_t row[5];  // 5x5, bit 4 = izquierda
};
const IconArt kIcon[IC_COUNT] = {{"gas", c565(232, 92, 60), {0b11100, 0b10110, 0b11101, 0b11101, 0b11110}},
                                 {"home", c565(80, 170, 90), {0b00100, 0b01110, 0b11111, 0b11011, 0b11011}},
                                 {"market", c565(60, 140, 200), {0b10000, 0b11111, 0b11110, 0b00000, 0b10010}},
                                 {"clothes", c565(200, 90, 180), {0b11011, 0b11111, 0b01110, 0b01110, 0b01110}},
                                 {"cafe", c565(150, 100, 60), {0b11110, 0b11111, 0b11111, 0b11110, 0b01100}},
                                 {"food", c565(210, 130, 40), {0b10101, 0b11101, 0b01001, 0b01001, 0b01001}},
                                 {"garage", c565(120, 120, 130), {0b01010, 0b11011, 0b01110, 0b00100, 0b00100}},
                                 {"dealer", c565(60, 90, 170), {0b01110, 0b10001, 0b11111, 0b11111, 0b01010}},
                                 {"hospital", c565(220, 50, 60), {0b00100, 0b00100, 0b11111, 0b00100, 0b00100}},
                                 {"police", c565(40, 70, 190), {0b11111, 0b11111, 0b11111, 0b01110, 0b00100}},
                                 {"bank", c565(50, 150, 110), {0b01110, 0b11100, 0b01110, 0b00111, 0b01110}},
                                 {"gym", c565(140, 80, 200), {0b00000, 0b11011, 0b11111, 0b11011, 0b00000}},
                                 {"taxi", c565(220, 180, 30), {0b11111, 0b00100, 0b00100, 0b00100, 0b00100}},
                                 {nullptr, Gold, {0b00100, 0b00100, 0b00100, 0b00000, 0b00100}},
                                 {nullptr, Coral, {0b01110, 0b11111, 0b11111, 0b11111, 0b01110}},
                                 {nullptr, Teal, {0b01110, 0b10001, 0b11111, 0b11111, 0b01010}}};
int iconOf(const char* type) {
  for (int i = 0; i < IC_STORY; ++i)
    if (!strcmp(kIcon[i].type, type)) return i;
  return IC_TARGET;
}
float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
}  // namespace

void Game::mapIcon(int x, int y, int k) const {
  const IconArt& a = kIcon[k];
  h_.fill(x - 4, y - 3, 9, 7, Night), h_.fill(x - 3, y - 4, 7, 9, Night);
  h_.fill(x - 3, y - 3, 7, 7, a.color);
  for (int j = 0; j < 5; ++j)
    for (int i = 0; i < 5; ++i)
      if (a.row[j] >> (4 - i) & 1) h_.fill(x - 2 + i, y - 2 + j, 1, 1, White);
}
// Mapa que gira con la camara: arriba es hacia donde se mira.
void Game::minimap(int x0, int y0, int w, int h, float) {
  const V3 p = s->where();
  const float a = s->cam.camera().at.x - s->cam.camera().eye.x, b = s->cam.camera().at.z - s->cam.camera().eye.z, l = sqrtf(a * a + b * b);
  const float fx = l > .01f ? a / l : 0, fz = l > .01f ? b / l : 1;  // adelante; la derecha es (-fz, fx)
  const float v = fabsf(s->player.speed());
  static float zoom = 1;
  const float want = s->player.car() >= 0 ? 1.05f + clampf(v / 40, 0, 1) * .8f : .7f;
  zoom += (want - zoom) * .06f;
  const int cx = w / 2, cy = s->player.car() >= 0 ? h * 2 / 3 : h / 2;
  // Recorrido en coma fija por cada fila
  const int32_t dxx = (int32_t)(-fz * zoom * 65536), dxz = (int32_t)(fx * zoom * 65536);
  for (int j = 0; j < h; ++j) {
    const float u = (float)-cx, t = (float)(cy - j);
    int32_t mx = (int32_t)((p.x * .5f + (-fz * u + fx * t) * zoom) * 65536), mz = (int32_t)((p.z * .5f + (fx * u + fz * t) * zoom) * 65536);
    uint16_t* o = h_.px + (y0 + j) * h_.w + x0;
    for (int i = 0; i < w; ++i, mx += dxx, mz += dxz) o[i] = world_->mapAt(mx >> 16, mz >> 16);
  }
  auto put = [&](float wx, float wz, int& sx, int& sy) {
    const float dx = (wx - p.x) * .5f / zoom, dz = (wz - p.z) * .5f / zoom;
    sx = cx + (int)floorf(-fz * dx + fx * dz + .5f), sy = cy - (int)floorf(fx * dx + fz * dz + .5f);
    return sx >= 0 && sy >= 0 && sx < w && sy < h;
  };
  const Gps& g = s->gps;
  if (g.on && g.n > 1) {  // ruta: gruesa, recortada al recuadro
    int ax = cx, ay = cy;
    bool in0 = true;
    for (int i = g.first; i < g.n; ++i) {
      int bx, by;
      const bool in1 = put(g.line[i].x, g.line[i].z, bx, by);
      if (in0 || in1) {
        const int n = abs(bx - ax) > abs(by - ay) ? abs(bx - ax) : abs(by - ay);
        if (n < 400)
          for (int k = 0; k <= n; ++k) {
            const int qx = ax + (n ? (bx - ax) * k / n : 0), qy = ay + (n ? (by - ay) * k / n : 0);
            if (qx >= 0 && qy >= 0 && qx < w - 1 && qy < h - 1) h_.fill(x0 + qx, y0 + qy, 2, 2, c565(210, 80, 230));
          }
      } else if (i > g.first + 60)
        break;
      ax = bx, ay = by, in0 = in1;
    }
  }
  auto icon = [&](float wx, float wz, int k, bool stick) {
    int sx, sy;
    if (!put(wx, wz, sx, sy)) {
      if (!stick) return;
      const float ex = (float)(sx - cx), ey = (float)(sy - cy);
      float q = 1;
      if (ex > 0) q = fminf(q, (w - 5 - cx) / ex);
      if (ex < 0) q = fminf(q, (4 - cx) / ex);
      if (ey > 0) q = fminf(q, (h - 5 - cy) / ey);
      if (ey < 0) q = fminf(q, (4 - cy) / ey);
      sx = cx + (int)(ex * q), sy = cy + (int)(ey * q);
    }
    sx = sx < 4 ? 4 : sx > w - 5 ? w - 5 : sx, sy = sy < 4 ? 4 : sy > h - 5 ? h - 5 : sy;
    mapIcon(x0 + sx, y0 + sy, k);
  };
  for (int i = 0; i < world_->npoi; ++i) icon(world_->poi[i].x, world_->poi[i].z, iconOf(s->poiType(i)), false);
  if (!mis->active()) {
    const int o = mis->offered();
    if (o >= 0) {
      const V3 q = mis->startOf(o);
      icon(q.x, q.z, IC_STORY, flat(q, p) < 260);
    }
  }
  for (int i = 0; i < Vehicles::kMax; ++i)
    if (s->cars[i].mode != CarMode::None && s->cars[i].garage >= 0 && s->player.car() != i) icon(s->cars[i].p.x, s->cars[i].p.z, IC_CAR, false);
  if (mis->camCar >= 0) icon(s->cars[mis->camCar].p.x, s->cars[mis->camCar].p.z, IC_TARGET, true);
  else if (g.on) icon(g.to.x, g.to.z, IC_TARGET, true);
  // Policia: zona que registran, patrullas y agentes; equipo por recoger
  const CrimeSystem& C = s->crime;
  if (C.wanted.stars()) {
    const float R = C.wanted.radius();
    const bool look = C.wanted.phase != Wanted::Phase::Pursuit;
    for (int i = 0; look && i < 40; ++i) {
      int sx, sy;
      if (put(C.wanted.known.x + cosF(i * PI / 20) * R, C.wanted.known.z + sinF(i * PI / 20) * R, sx, sy)) h_.fill(x0 + sx, y0 + sy, 1, 1, Coral);
    }
    const bool f = fmodf(time_, .5f) < .25f;
    for (const Unit& u : C.police.unit) {
      int sx, sy;
      if (u.st == Unit::St::Free || u.car < 0 || !put(s->cars[u.car].p.x, s->cars[u.car].p.z, sx, sy)) continue;
      h_.fill(x0 + sx - 1, y0 + sy - 1, 3, 3, f ? c565(232, 40, 52) : c565(60, 110, 255));
    }
    for (int i = 0; i < Crowd::kMax; ++i) {
      int sx, sy;
      if (C.police.officer(i) && put(s->crowd.ped[i].p.x, s->crowd.ped[i].p.z, sx, sy)) h_.fill(x0 + sx, y0 + sy, 2, 2, f ? c565(60, 110, 255) : White);
    }
  }
  for (const auto& b : C.box) {
    int sx, sy;
    if (b.gear && b.t >= 0 && put(b.p.x, b.p.z, sx, sy)) h_.fill(x0 + sx - 1, y0 + sy - 1, 2, 2, Teal);
  }
  // Protagonista: flecha segun su orientacion respecto a la camara
  const float yaw = s->player.heading(), hx = sinF(yaw), hz = cosF(yaw), ux = -fz * hx + fx * hz, uy = -(fx * hx + fz * hz);
  const int px = x0 + cx, py = y0 + cy;
  for (int k = -3; k <= 4; ++k) {
    const float hw = (4 - k) * .42f;
    for (float q = -hw; q <= hw; q += .5f) h_.fill(px + (int)floorf(ux * k - uy * q + .5f), py + (int)floorf(uy * k + ux * q + .5f), 1, 1, k > 2 ? Coral : White);
  }
  h_.frame(x0 - 1, y0 - 1, w + 2, h + 2, Night);
  // Norte (hacia -Z)
  const float nx = fz, ny = fz;  // proyeccion de (0,-1) en la pantalla
  (void)nx;
  const float rx = -fx, ry = ny;
  const float q = fminf((w / 2 - 4) / fmaxf(fabsf(rx), .01f), (h / 2 - 4) / fmaxf(fabsf(ry), .01f));
  h_.text(x0 + w / 2 + (int)(rx * q) - 2, y0 + h / 2 + (int)(ry * q) - 3, "N", Sand);
}

void Game::hud(float dt) {
  Session& S = *s;
  const Player& P = S.player;
  char b[96], m[16];
  if (S.cam.mode == CamMode::Cinema) {  // camara de cine: imagen limpia
    h_.fill(0, 0, h_.w, 14, 0), h_.fill(0, h_.h - 14, h_.w, 14, 0);
    return;
  }
  const int pc = P.car();
  const int H = 46, W = 62, mx = 5, my = h_.h - H - 9;
  if (cfg.minimap && S.inside() < 0) {
    minimap(mx, my, W, H, dt);
    // salud y, en coche, combustible
    ui.bar(mx, my + H + 3, W, 2, P.health / 100, P.health < 30 ? Red : Green);
  } else if (P.health < 99)
    ui.bar(mx, my + H + 3, W, 2, P.health / 100, P.health < 30 ? Red : Green);
  // GPS
  if (S.gps.on && S.inside() < 0) {
    const Gps& g = S.gps;
    const int y = my - 15;
    h_.blend(mx - 1, y, W + 2, 13, Night, 22);
    if (pc >= 0 && g.turnIn < 220 && g.turn) {
      const int ax = mx + 7, ay = y + 6;
      if (g.turn == 3) {  // media vuelta
        h_.fill(ax - 4, ay - 3, 8, 2, Gold), h_.fill(ax + 2, ay - 3, 2, 8, Gold), h_.fill(ax - 4, ay - 3, 2, 5, Gold);
        for (int k = 0; k < 3; ++k) h_.fill(ax - 6 + k, ay + 1 + k, 6 - k * 2, 1, Gold);
      } else if (g.turn == 2) h_.fill(ax - 2, ay - 2, 5, 5, Coral);
      else {  // flecha de giro: +1 izquierda, -1 derecha
        const int d = -g.turn;
        h_.fill(ax - d * 3, ay - 1, 2, 6, Gold), h_.fill(d > 0 ? ax - 3 : ax - 2, ay - 1, 6, 2, Gold);
        for (int k = 0; k < 3; ++k) h_.fill(ax + d * (3 + k) - (d < 0), ay - 3 + k, 2, 6 - k * 2, Gold);
      }
      if (g.turn == 3) h_.text(mx + 15, y + 3, "¡Vuelta!", White);
      else h_.printf(mx + 18, y + 3, White, "%d m", ((int)g.turnIn + 5) / 10 * 10);
    } else if (g.meters >= 950)
      h_.printf(mx + 3, y + 3, White, "%.1f km", g.meters / 1000);
    else
      h_.printf(mx + 3, y + 3, White, "%d m", ((int)g.meters + 5) / 10 * 10);
  }
  // Dinero y hora
  int n = snprintf(b, sizeof b, "%d $", S.eco.money);
  h_.text(h_.w - 6 - n * 6 + 1, 6, b, Night), h_.text(h_.w - 7 - n * 6 + 1, 5, b, Sand);
  if (S.eco.changeT > 0 && S.eco.lastChange) {
    n = snprintf(b, sizeof b, "%+d", S.eco.lastChange);
    h_.text(h_.w - 6 - n * 6, 15, b, S.eco.lastChange > 0 ? Green : Coral);
  } else
    h_.text(h_.w - 36, 15, clock(m), White);
  int right = 26;
  crimeHud(right);
  // Velocimetro
  if (P.driving()) {
    const Vehicle& c = S.cars[pc];
    const int x = h_.w - 62, y = h_.h - 33;
    h_.blend(x - 4, y - 3, 62, 32, Night, 16);
    n = snprintf(b, sizeof b, "%d", (int)(fabsf(c.speed()) * 3.6f));
    h_.text(x + 36 - n * 12, y, b, White, 2);
    h_.text(x + 37, y + 7, "km/h", Dim);
    h_.text(x - 1, y + 19, "G", c.fuel < .15f ? Red : Dim), ui.bar(x + 8, y + 21, 18, 3, c.fuel, c.fuel < .15f ? Red : Gold);
    h_.text(x + 30, y + 19, "M", c.health < 30 ? Red : Dim), ui.bar(x + 39, y + 21, 16, 3, c.health / 100, c.health < 30 ? Red : Teal);
  }
  // Nombre de la calle al cambiar
  const char* st = S.street();
  if (strncmp(st, street_, sizeof street_ - 1)) snprintf(street_, sizeof street_, "%s", st), streetT_ = 3.5f;
  streetT_ = fmaxf(0, streetT_ - dt);
  if (streetT_ > 0 && toastT_ <= 0 && mis->bannerT <= 0 && !S.moving()) {
    const int w = textLen(street_) * 6;
    h_.text(h_.w - 7 - w, right, street_, Night), h_.text(h_.w - 8 - w, right - 1, street_, White);
  }
  // Mision
  int y = 6;
  if (mis->objective) {
    h_.blend(3, 2, 6 + textLen(mis->objective) * 6, 12, Night, 18);
    h_.text(6, 4, mis->objective, Sand);
    y = 17;
  }
  if (mis->timer >= 0) {
    const int t = (int)ceilf(mis->timer);
    h_.printf(6, y, t < 15 && fmodf(time_, .5f) < .25f ? Red : White, "Tiempo %d:%02d", t / 60, t % 60), y += 10;
  }
  if (mis->total > 0) h_.printf(6, y, White, "%d/%d", mis->count, mis->total);
  // Conversacion
  const char *who = mis->line ? mis->speaker : say_ ? sayWho_ : nullptr, *line = mis->line ? mis->line : say_;
  int top = h_.h;
  if (line) {
    const int x = cfg.minimap && S.inside() < 0 ? mx + W + 6 : 8, w = h_.w - x - (P.driving() ? 70 : 8);
    int lines = 1, col = 0;  // cuenta las filas que hacen falta
    for (const char *q = line, *e; *q; q = *e ? e + 1 : e) {
      e = strchr(q, ' ');
      if (!e) e = q + strlen(q);
      int k = 0;
      for (const char* z = q; z < e; ++z) k += (*z & 0xC0) != 0x80;
      if (col && col + 1 + k > (w - 10) / 6) ++lines, col = k;
      else col += k + (col ? 1 : 0);
    }
    top = h_.h - 17 - lines * 10;
    h_.blend(x, top, w, 14 + lines * 10, Night, 24);
    h_.fill(x, top, 2, 14 + lines * 10, Coral);
    if (who) h_.text(x + 6, top + 3, who, Coral);
    ui.wrap(x + 6, top + 13, w - 10, line, White);
  }
  // Aviso de accion
  if (prompt_.text[0] && !mis->failed() && !S.moving()) {
    const char* t = prompt_.text;
    char key[16] = "";
    if (t[0] == '[' && t[2] == ']') snprintf(key, sizeof key, "%.12s", keyName(cfg.key[A_VEHICLE])), t += 4;
    else if (prompt_.what != Do::None) snprintf(key, sizeof key, "%.12s", keyName(cfg.key[A_USE]));
    const int kw = key[0] ? textLen(key) * 6 + 8 : 0, w = textLen(t) * 6 + kw, x = (h_.w - w) / 2 + (line ? 0 : 16), yy = line ? top - 14 : h_.h - 22;
    h_.blend(x - 4, yy - 3, w + 8, 14, Night, 20);
    if (kw) ui.key(x, yy, key);
    h_.text(x + kw, yy + 1, t, White);
  }
  if (mis->hasTarget && mis->camCar >= 0) {  // barra de distancia al perseguido
    const float d = flat(S.cars[mis->camCar].p, P.pos());
    const Step* q = mis->step();
    const float lo = q ? q->x : 11, hi = q ? q->y * .8f : 96;
    ui.bar(110, 18, 100, 4, d / (hi * 1.25f), d < lo || d > hi ? Red : Teal);
    if (d < lo || d > hi) h_.textC(160, 25, d < lo ? "¡Demasiado cerca!" : "¡Se escapa!", Coral);
  }
  // Rotulo grande
  if (mis->bannerT > 0 || mis->failed()) {
    const float a = mis->failed() ? 1 : fminf(1, mis->bannerT * 2);
    const int yy = 58;
    h_.blend(0, yy - 6, h_.w, 44, Night, (int)(20 * a));
    if (a > .4f) {
      const uint16_t c = mis->good ? Sand : Coral;
      const int big = textLen(mis->banner) <= 25 ? 2 : 1;
      h_.fill(0, yy - 6, h_.w, 1, c), h_.fill(0, yy + 37, h_.w, 1, c);
      h_.textC(161, yy + 1, mis->banner, Night, big), h_.textC(160, yy, mis->banner, c, big);
      h_.textC(160, yy + 20, mis->sub, White);
    }
    if (mis->failed()) {
      snprintf(b, sizeof b, "%s: repetir    %s: dejarlo", keyName(cfg.key[A_USE]), "Retroceso");
      h_.textC(160, yy + 46, b, White);
    }
  }
  if (saves.busy()) h_.fill(h_.w - 9, h_.h - 6, 4, 4, fmodf(time_, .4f) < .2f ? Teal : Plum);
  if (photo_ > 0) h_.blend(0, 0, h_.w, h_.h, White, (int)(photo_ * 32));
}

void Game::scrMap() {
  const Session& S = *s;
  // z = celdas de mapa (2 m) por pixel; mapZoom_ 0 = entero
  static const float Z[4] = {3.2f, 1.6f, .8f, .4f};
  int zi = (int)mapZoom_;
  if (in_.wheel > 0 || in_.hit(A_ZOOMIN)) zi = zi < 3 ? zi + 1 : 3;
  if (in_.wheel < 0 || in_.hit(A_ZOOMOUT)) zi = zi > 0 ? zi - 1 : 0;
  mapZoom_ = (float)zi;
  const float z = Z[zi], mpp = z * 2;  // metros por pixel
  const int Y0 = 14, H = h_.h - 28;
  // El cursor es el centro; el raton o las flechas mueven el mapa debajo.
  const float st = 130 * mpp / 30;
  if (in_.on(A_MLEFT) || in_.on(A_LEFT)) mapX_ -= st;
  if (in_.on(A_MRIGHT) || in_.on(A_RIGHT)) mapX_ += st;
  if (in_.on(A_UP) || in_.on(A_FORWARD)) mapZ_ -= st;
  if (in_.on(A_DOWN) || in_.on(A_BACK)) mapZ_ += st;
  mapX_ += in_.mouseX * mpp * .35f, mapZ_ += in_.mouseY * mpp * .35f;
  if (in_.touchX >= 0 && in_.touchY > Y0 && in_.touchY < Y0 + H) mapX_ += (in_.touchX - 160) * mpp, mapZ_ += (in_.touchY - Y0 - H / 2) * mpp;
  mapX_ = clampf(mapX_, 0, kWorldW), mapZ_ = clampf(mapZ_, 0, kWorldD);
  ui.pointer = false;
  const int32_t d = (int32_t)(z * 65536);
  int32_t mz = (int32_t)((mapZ_ * .5f - H / 2 * z) * 65536);
  for (int j = 0; j < H; ++j, mz += d) {
    uint16_t* o = h_.px + (Y0 + j) * h_.w;
    int32_t mx = (int32_t)((mapX_ * .5f - 160 * z) * 65536);
    for (int i = 0; i < h_.w; ++i, mx += d) o[i] = (mx | mz) < 0 || mx >= kMapW << 16 || mz >= kMapH << 16 ? Night : world_->mapAt(mx >> 16, mz >> 16);
  }
  const Hud view{h_.px + Y0 * h_.w, h_.w, H};  // recorta al marco
  auto put = [&](float x, float zz, int& sx, int& sy) {
    sx = 160 + (int)floorf((x - mapX_) / mpp + .5f), sy = H / 2 + (int)floorf((zz - mapZ_) / mpp + .5f);
    return sx > 3 && sy > 3 && sx < h_.w - 4 && sy < H - 4;
  };
  int sx, sy, ax = 0, ay = 0;
  if (S.gps.on)
    for (int i = S.gps.first; i < S.gps.n; ++i) {
      put(S.gps.line[i].x, S.gps.line[i].z, sx, sy);
      if (i > S.gps.first) view.line(ax, ay, sx, sy, c565(210, 80, 230)), view.line(ax + 1, ay, sx + 1, sy, c565(210, 80, 230));
      ax = sx, ay = sy;
    }
  float best = 11 * mpp;
  const char* name = nullptr;
  V3 snap{mapX_, 0, mapZ_};
  for (int i = 0; i < world_->npoi; ++i) {
    const WPoi& p = world_->poi[i];
    if (put(p.x, p.z, sx, sy)) mapIcon(sx, sy + Y0, iconOf(S.poiType(i)));
    const float q = flat({p.x, 0, p.z}, {mapX_, 0, mapZ_});
    if (q < best) best = q, name = S.poiName(i), snap = {p.x, p.y, p.z};
  }
  for (int i = 0; i < kSpots; ++i)
    if (mis->spots >> i & 1) {
      if (put(kSpot[i].x, kSpot[i].z, sx, sy)) view.fill(sx - 1, sy - 1, 3, 3, Teal);
      const float q = flat({kSpot[i].x, 0, kSpot[i].z}, {mapX_, 0, mapZ_});
      if (q < best) best = q, name = kSpot[i].name, snap = {kSpot[i].x, 0, kSpot[i].z};
    }
  const int o = mis->active() ? -1 : mis->offered();
  if (o >= 0) {
    const V3 p = mis->startOf(o);
    if (put(p.x, p.z, sx, sy)) mapIcon(sx, sy + Y0, IC_STORY);
    const float q = flat({p.x, 0, p.z}, {mapX_, 0, mapZ_});
    if (q <= best) best = q, name = kMission[o].title, snap = p;
  }
  for (int i = 0; i < Vehicles::kMax; ++i)
    if (S.cars[i].mode != CarMode::None && S.cars[i].garage >= 0 && put(S.cars[i].p.x, S.cars[i].p.z, sx, sy)) mapIcon(sx, sy + Y0, IC_CAR);
  if (S.gps.on && put(S.gps.to.x, S.gps.to.z, sx, sy)) mapIcon(sx, sy + Y0, IC_TARGET);
  // Jugador
  const V3 p = S.where();
  if (put(p.x, p.z, sx, sy) && fmodf(time_, .8f) < .6f) {
    const float yaw = S.player.heading(), ux = sinF(yaw), uy = cosF(yaw);
    for (int k = -4; k <= 5; ++k) {
      const float hw = (5 - k) * .42f;
      for (float q = -hw; q <= hw; q += .5f) view.fill(sx + (int)floorf(ux * k - uy * q + .5f), sy + (int)floorf(uy * k + ux * q + .5f), 1, 1, k > 3 ? Coral : White);
    }
  }
  // Cursor
  const int cy = Y0 + H / 2;
  for (int k = 3; k < 9; ++k) h_.fill(160 - k, cy, 1, 1, White), h_.fill(160 + k, cy, 1, 1, White), h_.fill(160, cy - k, 1, 1, White), h_.fill(160, cy + k, 1, 1, White);
  h_.fill(0, 0, h_.w, Y0, Night), h_.fill(0, h_.h - 14, h_.w, 14, Night);
  h_.text(6, 3, mapPick_ ? "¿Adónde vamos?" : "Mapa", Sand);
  if (!name) {
    const int e = world_->nearestEdge(mapX_, mapZ_, 40);
    name = e >= 0 ? world_->str(world_->edge[e].name) : kZoneName[world_->zoneAt(mapX_, mapZ_)];
  }
  h_.text(h_.w - 6 - textLen(name) * 6, 3, name, White);
  h_.text(6, h_.h - 10, mapPick_ ? "Intro: elegir   +/-: zoom   Esc: cancelar" : "Intro: marcar   +/-: zoom   R: tu posición", Dim);
  if (in_.hit(A_RESETCAM)) mapX_ = p.x, mapZ_ = p.z;
  const bool pick = ui.ok() || ui.clicked(0, Y0, h_.w, H);
  if (ui.back() || in_.hit(A_MAP)) {
    if (in_.hit(A_MAP) && t_ < .1f) return;
    mapPick_ = false;
    close();
    return;
  }
  if (!pick) return;
  if (!mapPick_) {
    if (s->gps.on && flat(s->gps.to, snap) < 14 * mpp && !mis->active()) s->gps.clear(), toast("Destino borrado");
    else if (mis->active()) toast("Termina antes lo que estás haciendo");
    else {
      snprintf(street_, sizeof street_, "%s", name);
      s->gps.set(snap, "Destino");
      toast("Destino marcado en el GPS", Teal);
    }
    ui.sound = Ui::Ok;
    return;
  }
  // Taxi: destino elegido
  mapPick_ = false;
  const int c = s->taxiCar;
  if (c < 0 || flat(snap, p) < 40) {
    toast(c < 0 ? "El taxi se ha ido" : "Eso está aquí al lado");
    go(Screen::Play);
    return;
  }
  if (s->eco.money < 10) {
    toast("No llevas dinero para el taxi (10 $)", Red);
    go(Screen::Play);
    return;
  }
  if (!s->traffic.route(c, snap)) {
    toast("No sé llegar hasta ahí", Red);
    go(Screen::Play);
    return;
  }
  s->player.ride(c);
  s->gps.set(snap, name);
  audio.play(Sfx::CarDoor, .8f);
  go(Screen::Play);
}

void Game::perfPanel() {
  const PerfMonitor& P = perf;
  if (cfg.showFps == 1) {
    h_.blend(130, 0, 60, 10, Night, 22);
    h_.printf(133, 1, P.fps < 28.5f ? Coral : Green, "%4.1f IPS", P.fps);
    return;
  }
  static const char* const N[] = {"lógica", "escena", "geometría", "relleno", "interfaz", "pantalla", "total"};
  h_.blend(0, 0, 176, 112, Night, 25);
  h_.printf(3, 2, P.fps < 28.5f ? Coral : Green, "%5.1f IPS  perdidos %u/%u", P.fps, (unsigned)P.lost, (unsigned)P.frames);
  for (int i = 0; i < (int)Phase::Count; ++i) h_.printf(3, 11 + i * 8, i == (int)Phase::Total ? White : Dim, "%s", N[i]), h_.printf(66, 11 + i * 8, White, "%5.1f max %5.1f ms", P.avg[i] / 1000.f, P.peak[i] / 1000.f);
  const GfxStats g = r.gfx->stats();
  h_.printf(3, 68, Sand, "tri %d>%d obj %d det %.2f", g.trisIn, g.trisOut, g.objects, lod.value);
  if (loaded_) {
    const auto& q = s->stream.stats;
    h_.printf(3, 77, Sand, "sect %d +%d %.1fMB leidos %uMB", q.ready, q.pending, q.used / 1048576.f, (unsigned)(q.bytes >> 20));
    h_.printf(3, 86, Sand, "coches %d gente %d son %d", s->traffic.stats.active, s->crowd.limit, audio.stats.active);
  }
  const MemoryInfo m = plat->memory();
  h_.printf(3, 95, Sand, "int %uK min %uK", (unsigned)(m.fastFree >> 10), (unsigned)(m.fastMin >> 10));
  h_.printf(3, 104, Sand, "psram %uK min %uK cortes %u", (unsigned)(m.bigFree >> 10), (unsigned)(m.bigMin >> 10), (unsigned)audio.stats.underruns.load());
}
}  // namespace gp4
