#pragma once
// Bancos de voces de la calle: gp4/voces_1.voz, voces_2.voz... Los fabrica herramientas/voces2.py a partir de un guion en texto. Se abren
// todos los que haya: para anadir frases, conversaciones o voces basta con otro banco; el juego no cambia. Aqui solo estan los indices y
// los textos (unos 110 KB); el sonido se lee de la unidad al decirlo (Audio::say).
#include "game/platform.h"
namespace gp4 {
constexpr uint32_t caso(const char* s) {         // crc32: el mismo numero que guarda el banco
  uint32_t c = ~0u;
  for (; *s; ++s) {
    c ^= (uint8_t)*s;
    for (int k = 0; k < 8; ++k) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
  }
  return ~c;
}
enum class Tono : uint8_t { Calma, Alegre, Sorpresa, Duda, Preocupado, Nervioso, Enojo, Miedo, Grito, Aviso, Orden, Radio, Count };
enum class Trato : uint8_t { Todos, Familia, Pareja, Amigos, Trabajo };              // que son los que conversan
enum class Lugar : uint8_t { Calle, Playa, Noche, Lluvia, Parque, Tienda };
struct Frase {               // 32 bytes, tal como estan en el banco
  uint32_t caso, ofs, bytes, text;
  uint16_t ms, nvis;
  uint8_t perfil, tono, turno, lado, trato, lugar;
  uint16_t dlg;
  uint32_t clave;
};
static_assert(sizeof(Frase) == 32, "Frase");
struct Pista {               // donde esta un sonido: 0, voces.bin; de 1 en adelante, los bancos
  uint32_t ofs = 0, bytes = 0;
  uint16_t ms = 0, nvis = 0;
  uint8_t file = 0;
};
class Bancos {
 public:
  static constexpr int kMax = 8, kPerfiles = 16;
  struct Toma {
    const Frase* f = nullptr;
    int banco = 0;
    explicit operator bool() const { return f; }
    Pista pista() const { return {f->ofs, f->bytes, f->ms, f->nvis, (uint8_t)(banco + 1)}; }
  };
  const char* open(FileSystem* fs);              // en la tarea de almacenamiento. Sin bancos se puede jugar
  // Una frase para ese caso con esa voz: la que haga mas que no se oye. Si esa voz no la grabo, la de quien mas se le parece
  // fresca: segundos que tiene que hacer que no se oye; si todas son recientes, mas vale callarse
  Toma pick(uint32_t caso, int perfil, uint32_t dice, float fresca = 0);
  // Conversacion para esas dos voces: la que haga mas que no se oye. 0: ninguna
  int charla(Trato q, Lugar d, int a, int b, uint32_t dice, int& banco, float fresca = 0);
  Toma turno(int banco, int dlg, int turno, int a, int b) const;
  const char* text(const Toma& t) const { return b_[t.banco].text + t.f->text; }
  int frases() const { int n = 0; for (const Banco& b : b_) n += b.n; return n; }
  int abiertos() const { int n = 0; for (const Banco& b : b_) n += b.n > 0; return n; }
  uint32_t bytes = 0;
  float ahora = 0;                               // reloj, para saber hace cuanto se dijo cada cosa
  static void path(int banco, char (&p)[32]);

 private:
  struct Banco { Frase* f = nullptr; const char* text = nullptr; int n = 0; } b_[kMax];
  int range(int b, uint32_t caso, int& end) const;
  static constexpr int kRecent = 96;
  uint32_t recent_[kRecent] = {};                // lo ultimo que se ha oido: clave del texto
  float when_[kRecent] = {};
  int at_ = 0;
  int age(uint32_t text) const;
  float since(uint32_t text) const { const int k = age(text); return k < kRecent ? ahora - when_[(at_ - 1 - k + 2 * kRecent) % kRecent] : 1e9f; }
  void heard(uint32_t text) { recent_[at_] = text, when_[at_] = ahora, at_ = (at_ + 1) % kRecent; }
};
}  // namespace gp4
