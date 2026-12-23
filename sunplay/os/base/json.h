#pragma once
// JSON pequeno para manifiestos, catalogos y ajustes. Lee con limites (profundidad y tamano) porque
// los archivos vienen de fuera, y escribe sin construir un arbol.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
namespace sp {
class Json {
 public:
  enum Type : uint8_t { Null, Bool, Number, String, Array, Object };
  static bool parse(const char* s, size_t n, Json& out);  // false si no es JSON correcto
  Type type = Null;
  bool isObject() const { return type == Object; }
  const Json& operator[](const char* key) const;           // Null si no existe
  const std::vector<Json>& items() const { return items_; }
  const std::vector<std::pair<std::string, Json>>& fields() const { return fields_; }
  const char* str(const char* def = "") const { return type == String ? text_.c_str() : def; }
  double num(double def = 0) const { return type == Number ? num_ : def; }
  int64_t integer(int64_t def = 0) const { return type == Number && num_ > -9e15 && num_ < 9e15 ? (int64_t)num_ : def; }
  bool boolean(bool def = false) const { return type == Bool ? num_ != 0 : def; }

 private:
  struct Reader;
  std::string text_;
  double num_ = 0;
  std::vector<Json> items_;
  std::vector<std::pair<std::string, Json>> fields_;
};
class JsonWriter {
 public:
  JsonWriter& open(const char* key = nullptr) { return begin(key, '{'); }
  JsonWriter& list(const char* key = nullptr) { return begin(key, '['); }
  JsonWriter& close();
  JsonWriter& put(const char* key, const char* v);
  JsonWriter& put(const char* key, int64_t v);
  JsonWriter& flag(const char* key, bool v);
  const std::string& text() const { return s_; }

 private:
  JsonWriter& begin(const char* key, char c);
  void name(const char* key);
  void quote(const char* v);
  std::string s_, stack_;
  bool comma_ = false;
};
}  // namespace sp
