#pragma once
// Formato de malla "de consola": lo que el juego lee en la placa.
//
//  * Vertices de 16 bytes en coma fija (el formato de edicion ocupa 32).
//  * La malla se corta en grupos ("clusters") de <=200 vertices con esfera y
//    cono de normales, para descartar de golpe lo que no se ve o da la espalda.
//  * Texturas de 8 bits: cada texel es un indice (0..63) a una paleta propia.
//    La luz se aplica con una tabla [nivel de luz][indice] -> RGB565, asi que
//    iluminar un pixel cuesta una lectura y ninguna multiplicacion.
//
// Todo es "POD": se puede volcar a un fichero y leer sin convertir nada.
#include <cstddef>
#include <cstdint>
#include "gp4/math.h"
namespace gp4 {

constexpr int kColors = 64;       // colores por paleta
constexpr int kLevels = 32;       // niveles de luz por paleta
constexpr uint8_t kHole = 0xFF;   // texel transparente (hojas, rejas)
constexpr float kUvOne = 1024.f;  // 1.0 de UV en coma fija

struct PVtx {
  int16_t x, y, z;    // posicion / Mesh::scale
  int8_t nx, ny, nz;  // normal * 127
  uint8_t ao;         // luz ambiental que llega al vertice (255 = despejado)
  int16_t u, v;       // UV * 1024
  uint8_t bones;      // hueso A (4 bits altos) y hueso B (4 bits bajos)
  uint8_t weight;     // peso de A sobre 255
};
static_assert(sizeof(PVtx) == 16, "PVtx debe ocupar 16 bytes");

// Texel = indice * 2 (ya desplazado para la tabla de luz) o kHole.
struct Tex8 {
  uint8_t wlog, hlog, levels, holes;
  uint32_t ofs[7];  // desplazamiento de cada nivel dentro del bloque de texels
};

struct Palette {
  uint8_t rgb[kColors][3];
  uint8_t emissive;  // ver Emissive
  uint8_t used;      // colores usados realmente
  uint8_t glow;      // desde este indice, ventanas que se encienden de noche (0 = ninguna)
  uint8_t wet;       // 1: el suelo se oscurece y refleja el cielo cuando llueve
};
enum Emissive : uint8_t {
  EM_NONE = 0,   // iluminado por el sol
  EM_ALWAYS,     // siempre encendido (semaforos, faros)
  EM_NIGHT,      // solo de noche (farolas, neones, rotulos)
  EM_ADD,        // luz que se suma a lo que hay debajo; el nivel de luz es la intensidad
};
constexpr int kGlowGroups = 4;  // grupos de ventanas que se encienden por separado

enum ClusterFlag : uint8_t {
  CF_TWOSIDED = 1,  // se ve por las dos caras
  CF_MATCAP = 2,    // UV segun la normal: pintura de coche, cristal de torre
  CF_BLEND = 4,     // translucido
  CF_SHADOW = 8,    // oscurece lo que hay debajo
  CF_HOLES = 16,    // textura con transparencias
  CF_SKINNED = 32,
  CF_FLAT = 64,  // sin textura: un solo color
  CF_UNLIT = 128,
  CF_LIGHT = CF_BLEND | CF_SHADOW,  // suma luz a la superficie de debajo
};
enum ClusterFlag2 : uint16_t { CF2_SCROLL = 1,  // agua: la textura se desliza
                               CF2_LAST = 2 };  // casi siempre queda detras de algo: se pinta despues que lo demas (solo en GTA VI)

// Indices de textura y paleta propios de un sector (no del paquete comun).
constexpr int kLocalTex = 0x4000;
constexpr uint32_t kLocalPal = 0x8000;

struct Cluster {
  float cx, cy, cz, r;   // esfera envolvente (espacio del modelo)
  int8_t ax, ay, az;     // eje del cono de normales
  uint8_t coneSin;       // 255 = sin cono (no se puede descartar por orientacion)
  uint8_t flags, alpha;  // alpha: 0..32 (32 = opaco)
  int16_t tex;           // -1 = sin textura
  uint16_t pal;          // paleta (material + color)
  uint16_t nv, nt;
  uint16_t flags2;
  uint32_t vofs, iofs;  // en vertices / en indices, dentro de la malla
};

struct LocalBank {  // texturas y tablas de luz de un sector cargado
  const Tex8* tex = nullptr;
  const uint8_t* texels = nullptr;
  const uint16_t* lut = nullptr;
};
struct Mesh {
  float scale;  // metros por unidad de PVtx
  Sphere bound;
  const PVtx* v = nullptr;
  const uint8_t* idx = nullptr;  // 3 por triangulo, relativos al cluster
  const Cluster* cl = nullptr;
  uint32_t nv = 0, nidx = 0, ncl = 0;
  const LocalBank* local = nullptr;
};

struct TexBank {
  const Tex8* tex = nullptr;
  const uint8_t* texels = nullptr;
  const Palette* pal = nullptr;
  const uint8_t* sky = nullptr;  // nubes: 1024x64, densidad*2 (panorama de 360 grados)
  uint32_t ntex = 0, npal = 0, nbytes = 0;
};
}  // namespace gp4
