// Puertas de los 3.512 vehiculos: cada pieza se mueve entera con su puerta o se queda entera en la carroceria. Si un triangulo tiene
// esquinas de dos sitios, al abrir se estira y parece una segunda puerta.
//   prueba_puertas CARPETA
#include "host.h"
static int gFail = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c);
  printf("  %-4s %-62s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
static constexpr int kDoors = 4;
int main(int n, char** v) {
  if (n < 2) return puts("prueba_puertas CARPETA"), 1;
  static Partida P(v[1]);
  Session& s = P.s;
  int cars = 0, torn = 0, tornCars = 0, none = 0, odd = 0, loose = 0, wide = 0, leak = 0, far = 0;
  float worst = 0, gap = 0;
  ObjSet tres;
  for (int m = 0; m < kModels + (int)CarKind::Count; ++m) {
    const ModelKind k = m < kModels ? catalogue.kind(m) : ModelKind{(CarKind)(m - kModels)};
    const ObjSet* o = nullptr;
    for (int i = 0; i < 40 && !(o = s.stream.car(m, tres)); ++i) s.stream.step(), s.stream.update(s.player.p, {}, {0, 0, 1}, *P.r.gfx, 0);
    if (!o) { check(false, "el modelo carga", "%.0f", m); continue; }
    ++cars;
    const Mesh& M = *o->lod[0];
    Vehicle c;
    c.kind = k;
    const DoorCard& D = catalogue.doors(k);
    for (int d = 0; d < kDoors; ++d) c.door[d] = (d < 2 ? D.front() : D.rear()) && !(k == CarKind::Bus && d & 1);
    s.cars.nhinge_ = 0;
    const M4* B = s.cars.bones(c, c.kind);
    if (!B) { none += k != CarKind::Moto; continue; }
    int bad = 0, used[16] = {};
    float lo[16], hi[16];
    for (int i = 0; i < 16; ++i) lo[i] = 1e9f, hi[i] = -1e9f;
    for (uint32_t q = 0; q < M.ncl; ++q) {
      const Cluster& cl = M.cl[q];
      for (int t = 0; t < cl.nt; ++t) {
        int bone[3];
        V3 a[3], b[3];
        for (int j = 0; j < 3; ++j) {
          const PVtx& x = M.v[cl.vofs + M.idx[cl.iofs + (uint32_t)(t * 3 + j)]];
          const int own = x.bones >> 4;
          bone[j] = own >= 14 ? own - 13 : own >= 5 ? 0 : own;  // las zonas de la chapa y el capo (destrozos.h) son carroceria; los retrovisores, de su puerta
          a[j] = V3{(float)x.x, (float)x.y, (float)x.z} * M.scale, b[j] = B[own].point(a[j]);
          ++used[bone[j]];
          if (a[j].y < (float)D.belt * .001f - .04f) lo[bone[j]] = fminf(lo[bone[j]], a[j].z), hi[bone[j]] = fmaxf(hi[bone[j]], a[j].z);  // de la cintura para abajo: el cristal va inclinado
        }
        bad += bone[0] != bone[1] || bone[1] != bone[2];
        for (int j = 0; j < 3; ++j) worst = fmaxf(worst, fabsf(len(a[j] - a[(j + 1) % 3]) - len(b[j] - b[(j + 1) % 3])));  // un solido no cambia de medidas
      }
    }
    torn += bad, tornCars += bad > 0;
    if (bad && getenv("VER")) printf("     %d %s: %d triangulos a caballo\n", m, catalogue.name(k), bad);
    for (int d = 0; d < kDoors; ++d) {
      const bool has = (d < 2 ? D.front() : D.rear()) && !(k == CarKind::Bus && d & 1);  // el autobus solo abre a la acera
      if (has != (used[1 + d] > 0)) ++odd;
      if (!has || k == CarKind::Bus) continue;
      const float za = (float)(d < 2 ? D.za : D.zc) * .001f, zb = (float)(d < 2 ? D.zb : D.zd) * .001f;
      if (hi[1 + d] > za + .06f || lo[1 + d] < zb - .06f) { ++wide; if (getenv("VER")) printf("     %d %s, puerta %d: de %.2f a %.2f, y el hueco de %.2f a %.2f\n", m, catalogue.name(k), d, hi[1 + d], lo[1 + d], za, zb); }                          // la pieza ocupa justo el hueco de la puerta
      const V3 h{(d & 1 ? -1.f : 1.f) * (float)D.hx * .001f, .6f, za}, e{h.x, .6f, zb};
      gap = fmaxf(gap, len(B[1 + d].point(h) - h));                                        // la bisagra no se mueve
      const V3 e2 = B[1 + d].point(e);
      if ((e2.x - e.x) * (d & 1 ? -1.f : 1.f) < .3f || e2.z < e.z) ++loose;                // y el borde de atras sale hacia fuera
    }
    if (len(B[14].pos() - B[1].pos()) + len(B[15].pos() - B[2].pos()) > 1e-4f) ++leak;     // y abren con ella
    for (int i = 1; i < 5; ++i) if (B[i].pos().x != B[i].pos().x) ++far;
  }
  check(cars == kModels + (int)CarKind::Count, "se revisan todos", "%.0f vehiculos", cars);
  check(torn == 0, "ninguna pieza a caballo entre la puerta y la carroceria", "%.0f triangulos en %.0f vehiculos", torn, tornCars);
  check(worst < .004f, "al abrir, nada se estira", "lo que mas cambia, %.3f m", worst);
  check(none == 0 && odd == 0, "cada puerta tiene su pieza, y solo una", "%.0f sin puertas, %.0f descuadres", none, odd);
  check(wide == 0, "la pieza ocupa justo el hueco", "%.0f fuera", wide);
  check(gap < .001f && loose == 0, "gira sobre su bisagra y abre hacia fuera", "la bisagra se mueve %.4f m, %.0f mal", gap, loose);
  check(leak == 0 && far == 0, "los retrovisores van con su puerta, sin piezas sueltas");
  {  // cierre: sin saltos, hasta el final, y a tiempo
    Vehicle& c = s.cars[s.cars.spawn(CarKind::Police, 0, s.player.p + V3{4, 0, 4}, 0, CarMode::Loose)];
    c.brake = 1, c.door[0] = 1;
    float t = 0, jump = 0, last = 1;
    bool back = false;
    for (; t < 5 && c.door[0] > 0; t += 1 / 30.f) s.cars.step(1 / 30.f, c.p, 1), jump = fmaxf(jump, last - c.door[0]), back |= c.door[0] > last, last = c.door[0];
    check(t > .4f && t < 1.6f && jump < .13f && !back, "una puerta suelta se cierra sola, con inercia", "en %.2f s, paso mayor %.2f", t, jump);
  }
  {  // llegar a la puerta aunque otro coche este pegado al morro o a la zaga: entre los dos no se pasa, hay que dar la vuelta
    s.cars.clear();
    Rng r(5);
    int tries = 0, lost = 0;
    float slow = 0;
    const V3 o{0, 900, 0};
    for (int k = 0; k < 4000; ++k) {
      s.cars.clear();
      const int mine = s.cars.spawn(catalogue.kind(r.i(kModels)), 0, o, 0, CarMode::Loose);
      if (s.cars[mine].kind == CarKind::Moto || s.cars[mine].kind == CarKind::Bus) continue;
      const int other = s.cars.spawn(catalogue.kind(r.i(kModels)), 0, o, 0, CarMode::Loose);
      Vehicle &A = s.cars[mine], &B = s.cars[other];
      A.p = o, A.yaw = r.r(-3, 3);
      const float gapZ = Vehicles::dims(A.kind).length * .5f + Vehicles::dims(B.kind).length * .5f + r.r(.02f, .4f);
      B.yaw = A.yaw + (r.f() < .5f ? PI : 0) + r.r(-.15f, .15f), B.p = o + A.fwd() * (r.f() < .5f ? gapZ : -gapZ) + A.side() * r.r(-1.2f, 1.2f);
      auto push = [&](V3& p) {
        for (const Vehicle* q : {&A, &B}) {
          const V3 f = q->fwd(), x = q->side(), u = p - q->p;
          const float a = u.x * x.x + u.z * x.z, b = u.x * f.x + u.z * f.z, w = Vehicles::dims(q->kind).width * .5f + .24f, l = Vehicles::dims(q->kind).length * .5f + .24f;
          if (fabsf(a) >= w || fabsf(b) >= l) continue;
          if (w - fabsf(a) < l - fabsf(b)) p = p + x * ((a < 0 ? -1.f : 1.f) * w - a); else p = p + f * ((b < 0 ? -1.f : 1.f) * l - b);
        }
      };
      const float a = r.r(0, 2 * PI), d = r.r(3.5f, 8);
      s.crowd.ped[0].p = o + V3{sinF(a) * d, 0, cosF(a) * d};
      V3& p = s.crowd.ped[0].p;
      push(p);
      const int seat = 1 + r.i(3);
      V3 door, was;
      s.crowd.atDoor(0, mine, seat, &door), door.y = p.y, was = door, push(was);
      if (len(was - door) > .05f) continue;                       // la puerta misma esta tapada
      ++tries;
      float t = 0;
      for (; t < 25 && len(p - door) > .34f; t += 1 / 30.f) {
        const V3 to = s.cars.around(mine, p, door), e{to.x - p.x, 0, to.z - p.z};
        if (const float l = len(e); l > .01f) p = p + e * (fminf(2.4f / 30, l) / l);
        push(p);
      }
      if (t >= 25) ++lost; else slow = fmaxf(slow, t);
    }
    check(tries > 1500 && lost == 0, "con otro coche pegado, el acompanante rodea y llega", "%.0f casos, %.0f sin llegar; el mas lento, %.1f s", tries, lost, slow);
  }
  puts(gFail ? "MAL" : "Puertas: bien");
  return gFail != 0;
}
