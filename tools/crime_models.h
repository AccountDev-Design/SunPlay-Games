#pragma once
// Modelos del sistema de criminalidad. Se anaden SIEMPRE al final de comun.gp4: asi las texturas y
// paletas anteriores conservan su numero y mundo.gp4 no cambia.
#include <functional>
#include <string>
#include "gp4/bake.h"
#include "gp4/models.h"
#include "gp4/pack.h"
namespace gp4 {
using AddSet = std::function<PackSet&(const std::string& name, const std::vector<Model>& lods, float d1, float d2, bool ao)>;
inline void addCrimeModels(Baker& bk, const AddSet& add) {
  auto lods = [](int n, auto f) {
    std::vector<Model> v;
    for (int i = 0; i < n; ++i) v.push_back(f(i));
    return v;
  };
  auto pal = [&](int16_t t, uint16_t col) {
    Mat m;
    m.tex = t, m.color = col;
    return (uint16_t)bk.palette(m);
  };
  // human12: policia; human13: unidad especial. Mismo orden de paletas que los demas cuerpos.
  for (int i = 0; i < 2; ++i) {
    HumanSpec s{rgb(224, 176, 140), rgb(36, 28, 24), i ? rgb(34, 38, 48) : rgb(44, 62, 118), i ? rgb(34, 36, 44) : rgb(30, 38, 66), rgb(24, 24, 28), i ? 1.16f : 1.06f, 0, true, false};
    s.uniform = (uint8_t)(i + 1);
    PackSet& p = add("human" + std::to_string(12 + i), lods(3, [&](int l) { return buildHuman(s, l); }), 9, 24, true);
    p.npaint = 5;
    p.paint[0] = pal(T_CLOTH, s.top), p.paint[1] = pal(T_CLOTH, s.bottom), p.paint[2] = pal(T_CLOTH, s.hair), p.paint[3] = pal(T_NONE, s.skin), p.paint[4] = pal(T_FACE, s.skin);
  }
  add("motokit", lods(3, [](int l) { return buildMotoKit(l); }), 13, 34, true);
  for (int k = 1; k <= 4; ++k) add("gear" + std::to_string(k), {buildGear(k)}, 0, 0, false);
  add("cuffs", {buildCuffs()}, 0, 0, false);
  add("gearbox", {buildGearBox()}, 0, 0, false);
  // Estrella de cuatro puntas para impactos y mareos (se suma a la imagen, como los halos).
  std::vector<uint16_t> h(32 * 32);
  for (int y = 0; y < 32; ++y)
    for (int x = 0; x < 32; ++x) {
      const float u = fabsf(x - 15.5f) / 15.5f, v = fabsf(y - 15.5f) / 15.5f, e = powf(u, .55f) + powf(v, .55f), a = clampf((1.02f - e) * 3.2f, 0, 1);
      h[(size_t)y * 32 + x] = rgb((int)(255 * a), (int)(232 * a), (int)(140 * a));
    }
  Builder b;
  b.mat.tex = bk.addTexture(32, 32, h.data(), nullptr);
  b.mat.em = EM_ADD;
  b.quad({-1, 0, 0}, {1, 0, 0}, {1, 1, 0}, {-1, 1, 0}, {1, 1}, {1, 1}, {1, 0}, {1, 0});
  add("star", {b.finish()}, 0, 0, false);
}
}  // namespace gp4
