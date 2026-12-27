#pragma once
#include "cast.h"
#include "gp4/model.h"
#include "props.h"
#include "texturas.h"
namespace lb {
enum class Coat : uint8_t { Jacket, Parka, LongCoat, Sweater, Apron, Uniform, Dress, Vest };
enum class Hair : uint8_t { Short, Bob, Bun, Bald, Long, Messy };
enum class Hat : uint8_t { None, Beret, Peaked, Wool, Brim };
struct PersonSpec {
  uint16_t skin, hair, top, under, bottom, shoe;
  float girth, belly, shoulder;
  Coat coat;
  Hair style;
  Hat hat;
  uint8_t beard, moustache, glasses;   // beard: 0..2
  float jaw, nose, age;                // forma de la cara
  bool female;
};
extern const PersonSpec kPerson[W_COUNT];
Model personBody(const PersonSpec& s, int lod);   // lod 0 sin cabeza (va aparte), 1 y 2 enteros
Model personHead(const PersonSpec& s);            // huesos HeadBone
Model foeModel(Foe f, int lod);
Model torchModel();                               // linterna: empunadura en el origen, haz hacia +Z
Model caneModel();
Model propModel(Prop p, int lod);
}  // namespace lb
