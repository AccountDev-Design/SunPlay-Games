#pragma once
// Mira los primeros sectores de una unidad: numero de serie y etiqueta si es FAT, o por que no se puede usar.
#include <functional>
#include "os/hal.h"
namespace sp {
using ReadSector = std::function<bool(uint32_t sector, uint8_t* out512)>;
// true si es FAT16 o FAT32; rellena fs, serial y name (la etiqueta, si tiene). Si no, `why` lo explica.
bool fatIdentify(const ReadSector& read, DriveInfo& d, std::string& why);
}  // namespace sp
