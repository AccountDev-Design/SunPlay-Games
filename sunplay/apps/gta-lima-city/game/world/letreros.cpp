#include "game/world/letreros.h"
#include <algorithm>
#include <cstring>
#include <new>
#include "gp4/cuadra.h"
#include "gp4/hud.h"
namespace gp4 {
using vi::mundo;
bool Letreros::begin(const Assets* c) {
  const ObjSet* s = c->find("letrero");
  if (!s || s->lod[0]->ncl < 5) return false;
  bank_ = &c->bank();
  if (!h_ && !(h_ = (Hueco*)bigAlloc(sizeof(Hueco) * kHuecos))) return false;
  if (!tinta_ && !(tinta_ = (uint16_t*)bigAlloc(kLw * kLh * 2))) return false;
  // Un modelo de cinco piezas dice cual es la primera textura y las cuatro paletas
  const int16_t t0 = s->lod[0]->cl[0].tex;
  for (int k = 0; k < 4; ++k) pal_[k >> 1][k & 1] = s->lod[0]->cl[1 + k].pal;
  for (int i = 0; i < kHuecos; ++i) new (h_ + i) Hueco, h_[i].tex = (int16_t)(t0 + i);
  const Tex8& t = bank_->tex[t0];
  return 1 << t.wlog == kW && 1 << t.hlog == kH;
}
static uint32_t mayuscula(uint32_t c) { return (c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7) ? c - 32 : c; }
// De cada clase, siete colores seguidos: del fondo a la letra en seis tonos, y el filo
void Letreros::escribe(Hueco& q, const vi::PLetrero& l, const char* s) {
  const int base = l.clase % 9 * (kTonos + 1);
  const bool pintado = l.clase == vi::CL_COLEGIO && !(l.flags & 1);
  // En mayusculas, y en dos lineas si es muy largo, partido por el espacio mas centrado
  char t[2][96] = {};
  {
    int n = textLen(s), k = 0, mejor = 99;
    const char* corte = nullptr;
    if (n > 26) for (const char* p = s; *p; ++k) { const char* a = p; const uint32_t c = utf8Next(p); const int d = k > n / 2 ? k - n / 2 : n / 2 - k; if (c == ' ' && d < mejor) mejor = d, corte = a; }
    int f = 0, o = 0;
    for (const char* p = s; *p && o < 90;) {
      if (p == corte) { utf8Next(p), f = 1, o = 0; continue; }
      const uint32_t c = mayuscula(utf8Next(p));
      if (c < 0x80) t[f][o++] = (char)c; else t[f][o++] = (char)(0xC0 | c >> 6), t[f][o++] = (char)(0x80 | (c & 63));
    }
  }
  const int filas = t[1][0] ? 2 : 1;
  memset(tinta_, 0, kLw * kLh * 2);
  // Cada linea, en grande: blanco sobre negro. Se apunta lo que ocupa
  Art letra;
  const bool fina = art_ && art_->ready();
  if (fina) letra = *art_;
  const Hud lienzo{tinta_, kLw, kLh};
  uint8_t tono[3][kH][kW] = {};                   // un nivel de detalle detras de otro; el primero, entero
  const int niveles = std::min<int>(3, bank_->tex[q.tex].levels);
  for (int i = 0; i < filas; ++i) {
    memset(tinta_, 0, kLw * kLh * 2);
    if (fina) {
      letra.begin(lienzo);
      const float k = letra.k();
      const FontId f = letra.width(t[i], F_BIG) * k < kLw - 8 ? F_BIG : F_HEAD;
      letra.text(2 / k, 4 / k, t[i], 0xFFFF, f);
    } else lienzo.text(2, 4, t[i], 0xFFFF, 3);
    int x0 = kLw, x1 = 0, y0 = kLh, y1 = 0;
    for (int y = 0; y < kLh; ++y) for (int x = 0; x < kLw; ++x) if (tinta_[y * kLw + x] >> 5 & 63) x0 = std::min(x0, x), x1 = std::max(x1, x + 1), y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
    if (x1 <= x0) continue;
    const float alto = (float)(filas == 2 ? kH / 2 : kH - 3), arriba = filas == 2 ? (float)(i * kH / 2) : 1.5f, sy = (float)(y1 - y0) / alto;
    const float sx = std::max((float)(x1 - x0) / (kW - 6), sy * .72f);   // la tabla real es menos alargada que la textura: la letra se ensancha un poco
    const float izq = ((float)kW - (float)(x1 - x0) / sx) / 2;
    for (int L = 0; L < niveles; ++L) {           // media de lo que cae en cada punto, en los tres niveles
      const float e = (float)(1 << L);
      for (int y = 0; y < kH >> L; ++y) {
        const float v0 = ((float)y * e - arriba) * sy + (float)y0, v1 = v0 + e * sy;
        if (v1 <= (float)y0 || v0 >= (float)y1) continue;
        const int j0 = std::max(y0, (int)v0), j1 = std::min(y1, (int)ceilf(v1));
        for (int x = 0; x < kW >> L; ++x) {
          const float u0 = ((float)x * e - izq) * sx + (float)x0, u1 = u0 + e * sx;
          if (u1 <= (float)x0 || u0 >= (float)x1) continue;
          const int i0 = std::max(x0, (int)u0), i1 = std::min(x1, (int)ceilf(u1));
          float suma = 0;
          for (int j = j0; j < j1; ++j) { const float h = std::min(v1, (float)(j + 1)) - std::max(v0, (float)j); for (int c = i0; c < i1; ++c) suma += h * (std::min(u1, (float)(c + 1)) - std::max(u0, (float)c)) * (float)(tinta_[j * kLw + c] >> 5 & 63); }
          const float k = suma / (63 * e * sx * e * sy) * (L ? 1.35f : 1.15f);   // un punto mas de peso: al reducir, la letra adelgaza
          tono[L][y][x] = std::max(tono[L][y][x], (uint8_t)std::min<int>(kTonos - 1, (int)(k * (kTonos - 1) + .5f)));
        }
      }
    }
  }
  const Tex8& tx = bank_->tex[q.tex];
  for (int L = 0; L < niveles; ++L) {
    uint8_t* o = const_cast<uint8_t*>(bank_->texels) + tx.ofs[L];
    const int w = kW >> L, h = kH >> L;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) o[y * w + x] = (uint8_t)((base + (!L && !pintado && filas == 1 && (y == 0 || y == h - 1) ? kTonos : tono[L][y][x])) * 2);
  }
  // La tabla: ancha y baja, centrada; con dos caras si se lee por ambas, y con su poste
  const float W = (float)l.w16 * (1 / 32.f), H = (float)l.h64 * (1 / 64.f), a = (float)l.yaw * (2 * PI / 65536), cx = cosF(a), sz = sinF(a);
  const float sc = (W > H ? W : H) * 1.002f / 32767, inv = 1 / sc;
  const bool dos = l.flags & 1;
  int nv = 0, ni = 0;
  for (int f = 0; f < (dos ? 2 : 1); ++f) {
    const float s_ = f ? -1.f : 1.f;
    const V3 r{cx * s_, 0, -sz * s_}, no{sz * s_, 0, cx * s_};
    const float X[4] = {-W, W, W, -W}, Y[4] = {0, 0, H, H};
    for (int k = 0; k < 4; ++k) q.v[nv + k] = {(int16_t)lroundf(r.x * X[k] * inv), (int16_t)lroundf(Y[k] * inv), (int16_t)lroundf(r.z * X[k] * inv), (int8_t)(no.x * 127), 0, (int8_t)(no.z * 127), 250, (int16_t)(k == 1 || k == 2 ? kUvOne : 0), (int16_t)(k < 2 ? kUvOne : 0), 0, 255};
    for (int k : {0, 1, 2, 0, 2, 3}) q.idx[ni++] = (uint8_t)(nv + k);
    nv += 4;
  }
  q.cl = Cluster{};
  q.cl.cy = H / 2, q.cl.r = sqrtf(W * W + H * H) + .05f, q.cl.coneSin = 255, q.cl.alpha = 32, q.cl.tex = q.tex, q.cl.pal = pal_[l.clase == vi::CL_CALLE || pintado][l.clase / 9], q.cl.nv = (uint16_t)nv, q.cl.nt = (uint16_t)(ni / 3);
  cuadra(q.cl, q.v, q.idx, sc, 1);
  q.mesh = Mesh{};
  q.mesh.scale = sc, q.mesh.bound = {{0, H / 2, 0}, q.cl.r}, q.mesh.v = q.v, q.mesh.idx = q.idx, q.mesh.cl = &q.cl, q.mesh.nv = (uint32_t)nv, q.mesh.nidx = (uint32_t)ni, q.mesh.ncl = 1;
  ++escritos;
}
void Letreros::draw(Gfx& g, const WorldView& w) {
  ++frame_;
  vistos = 0;
  const V3 e = w.eye();
  struct Op { float d; const vi::PLetrero* l; const char* t; uint32_t id; V3 p; } op[kHuecos];
  int n = 0;
  const float lod = clampf(w.lod(), .55f, 1);
  for (int k = 0; k < vi::kPages; ++k) {
    const vi::Page& P = mundo->slot(k);
    if (P.sector < 0 || !P.nletrero || e.x < P.X - 110 || e.z < P.Z - 110 || e.x > P.X + kBigSize + 110 || e.z > P.Z + kBigSize + 110) continue;
    const float ex = (e.x - P.X) * 64, ez = (e.z - P.Z) * 64;
    for (int i = 0; i < P.nletrero; ++i) {
      const vi::PLetrero& l = P.letrero[i];
      const float dx = (float)l.x - ex, dz = (float)l.z - ez, far = (l.clase == vi::CL_CALLE ? 30.f : l.clase == vi::CL_ESTACION ? 95.f : 26.f + 1.3f * (float)l.w16) * lod * 64, d2 = dx * dx + dz * dz;
      if (d2 > far * far) continue;
      const float a = (float)l.yaw * (2 * PI / 65536);
      if (!(l.flags & 1) && dx * sinF(a) + dz * cosF(a) > 0) continue;   // de espaldas
      const V3 p{P.X + (float)l.x * (1 / 64.f), P.Y + (float)l.y * (1 / 64.f), P.Z + (float)l.z * (1 / 64.f)};
      if (!g.visible(p, (float)l.w16 * (1 / 32.f) + .3f)) continue;
      const float s = sqrtf(d2) / (float)(l.w16 + 16);      // manda lo que mas se lee: lo grande y lo cercano
      if (n == kHuecos && s >= op[n - 1].d) continue;
      int at = n < kHuecos ? n++ : n - 1;
      for (; at > 0 && op[at - 1].d > s; --at) op[at] = op[at - 1];
      op[at] = {s, &l, P.texto + l.texto, (uint32_t)P.sector << 12 | (uint32_t)(i + 1), p};
    }
  }
  int nuevos = 1;
  for (int k = 0; k < n; ++k) {
    Hueco* q = nullptr;
    for (int i = 0; i < kHuecos && !q; ++i) if (h_[i].id == op[k].id) q = h_ + i;
    if (!q) {
      if (!nuevos) continue;
      for (int i = 0; i < kHuecos; ++i) if (h_[i].usado + 3 < frame_ && (!q || h_[i].usado < q->usado)) q = h_ + i;   // la imagen anterior puede estar pintandose todavia
      if (!q) continue;
      --nuevos, escribe(*q, *op[k].l, op[k].t), q->id = op[k].id;
    }
    q->usado = frame_, ++vistos;
    g.draw(q->mesh, translate(op[k].p));
  }
}
const vi::PLetrero* Letreros::cerca(V3 p, float lejos, const char** nombre) {
  const vi::PLetrero* r = nullptr;
  float best = lejos * lejos;
  for (int k = 0; k < vi::kPages; ++k) {
    const vi::Page& P = mundo->slot(k);
    if (P.sector < 0 || p.x < P.X - lejos || p.z < P.Z - lejos || p.x > P.X + kBigSize + lejos || p.z > P.Z + kBigSize + lejos) continue;
    for (int i = 0; i < P.nletrero; ++i) {
      const vi::PLetrero& l = P.letrero[i];
      if (l.clase >= vi::CL_CALLE) continue;
      const float dx = P.X + (float)l.x * (1 / 64.f) - p.x, dz = P.Z + (float)l.z * (1 / 64.f) - p.z, d = dx * dx + dz * dz;
      if (d < best) best = d, r = &l, *nombre = P.texto + l.texto;
    }
  }
  return r;
}
}  // namespace gp4
