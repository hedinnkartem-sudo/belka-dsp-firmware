#pragma once
#include <Arduino.h>

enum MenuItem {
  MENU_VOL = 0,
  MENU_STEP,
  MENU_MODE,
  MENU_BW,
  MENU_AGC,
  MENU_BFO,
  MENU_COUNT
};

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

  uint8_t volume = 48;
  uint8_t agcAtt = 0;
  int16_t bfoHz = 0;

  bool menuOpen = false;
  bool menuEditing = false;
  uint8_t menuIndex = 0;
  uint32_t volPopupUntil = 0;
};

void uiBegin();
void uiShowSplash(const char* title, const char* subtitle);
void uiDraw(const RadioState& st, bool forceFull = false);
