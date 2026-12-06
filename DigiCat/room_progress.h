#pragma once
#include <Arduino.h>

struct RoomProgress {
  static constexpr uint16_t MaxCoins = 9999;
  static constexpr uint32_t GrowMinutes = 30;
  static constexpr uint8_t Lamp = 1, Cushion = 2;
  uint16_t coins = 0;
  uint8_t stage = 0;       // 0 seed, 1 sprout, 2 leaves, 3 flower
  uint8_t watered = 0;
  uint8_t owned = 0;
  uint8_t equipped = 0;
  uint8_t companion = 1;
  uint8_t version = 1;
  uint32_t waterAge = 0;
  void reward(unsigned n) { coins = uint16_t(min<unsigned>(MaxCoins, unsigned(coins) + n)); }
  bool update(uint32_t age) {
    if (!watered || stage >= 3) return false;
    // The pet age is the persisted powered-on clock. A reset starts a new plant.
    if (age < waterAge) return false;
    if (age - waterAge < GrowMinutes) return false;
    ++stage; watered = 0; return true;
  }
  bool waterOrHarvest(uint32_t age) {
    if (stage == 3) { reward(5); stage = watered = 0; waterAge = age; return true; }
    if (watered) return false;
    watered = 1; waterAge = age; return true;
  }
  bool buyOrToggle(uint8_t item, uint16_t cost) {
    if (owned & item) { equipped ^= item; return true; }
    if (coins < cost) return false;
    coins -= cost; owned |= item; equipped |= item; return true;
  }
};
