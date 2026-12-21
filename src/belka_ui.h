#pragma once
#include <Arduino.h>

struct RadioState {
  uint32_t freqHz = 7050000;
  uint8_t digitPos = 3;
  bool digitSelectMode = false;
  bool isFm = false;
  bool stereo = false;
  bool si4732Online = false;
  bool ssbLoaded = false;
  int snrDb = 0;
  int rssiDbuv = 0;
  const char* mode = "LSB";
  uint16_t bwHz = 2700;
  float batVolt = 4.10f;
};

void uiBegin();
void uiShowSplash(const char* title, const char* subtitle);
void uiDraw(const RadioState& st, bool forceFull = false);
