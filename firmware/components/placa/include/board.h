#pragma once
// Placa GUITION JC4880P443C: pantalla ST7701 por MIPI-DSI, tactil GT911 y PPA.
// Unico sitio del proyecto que conoce pines y registros.
#include <cstdint>
namespace board {
constexpr int kImageW = 320, kImageH = 180;  // imagen interna que recibe present()

// Devuelve nullptr si todo va bien, o el paso que fallo.
const char* initDisplay();
bool initTouch();
void backlight(int percent);

// Manda una imagen a la pantalla sin esperar. Otra tarea la escala x2.5, la gira
// y cambia de framebuffer justo en el refresco: nunca se ve a medio dibujar.
// La imagen no se puede tocar hasta que waitImage() vuelva.
void present(const uint16_t* image);
void waitImage();
void setPace(int refreshes);  // refrescos minimos por imagen: 1 = 60 Hz, 2 = 30 Hz

struct Touch {
  bool down;
  int x, y;  // en pixeles de la imagen de 320x180
};
Touch readTouch();

// Sonido por el altavoz: estereo de 16 bits. playAudio espera a que haya sitio.
const char* initAudio(int rate);
bool playAudio(const int16_t* stereo, int frames);

struct DisplayStats {
  uint32_t shown, refreshes, errors;
  float ppaUs;  // media movil
};
DisplayStats displayStats();
}  // namespace board
