#pragma once
#include <Arduino.h>

struct RadioState {
  uint32_t freqHz = 7050000;
  uint8_t digitPos = 3;         // 0..6: 0=10МГц, 1=1МГц, 2=100кГц, 3=10кГц, 4=1кГц, 5=100Гц, 6=10Гц
  bool digitSelectMode = false;
  int snrDb = 0;
  int rssiDbuv = 0;
  const char* mode = "LSB";     // LSB, USB, CW, AM, FM
  uint16_t bwHz = 2200;
  float batVolt = 4.1f;
  bool isFm = false;
  bool stereo = false;
  bool si4732Online = false;
  bool ssbLoaded = false;
};

void uiBegin();
void uiShowSplash(const char* line1, const char* line2);
void uiDraw(const RadioState& st, bool fullRedraw = false);
