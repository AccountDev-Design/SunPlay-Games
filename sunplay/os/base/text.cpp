#include "os/base/text.h"
#include <cstdlib>
#include <strings.h>
#include "os/base/thread.h"
namespace sp {
std::atomic<bool> englishUi{false};
std::string format(const char* f, ...) {
  va_list a, b;
  va_start(a, f);
  va_copy(b, a);
  const int n = vsnprintf(nullptr, 0, f, a);
  va_end(a);
  std::string s((size_t)(n > 0 ? n : 0), 0);
  if (n > 0) vsnprintf(&s[0], (size_t)n + 1, f, b);
  va_end(b);
  return s;
}
std::string sizeText(uint64_t b) {
  if (b >= 1000000000ull) return format("%llu,%llu GB", (unsigned long long)(b / 1000000000ull), (unsigned long long)(b / 100000000ull % 10));
  if (b >= 1000000ull) return format("%llu MB", (unsigned long long)((b + 500000) / 1000000ull));
  return format("%llu KB", (unsigned long long)((b + 999) / 1000));
}
bool safeName(const char* s) {
  const size_t n = strlen(s);
  if (!n || n > 63 || s[0] == '.' || s[0] == ' ' || s[n - 1] == '.' || s[n - 1] == ' ') return false;
  for (const char* p = s; *p; ++p)
    if ((uint8_t)*p < 32 || *p == 127 || strchr("/\\:*?\"<>|", *p)) return false;
  static const char* const kDos[] = {"con", "prn", "aux", "nul", "com", "lpt"};
  const size_t stem = strcspn(s, ".");
  for (int i = 0; i < 6; ++i)
    if (!strncasecmp(s, kDos[i], 3) && (i < 4 ? stem == 3 : stem == 4 && s[3] >= '0' && s[3] <= '9')) return false;
  return true;
}
bool safePath(const char* s) {
  if (strlen(s) > 120) return false;
  char part[64];
  for (;;) {
    const size_t n = strcspn(s, "/");
    if (n >= sizeof part) return false;
    memcpy(part, s, n), part[n] = 0;
    if (!safeName(part)) return false;
    if (!s[n]) return true;
    s += n + 1;
  }
}
bool safeId(const char* s) {
  const size_t n = strlen(s);
  if (!n || n > 40 || !safeName(s)) return false;
  for (; *s; ++s)
    if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '-')) return false;
  return true;
}
int compareVersions(const char* a, const char* b) {
  for (;;) {
    char *x, *y;
    const long m = strtol(a, &x, 10), n = strtol(b, &y, 10);
    if (m != n) return m < n ? -1 : 1;
    if (*x != '.' && *y != '.') return 0;
    a = *x == '.' ? x + 1 : "0", b = *y == '.' ? y + 1 : "0";
  }
}
void logf(const char* f, ...) {
  char b[256];
  va_list a;
  va_start(a, f);
  vsnprintf(b, sizeof b, f, a);
  va_end(a);
  printf("[%6lu] %s\n", (unsigned long)(micros() / 1000), b);
}
}  // namespace sp
