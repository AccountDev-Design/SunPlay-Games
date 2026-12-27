#pragma once
#include <string>
#include <vector>
#include "gp4/model.h"
namespace gp4 {
void buildViTextures(Texture t[T_COUNT], const std::vector<std::string>& poi);
void eyeAtlas(std::vector<uint16_t>& px, std::vector<uint8_t>& hole);
void mouthAtlas(std::vector<uint16_t>& px, std::vector<uint8_t>& hole);
void skyPanorama(std::vector<uint8_t>& o);
}  // namespace gp4
