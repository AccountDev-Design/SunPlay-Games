// Lo que se ve encima de la partida: iconos de accion a la derecha, minimapa, subtitulos y pequenos indicadores. Ningun rotulo.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "game/game.h"
#include "game/ui/mapa.h"
#include "gp4/frio.h"
#include "game/world/letreros.h"
#include "src/mundo.h"
namespace gp4 {
using namespace theme;
namespace {
struct Place { const char* type; Icon icon; uint16_t color; const char* label; };
constexpr Place kPlace[] = {{"gas", I_PGAS, c565(232, 104, 70), "Grifo"}, {"casa", I_PHOME, c565(96, 190, 110), "Vivienda"}, {"depto", I_PHOME, c565(96, 190, 110), "Vivienda"}, {"market", I_PMARKET, c565(80, 160, 220), "Bodega"},
                            {"clothes", I_PCLOTHES, c565(214, 104, 196), "Ropa"}, {"cafe", I_PCAFE, c565(190, 136, 90), "Cafetín"}, {"food", I_PFOOD, c565(226, 150, 60), "Restaurante"}, {"garage", I_PGARAGE, c565(160, 164, 176), "Taller"},
                            {"dealer", I_PDEALER, c565(110, 140, 230), "Vehículos"}, {"hospital", I_PHOSPITAL, c565(236, 74, 84), "Hospital"}, {"police", I_PPOLICE, c565(84, 120, 240), "Comisaría"}, {"bank", I_PBANK, c565(76, 184, 140), "Banco"},
                            {"gym", I_PGYM, c565(170, 110, 226), "Gimnasio"}, {"taxi", I_PTAXI, c565(236, 200, 60), "Paradero"}, {"bar", I_PBAR, c565(240, 110, 160), "Bar"}, {"motel", I_PMOTEL, c565(120, 200, 200), "Hostal"},
                            {"oficina", I_POFFICE, c565(170, 170, 200), "Oficina"}, {"varadero", I_PGARAGE, c565(90, 190, 220), "Cochera"},
                            {"armeria", I_PARMS, c565(214, 92, 60), "Armería"}};
constexpr uint16_t kRoute = c565(226, 96, 236);
float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
}  // namespace
Icon Game::poiIcon(const char* t, uint16_t* c) const {
  for (const Place& p : kPlace)
    if (!strcmp(p.type, t)) return c ? (void)(*c = p.color) : (void)0, p.icon;
  if (c) *c = White;
  return I_PIN;
}
void Game::mapIcon(float x, float y, Icon i, uint16_t c, float) const {
  art.round(x - 5, y - 5, 10, 10, Night, 24);
  art.iconHalf(x, y, i, c);
}
// ---- Iconos de accion --------------------------------------------------------------------------------------
void Game::actions(float) {
  Session& S = *s;
  const Player& P = S.player;
  struct Act { int icon; Action key; bool hot; } a[8];
  int n = 0;
  auto add = [&](int i, Action k, bool hot = true) { if (n < 8) a[n++] = {i, k, hot}; };
  if (!mis->failed() && !mis->optA && !S.moving() && P.state != PState::Enter && P.state != PState::Exit && P.state != PState::Down && P.state != PState::Held && P.state != PState::Stoop) {
    int e = -1;
    switch (prompt_.what) {
      case Do::Door: e = I_DOOR; break;
      case Do::Closed: e = I_CLOCK; break;
      case Do::Leave: e = I_EXIT; break;
      case Do::Counter: e = strcmp(S.inside() >= 0 ? S.poiType(S.inside()) : "", "gym") ? I_CART : I_PGYM; break;
      case Do::Seat: case Do::Bench: case Do::Asiento: e = I_SIT; break;
      case Do::Bed: e = I_BED; break;
      case Do::Talk: e = I_TALK; break;
      case Do::Fuel: e = I_FUEL; break;
      case Do::Garage: e = I_WRENCH; break;
      case Do::Bus: e = P.state == PState::Ride ? I_EXIT : I_BUS; break;
      case Do::Tren: e = I_BUS; break;
      case Do::Ascensor: e = I_DOOR; break;
      case Do::Rescue: e = I_CRANE; break;
      case Do::Gear: e = I_BOX; break;
      case Do::Loot: e = I_HAND; break;
      case Do::Rob: break;
      case Do::Surrender: e = I_SURRENDER; break;
      case Do::Mission: e = prompt_.id == 1 ? I_CAMERA : prompt_.id == 0 ? I_TALK : I_STAR; break;
      case Do::Use: {
        static const Icon U[6] = {I_TV, I_FRIDGE, I_WASH, I_CLOSET, I_BAG, I_PLAN};
        const int u = S.col.room.d ? S.col.room.spot[prompt_.id].use - 6 : 0;
        e = U[u < 0 || u > 5 ? 0 : u];
        break;
      }
      default: break;
    }
    if (e >= 0) add(e, A_USE, prompt_.what != Do::Closed);
    if (P.driving()) add(I_EXIT, A_VEHICLE, fabsf(P.speed()) < 3);
    else if (P.state == PState::Foot && S.inside() < 0) {
      bool car = prompt_.what == Do::EnterCar || prompt_.what == Do::Jack;
      if (!car) {
        const int c = S.cars.nearest(P.p, 2.4f);
        car = (c >= 0 && S.cars[c].mode != CarMode::Rail && !S.cars[c].driver) || S.cars.parkedNear(P.p, 2.6f, true);
      }
      if (car) add(I_CAR, A_VEHICLE);
    }
    if (S.inside() >= 0 && P.state == PState::Foot && prompt_.what == Do::Counter && S.crime.robbable(S.inside()) && !S.crime.threatened() && !mis->active()) add(I_FIST, A_BLOCK, false);  // por las malas
    add(I_PHONE, A_PHONE, false), add(I_MAP, A_MAP, false);
  }
  // Entran y salen con suavidad: cada icono conserva su sitio mientras exista
  static struct Slot { int icon = -1; Action key = A_USE; float a = 0, y = 0; bool on = false; } slot[8];
  for (Slot& q : slot) q.on = false;
  const float H = 21, top = 120 - (float)n * H / 2;
  for (int i = 0; i < n; ++i) {
    Slot* q = nullptr;
    for (Slot& k : slot) if (k.icon == a[i].icon && k.key == a[i].key) q = &k;
    if (!q) for (Slot& k : slot) if (k.icon < 0) { q = &k, *q = Slot{a[i].icon, a[i].key, 0, top + (float)i * H, false}; break; }
    if (!q) continue;
    q->on = true, q->y += (top + (float)i * H - q->y) * .3f, q->a += ((a[i].hot ? 1.f : .5f) - q->a) * .22f;
  }
  for (Slot& q : slot) {
    if (q.icon < 0) continue;
    if (!q.on && (q.a -= .12f) <= 0) { q.icon = -1; continue; }
    if (!cfg.hud) continue;
    const char* k = keyName(cfg.key[q.key]);
    char b[8];
    snprintf(b, sizeof b, "%.5s", !strcmp(k, "Espacio") ? "Esp" : k);
    const float w = fmaxf(12, art.width(b) + 7), W = 24 + w;
    const int al = (int)(q.a * 32), back = (int)(q.a * (float)(4 + cfg.hudAlpha * 2));
    art.round(396 - W, q.y, W, 19, Night, back);
    art.icon(396 - W + 11, q.y + 9.5f, (Icon)q.icon, White, al);
    ui.key(396 - w - 3, q.y + 3.5f, b, al);
  }
}
// Linea 1: como el letrero de la estacion y el del vagon. En el anden, lo que falta para el proximo; a bordo, la estacion que viene
void Game::letreroTren() {
  Session& S = *s;
  const Tren& T = S.tren;
  if (S.inside() >= 0 || S.moving() || !cfg.hud) return;
  char a[64], b[40] = "";
  uint16_t c = c565(255, 176, 40);
  int lado, e;
  auto reloj = [&](float t) { const int q = (int)fmaxf(0, t); snprintf(b, sizeof b, "%d:%02d", q / 60, q % 60); };
  if (T.dentro()) {
    const Tren::Ficha f = T.suyo();
    if (!f.servicio) snprintf(a, sizeof a, "Fin de servicio");
    else if (f.en >= 0) snprintf(a, sizeof a, "%s", T.corto(f.est)), snprintf(b, sizeof b, "%s", f.puertas == Puertas::Abiertas ? "puertas abiertas" : f.puertas == Puertas::Bloqueadas ? "puerta obstruida" : f.puertas >= Puertas::PorCerrar ? "cierre de puertas" : "");
    else snprintf(a, sizeof a, "Próxima: %s", T.corto(f.prox)), reloj(f.falta);
    const int meta = T.pedida() >= 0 ? T.pedida() : T.destino;
    if (meta >= 0 && meta == (f.en >= 0 ? f.est : f.prox)) c = Green, snprintf(b, sizeof b, f.en >= 0 ? "baja aquí" : "es la tuya");
  } else if ((e = T.estacion(S.player.p)) >= 0 && T.enAnden(e, S.player.p, &lado)) {
    const int fin = lado > 0 ? T.estaciones() - 1 : 0;
    if (e == fin) return;
    float t;
    T.siguiente(e, lado, &t);
    snprintf(a, sizeof a, "A %s", T.corto(fin));
    if (t <= 0) snprintf(b, sizeof b, "en el andén"); else reloj(t);
  } else return;
  const float w = art.width(a) + (*b ? art.width(b) + 12 : 0) + 14, x = 200 - w / 2;
  art.round(x, 6, w, 15, c565(18, 16, 20), 27);
  art.text(x + 7, 8.5f, a, c);
  if (*b) art.textR(x + w - 7, 8.5f, b, White);
  if (T.dentro() && S.player.seated()) {         // avanzar deprisa: el reloj de toda la linea, no un salto
    const char* k = keyName(cfg.key[A_RUN]);
    const char* q = T.rapido ? "avanzando" : "mantener: avanzar";
    const float kw = fmaxf(12, art.width(k) + 7), tw = art.width(q) + kw + 5;
    ui.key(200 - tw / 2, 25, k, T.rapido ? 32 : 24), art.text(200 - tw / 2 + kw + 5, 25, q, White, F_TEXT, 24);
  }
}
void Game::subtitles() {
  if (cfg.subtitles) s->dialogo.draw(art, cfg.subSize, cfg.subBack, film.playing());
}
// Minimapa: gira con la camara (o con el norte arriba). Sin letras.
// El plano pequeno se dibuja en dos imagenes, primero el suelo y despues las calles, en un lienzo aparte; cada imagen copia el ultimo terminado. Lo que
// va encima (ruta, marcas, policia) se coloca con la posicion y el giro de ese plano, asi que nada baila. Son 15 planos por segundo y la mitad de coste
namespace {
struct Plano { V3 p; float fx, fz, mpp; int cx, cy, w, h; };
constexpr int kPlanoMax = 104 * 70;
GP4_FRIO uint16_t planoPx[2][kPlanoMax];
GP4_FRIO Plano plano[2];
int planoVe = 0, planoPaso = 0;                  // cual se ve; que toca dibujar en el otro: 0 suelo, 1 calles
float planoT = -1;
void planoSuelo(const WorldData& W, const Plano& q, uint16_t* px) {
  // Lo cargado se pinta con el suelo de verdad, celda a celda; mas alla, con el plano del distrito
  static const uint16_t Suelo[16] = {rgb(120, 104, 82), rgb(96, 84, 68), rgb(196, 194, 200), rgb(210, 208, 214), rgb(128, 124, 122), rgb(140, 134, 126), rgb(92, 134, 80), rgb(88, 84, 86), rgb(112, 110, 112), rgb(64, 108, 140), rgb(74, 70, 76), rgb(170, 160, 146), rgb(146, 132, 106), rgb(92, 134, 80), rgb(34, 36, 42), rgb(76, 126, 110)};
  const vi::Page* page = nullptr;
  for (int j = 0; j < q.h; ++j) {
    const float t = (float)(q.cy - j), sx = q.fz * q.mpp, sz = q.fx * q.mpp;
    float wx = q.p.x + q.fz * (float)q.cx * q.mpp + q.fx * t * q.mpp, wz = q.p.z - q.fx * (float)q.cx * q.mpp + q.fz * t * q.mpp;
    for (uint16_t *o = px + j * q.w, *const e = o + q.w; o != e; ++o, wx -= sx, wz += sz) {
      if (!page || wx < page->X || wz < page->Z || wx >= page->X + kBigSize || wz >= page->Z + kBigSize) page = vi::mundo->pageAt(wx, wz);
      if (!page) { *o = W.mapAt(wx, wz); continue; }
      const uint32_t k = (uint32_t)((int)((wz - page->Z) * (1 / vi::kCell)) * vi::kSecCells + (int)((wx - page->X) * (1 / vi::kCell)));
      *o = Suelo[page->cell[k >> 1] >> ((k & 1) << 2) & 15];
    }
  }
}
// Las calles cargadas, trazadas con su ancho y el borde suavizado: el suelo por casillas solo pone el color de fondo
void planoCalles(const WorldData& W, const Plano& q, uint16_t* px) {
  const Lienzo L{Hud{px, q.w, q.h}, 0, 0, q.w, q.h};
  const float inv = 1 / q.mpp, a = -q.fz * inv, b = q.fx * inv, c = -q.fx * inv, d = -q.fz * inv;
  auto put = [&](float wx, float wz, float& sx, float& sy) { wx -= q.p.x, wz -= q.p.z, sx = (float)q.cx + a * wx + b * wz, sy = (float)q.cy + c * wx + d * wz; };
  const float lx = (float)std::max(q.cx, q.w - q.cx), ly = (float)std::max(q.cy, q.h - q.cy), R = sqrtf(lx * lx + ly * ly) * q.mpp;   // hasta la esquina mas alejada
  uint16_t ve[260];
  int n = 0;
  for (int e = 0; e < WorldData::nedge && n < 260; ++e) {
    const WEdge& E = W.edge[e];
    if (!E.npt) continue;
    const WPt *u = W.pt + E.firstPt, *z = u + E.npt - 1;
    const float r = R + E.hw + 4;
    if (std::max(u->x, z->x) < q.p.x - r || std::min(u->x, z->x) > q.p.x + r || std::max(u->z, z->z) < q.p.z - r || std::min(u->z, z->z) > q.p.z + r) continue;
    ve[n++] = (uint16_t)e;
  }
  for (int pasada = 0; pasada < 2; ++pasada)
    for (int k = 0; k < n; ++k) {
      const WEdge& E = W.edge[ve[k]];
      const WPt *u = W.pt + E.firstPt, *z = u + E.npt - 1;
      const uint16_t color = pasada ? E.cls == WC_AVENUE ? rgb(232, 206, 134) : E.cls == WC_RURAL ? rgb(176, 160, 136) : rgb(204, 202, 210) : rgb(60, 58, 66);
      const float g = fmaxf(E.hw * 2 * inv, 1.6f) + (pasada ? 0 : 1.6f);
      float ax, ay, bx, by;
      put(u->x, u->z, ax, ay);
      for (++u; u <= z; ++u, ax = bx, ay = by) put(u->x, u->z, bx, by), L.trazo(ax, ay, bx, by, g, color);
    }
  // Linea 1, por encima de todo: linea, ramal y patio
  auto via = [&](const WRail& u, const WRail& v, float g) {
    if (fabsf(u.x - q.p.x) > R + 30 || fabsf(u.z - q.p.z) > R + 30) return;
    float ax, ay, bx, by;
    put(u.x, u.z, ax, ay), put(v.x, v.z, bx, by), L.trazo(ax, ay, bx, by, g, rgb(60, 200, 130));
  };
  for (int i = 0; i + 1 < W.nrail; ++i) via(W.rail[i], W.rail[i + 1], fmaxf(2.f, 5 * inv));
  for (int i = 0; i + 1 < W.nvia; ++i) if (W.via[i + 1].s > W.via[i].s) via(W.via[i], W.via[i + 1], 1.2f);
}
}  // namespace
void Game::minimap(float X, float Y, float WW, float HH, float dt) {
  const V3 yo = s->where();
  const Camera cam = s->cam.camera();
  const float a = cam.at.x - cam.eye.x, b = cam.at.z - cam.eye.z, l = sqrtf(a * a + b * b);
  static float zoom = 3;
  const float want = s->player.car() >= 0 ? 3.1f + clampf(fabsf(s->player.speed()) / 40, 0, 1) * 2.6f : 2.1f;  // metros por unidad
  zoom += (want - zoom) * fminf(1, dt * 2);
  const int x0 = art.u(X), y0 = art.u(Y), w = art.u(X + WW) - x0, h = std::min(art.u(Y + HH) - y0, kPlanoMax / w);
  // adelante es (fx, fz); la derecha, (-fz, fx)
  const Plano ya{yo, cfg.mapNorth ? 0 : l > .01f ? a / l : 0, cfg.mapNorth ? -1 : l > .01f ? b / l : 1, zoom / art.k(), w / 2, s->player.car() >= 0 && !cfg.mapNorth ? h * 2 / 3 : h / 2, w, h};
  const Plano& antes = plano[planoVe];
  if (planoT < 0 || time_ < planoT || time_ - planoT > .2f || antes.w != w || antes.h != h || antes.cy != ya.cy || flat(antes.p, yo) > 30) {   // recien abierto, o un salto: entero
    plano[planoVe] = ya, planoPaso = 0;
    planoSuelo(*world_, ya, planoPx[planoVe]), planoCalles(*world_, ya, planoPx[planoVe]);
  } else if (const int o = planoVe ^ 1; !planoPaso)
    plano[o] = ya, planoSuelo(*world_, ya, planoPx[o]), planoPaso = 1;
  else
    planoCalles(*world_, plano[o], planoPx[o]), planoVe = o, planoPaso = 0;
  planoT = time_;
  for (int j = 0; j < h; ++j) {
    const int cut = j == 0 || j == h - 1 ? 1 : 0;
    memcpy(h_.px + (y0 + j) * h_.w + x0 + cut, planoPx[planoVe] + j * w + cut, (size_t)(w - cut * 2) * 2);
  }
  const Plano& q_ = plano[planoVe];
  const V3 p = q_.p;
  const float fx = q_.fx, fz = q_.fz, mpp = q_.mpp;
  const int cx = q_.cx, cy = q_.cy;
  auto put = [&](float wx, float wz, float& sx, float& sy) {
    const float dx = (wx - p.x) / mpp, dz = (wz - p.z) / mpp;
    sx = (float)cx - fz * dx + fx * dz, sy = (float)cy - fx * dx - fz * dz;
    return sx >= 0 && sy >= 0 && sx < (float)w && sy < (float)h;
  };
  const Gps& g = s->gps;
  if (g.on && g.n > 1) {  // ruta: gruesa, recortada al recuadro
    const Lienzo L{h_, x0 + 1, y0 + 1, x0 + w - 1, y0 + h - 1};
    float ax = (float)cx, ay = (float)cy;
    for (int i = g.first + 1; i < g.n && i < g.first + 90; ++i) {
      float bx, by;
      put(g.line[i].x, g.line[i].z, bx, by);
      L.trazo(ax + (float)x0, ay + (float)y0, bx + (float)x0, by + (float)y0, 2.6f * art.k(), kRoute);
      ax = bx, ay = by;
    }
  }
  auto icon = [&](float wx, float wz, Icon k, uint16_t c, bool stick) {
    float sx, sy;
    if (!put(wx, wz, sx, sy)) {
      if (!stick) return;
      const float ex = sx - (float)cx, ey = sy - (float)cy;
      float q = 1;
      if (ex > 0) q = fminf(q, (float)(w - 6 - cx) / ex);
      if (ex < 0) q = fminf(q, (float)(5 - cx) / ex);
      if (ey > 0) q = fminf(q, (float)(h - 6 - cy) / ey);
      if (ey < 0) q = fminf(q, (float)(5 - cy) / ey);
      sx = (float)cx + ex * q, sy = (float)cy + ey * q;
    }
    mapIcon(X + clampf(sx / art.k(), 5, WW - 5), Y + clampf(sy / art.k(), 5, HH - 5), k, c);
  };
  for (int i = 0; i < world_->npoi; ++i) {
    if (fabsf(world_->poi[i].x - p.x) > 300 || fabsf(world_->poi[i].z - p.z) > 300) continue;
    uint16_t c;
    const Icon k = poiIcon(s->poiType(i), &c);
    icon(world_->poi[i].x, world_->poi[i].z, k, c, false);
  }
  if (!mis->active()) {
    if (const int o = mis->offered(); o >= 0) {
      const V3 q = mis->startOf(o);
      icon(q.x, q.z, I_STAR, Gold, flat(q, p) < 420);
    }
  }
  for (const auto& q : pin_) if (q.on) icon(q.x, q.z, I_PIN, Teal, &q == pin_ + (pinNow_ < 0 ? 0 : pinNow_) && pinNow_ >= 0);
  for (int i = 0; i < Vehicles::kMax; ++i)
    if (s->cars[i].mode != CarMode::None && s->cars[i].garage >= 0 && s->player.car() != i) icon(s->cars[i].p.x, s->cars[i].p.z, I_CAR, White, false);
  if (mis->camCar >= 0) icon(s->cars[mis->camCar].p.x, s->cars[mis->camCar].p.z, I_EYE, Coral, true);
  else if (g.on) icon(g.to.x, g.to.z, I_FLAG, mis->active() ? Gold : kRoute, true);
  // Policia: solo lo que el protagonista puede ver u oir (Police::perceive). Ni donde lo buscan, ni donde investigan, ni las patrullas que aun
  // no ha visto: eso lo sabe la policia, no el
  const CrimeSystem& C = s->crime;
  if (C.wanted.stars()) {
    const bool f = fmodf(time_, .5f) < .25f;
    const int p4 = std::max(2, art.u(2)), p2 = std::max(1, art.u(1));   // marcas: la misma medida en la pantalla a cualquier resolucion
    for (int k = 0; k < Police::kUnits; ++k) {
      const Unit& u = C.police.unit[k];
      float sx, sy;
      if (u.st != Unit::St::Free && u.car >= 0 && C.police.percibida(k) && put(s->cars[u.car].p.x, s->cars[u.car].p.z, sx, sy)) h_.fill(x0 + (int)sx - p2, y0 + (int)sy - p2, p4, p4, f ? c565(232, 40, 52) : c565(60, 110, 255));
    }
    for (int i = 0; i < Crowd::kMax; ++i) {
      float sx, sy;
      if (C.police.officer(i) && C.police.percibido(i) && put(s->crowd.ped[i].p.x, s->crowd.ped[i].p.z, sx, sy)) h_.fill(x0 + (int)sx - p2 / 2, y0 + (int)sy - p2 / 2, p2, p2, f ? c565(60, 110, 255) : White);
    }
  }
  if (C.wanted.stars())
    for (int k = 0; k < Police::kAire; ++k) {     // helicoptero: un aspa que gira, si se ve o se oye
      float sx, sy;
      if (!C.police.percibidoAire(k) || !put(C.police.aire[k].p.x, C.police.aire[k].p.z, sx, sy)) continue;
      const int X = x0 + (int)sx, Y = y0 + (int)sy, r = (int)(3 * art.k()) / 2 + 1;
      const bool f = fmodf(time_, .24f) < .12f;
      for (int q = -r; q <= r; ++q) h_.fill(X + q, Y + (f ? q : 0), 1, 1, White), h_.fill(X + (f ? -q : 0), Y + q, 1, 1, White);
      h_.fill(X - 1, Y - 1, 2, 2, c565(60, 110, 255));
    }
  for (int f : {0, 1, 2, 3, 4, 5, 6, 7}) {  // rivales en pie
    float sx, sy;
    if (const int k = mis->foe(f); k >= 0 && put(s->crowd.ped[k].p.x, s->crowd.ped[k].p.z, sx, sy)) h_.fill(x0 + (int)sx - 1, y0 + (int)sy - 1, std::max(2, art.u(1.5f)), std::max(2, art.u(1.5f)), Red);
  }
  // Protagonista: flecha segun su orientacion respecto al mapa
  const float yaw = s->player.heading(), ux = sinF(yaw), uz = cosF(yaw), dx = -fz * ux + fx * uz, dy = -(fx * ux + fz * uz), z = art.k();
  const int px = x0 + cx, py = y0 + cy;
  for (int pass = 0; pass < 2; ++pass)
    for (float k = -4.5f * z; k <= 5.5f * z; k += .5f) {
      const float hw = (5.5f * z - k) * .45f + (pass ? 0 : 1.4f);
      if (k < -2.5f * z && !pass) continue;
      for (float q = -hw; q <= hw; q += .5f) {
        if (k < -2.2f * z && fabsf(q) < (-2.2f * z - k) * 1.6f) continue;
        h_.fill(px + (int)floorf(dx * k - dy * q + .5f), py + (int)floorf(dy * k + dx * q + .5f), 1, 1, pass ? White : Night);
      }
    }
  // Marco: con la policia a la vista late en rojo y azul
  const uint16_t edge = C.wanted.stars() && C.police.cerca() ? (fmodf(time_ * 2.2f, 1) < .5f ? c565(226, 50, 62) : c565(60, 104, 240)) : c565(30, 26, 48);
  h_.fill(x0 + 2, y0, w - 4, 1, edge), h_.fill(x0 + 2, y0 + h - 1, w - 4, 1, edge), h_.fill(x0, y0 + 2, 1, h - 4, edge), h_.fill(x0 + w - 1, y0 + 2, 1, h - 4, edge);
  h_.fill(x0 + 1, y0 + 1, 1, 1, edge), h_.fill(x0 + w - 2, y0 + 1, 1, 1, edge), h_.fill(x0 + 1, y0 + h - 2, 1, 1, edge), h_.fill(x0 + w - 2, y0 + h - 2, 1, 1, edge);
}
bool Game::cinema() const { return mis->talking() || s->cam.mode == CamMode::Cinema || s->cam.cine.peso > .02f; }
bool Game::mapBox(float& x, float& y, float& W, float& H) const {
  static const float MW[3] = {62, 80, 104}, MH[3] = {42, 54, 70};
  W = MW[cfg.mapSize % 3], H = MH[cfg.mapSize % 3], x = 6, y = 240 - 12 - H;
  return !cinema() && !s->moving() && cfg.minimap && s->inside() < 0;
}
void Game::hud(float dt) {
  Session& S = *s;
  const Player& P = S.player;
  char b[64];
  const bool cine = cinema();
  // Golpe recibido: los bordes se enrojecen un instante. Poca salud: tambien se nota
  const float hurt = fmaxf(S.crime.flash, P.health < 30 ? .35f + .15f * sinF(time_ * 5) : 0);
  if (hurt > .05f)
    for (int i = 0; i < 6; ++i) {
      const float k = (float)i * 3;
      const int q = (int)(hurt * (float)(14 - i * 2));
      art.blend(k, k, 400 - 2 * k, 3, Red, q), art.blend(k, 237 - k, 400 - 2 * k, 3, Red, q), art.blend(k, k + 3, 3, 234 - 2 * k, Red, q), art.blend(397 - k, k + 3, 3, 234 - 2 * k, Red, q);
    }
  if (const int bar = (int)((float)h_.h * (r.enCine() ? (float)Renderer::kFranja : mis->talking() ? 26.f : 20 * S.cam.cine.peso) / 240); bar > 0) h_.fill(0, 0, h_.w, bar, 0), h_.fill(0, h_.h - bar, h_.w, bar, 0);
  // Minimapa e indicadores pegados a el
  float x, y, W, H;
  const bool map = mapBox(x, y, W, H);
  if (!cine && !S.moving()) {
    if (map) minimap(x, y, W, H, dt);
    const float by = 240 - 9;
    ui.bar(x, by, W * .62f, 2.4f, P.health / 100, P.health < 30 ? Red : Green);
    if (P.car() >= 0) {
      const Vehicle& c = S.cars[P.car()];
      ui.bar(x + W * .62f + 2, by, W * .19f - 2, 2.4f, c.fuel, c.fuel < .15f ? Red : Gold);
      ui.bar(x + W * .81f + 2, by, W * .19f - 2, 2.4f, c.health / 100, c.health < 40 ? Red : Teal);
    }
    float iy = y - 7;
    if (const int k = S.crime.wanted.stars())  // busqueda: un escudo pequeno por nivel. Si lo han perdido de vista o sospechan de el, se nota en los agentes, no aqui
      for (int i = 0; i < k; ++i) art.iconHalf(x + 5 + (float)i * 9, iy, I_POLICE, White);
    if (!P.driving()) S.crime.arsenal.overlay(art, x + W, iy, P.guard && isGun(P.gear));  // solo un instante
    if (mis->timer >= 0) {
      const int t = (int)ceilf(mis->timer);
      snprintf(b, sizeof b, "%d:%02d", t / 60, t % 60);
      const float tx = 200 - art.width(b, F_HEAD) / 2;
      art.icon(tx - 11, 14, I_CLOCK, t < 15 ? Coral : White), art.shade(tx, 6, b, t < 15 && fmodf(time_, .5f) < .25f ? Red : White, F_HEAD);
    }
    if (mis->total > 1) snprintf(b, sizeof b, "%d/%d", mis->count, mis->total), art.shade(200 - art.width(b) / 2, mis->timer >= 0 ? 24 : 8, b, White);
    if (mis->hasTarget && mis->camCar >= 0) {  // distancia al perseguido: un punto entre dos marcas
      const float d = flat(S.cars[mis->camCar].p, P.pos());
      const Step* q = mis->step();
      const float hi = q && q->y > 0 ? q->y : 120, lo = q ? q->x : 11;
      ui.bar(160, 12, 80, 2.4f, 0, Teal);
      art.fill(160 + 80 * fminf(1, lo / hi), 10, 1, 6, Coral), art.icon(160 + 80 * clampf(d / hi, 0, 1), 13, I_EYE, d < lo || d > hi * .9f ? Coral : Teal);
    }
    // Al entrar en otro distrito, su nombre un momento. Tres segundos dentro antes de decirlo: por la raya se puede ir y venir
    if (const int d = world_->distritoAt(P.pos().x, P.pos().z); d < 0 || d == lastZone_ || S.inside() >= 0) zoneT_ = fminf(zoneT_, 0);
    else if (lastZone_ < 0) lastZone_ = d;       // recien cargada la partida no hace falta
    else if ((zoneT_ -= dt) < -3) lastZone_ = d, zoneShow_ = 4.5f, zoneT_ = 0;
    if (zoneShow_ > 0 && lastZone_ >= 0 && !mis->talking()) {
      const char* t = world_->str(world_->distrito[lastZone_].name);
      art.shade(390 - art.width(t, F_HEAD), 218, t, Sand, F_HEAD, (int)(fminf(1, fminf(zoneShow_, 4.5f - zoneShow_) * 2) * 32));
    }
    zoneShow_ = fmaxf(0, zoneShow_ - dt);
    if (moneyT_ > 0) {  // el bolsillo, solo cuando cambia
      snprintf(b, sizeof b, "S/ %d", S.eco.money);
      const int al = (int)(fminf(1, moneyT_ * 2) * 32);
      art.textR(394.8f, 8.8f, b, 0, F_HEAD, al), art.textR(394, 8, b, S.eco.lastChange < 0 ? Coral : Green, F_HEAD, al);
    }
    if (S.eco.gotT > 0 && S.eco.got >= 0) {  // algo mas en la mochila
      const int al = (int)(fminf(1, S.eco.gotT * 2) * 30);
      art.icon(386, 32, I_BAG, White, al), art.textR(376, 27, "+1", Teal, F_TEXT, al);
    }
    if (cfg.reminder && remindT_ > 0 && mis->objective) art.shade(x, y - 24, mis->objective, Sand, F_TEXT, (int)(fminf(1, remindT_) * 32));
    actions(dt);
    // Mira: solo al apuntar
    if (P.guard && P.gear >= G_PULSE) {
      const int cx = h_.w / 2, cy = h_.h / 2;
      const int l = std::max(2, art.u(2)), g = std::max(2, art.u(1.5f));   // largo de cada brazo y hueco del centro
      h_.fill(cx - g - l + 1, cy, l, 1, White), h_.fill(cx + g, cy, l, 1, White), h_.fill(cx, cy - g - l + 1, 1, l, White), h_.fill(cx, cy + g, 1, l, White);
    }
  }
  if (saves.busy()) art.iconHalf(392, 232, I_SAVE, fmodf(time_, .6f) < .3f ? Teal : Off);
  // Decision de la historia
  if (mis->optA && !S.moving()) {
    const char* o[2] = {mis->optA, mis->optB};
    for (int i = 0; i < 2; ++i) {
      const char* k = keyName(cfg.key[i ? A_VEHICLE : A_USE]);
      const float tw = art.width(o[i], F_HEAD) + 34, px = i ? 206 : 194 - tw;
      art.round(px, 168, tw, 20, Night, 24);
      const float kw = ui.key(px + 5, 172, k);
      art.text(px + kw + 10, 170, o[i], White, F_HEAD);
    }
  }
  if (mis->failed()) {  // sin rotulo: la imagen se apaga y quedan dos salidas
    art.blend(0, 0, 400, 240, Night, 18);
    const struct { Icon i; Action k; uint16_t c; } o[2] = {{I_RETRY, A_USE, Teal}, {I_CROSS, A_VEHICLE, Coral}};
    for (int i = 0; i < 2; ++i) {
      const float px = i ? 212 : 152;
      art.round(px, 106, 36, 40, Night, 26), art.icon(px + 18, 118, o[i].i, o[i].c);
      const char* k = keyName(cfg.key[o[i].k]);
      ui.key(px + 18 - fmaxf(12, art.width(k) + 7) / 2, 130, k);
    }
  }
  letreroTren();
  subtitles();
  if (flashT_ > 0) art.blend(0, 0, 400, 240, White, (int)(flashT_ * 32));
}

// ---- Mapa completo ---------------------------------------------------------------------------------------------
void Game::scrMap() {
  const Session& S = *s;
  if (in_.wheel > 0 || in_.hit(A_ZOOMIN)) mapZoom_ = fminf(26, mapZoom_ * 1.35f);
  if (in_.wheel < 0 || in_.hit(A_ZOOMOUT)) mapZoom_ = fmaxf(.175f, mapZoom_ / 1.35f);
  const bool full = mapFull_ > .5f;
  if (in_.hit(A_VEHICLE)) mapFull_ = full ? 0 : 1;
  const float mpu = 15.6f / mapZoom_, mpp = mpu / art.k();  // metros por unidad y por punto
  const float st = 160 * mpu / 30;
  if (in_.on(A_MLEFT) || in_.on(A_LEFT)) mapX_ -= st;
  if (in_.on(A_MRIGHT) || in_.on(A_RIGHT)) mapX_ += st;
  if (in_.on(A_UP) || in_.on(A_FORWARD)) mapZ_ -= st;
  if (in_.on(A_DOWN) || in_.on(A_BACK)) mapZ_ += st;
  mapX_ += in_.mouseX * mpu * .35f, mapZ_ += in_.mouseY * mpu * .35f;
  const float CX = full ? 200 : 150, CY = 120;
  if (in_.touchX >= 0) mapX_ += (in_.touchX / art.k() - CX) * mpu, mapZ_ += (in_.touchY / art.k() - CY) * mpu;
  mapX_ = clampf(mapX_, 0, kWorldW), mapZ_ = clampf(mapZ_, 0, kWorldD);
  // De cerca hacen falta las calles de lo que se ve: se piden sus hojas, y mientras llegan se ve la red principal
  if (mpp < Mapa::kFino) world_->pide(WorldData::Q_MAPA, mapX_ - CX * mpu, mapZ_ - CY * mpu, mapX_ + (400 - CX) * mpu, mapZ_ + (240 - CY) * mpu);
  else world_->noPide(WorldData::Q_MAPA);
  ui.pointer = false;
  // Todo se traza a la escala del momento: nada que ampliar, nada que se pixele
  const Lienzo lz{h_, 0, 0, h_.w, h_.h};
  const Mapa::Vista vista{mapX_, mapZ_, CX * art.k(), CY * art.k(), mpp};
  Mapa::fondo(lz, *world_, vista), Mapa::calles(lz, *world_, vista);
  auto put = [&](float x, float z, float& sx, float& sy) {
    sx = CX + (x - mapX_) / mpu, sy = CY + (z - mapZ_) / mpu;
    return sx > 5 && sy > 5 && sx < 395 && sy < 235;
  };
  float sx, sy;
  if (S.gps.on)
    for (int i = S.gps.first + 1; i < S.gps.n; ++i) {
      const auto &a = S.gps.line[i - 1], &b = S.gps.line[i];
      lz.trazo(vista.X(a.x), vista.Y(a.z), vista.X(b.x), vista.Y(b.z), 4.4f, Night, 22), lz.trazo(vista.X(a.x), vista.Y(a.z), vista.X(b.x), vista.Y(b.z), 3, kRoute);
    }
  // Distritos desde muy lejos, barrios al acercarse y calles con nombre de cerca
  struct Box4 { float x0, y0, x1, y1; } used[64];
  int nused = 0;
  auto room = [&](const char* t, float x, float y) {  // sin pisar otro rotulo
    const float w = art.width(t) / 2 + 2;
    const Box4 b{x - w, y - 5, x + w, y + 6};
    for (int i = 0; i < nused; ++i) if (b.x0 < used[i].x1 && b.x1 > used[i].x0 && b.y0 < used[i].y1 && b.y1 > used[i].y0) return false;
    if (nused < 64) used[nused++] = b;
    return true;
  };
  if (mapZoom_ < .9f)
    for (int i = 0; i < world_->ndistrito; ++i) if (const WDistrito& q = world_->distrito[i]; q.hecho && put(q.x, q.z, sx, sy)) if (const char* t = world_->str(q.name); room(t, sx, sy)) art.shade(sx - art.width(t) / 2, sy - 6, t, rgb(255, 214, 140), F_TEXT, 32);
  if (mapZoom_ < 2.4f && mapZoom_ > .38f) {
    for (int pass = 0; pass < 2; ++pass)           // primero los mas extensos
      for (int i = 1; i < world_->nbarrio; ++i) if (const WBarrio& q = world_->barrio[i]; q.peso && (q.peso > 34) == !pass && (pass == 0 || mapZoom_ > .8f) && put(q.x, q.z, sx, sy)) if (const char* t = world_->str(q.name); room(t, sx, sy)) art.shade(sx - art.width(t) / 2, sy - 6, t, White, F_TEXT, 28);
  }
  // Estaciones: su nombre, desde bastante lejos
  if (mapZoom_ > .55f) for (int i = 0; i < world_->nstation; ++i) if (const WStation& q = world_->station[i]; put(q.x, q.z, sx, sy)) {
    const char* t = world_->str(q.name);
    if (mapZoom_ < 1.6f && !strncmp(t, "Estación ", 10)) t += 10;
    if (room(t, sx, sy + 9)) art.shade(sx - art.width(t) / 2, sy + 4, t, rgb(150, 240, 190), F_TEXT, 32);
  }
  if (mapZoom_ >= 1.5f) {                          // calles: las avenidas primero, y cada nombre en el tramo mas centrado de los que se ven
    struct Rot { const char* name; uint8_t c; float x, y, d; } rot[40];
    int n = 0;
    const float R = 215 * mpu;
    world_->hojasCerca(mapX_ - R, mapZ_ - R, mapX_ + R, mapZ_ + R, [&](const Hoja& h) {
      for (int e = 0; e < h.nedge; ++e) {
        const WGEdge& E = h.edge[e];
        const int c = E.flags & 2 ? 0 : E.flags & 4 ? 1 : 2;
        if (!E.name || E.a >= h.nnode || (c == 2 && mapZoom_ < 4) || (c == 1 && mapZoom_ < 2.2f)) continue;
        const float x = (h.X(E.a) + h.X(E.b)) * .5f, z = (h.Z(E.a) + h.Z(E.b)) * .5f;
        if (fabsf(x - mapX_) > R || fabsf(z - mapZ_) > R || !put(x, z, sx, sy) || (!full && sx > 286) || sy < 28 || sy > 214) continue;
        const float d = fabsf(sx - CX) + fabsf(sy - CY) * 1.4f - (float)E.len * .02f;
        const char* t = h.nombre(E);
        int k = 0;
        while (k < n && strcmp(rot[k].name, t)) ++k;
        if (k < n) { if (d < rot[k].d) rot[k].x = sx, rot[k].y = sy, rot[k].d = d; continue; }
        if (n < 40) { rot[n++] = {t, (uint8_t)c, sx, sy, d}; continue; }
        for (int q = 0; q < 40; ++q) if (rot[q].c > c || (rot[q].c == c && rot[q].d > d + 60)) { rot[q] = {t, (uint8_t)c, sx, sy, d}; break; }
      }
    });
    std::sort(rot, rot + n, [](const Rot& a, const Rot& b) { return a.c != b.c ? a.c < b.c : a.d < b.d; });
    for (int k = 0; k < n; ++k) {
      const char* t = rot[k].name;
      if (room(t, rot[k].x, rot[k].y)) art.shade(rot[k].x - art.width(t) / 2, rot[k].y - 5, t, rot[k].c == 0 ? rgb(255, 236, 170) : rot[k].c == 1 ? Sand : White, F_TEXT, 32);
    }
  }
  // Lugares de verdad: colegios, templos, mercados, centros de salud e instituciones de todo el distrito; de cerca, tambien los negocios de las paginas cargadas
  const char* sitio = nullptr;
  float dsitio = 10;
  auto marca = [&](float x, float z, int clase, const char* t, bool texto) {
    if (!put(x, z, sx, sy) || (!full && sx > 292)) return;
    const float r = mapZoom_ > 5 ? 2.6f : 1.8f;
    lz.disco(sx * art.k(), sy * art.k(), (r + 1) * art.k(), Night), lz.disco(sx * art.k(), sy * art.k(), r * art.k(), Mapa::colorClase(clase));
    if (texto && sy > 26 && sy < 212 && room(t, sx, sy + 8)) art.shade(sx - art.width(t) / 2, sy + 3, t, Mapa::colorClase(clase), F_TEXT, 30);
    if (const float d = fabsf(sx - CX) + fabsf(sy - CY); d < dsitio) dsitio = d, sitio = t;
  };
  if (mapZoom_ > 1.1f) world_->hojasCerca(mapX_ - 215 * mpu, mapZ_ - 125 * mpu, mapX_ + 250 * mpu, mapZ_ + 125 * mpu, [&](const Hoja& h) {
    for (int i = 0; i < h.nlugar; ++i) {
      const WLugar& q = h.lugar[i];
      if (mapZoom_ < 2.6f && (q.clase == CL_COLEGIO || q.clase == CL_TEMPLO || q.clase == CL_SALUD)) continue;
      marca(h.cx + (float)q.x * (1 / 16.f), h.cz + (float)q.z * (1 / 16.f), q.clase, h.str + q.texto, mapZoom_ > 3.4f);
    }
  });
  if (mapZoom_ > 7) for (int k = 0; k < vi::kPages; ++k) {
    const vi::Page& P = vi::mundo->slot(k);
    if (P.sector < 0) continue;
    for (int i = 0; i < P.nletrero; ++i) if (const PLetrero& l = P.letrero[i]; l.clase < CL_CALLE && l.clase != CL_COLEGIO && l.clase != CL_TEMPLO && l.clase != CL_INSTITUCION) marca(P.X + (float)l.x * (1 / 64.f), P.Z + (float)l.z * (1 / 64.f), l.clase, P.texto + l.texto, mapZoom_ > 11);
  }
  float best = 9 * mpu;
  const char* name = nullptr;
  int pin = -1;
  V3 snap{mapX_, 0, mapZ_};
  auto near = [&](V3 p, const char* n) {
    if (const float q = flat(p, {mapX_, 0, mapZ_}); q < best) return best = q, name = n, snap = p, pin = -1, true;
    return false;
  };
  for (int i = 0; i < world_->npoi; ++i) {
    const WPoi& p = world_->poi[i];
    uint16_t c;
    const Icon k = poiIcon(S.poiType(i), &c);
    if (put(p.x, p.z, sx, sy)) mapIcon(sx, sy, k, c);
    near({p.x, p.y, p.z}, S.poiName(i));
  }
  for (int i = 0; i < world_->nstation; ++i) near({world_->station[i].x, 0, world_->station[i].z}, world_->str(world_->station[i].name));
  for (int i = 0; i < kSpots; ++i)
    if (mis->spots >> i & 1) {
      const V3 p = mis->anchor(kSpot[i].place);
      if (put(p.x, p.z, sx, sy)) mapIcon(sx, sy, I_EYE, Teal);
      near(p, kSpot[i].name);
    }
  if (!mis->active())
    for (int who = 0; who < 1; ++who)
      if (const int o = mis->offeredTo(who); o >= 0 && playing && (who == S.hero || mis->offeredTo(S.hero) != o)) {
        const V3 p = mis->startOf(o);
        if (put(p.x, p.z, sx, sy)) mapIcon(sx, sy, I_STAR, who == S.hero ? Gold : Off);
        if (who == S.hero) near(p, kMission[o].title);
      }
  for (int i = 0; i < Vehicles::kMax; ++i)
    if (S.cars[i].mode != CarMode::None && S.cars[i].garage >= 0 && put(S.cars[i].p.x, S.cars[i].p.z, sx, sy)) mapIcon(sx, sy, I_CAR, White);
  for (int i = 0; i < 8; ++i)
    if (pin_[i].on) {
      if (put(pin_[i].x, pin_[i].z, sx, sy)) mapIcon(sx, sy, I_PIN, i == pinNow_ ? kRoute : Teal);
      if (near({pin_[i].x, 0, pin_[i].z}, "Tu marcador")) pin = i;
    }
  if (S.gps.on && put(S.gps.to.x, S.gps.to.z, sx, sy)) mapIcon(sx, sy, I_FLAG, mis->active() ? Gold : kRoute);
  // Jugador
  const V3 p = S.where();
  if (put(p.x, p.z, sx, sy)) {
    const float yaw = S.player.heading(), ux = sinF(yaw), uy = cosF(yaw), z = art.k();
    const int px = art.u(sx), py = art.u(sy);
    for (int pass = 0; pass < 2; ++pass)
      for (float k = -4 * z; k <= 6 * z; k += .5f) {
        const float hw = (6 * z - k) * .45f + (pass ? 0 : 1.3f);
        for (float q = -hw; q <= hw; q += .5f) h_.fill(px + (int)floorf(ux * k - uy * q + .5f), py + (int)floorf(uy * k + ux * q + .5f), 1, 1, pass ? White : Night);
      }
  }
  // Cursor
  for (int k = 4; k < 11; ++k) art.fill(CX - (float)k, CY, 1, .9f, White), art.fill(CX + (float)k, CY, 1, .9f, White), art.fill(CX, CY - (float)k, .9f, 1, White), art.fill(CX, CY + (float)k, .9f, 1, White);
  if (!name) name = sitio;
  if (!name) {
    const char* calle = nullptr;                   // la calle mas cercana al cursor
    float bd = 60 * 60;
    if (mapZoom_ > 1) world_->hojasCerca(mapX_ - 320, mapZ_ - 320, mapX_ + 320, mapZ_ + 320, [&](const Hoja& h) {
      for (int k = 0; k < h.nedge; ++k) {
        const WGEdge& E = h.edge[k];
        const float ax = h.X(E.a), az = h.Z(E.a), ux = h.X(E.b) - ax, uz = h.Z(E.b) - az;
        if (!E.name || fabsf(ax - mapX_) > 320 || fabsf(az - mapZ_) > 320) continue;
        const float l2 = ux * ux + uz * uz, t = l2 > 0 ? clampf(((mapX_ - ax) * ux + (mapZ_ - az) * uz) / l2, 0, 1) : 0, dx = ax + ux * t - mapX_, dz = az + uz * t - mapZ_;
        if (dx * dx + dz * dz < bd) bd = dx * dx + dz * dz, calle = h.nombre(E);
      }
    });
    const char* b = world_->hoodAt(mapX_, mapZ_);
    const int d = world_->distritoAt(mapX_, mapZ_);
    if (!calle && !*b && d < 0) {                   // de lejos, sin hoja: el distrito en el que cae, por su limite
      for (int i = 0; i < world_->npoli && !calle; ++i) {
        const WPoli& q = world_->poli[i];
        if (q.clase == 255 || q.clase < 1 || q.clase > world_->ndistrito) continue;
        const WMPt* p = world_->punto + q.primero;
        bool in = false;
        for (int k = 0, o = q.n - 1; k < q.n; o = k++) if ((p[k].z > mapZ_) != (p[o].z > mapZ_) && mapX_ < ((float)p[o].x - (float)p[k].x) * (mapZ_ - (float)p[k].z) / ((float)p[o].z - (float)p[k].z) + (float)p[k].x) in = !in;
        if (in) calle = world_->str(world_->distrito[q.clase - 1].name);
      }
    }
    name = calle ? calle : *b && mapZoom_ > .5f ? b : d >= 0 ? world_->str(world_->distrito[d].name) : "Lima";
  }
  const float nw = art.width(name, F_HEAD) + 18;
  art.round(CX - nw / 2, 6, nw, 18, Night, 25), art.textC(CX, 7, name, White, F_HEAD);
  if (!full) {  // leyenda
    art.round(302, 6, 94, 228, Night, 26);
    art.text(309, 9, mapPick_ ? "¿Adónde vamos?" : "Mapa", Sand, F_HEAD);
    float y = 31;
    auto row = [&](Icon i, uint16_t c, const char* t) { art.iconHalf(313, y, i, c), art.text(321, y - 6, t, Dim), y += 9.7f; };
    for (const Place& q : kPlace) if (strcmp(q.type, "depto")) row(q.icon, q.color, q.label);
    row(I_STAR, Gold, "Historia"), row(I_EYE, Teal, "Lugar visto"), row(I_PIN, Teal, "Marcador");
    static const uint8_t LC[4] = {CL_COLEGIO, CL_TEMPLO, CL_MERCADO, CL_ESTACION};
    for (int i = 0; i < 4 && y < 226; ++i) lz.disco(313 * art.k(), y * art.k(), 2.6f * art.k(), Mapa::colorClase(LC[i])), art.text(321, y - 6, Mapa::nombreClase(LC[i]), Dim), y += 9.7f;
  }
  const char* help = mapPick_ ? "Intro elegir   + - zoom   Esc cancelar" : "Intro marcar   + - zoom   R tu sitio   F ampliar";
  if (!full) art.round(6, 220, 290, 14, Night, 23), art.text(12, 221.5f, help, Dim);
  if (in_.hit(A_RESETCAM)) mapX_ = p.x, mapZ_ = p.z;
  const bool pick = ui.ok() || ui.clicked(0, 0, 400, 240);
  if (ui.back() || (in_.hit(A_MAP) && t_ > .1f)) {
    mapPick_ = false, mapFull_ = 0;
    close();
    return;
  }
  if (!pick) return;
  ui.sound = Ui::Ok;
  if (!mapPick_) {
    if (pin >= 0) {  // quitar
      pin_[pin].on = 0;
      if (pin == pinNow_) { pinNow_ = -1; if (!mis->active()) s->gps.clear(); }
      return;
    }
    int k = 0;
    while (k < 7 && pin_[k].on) ++k;
    pin_[k].on = 1, pin_[k].x = snap.x, pin_[k].z = snap.z, pinNow_ = k;
    if (!mis->active()) s->gps.set(snap, "");
    return;
  }
  // Taxi: destino elegido
  mapPick_ = false;
  const int c = s->taxiCar;
  if (c >= 0 && flat(snap, p) > 40 && s->eco.money >= 10) {
    if (!s->traffic.route(c, snap)) s->traffic.driver(c).job = Job::Wander;   // muy lejos: arranca, y a los pocos segundos se llega
    s->traffic.driver(c).pause = 3;
    s->player.ride(c, 3);
    s->gps.set(snap, "");
  } else
    audio.play(Sfx::Fail, .5f);
  go(Screen::Play);
}
void Game::perfPanel() {
  const PerfMonitor& P = perf;
  char b[80];
  if (cfg.showFps == 1) {
    snprintf(b, sizeof b, "%.1f", P.fps);
    art.round(186, 1, 28, 12, Night, 22), art.textC(200, 1.5f, b, P.fps < (cfg.pace ? 18.5f : 28.5f) ? Coral : Green);
    return;
  }
  static const char* const N[] = {"lógica", "escena", "geometría", "relleno", "interfaz", "pantalla", "total"};
  if (cfg.showFps >= 3) {  // que parte de la logica pesa, medido en ciclos
    float y = 4;
    auto row = [&](uint16_t c, const char* t) { art.text(7, y, t, c), y += 11; };
    art.round(2, 2, 196, 6 + 11 * (Sonda::kTramos + 6), Night, 26);
    snprintf(b, sizeof b, "%.1f IPS  p95 %.1f  p99 %.1f ms", (double)P.fps, (double)sonda.p95 / 1000, (double)sonda.p99 / 1000), row(Green, b);
    snprintf(b, sizeof b, "%.0f MHz   lógica %.1f   relleno %.1f ms", (double)sonda.mhz, (double)P.avg[0] / 1000, (double)P.avg[(int)Phase::Raster] / 1000), row(Sand, b);
    snprintf(b, sizeof b, "núcleo 1  %.1f ms   lo espera %.1f ms", (double)sonda.nucleo1 / 1000, (double)sonda.espera / 1000), row(Sand, b);
    for (int i = 0; i < Sonda::kTramos; ++i) snprintf(b, sizeof b, "%s  %.2f  (máx %.2f) ms", Sonda::nombre(i), (double)sonda.ahora[i] / 1000, (double)sonda.pico[i] / 1000), row(Dim, b);
    snprintf(b, sizeof b, "física: %d completa  %d simple  %d dormidos", sonda.nCompleta, sonda.nSimple, sonda.nDormidos), row(Sand, b);
    const Sonda::Informe q = sonda.informe();
    snprintf(b, sizeof b, "PSRAM usa %u K  libre %u K", (unsigned)(q.psramUsada >> 10), (unsigned)(q.psramLibre >> 10)), row(Sand, b);
    snprintf(b, sizeof b, "interna pico %u K  libre %u K", (unsigned)(q.internaPico >> 10), (unsigned)(q.internaLibre >> 10)), row(Sand, b);
    return;
  }
  art.round(2, 2, 186, 172, Night, 26);
  float y = 4;
  auto line = [&](uint16_t c, const char* t) { art.text(7, y, t, c), y += 11; };
  snprintf(b, sizeof b, "%.1f IPS   tarde %u de %u", P.fps, (unsigned)P.lost, (unsigned)P.frames), line(Green, b);
  for (int i = 0; i < (int)Phase::Count; ++i) snprintf(b, sizeof b, "%s  %.1f  (máx %.1f) ms", N[i], (float)P.avg[i] / 1000, (float)P.peak[i] / 1000), line(i == (int)Phase::Total ? White : Dim, b);
  const GfxStats g = r.gfx->stats();
  snprintf(b, sizeof b, "mundo %dx%d  tri %d  obj %d  det %.2f", r.gfx->width(), r.gfx->height(), g.trisOut, g.objects, lod.value), line(Sand, b);
  if (loaded_) {                                  // lo que se esta dibujando, por nivel de detalle: del completo al mas lejano
    const LodCount& q = s->view.lods;
    snprintf(b, sizeof b, "vehículos %d %d %d %d  personas %d %d %d %d", q.cars[0], q.cars[1], q.cars[2], q.cars[3], q.people[0], q.people[1], q.people[2], q.people[3]), line(Sand, b);
  }
  if (loaded_) snprintf(b, sizeof b, "sect %d +%d  leído %u MB  mallas +%d", s->stream.stats.ready, s->stream.stats.pending, (unsigned)(s->stream.stats.bytes >> 20), s->stream.obra.pending.load()), line(Sand, b);
  if (loaded_) {
    if (!(P.frames & 31)) s->cars.fleet.count();   // recorre el parque entero: una vez por segundo
    const Fleet::Stats& F = s->cars.fleet.stats;
    snprintf(b, sizeof b, "carros %d (circulan %d de %d)  piezas %d, %u K", s->traffic.stats.active, F.light + F.active, Fleet::kCars, s->stream.carPieces(), (unsigned)(s->stream.carBytes() >> 10)), line(Sand, b);
    snprintf(b, sizeof b, "gente %d (%d con los suyos)  sonidos %d", s->crowd.stats.active, s->crowd.stats.together, audio.stats.active), line(Sand, b);
  }
  const MemoryInfo m = plat->memory();
  snprintf(b, sizeof b, "interna %u K (mín %u)", (unsigned)(m.fastFree >> 10), (unsigned)(m.fastMin >> 10)), line(Sand, b);
  snprintf(b, sizeof b, "PSRAM %u K (mín %u)", (unsigned)(m.bigFree >> 10), (unsigned)(m.bigMin >> 10)), line(Sand, b);
}
}  // namespace gp4
