#include "game/intro/director.h"
#include "game/ui/ui.h"
namespace gp4 {
using namespace theme;
namespace {
// Alturas sobre el suelo. Cada plano dura poco: el ritmo lo marca la musica.
const Shot kIntro[] = {
    {{700, 42, 850}, {1100, 5, 700}, {766, 30, 830}, {1120, 6, 690}, 6, 6.9f, 50, Sky::Clear, "BAHÍA AURORA", 0},
    {{1010, 1.6f, 905}, {1120, 3, 893}, {1046, 2.3f, 903}, {1156, 3, 891}, 5, 8.6f, 50, Sky::Clear, nullptr, 0},
    {{1128, 2.4f, 518}, {1154, 1.6f, 529}, {1140, 1.7f, 523}, {1158, 1.6f, 530}, 5, 10.2f, 48, Sky::Clear, "Una ciudad que no se vende", 0},
    {{262, 6, 236}, {700, -40, 600}, {286, 12, 250}, {900, -50, 640}, 5.5f, 16.8f, 48, Sky::Clear, nullptr, 0},
    {{1846, 9, 594}, {1760, 9, 680}, {1826, 7, 610}, {1752, 11, 672}, 5, 18.4f, 46, Sky::Clear, "Una mensajería con tres generaciones", 0},
    {{1206, 1.7f, 640.5f}, {1050, 5, 640}, {1184, 2.4f, 640.5f}, {1040, 6, 640}, 5, 21.6f, 50, Sky::Rain, nullptr, 0},
    {{1300, 3.2f, 913}, {1380, 2, 893}, {1318, 2.0f, 906}, {1396, 3, 892}, 4, 17.6f, 44, Sky::Clear, "Y alguien que vuelve a casa", 0},
    {{1158.6f, 1.5f, 946.5f}, {1157, 1.25f, 951}, {1163, 2.6f, 939}, {1157.4f, 1.9f, 953}, 8, 18.75f, 44, Sky::Clear, nullptr, 1}};
constexpr int kIntroN = (int)(sizeof kIntro / sizeof kIntro[0]);
}  // namespace
const Shot kMenuShot[] = {{{1240, 16, 985}, {1120, 24, 760}, {1120, 20, 985}, {1160, 26, 740}, 46, 18.55f, 46, Sky::Clear, nullptr, 0}};
const int kMenuShots = 1;

void Director::play(const Shot* s, int n, bool loop) {
  s_ = s, n_ = n, loop_ = loop;
  i_ = 0, phase_ = 0, warm_ = 0, t_ = 0, black_ = 1;
}
void Director::stop(Session& s) {
  s.cam.forced = false;
  s.intro = s.fill = s.hero = false;
  n_ = 0;
}
void Director::load(Session& s) {
  const Shot& q = s_[i_];
  auto up = [&](V3 p) {  // altura del suelo; el mar esta a cota 0
    float d, l;
    GroundHit g;
    if (s.col.ground(p.x, p.z, 400, g)) p.y += g.mat == GM_WATER ? 0 : g.y;
    else if (const int e = s.world->nearestEdge(p.x, p.z, 60, &d, &l); e >= 0) p.y += s.world->along(e, d, 0).y;
    return p;
  };
  e0_ = up(q.eye0), e1_ = up(q.eye1);
  a0_ = up(q.at0), a1_ = up(q.at1);
}
bool Director::update(float dt, Session& s) {
  if (i_ >= n_) return false;
  const Shot& q = s_[i_];
  s.intro = true;
  s.hero = q.flags & 1;
  s.cam.forced = true;
  Camera& c = s.cam.manual;
  if (phase_ == 0) {  // en negro: carga el sitio y pone la hora
    if (t_ == 0) {
      s.weather.frozen = true;
      s.weather.setHour(q.hour);
      s.weather.setSky(q.sky, 60);
      s.weather.snap();
      s.traffic.clear(), s.cars.clear(), s.crowd.clear();
      s.r->gfx->setEnvironment(s.weather.environment());
      s.stream.relightAll(*s.r->gfx);
      warm_ = 0;
    }
    t_ += dt;
    load(s);
    c.eye = e0_, c.at = a0_, c.fovY = q.fov, c.zNear = .3f, c.zFar = 1500;
    s.cam.yaw = atan2f(a0_.x - e0_.x, a0_.z - e0_.z);
    s.r->gfx->beginFrame(c);
    s.step(dt, Input{}, false, false);
    if (s.stream.settled()) {
      s.fill = warm_ < 30;
      for (int k = 0; k < 6 && warm_ < 150; ++k, ++warm_) s.step(1 / 15.f, Input{}, false, true);  // la calle ya esta viva al abrir
      s.fill = false;
      load(s);
      if (q.flags & 1) {
        s.player.place(a0_ - V3{0, q.at0.y, 0}, atan2f(a0_.x - e0_.x, a0_.z - e0_.z) + .35f);
        s.player.body.update(.1f, 0);
      }
    }
    const float least = q.text ? 1.9f : i_ ? .35f : 1.f;
    if ((warm_ >= 150 && t_ > least) || t_ > 9) phase_ = 1, t_ = 0;
    black_ = 1;
    return true;
  }
  t_ += dt;
  const float k = clampf(t_ / q.time, 0, 1), e = k * k * (3 - 2 * k) * .5f + k * .5f;
  c.eye = lerp(e0_, e1_, e), c.at = lerp(a0_, a1_, e), c.fovY = q.fov;
  GroundHit g;
  if (s.col.ground(c.eye.x, c.eye.z, c.eye.y + 3, g) && g.mat != GM_WATER) c.eye.y = fmaxf(c.eye.y, g.y + .5f);
  s.cam.yaw = atan2f(c.at.x - c.eye.x, c.at.z - c.eye.z);
  s.step(dt, Input{}, false, true);
  if (q.flags & 1) s.player.body.set(Anim::Idle), s.player.body.update(dt, 0);
  black_ = fmaxf(1 - t_ / .6f, loop_ ? 0 : (t_ - q.time + .5f) / .5f);
  if (t_ >= q.time) {
    if (loop_) {  // va y vuelve
      const V3 a = e0_, b = a0_;
      e0_ = e1_, a0_ = a1_, e1_ = a, a1_ = b;
      t_ = .6f;
      return true;
    }
    ++i_, t_ = 0, phase_ = 0;
  }
  return i_ < n_;
}
void Director::overlay(const Hud& h) const {
  if (bars) h.fill(0, 0, h.w, 18, 0), h.fill(0, h.h - 18, h.w, 18, 0);
  if (black_ > 0) h.blend(0, 0, h.w, h.h, 0, (int)(clampf(black_, 0, 1) * 32 + .5f));
  if (phase_ == 0 && i_ < n_ && s_[i_].text && t_ > .25f) {
    const float a = fminf(1, (t_ - .25f) * 2.5f);
    h.textC(h.w / 2, h.h / 2 - 4, s_[i_].text, c565((int)(255 * a), (int)(214 * a), (int)(150 * a)));
  }
}

// ---- Logotipo "Faro Nueve": un faro que se dibuja solo y barre las letras con su luz ----
void drawStudio(const Hud& h, float t) {
  h.fill(0, 0, h.w, h.h, 0);
  const int cx = h.w / 2, base = 112;
  auto fade = [&](float a, uint16_t c) {
    a = clampf(a, 0, 1);
    return (uint16_t)((int)((c >> 11) * a) << 11 | (int)((c >> 5 & 63) * a) << 5 | (int)((c & 31) * a));
  };
  const float out = 1 - smooth(4.6f, 5.4f, t);
  const float grow = smooth(.4f, 1.5f, t);
  const int l = (int)(70 * grow);
  h.fill(cx - l, base, l * 2, 1, fade(out, Teal));  // horizonte
  for (int i = 0; i < 3; ++i) {
    const float s = smooth(.9f + i * .15f, 1.6f + i * .15f, t);
    const int w = (int)((52 - i * 14) * s);
    h.fill(cx - w + (int)(3 * sinf(t * 2 + i)), base + 4 + i * 4, w * 2, 1, fade(out * (.7f - i * .18f), Teal));
  }
  const int H = (int)(58 * smooth(1.1f, 2.0f, t));  // torre a franjas
  for (int y = 0; y < H; ++y) {
    const int w = 11 - y * 5 / 58;
    h.fill(cx - w, base - 1 - y, w * 2, 1, fade(out, (y / 10) & 1 ? Coral : White));
  }
  if (t > 1.95f) {
    h.fill(cx - 9, base - 62, 18, 3, fade(out, Night | 0x18C3));
    h.fill(cx - 5, base - 70, 10, 8, fade(out, Gold));
    for (int i = 0; i < 5; ++i) h.fill(cx - 7 + i, base - 71 - i, 14 - i * 2, 1, fade(out, Coral));
  }
  // Haz de luz: dos conos que giran
  const float a = (t - 2.05f) * 2.3f;
  if (t > 2.05f)
    for (int side = -1; side <= 1; side += 2) {
      const float c = cosf(a) * side;
      if (c < .05f) continue;
      const int reach = (int)(150 * c);
      for (int x = 8; x < reach; x += 2) {
        const int hw = 2 + x / 9;
        h.blend(cx + side * x, base - 66 - hw + x / 14, 2, hw * 2, Gold, (int)(11 * out * (1 - x / 158.f)));
      }
    }
  const char* const n = "FARO NUEVE";
  for (int i = 0; n[i]; ++i) {
    const float k = smooth(2.3f + i * .07f, 2.7f + i * .07f, t) * out;
    if (k <= 0 || n[i] == ' ') continue;
    const char s[2] = {n[i], 0};
    h.text(cx - 58 + i * 12, base + 20 + (int)((1 - k) * 4), s, fade(k, White), 2);
  }
  if (t > 3.3f) h.textC(cx, base + 42, "presenta", fade(smooth(3.3f, 3.8f, t) * out, Dim));
}
// ---- Titulo ------------------------------------------------------------------------------
void drawTitle(const Hud& h, int xc, int y, float t) {
  // Letras grandes con el degradado del atardecer, sombra desplazada y linea de horizonte.
  static const char* const L[2] = {"GTA RETRO", "P4"};
  auto big = [&](const char* s, int x0, int y0, int sc, float k) {
    for (int i = 0; s[i]; ++i) {
      if (s[i] == ' ') continue;
      uint16_t g[5];
      glyph((uint32_t)s[i], g);
      const float a = clampf(k * 1.6f - i * .07f, 0, 1);
      if (a <= 0) continue;
      const int dy = (int)((1 - a) * -26);
      for (int pass = 0; pass < 2; ++pass)
        for (int c = 0; c < 5; ++c)
          for (int r = 2; r < 9; ++r) {
            if (!(g[c] >> r & 1)) continue;
            const int px = x0 + (i * 6 + c) * sc, py = y0 + (r - 2) * sc + dy;
            if (!pass) h.fill(px + 2, py + 2, sc, sc, Night);
            else
              for (int q = 0; q < sc; ++q) {
                const float v = ((r - 2) * sc + q) / (float)(7 * sc);
                const uint16_t col = v < .45f ? c565(255, 214 - (int)(v * 120), 140 - (int)(v * 60)) : v < .52f ? Night : c565(255 - (int)((v - .5f) * 150), 110 - (int)((v - .5f) * 80), 110 + (int)((v - .5f) * 170));
                h.fill(px, py + q, sc, 1, col);
              }
          }
    }
  };
  big(L[0], xc - 9 * 6 * 4 / 2 + 2, y, 4, t);
  const float k2 = clampf(t * 1.8f - .8f, 0, 1);
  if (k2 > 0) {
    const int w = (int)(108 * k2);
    h.fill(xc - w, y + 40, w * 2, 2, Teal);
    h.fill(xc - 24, y + 40, 48, 2, Night);
    big(L[1], xc - 21, y + 33, 4, k2);
  }
}

void Intro::start() {
  part_ = 0, t_ = 0;
  cue = None;
}
bool Intro::update(float dt, Session& s, bool skip) {
  cue = None;
  const float was = t_;
  t_ += dt;
  if (skip && t_ > .3f) {
    dir_.stop(s);
    return false;
  }
  if (part_ == 0) {
    if (was < 1.1f && t_ >= 1.1f) cue = Whoosh;
    if (was < 2.1f && t_ >= 2.1f) cue = Hit;
    // La primera toma se carga mientras se ve el logotipo
    if (t_ > 5.6f) part_ = 1, t_ = 0, dir_.play(kIntro, kIntroN, false);
    return true;
  }
  if (part_ == 1) {
    dir_.update(dt, s);
    if (dir_.index() >= kIntroN - 1 && dir_.showing() && dir_.shotTime() > 2.7f) part_ = 2, t_ = 0, cue = Hit;
    return true;
  }
  if (dir_.shotTime() < 7.3f || !dir_.showing()) dir_.update(dt * .55f, s);
  else s.step(dt, Input{}, false, true);
  if (t_ > 6.5f) {
    dir_.stop(s);
    return false;
  }
  return true;
}
void Intro::overlay(const Hud& h) const {
  if (part_ == 0) {
    drawStudio(h, t_);
    return;
  }
  dir_.overlay(h);
  if (part_ == 2) {
    h.blend(0, 0, h.w, h.h, Night, (int)(10 * clampf(t_ * 2, 0, 1)));
    drawTitle(h, h.w / 2, 32, t_ / 1.6f);
    if (t_ > 5.7f) h.blend(0, 0, h.w, h.h, 0, (int)(clampf((t_ - 5.7f) / .7f, 0, 1) * 32));
  }
}
}  // namespace gp4
