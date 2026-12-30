#pragma once
// Como se reparte cada imagen entre los dos nucleos. Lo usan la consola (puerto.cpp) y la prueba con hilos (sim/prueba_hilos).
//
//   nucleo 0   simula N+1 ------ | pinta N | indicadores N | prepara N+1 | geometria N+1 | simula N+2 ...
//   nucleo 1   pinta N ----------|---------| vida de la calle -- | geometria N+1 ------------- | pinta N+1 ...
//
// Mientras uno simula, el otro ya pinta la imagen que se acaba de preparar: antes esperaba parado. La imagen sale a la pantalla cuando ha acabado la
// simulacion de la siguiente, unos milisegundos despues, y no una imagen entera mas tarde.
// Solo jugando. En los menus, las escenas y las cargas todo va seguido, como siempre.
#include "game/game.h"
namespace gp4 {
class Bucle {
 public:
  enum Tarea : int { GEOMETRIA = 1, PINTA, FONDO, AMPLIA, FIN };
  struct Sistema {                               // lo que pone quien lo usa
    virtual void lanza(int tarea) = 0;           // al otro nucleo, que llamara a ayuda(tarea)
    virtual void espera() = 0;                   // hasta que acabe
    virtual void libre() = 0;                    // hasta que la pantalla suelte la imagen anterior
    virtual void muestra() = 0;                  // entrega game.r.salida()
    virtual uint64_t micros() = 0;
    virtual ~Sistema() = default;
  };
  void begin(Game* g, Sistema* s);
  void imagen(float dt, const Input& in);        // una vuelta. En el nucleo 0
  void acaba();                                  // si hay una imagen a medias, la termina y la ensena
  void ayuda(int tarea);                         // en el nucleo 1
  bool encadena = true;                          // falso: todo seguido, para comparar

 private:
  void ambos(int tarea);
  void remata(float dt, bool calle);             // indicadores, ampliar y ensenar
  void manda(int tarea);
  void suelta();                                 // espera a la vida de la calle, si sigue
  void cierra();
  void une();                                    // el relleno que quede, entre los dos
  static void abre();
  static void toca();
  Game* g_ = nullptr;
  Sistema* s_ = nullptr;
  bool antes_ = false;                           // el otro nucleo ya esta con la geometria
  bool pinta_ = false, medias_ = false;          // el otro nucleo esta pintando; hay una imagen sin ensenar
  bool calle_ = false;                           // el otro nucleo sigue con ella
  bool rematando_ = false, nitida_ = false;
  float dt_ = 0;
  int w_ = 0;
};
}  // namespace gp4
