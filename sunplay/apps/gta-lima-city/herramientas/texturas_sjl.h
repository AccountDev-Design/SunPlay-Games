#pragma once
#include <functional>
#include <string>
#include <vector>
#include "gp4/model.h"
namespace gp4 {
void eyeAtlas(std::vector<uint16_t>& px, std::vector<uint8_t>& hole);
void mouthAtlas(std::vector<uint16_t>& px, std::vector<uint8_t>& hole);
void skyPanorama(std::vector<uint8_t>& o);
void buildSjlTextures(Texture t[T_COUNT], const std::vector<std::string>& poi);
struct Extras { int16_t porton, reja, ropa, riel, grada, tren, tren2, pnp; };   // las que no caben en las ranuras del motor
Extras extras(const std::function<int16_t(int, int, const uint16_t*, const uint8_t*)>& mete);
}  // namespace gp4
