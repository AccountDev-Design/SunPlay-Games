#pragma once
#include <cstddef>
#include <cstdint>
namespace sp {
uint32_t crc32(const void* p, size_t n, uint32_t seed = 0);  // el de zlib
}
