#pragma once
// Cargador de modulos .spx. No reserva ni ejecuta: comprueba, copia por trozos y reubica. Asi el
// mismo codigo sirve en la placa, en QEMU y en las pruebas del PC.
#include <cstddef>
#include <cstdint>
#include "sunplay/spx.h"
namespace sp {
struct SpxSource {
  virtual ~SpxSource() = default;
  virtual bool read(uint32_t ofs, void* p, uint32_t n) = 0;
};
// nullptr si la cabecera es coherente con un archivo de `size` bytes; si no, el motivo.
const char* spxCheck(const SpxHeader& h, uint32_t size, uint16_t machine);
// Copia los dos segmentos a memoria (multiplos de SPX_PAGE, seg[i].mem bytes) y los reubica.
const char* spxLoad(SpxSource& f, const SpxHeader& h, void* seg0, void* seg1);
inline void* spxEntry(const SpxHeader& h, void* seg0) { return (char*)seg0 + (h.entry - h.seg[0].link); }
}  // namespace sp
