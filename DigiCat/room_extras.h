#pragma once
#include <Arduino.h>
struct RoomExtras {
  uint8_t version=3, weather=0, brightness=1, plantKind=0;
  uint8_t plantCollection=0, fishStage=0, fishFed=0, furniture=0;
  uint8_t furnitureOn=0, catMode=0;
  uint8_t duoA=10, duoB=11;
  uint32_t fishAge=0;
  bool valid() const { return (version>=1 && version<=3) && weather<4 && brightness<3 && plantKind<3 && plantCollection<8 && fishStage<3 && fishFed<2 && furniture<4 && (furnitureOn & ~furniture)==0 && catMode<2 && (version<3 || (duoA<12 && duoB<12)); }
  bool updateFish(uint32_t age) { if (!fishFed || age<fishAge || age-fishAge<15) return false; fishFed=0; if(fishStage<2) ++fishStage; return true; }
  bool feedFish(uint32_t age) { if(fishFed || fishStage>=2) return false; fishFed=1; fishAge=age; return true; }
};
