#pragma once
// Formato de mundo.bin. El valle mide 768 x 768 m en 24 x 24 sectores. Una parte pequena vive siempre en memoria
// (relieve, paso, luces, puertas y sitios); lo demas son bloques comprimidos, uno por sector, que se leen al acercarse.
#include "gp4/mesh.h"
namespace lb {
using namespace gp4;
constexpr uint32_t kMapMagic = 0x3157424C, kMapVersion = 1;   // "LBW1"
constexpr int kSec = 24, kSectors = kSec * kSec, kCell = 16, kGrid = kSec * kCell + 1;   // casillas de 2 m; 385 vertices por lado
constexpr float kSecM = 32, kCellM = 2, kWorldM = kSec * kSecM, kHeightUnit = 1.f / 64;
constexpr int kNav = 1536;                    // paso, en casillas de medio metro: un bit cada una
constexpr float kMeshUnit = 1.f / 256;        // todas las mallas de sector, relativas a su esquina
struct Place { char name[24]; float x, y, z, yaw; };
struct DoorDef { char name[24]; float x, y, z, yaw; uint8_t kind, state, swing, pad; };           // bisagra; state 0 cerrada, 1 abierta, 2 con llave
enum LampKind : uint8_t { LK_BULB, LK_STREET, LK_CANDIL, LK_TUBE, LK_FIRE, LK_FLOOD };
struct LampDef { char name[24]; float x, y, z, r, power; uint8_t kind, group, on, pad; };          // group: ver LampGroup
enum LampGroup : uint8_t { LG_NONE, LG_VILLAGE, LG_BAR, LG_VIDAL, LG_DAM, LG_OLD, LG_CABIN, LG_ELADIO, LG_HALL, LG_POCKET, LG_CHURCH, LG_COUNT };
struct BuildingDef { char name[24]; float x, z, c, s, hx, hz, y0, y1; uint8_t interior, sector_hi; uint16_t far; };   // caja girada: c = cos, s = sin de su yaw. far: malla lejana, 0xFFFF si no tiene
enum ColKind : uint8_t { CK_WALL, CK_FLOOR, CK_RAMP, CK_ROUND };                                     // CK_RAMP sube de y0 a y1 a lo largo de su +z
struct Collider { float x, z, c, s, hx, hz, y0, y1; uint32_t kind; };
struct Inst { float x, y, z; uint8_t yaw, scale, kind, pad; };                                       // yaw en 1/256 de vuelta; scale 64 = 1
struct SMesh { Sphere bound; uint32_t v, nv, idx, nidx, cl, ncl; uint8_t kind, building; uint16_t pad; };
enum MeshKind : uint8_t { MK_OUT, MK_IN, MK_ROAD, MK_WATER, MK_ALWAYS };
struct SectorHead { uint32_t nmesh, ninst, ncol, nv, nidx, ncl, near, pad; };                         // luego: SMesh, Inst, Collider, PVtx, Cluster, indices. near: cuantas instancias no son arboles
struct SectorRef { uint32_t ofs, packed, size, crc; };
struct FarTree { uint8_t x, z, cell, h; };                                                            // en 1/8 de m dentro del sector; h en 1/16 de m
struct MapHead {
  uint32_t magic, version, crc, resOfs, resPacked, resSize;
  uint32_t nplace, ndoor, nlamp, nbuilding, nfar;                                                    // nfar: mallas residentes (presa, torre y siluetas de casas)
  uint32_t oHeight, oGround, oLight, oNav, oPlace, oDoor, oLamp, oBuilding, oFar, oTreeAt, oTree, oV, oIdx, oCl, fv, fidx, fcl;   // dentro del bloque residente
  SectorRef sec[kSectors];
};
}  // namespace lb
