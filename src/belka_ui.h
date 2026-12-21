#pragma once
#include <Arduino.h>

struct RadioState {
  uint32_t freqHz = 7050000;
  uint8_t digitPos = 3;
  bool digitSelectMode = false;
  int snrDb = 0;
  int rssiDb = 0;
  const char* mode = "LSB";
  uint16_t bwHz = 2700;
  float batVolt = 4.1;
};

void uiBegin();
void uiDraw(const RadioState& st);
