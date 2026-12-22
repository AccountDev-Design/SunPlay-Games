#include "game/world/weather.h"
namespace gp4 {
const char* const kSkyName[(int)Sky::Count] = {"Despejado", "Nublado", "Lluvia", "Niebla", "Tormenta"};
//                                         nube   sol   amb   niebla: inicio, fin, max  gris lluvia
const Weather::Mood Weather::kMood[] = {{.38f, 1.00f, 1.00f, 90, 620, .92f, .00f, 0},
                                        {.85f, .55f, 1.06f, 80, 520, .95f, .45f, 0},
                                        {.98f, .30f, 1.02f, 45, 330, .97f, .75f, .7f},
                                        {.75f, .38f, 1.05f, 12, 150, 1.0f, .70f, 0},
                                        {1.0f, .16f, .88f, 30, 260, .98f, .92f, 1.f}};
namespace {
struct Key {  // luz a una hora concreta
  float h;
  V3 sun, amb, fog, zen, cloud;
  float night;
};
const Key K[] = {
    {0.0f, {.10f, .13f, .24f}, {.25f, .27f, .44f}, {.10f, .10f, .22f}, {.03f, .04f, .13f}, {.12f, .12f, .24f}, 1},
    {5.0f, {.10f, .12f, .22f}, {.26f, .28f, .45f}, {.13f, .12f, .25f}, {.04f, .05f, .16f}, {.16f, .14f, .27f}, 1},
    {6.1f, {.62f, .36f, .26f}, {.33f, .31f, .43f}, {.80f, .50f, .46f}, {.22f, .26f, .48f}, {.95f, .60f, .52f}, .55f},
    {7.2f, {.98f, .74f, .50f}, {.49f, .49f, .57f}, {.93f, .76f, .62f}, {.28f, .44f, .72f}, {1.f, .88f, .76f}, .05f},
    {9.5f, {1.04f, .96f, .82f}, {.56f, .59f, .66f}, {.78f, .84f, .89f}, {.24f, .47f, .80f}, {1.f, 1.f, 1.f}, 0},
    {13.f, {1.06f, 1.f, .90f}, {.58f, .61f, .67f}, {.74f, .83f, .90f}, {.20f, .45f, .82f}, {1.f, 1.f, 1.f}, 0},
    {16.5f, {1.06f, .92f, .72f}, {.55f, .57f, .63f}, {.86f, .82f, .78f}, {.25f, .45f, .76f}, {1.f, .96f, .90f}, 0},
    {18.3f, {1.06f, .64f, .36f}, {.49f, .43f, .53f}, {.98f, .64f, .46f}, {.32f, .32f, .62f}, {1.f, .70f, .55f}, .12f},
    {19.3f, {.74f, .34f, .30f}, {.38f, .32f, .47f}, {.90f, .44f, .46f}, {.24f, .18f, .46f}, {.92f, .46f, .52f}, .7f},
    {20.3f, {.16f, .15f, .28f}, {.31f, .28f, .47f}, {.34f, .20f, .38f}, {.09f, .07f, .24f}, {.36f, .22f, .40f}, 1},
    {21.5f, {.10f, .13f, .24f}, {.26f, .27f, .45f}, {.13f, .11f, .26f}, {.03f, .04f, .14f}, {.15f, .13f, .27f}, 1},
    {24.f, {.10f, .13f, .24f}, {.25f, .27f, .44f}, {.10f, .10f, .22f}, {.03f, .04f, .13f}, {.12f, .12f, .24f}, 1}};
}  // namespace
void Weather::begin(uint32_t seed, float hour) {
  rng_ = Rng(seed);
  hour_ = hour;
  day_ = 1;
  now_ = from_ = Sky::Clear;
  left_ = 9;
  snap();
}
void Weather::setSky(Sky s, float minutes) {
  if (s != now_) {
    from_ = mix_ < .5f ? from_ : now_;
    now_ = s;
    mix_ = 0;
  }
  left_ = minutes;
}
Weather::Mood Weather::mood() const {
  const Mood &a = kMood[(int)from_], &b = kMood[(int)now_];
  const float t = smooth(0, 1, mix_);
  Mood m;
  for (int i = 0; i < 8; ++i) ((float*)&m)[i] = mix(((const float*)&a)[i], ((const float*)&b)[i], t);
  return m;
}
void Weather::settle() {
  rain_ = mood().rain;
  wet_ = rain_ > .1f ? 1.f : 0.f;
}
void Weather::update(float dt) {
  if (!frozen) {
    hour_ += dt * timeScale / 3600;
    if (hour_ >= 24) hour_ -= 24, ++day_;
    left_ -= dt * timeScale / 3600;
    if (left_ <= 0) {
      // Cadena de tiempo: del claro a la tormenta se pasa siempre por nubes.
      const float r = rng_.f();
      Sky n = Sky::Clear;
      switch (now_) {
        case Sky::Clear: n = r < .75f ? Sky::Cloudy : Sky::Fog; break;
        case Sky::Cloudy: n = r < .45f ? Sky::Clear : r < .85f ? Sky::Rain : Sky::Fog; break;
        case Sky::Rain: n = r < .35f ? Sky::Storm : Sky::Cloudy; break;
        case Sky::Storm: n = Sky::Rain; break;
        default: n = r < .6f ? Sky::Clear : Sky::Cloudy;
      }
      if (n == Sky::Fog && hour_ > 9 && hour_ < 19) n = Sky::Clear;
      setSky(n, n == Sky::Clear ? rng_.r(4, 9) : n == Sky::Cloudy ? rng_.r(1.5f, 4) : rng_.r(1, 2.5f));
    }
  }
  if (mix_ < 1) mix_ = fminf(1, mix_ + dt / 25);
  const float target = mood().rain;
  rain_ += clampf(target - rain_, -dt * .08f, dt * .08f);
  wet_ = clampf(wet_ + dt * (rain_ > .1f ? .05f * rain_ : -.012f), 0, 1);
  flash_ = fmaxf(0, flash_ - dt * 5);
  if (now_ == Sky::Storm && mix_ > .6f) {
    nextFlash_ -= dt;
    if (nextFlash_ <= 0) {
      flash_ = 1;
      nextFlash_ = rng_.r(5, 16);
      sound_ = rng_.r(.4f, 2.5f);
    }
  }
  if (sound_ > 0 && (sound_ -= dt) <= 0) thunder_ = true;
}
float Weather::night() const {
  int i = 0;
  while (K[i + 1].h <= hour_) ++i;
  const float n = mix(K[i].night, K[i + 1].night, (hour_ - K[i].h) / (K[i + 1].h - K[i].h));
  return clampf(fmaxf(n, mood().gray > .8f ? .45f : 0.f), 0, 1);
}
Environment Weather::environment() const {
  int i = 0;
  while (K[i + 1].h <= hour_) ++i;
  const Key &a = K[i], &b = K[i + 1];
  const float t = (hour_ - a.h) / (b.h - a.h);
  const Mood m = mood();
  Environment e;
  e.sun = lerp(a.sun, b.sun, t) * m.sun;
  e.ambient = lerp(a.amb, b.amb, t) * m.amb;
  e.fog = lerp(a.fog, b.fog, t), e.zenith = lerp(a.zen, b.zen, t), e.cloud = lerp(a.cloud, b.cloud, t);
  auto gray = [&](V3 c, float k) {
    const float l = c.x * .3f + c.y * .5f + c.z * .2f;
    return lerp(c, V3{l * .96f, l, l * 1.05f} * k, m.gray);
  };
  e.fog = gray(e.fog, .82f), e.zenith = gray(e.zenith, 1.05f), e.cloud = gray(e.cloud, .74f), e.ambient = gray(e.ambient, 1);

  // Arco del sol de este (+X) a oeste (-X), inclinado al sur; de noche manda la luna.
  const float day = (hour_ - 5.7f) / (19.3f - 5.7f), an = day * PI;
  const V3 s = norm({cosf(an), sinf(an) * .9f + .02f, .45f});
  const bool up = day > 0 && day < 1;
  float moon = (hour_ < 12 ? hour_ + 24 : hour_) - 19.3f;
  moon = clampf(moon / 10.4f, 0, 1) * PI;
  const V3 mo = norm({cosf(moon) * .8f, .35f + .6f * sinf(moon), -.5f});
  // La direccion que ilumina nunca baja de 12 grados: evita sombras absurdas al amanecer.
  e.sunDir = up ? norm({s.x, fmaxf(s.y, .22f), s.z}) : mo;
  e.discDir = up ? s : mo;
  e.disc = up ? lerp(V3{1, .95f, .8f}, V3{1, .55f, .3f}, 1 - smooth(.05f, .4f, s.y)) : V3{.86f, .88f, .94f};
  e.discR = m.gray > .6f ? 0 : up ? .035f : .028f;
  e.night = night();
  e.stars = clampf((e.night - .6f) * 2.5f, 0, 1) * (1 - m.gray);
  e.fogStart = m.fog0, e.fogEnd = mix(m.fog1, m.fog1 * .72f, e.night), e.fogMax = m.fogMax;
  e.cloudCover = m.cloud;
  e.wet = wet_;
  // Las ventanas se apagan por grupos segun avanza la noche.
  const float h = hour_ < 12 ? hour_ + 24 : hour_;
  static const float off[kGlowGroups] = {25.5f, 23.2f, 27.0f, 24.4f};
  for (int g = 0; g < kGlowGroups; ++g) e.glow[g] = h > 29.6f ? .8f : 1 - .85f * smooth(off[g] - .3f, off[g] + .3f, h);
  return e;
}
}  // namespace gp4
