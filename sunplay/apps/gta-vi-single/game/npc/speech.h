#pragma once
// Frases de la calle, por situacion. Son modulares: cada vecino dice las suyas segun su voz, su humor y lo que recuerda.
// herramientas/voces.py las lee con el volcador y graba cada una con las voces que la usan.
#include <cstdint>
namespace gp4 {
enum class Say : uint8_t {
  Hello, HelloFriend, Chat, ChatAnswer, Rain, Night, Beach, Woods, Job,     // vida normal
  Close, Blocked, Followed, Leave, Help, Look,                              // reacciones al protagonista
  Scared, Hurt, Crash, Honk, Robbed, Grudge, Thanks, Goodbye,
  Halt, Backup, Calm,                                                       // agentes
  Count
};
struct SayGroup { const char* const* line; int n; };
extern const SayGroup kSay[(int)Say::Count];
const char* sayLine(Say s, uint32_t dice);
}  // namespace gp4
