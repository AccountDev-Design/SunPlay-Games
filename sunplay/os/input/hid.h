#pragma once
// Informes de teclados, ratones y mandos multimedia USB, a partir del descriptor de cada interfaz
// (HID 1.11). No mira marcas ni modelos: un receptor inalambrico con varias interfaces, o una sola
// interfaz con teclado, raton y teclas multimedia mezclados, funcionan igual.
// Parte de game/input_hid.cpp, que ya funciona con aparatos reales; anade teclado sin limite de
// teclas, cinco botones, posicion absoluta y teclas multimedia.
#include <cstddef>
#include <cstdint>
namespace sp {
struct HidReport {
  bool keys = false, pointer = false, media = false;  // que traia este informe
  uint32_t key[8] = {};       // un bit por tecla
  bool overflow = false;      // el teclado no distingue tantas teclas: el informe no vale
  uint32_t buttons = 0;
  int dx = 0, dy = 0, wheel = 0;
  bool absolute = false;
  float ax = 0, ay = 0;       // 0..1
  uint16_t mediaKey = 0;      // uso de la pagina 0x0C; 0 = ninguna
};
class HidDecoder {
 public:
  bool parse(const uint8_t* desc, size_t n);  // false si no hay nada util
  void boot(bool keyboard);                   // formato fijo de la BIOS
  bool decode(const uint8_t* p, size_t n, HidReport& out) const;
  bool keyboard() const { return kb_; }
  bool mouse() const { return ms_; }
  bool media() const { return md_; }

 private:
  enum Kind : uint8_t { Button, X, Y, Wheel, KeyBits, KeyArray, MediaBit, MediaArray };
  struct Field {
    Kind kind;
    uint8_t id, size, count;
    bool sign, absolute;
    uint16_t bit, first;
    int32_t lo, hi;
  };
  void add(Field f);
  static constexpr int kMax = 40;
  Field f_[kMax];
  int n_ = 0;
  bool ids_ = false, kb_ = false, ms_ = false, md_ = false;
};
}  // namespace sp
