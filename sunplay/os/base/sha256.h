#pragma once
// SHA-256 (FIPS 180-4). En la placa usa el acelerador del chip; en el PC, la version en C.
#include <cstddef>
#include <cstdint>
#include <string>
namespace sp {
class Sha256 {
 public:
  Sha256();
  ~Sha256();
  Sha256(const Sha256&) = delete;
  void add(const void* p, size_t n);
  void end(uint8_t out[32]);

 private:
  void* h_ = nullptr;        // contexto de mbedtls en la placa
  uint32_t s_[8];
  uint64_t n_ = 0;
  uint8_t b_[64];
  void block(const uint8_t* p);
};
std::string hex(const uint8_t* p, size_t n);
bool unhex(const char* s, uint8_t* out, size_t n);  // exactamente 2n letras
// Firma ECDSA P-256 (r y s, 32 bytes cada uno) de un resumen SHA-256. Clave: x e y. La da la plataforma.
bool verifyP256(const uint8_t key[64], const uint8_t digest[32], const uint8_t sig[64]);
}  // namespace sp
