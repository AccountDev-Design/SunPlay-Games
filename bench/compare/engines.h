#pragma once
// Interfaz comun para que tres motores dibujen exactamente la misma lista.
#include "compare_scene.h"
struct EngineBench {
  virtual ~EngineBench() = default;
  virtual const char* name() const = 0;
  virtual bool begin(int w, int h, const gp4::Texture* tex) = 0;
  virtual void reset() = 0;                                   // la escena cambio: olvidar geometria
  virtual void prepare(const std::vector<gp4::Draw>& d) = 0;  // conversion de formato: no se mide
  virtual void render(const std::vector<gp4::Draw>& d, const gp4::Camera& c) = 0;  // esto es lo que se mide
  virtual const uint16_t* pixels() const = 0;
};
EngineBench* makeEngine();
