#include "os/base/json.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "os/base/text.h"
namespace sp {
struct Json::Reader {
  const char *p, *e;
  int depth = 0, nodes = 0;
  void space() {
    while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) ++p;
  }
  bool word(const char* w) {
    const size_t n = strlen(w);
    if ((size_t)(e - p) < n || memcmp(p, w, n)) return false;
    return p += n, true;
  }
  bool hex(uint32_t& v) {
    if (e - p < 4) return false;
    v = 0;
    for (int i = 0; i < 4; ++i) {
      const char c = *p++;
      const int d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
      if (d < 0) return false;
      v = v << 4 | (uint32_t)d;
    }
    return true;
  }
  bool string(std::string& o) {
    if (p >= e || *p != '"') return false;
    for (++p; p < e;) {
      const char c = *p++;
      if (c == '"') return true;
      if ((uint8_t)c < 32) return false;
      if (c != '\\') {
        o += c;
        continue;
      }
      if (p >= e) return false;
      const char x = *p++;
      if (x == 'u') {
        uint32_t v, w;
        if (!hex(v) || !v) return false;
        if (v >= 0xD800 && v < 0xDC00) {
          if (!word("\\u") || !hex(w) || w < 0xDC00 || w > 0xDFFF) return false;
          v = 0x10000 + ((v - 0xD800) << 10) + (w - 0xDC00);
        }
        if (v < 0x80) o += (char)v;
        else if (v < 0x800) o += (char)(0xC0 | v >> 6), o += (char)(0x80 | (v & 63));
        else if (v < 0x10000) o += (char)(0xE0 | v >> 12), o += (char)(0x80 | (v >> 6 & 63)), o += (char)(0x80 | (v & 63));
        else o += (char)(0xF0 | v >> 18), o += (char)(0x80 | (v >> 12 & 63)), o += (char)(0x80 | (v >> 6 & 63)), o += (char)(0x80 | (v & 63));
        continue;
      }
      static const char from[] = "\"\\/bfnrt", to[] = "\"\\/\b\f\n\r\t";
      const char* q = strchr(from, x);
      if (!q || !x) return false;
      o += to[q - from];
    }
    return false;
  }
  bool value(Json& o) {
    if (++nodes > 20000 || depth > 16) return false;
    space();
    if (p >= e) return false;
    if (*p == '"') return o.type = String, string(o.text_);
    if (*p == '{' || *p == '[') {
      const bool obj = *p++ == '{';
      const char end = obj ? '}' : ']';
      o.type = obj ? Object : Array;
      ++depth;
      space();
      if (p < e && *p == end) return ++p, --depth, true;
      for (;;) {
        Json* v;
        if (obj) {
          std::string k;
          space();
          if (!string(k)) return false;
          space();
          if (p >= e || *p++ != ':') return false;
          o.fields_.emplace_back(std::move(k), Json{});
          v = &o.fields_.back().second;
        } else
          o.items_.emplace_back(), v = &o.items_.back();
        if (!value(*v)) return false;
        space();
        if (p >= e) return false;
        const char c = *p++;
        if (c == end) return --depth, true;
        if (c != ',') return false;
      }
    }
    if (word("true")) return o.type = Bool, o.num_ = 1, true;
    if (word("false")) return o.type = Bool, true;
    if (word("null")) return true;
    char b[40];
    size_t n = 0;
    while (p < e && n < sizeof b - 1 && strchr("+-.0123456789eE", *p) && *p) b[n++] = *p++;
    b[n] = 0;
    char* q;
    o.type = Number, o.num_ = strtod(b, &q);
    return n && !*q;
  }
};
bool Json::parse(const char* s, size_t n, Json& out) {
  out = Json{};
  Reader r{s, s + n};
  if (!r.value(out)) return out = Json{}, false;
  r.space();
  return r.p == r.e;
}
const Json& Json::operator[](const char* k) const {
  static const Json none;
  for (const auto& f : fields_)
    if (f.first == k) return f.second;
  return none;
}
void JsonWriter::quote(const char* v) {
  s_ += '"';
  for (; *v; ++v) {
    if (*v == '"' || *v == '\\') s_ += '\\', s_ += *v;
    else if ((uint8_t)*v < 32) s_ += format("\\u%04x", *v);
    else s_ += *v;
  }
  s_ += '"';
}
void JsonWriter::name(const char* k) {
  if (comma_) s_ += ',';
  comma_ = true;
  if (k) quote(k), s_ += ':';
}
JsonWriter& JsonWriter::begin(const char* k, char c) {
  name(k);
  s_ += c, stack_ += c == '{' ? '}' : ']', comma_ = false;
  return *this;
}
JsonWriter& JsonWriter::close() {
  s_ += stack_.back(), stack_.pop_back(), comma_ = true;
  return *this;
}
JsonWriter& JsonWriter::put(const char* k, const char* v) { return name(k), quote(v), *this; }
JsonWriter& JsonWriter::put(const char* k, int64_t v) { return name(k), s_ += format("%lld", (long long)v), *this; }
JsonWriter& JsonWriter::flag(const char* k, bool v) { return name(k), s_ += v ? "true" : "false", *this; }
}  // namespace sp
