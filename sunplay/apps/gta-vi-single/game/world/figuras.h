#pragma once
// Figuras: como se ve a la gente y a los coches cuando ya no merece la pena gastar triangulos en ellos (figuras.bin, que fabrica
// sim/figurar.cpp retratando las mallas de verdad). De cada cuerpo hay veinte posturas y de cada carroceria una, vistas desde todos los
// lados: los vehiculos cada 11 grados; quien anda o corre, cada 22, y quien esta quieto, cada 45. Solo se retrata media vuelta: la otra
// media es la misma imagen en espejo. Los puntos no guardan un color sino que pieza es y con que luz: los colores de cada vecino y de cada
// coche se ponen al vuelo.
#include "game/world/streaming.h"
#include "gp4/gfx.h"
namespace gp4 {
enum FigPose : uint8_t { FP_WALK, FP_RUN = 8, FP_IDLE = 12, FP_TALK = 14, FP_PHONE = 17, FP_SIT = 18, FP_WAVE = 19, FP_COUNT = 20 };
enum FigPart : uint8_t { PT_FIXED, PT_TOP, PT_BOTTOM, PT_HAIR, PT_SKIN, PT_FACE, PT_SHOE, PT_PAINT };   // que color se cambia
struct FigSubject {
  uint16_t pal[16];        // paletas que usa
  uint8_t part[16];        // FigPart de cada una
  struct Ent { uint8_t reg, level, c, pad; } ent[64];   // cada indice de la imagen: paleta, nivel de luz y color dentro de ella
  uint8_t nent, frames, views, mips;
  uint8_t moving, quiet, pad[2];                        // las `moving` primeras posturas se ven desde `views` lados; las demas, desde `quiet`
  float w, h;              // metros que abarca la imagen
  float len, wid, high;    // medidas del vehiculo retratado
  int16_t kind;            // vehiculos: clase
  uint16_t first;          // primera imagen
};
class Figuras {
 public:
  static constexpr uint32_t kMagic = 0x32474946;   // "FIG2"
  struct Head { uint32_t magic; uint16_t nsub, npeople, ncell, pad; uint8_t body[40]; };   // body: que retrato corresponde a cada cuerpo
  const char* open(const uint8_t* blob, size_t size);
  bool ready() const { return head_ != nullptr; }
  static int shots(const FigSubject& S) { return S.moving * S.views + (S.frames - S.moving) * S.quiet; }   // retratos de cada uno
  static int shot(const FigSubject& S, int frame, int view) { return frame < S.moving ? frame * S.views + view : S.moving * S.views + (frame - S.moving) * S.quiet + view; }
  static int views(const FigSubject& S, int frame) { return frame < S.moving ? S.views : S.quiet; }
  int person(int body) const { return head_->body[body]; }
  int cars() const { return head_->npeople; }      // primer retrato de vehiculo
  int count() const { return head_->nsub; }
  const FigSubject& subject(int i) const { return sub_[i]; }
  // `turn`: hacia donde mira menos hacia donde esta la camara, en radianes: 0 de frente, PI de espaldas; positivo, con el morro hacia la
  // derecha de la pantalla. flip: hay que darle la vuelta
  const Cell* pick(int sub, int frame, float turn, float pixels, bool& flip) const;
  float seen(int sub, int frame, float turn) const;     // el angulo, de 0 a PI, desde el que esta hecho el retrato que elige pick()
  // Colores de uno: `pals` dice que paleta lleva cada pieza (FigPart), y `boost`, la luz extra de una farola
  void colors(const Gfx& g, int sub, const uint16_t* pals, int boost, uint16_t out[64]) const;

 private:
  const Head* head_ = nullptr;
  const FigSubject* sub_ = nullptr;
  const uint32_t* ofs_ = nullptr;
  const uint8_t* data_ = nullptr;
};
// Las figuras de una imagen, de cerca a lejos. Cada tramo de distancia se entrega como un solo objeto.
class Figurantes {
 public:
  static constexpr int kMax = 640, kBins = 9;
  bool begin();
  void clear() { n_ = lost = 0; }
  void add(V3 base, float hw, float h, const Cell* c, const uint16_t* lut, bool flip, float d);
  void flush(Gfx& g);
  int count() const { return n_; }
  int lost = 0;                                  // no cabian

 private:
  Figure *in_ = nullptr, *out_ = nullptr;
  uint8_t* bin_ = nullptr;
  int n_ = 0;
};
// Angulo sin arcotangentes de precision: a estas figuras les sobra con un grado
inline float rumbo(float x, float z) {           // atan2(x, z)
  const float ax = fabsf(x), az = fabsf(z), m = ax > az ? ax : az;
  if (m < 1e-6f) return 0;
  const float t = (ax > az ? az : ax) / m, a = t * (.9724f - .1919f * t * t), b = ax > az ? PI / 2 - a : a, c = z < 0 ? PI - b : b;
  return x < 0 ? -c : c;
}
}  // namespace gp4
