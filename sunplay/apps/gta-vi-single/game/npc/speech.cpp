#include "game/npc/speech.h"
#include "game/audio/voces.h"
namespace gp4 {
uint32_t sayCase(Say s) {
  static constexpr uint32_t K[(int)Say::Count] = {caso("saludo"), caso("saludo.amigo"), caso("saludo.respuesta"), caso("platica"), caso("lluvia"), caso("noche"), caso("playa"), caso("parque"), caso("trabajo"),
                                                  caso("jugador.cerca"), caso("jugador.paso"), caso("jugador.sigue"), caso("jugador.adios"), caso("jugador.ayuda"), caso("jugador.mira"), caso("jugador.choca"),
                                                  caso("susto"), caso("dolor"), caso("choque"), caso("rencor"), caso("gracias"), caso("despedida"), caso("aviso"), caso("escaparate")};
  return K[(int)s];
}
}  // namespace gp4
