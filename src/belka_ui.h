#pragma once
#include <Arduino.h>

struct RadioState {
  uint32_t freqHz = 7050000;
  uint8_t digitPos = 3;
  bool digitSelectMode = false;
  bool isFm = false;
  bool stereo = false;
  int snrDb = 0;
  int rssi = 0;
  const char* mode = "LSB";
  uint16_t bwHz = 2700;
  float batVolt = 4.10f;
};

void uiBegin();
void uiDraw(const RadioState& st, bool forceFull = false);
