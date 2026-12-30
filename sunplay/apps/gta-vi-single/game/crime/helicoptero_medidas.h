#pragma once
// Medidas del helicoptero que comparten el modelo (herramientas/helicoptero.h) y quien lo mueve y lo dibuja (game/crime/helicoptero).
namespace gp4 {
struct MedidasHeli {
  float puertaZ0 = -.72f, puertaZ1 = .62f;       // hueco de las puertas corredizas, a los dos lados
  float suelo = -.80f;                           // cabina
  float patinX = 1.22f, patinY = -1.48f;         // patines
  float rotorY = 1.86f, rotorZ = -.15f, rotorR = 5.2f;
  float colaX = .16f, colaY = .92f, colaZ = -5.72f, colaR = .78f;
  float faroY = -1.02f, faroZ = 1.35f, faroX = .55f;
  float cuerdaX = 1.42f, cuerdaZ = -.05f, cuerdaY = .62f;   // de donde cuelgan, por fuera del patin
};
constexpr MedidasHeli kHeli{};
}  // namespace gp4
