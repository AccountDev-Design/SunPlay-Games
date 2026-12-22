#pragma once
// Hora del dia y clima: calculan la luz, el cielo y la niebla, siempre con transiciones.
#include "gp4/gfx.h"
namespace gp4 {
enum class Sky : uint8_t { Clear, Cloudy, Rain, Fog, Storm, Count };
extern const char* const kSkyName[(int)Sky::Count];
class Weather {
 public:
  void begin(uint32_t seed, float hour);
  void update(float dt);
  Environment environment() const;
  float hour() const { return hour_; }  // 0..24
  void setHour(float h) { hour_ = fmodf(h + 48, 24.f); }
  int day() const { return day_; }
  void setDay(int d) { day_ = d; }
  Sky sky() const { return now_; }
  void setSky(Sky s, float minutes = 6);  // minutos de juego hasta el siguiente cambio
  float night() const;                    // 0 dia .. 1 noche
  float rain() const { return rain_; }
  float wet() const { return wet_; }
  float flash() const { return flash_; }  // relampago
  float grip() const { return 1 - .28f * wet_; }
  bool thunder() { const bool t = thunder_; thunder_ = false; return t; }
  float timeScale = 60;                   // segundos de juego por segundo real: un dia dura 24 minutos
  bool frozen = false;                    // la intro y las pruebas fijan hora y clima
  void snap() { mix_ = 1; settle(); }

 private:
  struct Mood {
    float cloud, sun, amb, fog0, fog1, fogMax, gray, rain;
  };
  static const Mood kMood[(int)Sky::Count];
  Mood mood() const;
  void settle();
  Rng rng_{1};
  float hour_ = 9, left_ = 5, mix_ = 1, rain_ = 0, wet_ = 0, flash_ = 0, nextFlash_ = 5, sound_ = -1;
  int day_ = 1;
  Sky now_ = Sky::Clear, from_ = Sky::Clear;
  bool thunder_ = false;
};
}  // namespace gp4
