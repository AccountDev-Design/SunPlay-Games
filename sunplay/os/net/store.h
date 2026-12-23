#pragma once
// SunPlay Store y descargas. El catalogo es un JSON en un servidor (tools/catalogo.py lo crea). Si no
// hay servidor configurado, la tienda lo dice: nunca finge una descarga.
#include "os/games/installer.h"
namespace sp {
struct StoreItem {
  Manifest man;
  std::string url, cover;        // cover: URL de la portada, o vacio
  uint64_t size = 0, unpacked = 0;
  Str<65> sha;
};
struct Catalog {
  enum class State : uint8_t { NoServer, Offline, Loading, Ready, Failed };
  State state = State::NoServer;
  std::string error, from;
  std::vector<StoreItem> games;
  StoreItem system;              // version mas nueva de SunPlay OS, si el servidor la ofrece
};
class Downloader {
 public:
  Downloader(Hal& h, Volumes& v) : hal_(h), vols_(v) {}
  // Descarga a SunPlay/descargas/ de la unidad `slot`, siguiendo donde se quedo, y comprueba el
  // SHA-256. Devuelve "" y la ruta, o el motivo del fallo. Un fallo o una pausa conservan lo descargado.
  std::string fetch(const StoreItem& i, int slot, JobState& s, std::string& path);
  static uint64_t partial(Volume& v, const StoreItem& i);  // bytes ya descargados
  static void discard(Volume& v, const StoreItem& i);

 private:
  Hal& hal_;
  Volumes& vols_;
};
class Store {
 public:
  Store(Hal& h, Events& e) : hal_(h), ev_(e) {}
  void refresh(const std::string& url, bool online);       // en la tarea de archivos
  Catalog catalog() const {
    Lock l(m_);
    return c_;
  }
  static bool parse(const std::string& text, const std::string& base, Catalog& out);
  static std::string resolve(const std::string& base, const std::string& ref);  // "" si no es http(s)
  std::string get(const std::string& url, std::string& body, uint32_t max);     // "" o el motivo

 private:
  Hal& hal_;
  Events& ev_;
  mutable Mutex m_;
  Catalog c_;
};
}  // namespace sp
