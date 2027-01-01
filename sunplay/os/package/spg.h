#pragma once
// SunPlay Game Package (.spg): un juego en un solo archivo.
//
//   cabecera (64) | manifiesto JSON | indice (160 por archivo) | firma (136, opcional) | datos
//
// El indice lleva el SHA-256 de cada archivo ya descomprimido y la firma cubre cabecera, manifiesto
// e indice: con eso basta para dar por buenos todos los datos. Metodo 1: bloques de 64 KB
// comprimidos por separado, para instalar con poca memoria. Lo escribe tools/spg.py.
#include "os/storage/safe.h"
namespace sp {
struct SpgHeader {
  char magic[4];           // "SPG1"
  uint16_t version, header;
  uint32_t manifest, index, files, sign;  // tamanos en bytes, salvo files
  uint64_t total;          // tamano del archivo
  uint32_t flags, meta;    // meta: CRC-32 de manifiesto e indice
  uint32_t reserved[5];
  uint32_t crc;            // de los 60 bytes anteriores
};
struct SpgEntry {
  char path[96];
  uint64_t size, packed, offset;
  uint32_t method, reserved;
  uint8_t sha[32];
};
static_assert(sizeof(SpgHeader) == 64 && sizeof(SpgEntry) == 160);
struct Manifest {
  Str<41> id;
  Str<64> name;
  Str<24> version, minOs;
  Str<48> developer;
  std::string description;
  Str<64> exec, icon, cover;
  std::vector<Str<41>> previous;  // identificadores que tuvo antes (`previous`): de ellos hereda las partidas
  uint32_t psramKb = 0, fastKb = 0;
  int videoW = 0, videoH = 0;
  bool videoSync = false;  // admite usar la resolucion del sistema
  bool keyboard = false, mouse = false;
  const char* parse(const std::string& json);  // nullptr si vale; si no, el motivo
};
enum class Trust : uint8_t { Unsigned, Unknown, Official, Broken };
class SpgReader {
 public:
  ~SpgReader() { close(); }
  // Comprueba cabecera, manifiesto, indice, rutas y firma. nullptr si todo es coherente.
  const char* open(Volume& v, const std::string& path);
  void close();
  Manifest man;
  std::string manifestText;
  std::vector<SpgEntry> files;
  Trust trust = Trust::Unsigned;
  uint64_t unpacked = 0;                       // suma de los archivos
  const SpgEntry* find(const char* path) const;
  // Entrega el contenido por trozos y comprueba el SHA-256 al final. `sink` devuelve false para parar.
  enum class Result : uint8_t { Ok, ReadError, Corrupt, Stopped, NoMemory };
  Result extract(const SpgEntry& e, const std::function<bool(const uint8_t*, uint32_t)>& sink);
  bool extractTo(const SpgEntry& e, std::string& out, uint32_t max);

 private:
  Volume* v_ = nullptr;
  int f_ = -1;
};
// ¿Se puede instalar aqui? nullptr, o por que no.
const char* compatible(const Manifest& m);
extern const char kOsVersion[];
// Clave publica con la que se firman los paquetes oficiales; nullptr si no hay ninguna configurada.
extern const uint8_t* officialKey;
// Bloque deflate de `in` a `out`, que mide exactamente `n`. Lo da la plataforma.
bool inflateBlock(const uint8_t* in, uint32_t size, uint8_t* out, uint32_t n);
}  // namespace sp
