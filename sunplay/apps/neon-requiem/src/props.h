#pragma once
// Mobiliario urbano: el orden es el de los modelos "p_*" de comun.gp4.
namespace nr {
enum class PropKind : unsigned char {
  Lamp, Signal, HoloAd, Billboard, Vending, Bench, Bin, Planter, Tree, Shelter, Barrier, Container, Dumpster, Antenna, Pipes, Crates, Bollard, Palm, Rock, Pine, Fountain, Dish, Drum, Sign, Count
};
struct PropInfo {
  const char* model;
  float radius, height;  // cilindro que estorba (0 = se atraviesa)
  float draw;            // distancia maxima de dibujo
};
constexpr PropInfo kProp[(int)PropKind::Count] = {
    {"p_lamp", .16f, 6, 190}, {"p_signal", .16f, 5, 130}, {"p_holo", .5f, 7, 260}, {"p_board", .3f, 9, 260}, {"p_vending", .55f, 2, 70}, {"p_bench", .5f, .9f, 60},
    {"p_bin", .3f, 1.1f, 50}, {"p_planter", .9f, 1.2f, 80}, {"p_tree", .3f, 6, 150}, {"p_shelter", 0, 2.8f, 110}, {"p_barrier", .7f, 1.1f, 70}, {"p_container", 1.6f, 2.6f, 170},
    {"p_dumpster", .8f, 1.5f, 70}, {"p_antenna", .3f, 14, 300}, {"p_pipes", .9f, 2.2f, 100}, {"p_crates", .8f, 1.6f, 80}, {"p_bollard", .15f, 1, 50}, {"p_palm", .25f, 8, 170},
    {"p_rock", 1.2f, 1.6f, 170}, {"p_pine", .35f, 9, 230}, {"p_fountain", 2.4f, 1, 120}, {"p_dish", 1.1f, 4, 170}, {"p_drum", .45f, 1.1f, 60}, {"p_sign", .1f, 3, 80}};
}  // namespace nr
