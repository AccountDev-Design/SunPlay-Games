#pragma once
// Lee informes de teclados y ratones USB a partir de su propio descriptor (HID 1.11), asi que
// sirve cualquier modelo: receptores Logitech, ratones de 12 o 16 bits, teclados con muchas teclas...
#include <cstddef>
#include <cstdint>
#include "game/controls.h"
namespace gp4 {
class HidDecoder {
 public:
  // Analiza el descriptor de informes de una interfaz. false si no hay nada que el juego use.
  bool parse(const uint8_t* desc, size_t n);
  // Formato fijo "de arranque" (BIOS) para aparatos sin descriptor util.
  void boot(bool keyboard);
  // Informe recien llegado. Devuelve true si traia teclas o raton.
  bool decode(const uint8_t* p, size_t n, Controls& out);
  bool keyboard() const { return kb_; }
  bool mouse() const { return ms_; }
  int fields() const { return n_; }

 private:
  enum Kind : uint8_t { Button, X, Y, Wheel, KeyBits, KeyArray };
  struct Field {
    Kind kind;
    uint8_t id;        // numero de informe; 0 si no lleva
    uint8_t size;      // bits de cada elemento
    uint8_t count;
    uint8_t first;     // primer uso (tecla o boton)
    bool sign;
    uint16_t bit;      // posicion desde el principio de los datos (sin el numero de informe)
  };
  void add(Kind k, uint8_t id, uint32_t bit, uint32_t size, uint32_t count, uint32_t first, bool sign);
  static constexpr int kMax = 24;
  Field f_[kMax];
  int n_ = 0;
  bool ids_ = false, kb_ = false, ms_ = false;
};
}  // namespace gp4
