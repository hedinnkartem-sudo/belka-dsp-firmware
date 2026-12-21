#include <Arduino.h>
#include <Wire.h>
#include <SI4735.h>
#include <patch_init.h>
#include "encoder.h"
#include "belka_ui.h"

#define SI4732_RESET_PIN 14
#define I2C_SDA 21
#define I2C_SCL 22

SingleEncoder enc(32, 33, 25);

SI4735 rx;
RadioState radio;

const uint32_t stepTable[] = {1000000, 100000, 10000, 1000, 100, 10};
const char* modes[] = {"LSB", "USB", "CW", "AM"};
uint8_t modeIdx = 0;

const uint16_t ssbPatchSize = sizeof(ssb_patch_content);

void applyRadioParams() {
  uint16_t freqKhz = radio.freqHz / 1000;
  int16_t bfoHz = (int16_t)(radio.freqHz % 1000);

  if (modeIdx == 3) {
    rx.setAM(150, 30000, freqKhz, 1);
  } else {
    rx.setFrequency(freqKhz);
    uint8_t sideband = (modeIdx == 1) ? 2 : 1;
    rx.setSSB(150, 30000, freqKhz, 1, sideband);
    rx.setSSBBfo(bfoHz);
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(I2C_SDA, I2C_SCL);

  enc.begin();
  uiBegin();

  rx.setup(SI4732_RESET_PIN, 0);
  rx.loadPatch(ssb_patch_content, ssbPatchSize);
  delay(50);

  rx.setVolume(55);
  rx.setSSB(150, 30000, radio.freqHz / 1000, 1, 1);
  rx.setSSBAudioBandwidth(2);
  rx.setSBBSidebandCutoffFilter(0);

  uiDraw(radio);
}

void loop() {
  EncoderEvent ev = enc.update();
  bool needRedraw = false;

  if (ev != ENC_NONE) {
    if (ev == ENC_HOLD_3S) {
      radio.digitSelectMode = !radio.digitSelectMode;
    } 
    else if (ev == ENC_STEP_UP || ev == ENC_STEP_DOWN) {
      int dir = (ev == ENC_STEP_UP) ? 1 : -1;
      if (radio.digitSelectMode) {
        int next = (int)radio.digitPos + dir;
        if (next == 5) next += dir;
        radio.digitPos = constrain(next, 0, 7);
      } else {
        uint32_t step = 1000;
        if (radio.digitPos <= 4) step = stepTable[radio.digitPos];
        else if (radio.digitPos >= 6) step = stepTable[radio.digitPos - 1];
        radio.freqHz = constrain((int32_t)radio.freqHz + dir * (int32_t)step, 150000, 30000000);
        applyRadioParams();
      }
    } 
    else if (ev == ENC_CLICK_1) {
      radio.digitSelectMode = false;
    } 
    else if (ev == ENC_CLICK_2) {
      modeIdx = (modeIdx + 1) % 4;
      radio.mode = modes[modeIdx];
      applyRadioParams();
    } 
    else if (ev == ENC_CLICK_3) {
      if (radio.bwHz == 2700) {
        radio.bwHz = 500;
        rx.setSSBAudioBandwidth(4);
      } else if (radio.bwHz == 500) {
        radio.bwHz = 4000;
        rx.setSSBAudioBandwidth(3);
      } else {
        radio.bwHz = 2700;
        rx.setSSBAudioBandwidth(2);
      }
    } 
    else if (ev == ENC_CLICK_4) {
      radio.freqHz = 7050000;
      applyRadioParams();
    }
    needRedraw = true;
  }

  static unsigned long lastPoll = 0;
  if (millis() - lastPoll >= 250) {
    lastPoll = millis();
    rx.getCurrentReceivedSignalQuality();
    int newSnr = rx.getCurrentSNR();
    int newRssi = rx.getCurrentRSSI();
    if (newSnr != radio.snrDb || newRssi != radio.rssiDb) {
      radio.snrDb = newSnr;
      radio.rssiDb = newRssi;
      needRedraw = true;
    }
  }

  if (needRedraw) {
    uiDraw(radio);
  }
}
