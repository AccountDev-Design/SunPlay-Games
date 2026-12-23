#pragma once
#include <atomic>
#include "sunplay/api.h"
struct TestGame {
  std::atomic<bool> hang{false}, crash{false}, ignoreQuit{false}, leaveTask{false};
  std::atomic<uint32_t> frames{0}, events{0};
  std::atomic<uint64_t> clock{0};
  std::atomic<int> read{0}, dx{0}, dy{0}, presses{0}, code{0};
  std::atomic<bool> keys[256] = {}, button{false}, audioDone{false};
  uint32_t arena = 0;
  bool aligned = false, arenaClean = false, escape = false;
  int data = 0, loaded = 0;
  char bytes[8] = "";
};
extern TestGame tg;
int test_game_main(const SpApi* a);
