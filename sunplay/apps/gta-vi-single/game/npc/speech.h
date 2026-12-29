#pragma once
// Situaciones en las que un vecino dice algo por su cuenta. Las frases estan en herramientas/guion y se graban en los bancos de voces:
// aqui solo se dice a que caso del guion corresponde cada una.
#include <cstdint>
namespace gp4 {
enum class Say : uint8_t {
  Hello, HelloFriend, Answer, Chat, Rain, Night, Beach, Woods, Job,         // vida normal
  Close, Blocked, Followed, Leave, Help, Look, Bump,                        // reacciones al protagonista
  Scared, Hurt, Crash, Grudge, Thanks, Goodbye, Warn, Window,
  Count
};
uint32_t sayCase(Say s);
}  // namespace gp4
