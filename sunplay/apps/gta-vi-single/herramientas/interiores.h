#pragma once
#include <string>
#include "gp4/city.h"
namespace gp4 {
// Usos propios, a continuacion de los de gp4::InteriorUse
enum ViUse : int16_t { VI_USE_TV = 6, VI_USE_FRIDGE, VI_USE_WASH, VI_USE_CLOSET, VI_USE_BAG, VI_USE_PLAN };
Interior buildViInterior(const std::string& kind, uint32_t seed);
}  // namespace gp4
