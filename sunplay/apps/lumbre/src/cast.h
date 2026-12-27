#pragma once
// Reparto y esqueletos: lo comparten el generador de modelos (PC) y el juego.
#include "gp4/pose.h"
namespace lb {
using namespace gp4;
enum Who : uint8_t { W_INES, W_AMPARO, W_ELADIO, W_TASIO, W_BRUNO, W_MARISA, W_MATEO, W_ABUELA, W_PILAR, W_GOYO, W_JULIAN, W_LOLA, W_NINA, W_COUNT };
enum Foe : uint8_t { F_CALLADO, F_ZAHORI, F_LAVANDERA, F_CAN, F_CAPATAZ, F_COUNT };
// Manera de moverse: cada persona la suya
struct Style { float slouch, sway, swing, stride, width, limp, bob, head; };
struct CastInfo {
  const char *id, *name;   // el primero, en los guiones
  uint16_t color;          // de sus subtitulos
  float height;            // en metros
  Style style;
  uint8_t cane;
};
extern const CastInfo kCast[W_COUNT];
// Huesos de la cabeza cercana (malla aparte, con su propio juego de 16)
enum HeadBone : uint8_t { H_SKULL, H_JAW, H_LIPU, H_LIPL, H_CORNL, H_CORNR, H_BROWL, H_BROWR, H_LIDL, H_LIDR, H_EYEL, H_EYER, H_COUNT };
// Huesos del perro
enum DogBone : uint8_t { D_HIP, D_SPINE, D_CHEST, D_NECK, D_HEAD, D_JAW, D_FLU, D_FLL, D_FRU, D_FRL, D_BLU, D_BLL, D_BRU, D_BRL, D_TAIL, D_TAIL2 };
struct Skeleton { V3 j[16]; int8_t parent[16]; };
extern const Skeleton kHuman, kTall, kDog;
constexpr float kHumanHeight = 1.78f;
}  // namespace lb
