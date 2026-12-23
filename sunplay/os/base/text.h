#pragma once
// Textos de tamano fijo: sin reservas de memoria ni desbordamientos.
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
namespace sp {
template <size_t N>
struct Str {
  char s[N] = "";
  Str() = default;
  Str(const char* t) { *this = t; }
  Str& operator=(const char* t) {  // corta en un caracter entero de UTF-8
    size_t n = t ? strlen(t) : 0;
    if (n >= N) {
      n = N - 1;
      while (n && ((uint8_t)t[n] & 0xC0) == 0x80) --n;
    }
    if (n) memmove(s, t, n);
    s[n] = 0;
    return *this;
  }
  __attribute__((format(printf, 2, 3))) Str& fmt(const char* f, ...) {
    va_list a;
    va_start(a, f);
    vsnprintf(s, N, f, a);
    va_end(a);
    return *this;
  }
  operator const char*() const { return s; }
  bool empty() const { return !s[0]; }
  bool is(const char* t) const { return !strcmp(s, t); }
};
// Texto en el idioma elegido en Ajustes.
extern std::atomic<bool> englishUi;
inline const char* L(const char* es, const char* en) { return englishUi ? en : es; }
std::string format(const char* f, ...) __attribute__((format(printf, 1, 2)));
std::string sizeText(uint64_t bytes);       // "78 MB", "1,4 GB"
// Nombre de una sola carpeta o archivo, valido en FAT y sin trucos: ni "..", ni separadores, ni nombres de DOS.
bool safeName(const char* s);
bool safePath(const char* s);               // ruta relativa hecha de nombres validos
bool safeId(const char* s);                 // a-z 0-9 - y hasta 40 letras
int compareVersions(const char* a, const char* b);  // <0, 0, >0
void logf(const char* f, ...) __attribute__((format(printf, 1, 2)));
}  // namespace sp
