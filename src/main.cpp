#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <SI4735.h>
#include <patch_init.h>
#include "encoder.h"
#include "belka_ui.h"

// Точная распиновка ATS-Mini V4 (ESP32-S3-WROOM-1)
#define PIN_POWER_ON     15   // Включение питания LDO чипа SI4732 (ОБЯЗАТЕЛЬНО = 1!)
#define SI4732_RESET_PIN 16   // Reset SI4732
#define I2C_SDA_PIN      18   // I2C SDA
#define I2C_SCL_PIN      17   // I2C SCL
#define AUDIO_MUTE_PIN   3    // 0 = звук включен, 1 = MUTE
#define PIN_AMP_EN       10   // 1 = включение усилителя динамика NS4160/AD4150B
#define BAT_ADC_PIN      4    // Монитор напряжения батареи
#define ENC_A_PIN        2    // Валкодер A
#define ENC_B_PIN        1    // Валкодер B
#define ENC_BTN_PIN      21   // Кнопка валкодера

SingleEncoder enc(ENC_A_PIN, ENC_B_PIN, ENC_BTN_PIN);
SI4735 rx;
Preferences prefs;
RadioState radio;

const uint32_t stepTable[7] = {10000000, 1000000, 100000, 10000, 1000, 100, 10};
const char* modes[] = {"LSB", "USB", "CW", "AM", "FM"};
uint8_t modeIdx = 0;

const uint8_t ssbBwCodes[]  = {4, 5, 0, 1, 2, 3};
const uint16_t ssbBwValues[] = {500, 1000, 1200, 2200, 3000, 4000};
uint8_t ssbBwIdx = 3;

const uint8_t amBwCodes[]  = {4, 3, 2, 1, 0};
const uint16_t amBwValues[] = {1000, 2000, 3000, 4000, 6000};
uint8_t amBwIdx = 3;

unsigned long lastActionTime = 0;
bool needSave = false;
unsigned long lastPollTime = 0;
uint16_t lastTunedKhz = 0;

void loadSsbPatch() {
  if (!radio.si4732Online || radio.ssbLoaded) return;
  uiShowSplash("BELKA-DSP", "Loading SSB patch...");
  rx.setI2CFastModeCustom(100000);
  rx.loadPatch(ssb_patch_content, sizeof(ssb_patch_content));
  radio.ssbLoaded = true;
  lastTunedKhz = 0;
}

void applyRadioSettings(bool modeChanged) {
  if (!radio.si4732Online) return;

  if (radio.isFm) {
    radio.ssbLoaded = false;
    uint16_t fmFreq10k = radio.freqHz / 10000;
    if (modeChanged) {
      rx.setFM(6400, 10800, fmFreq10k, 5);
      rx.setFmBandwidth(0);
      rx.setFmStereoOn();
    } else {
      rx.setFrequency(fmFreq10k);
    }
  } 
  else if (strcmp(radio.mode, "AM") == 0) {
    radio.ssbLoaded = false;
    uint16_t amKhz = radio.freqHz / 1000;
    if (modeChanged) {
      rx.setAM(150, 30000, amKhz, 1);
      rx.setBandwidth(amBwCodes[amBwIdx], 1);
      radio.bwHz = amBwValues[amBwIdx];
    } else {
      rx.setFrequency(amKhz);
    }
  } 
  else {
    if (!radio.ssbLoaded) {
      loadSsbPatch();
      modeChanged = true;
    }

    uint16_t ssbKhz = radio.freqHz / 1000;
    int16_t bfoHz = (int16_t)(radio.freqHz % 1000);
    uint8_t ssbSideband = (strcmp(radio.mode, "USB") == 0) ? 2 : 1;

    if (modeChanged || ssbKhz != lastTunedKhz) {
      rx.setSSB(150, 30000, ssbKhz, 1, ssbSideband);
      lastTunedKhz = ssbKhz;
      if (strcmp(radio.mode, "CW") == 0) {
        rx.setSSBAudioBandwidth(4);
        radio.bwHz = 500;
      } else {
        rx.setSSBAudioBandwidth(ssbBwCodes[ssbBwIdx]);
        radio.bwHz = ssbBwValues[ssbBwIdx];
      }
      rx.setSSBBfo(bfoHz);
    } else {
      rx.setSSBBfo(bfoHz);
    }
  }
}

void setup() {
  Serial.begin(115200);

  // 1. Включаем питание радиотракта и усилителя звука ATS-Mini V4
  pinMode(PIN_POWER_ON, OUTPUT);
  digitalWrite(PIN_POWER_ON, HIGH);

  pinMode(AUDIO_MUTE_PIN, OUTPUT);
  digitalWrite(AUDIO_MUTE_PIN, HIGH); // Пока идёт инициализация — звук замьючен

  pinMode(PIN_AMP_EN, OUTPUT);
  digitalWrite(PIN_AMP_EN, HIGH);     // Включаем УНЧ динамика

  delay(100);

  enc.begin();
  uiBegin();
  uiShowSplash("BELKA-DSP", "ATS-Mini V4 (S3)");

  prefs.begin("belka", false);
  radio.freqHz = prefs.getUInt("freq", 7050000);
  modeIdx = prefs.getUChar("modeIdx", 0) % 5;
  radio.mode = modes[modeIdx];
  radio.isFm = (modeIdx == 4);
  radio.digitPos = radio.isFm ? 2 : 4;

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.setClock(100000);

  int16_t i2cAddr = rx.getDeviceI2CAddress(SI4732_RESET_PIN);
  if (i2cAddr != 0) {
    radio.si4732Online = true;
    rx.setup(SI4732_RESET_PIN, 0);
    rx.setVolume(55);
    rx.setAutomaticGainControl(0, 0);
    applyRadioSettings(true);
  } else {
    radio.si4732Online = false;
  }

  // Снимаем MUTE после настройки чипа
  digitalWrite(AUDIO_MUTE_PIN, LOW);

  uiDraw(radio, true);
}

void loop() {
  unsigned long now = millis();
  EncoderEvent ev = enc.update();

  if (ev != ENC_NONE) {
    lastActionTime = now;
    needSave = true;

    if (ev == ENC_HOLD_3S) {
      radio.digitSelectMode = !radio.digitSelectMode;
    } 
    else if (ev == ENC_STEP_UP || ev == ENC_STEP_DOWN) {
      int dir = (ev == ENC_STEP_UP) ? 1 : -1;
      if (radio.digitSelectMode) {
        int next = (int)radio.digitPos + dir;
        uint8_t maxPos = radio.isFm ? 3 : 6;
        radio.digitPos = constrain(next, 0, maxPos);
      } else {
        uint32_t step = stepTable[constrain(radio.digitPos, 0, 6)];
        if (radio.isFm && step < 50000) step = 50000;

        int64_t nf = (int64_t)radio.freqHz + (int64_t)dir * (int64_t)step;
        if (radio.isFm) {
          radio.freqHz = constrain(nf, 64000000LL, 108000000LL);
        } else {
          radio.freqHz = constrain(nf, 150000LL, 30000000LL);
        }
        applyRadioSettings(false);
      }
    } 
    else if (ev == ENC_CLICK_1) {
      radio.digitSelectMode = false;
    } 
    else if (ev == ENC_CLICK_2) {
      modeIdx = (modeIdx + 1) % 5;
      radio.mode = modes[modeIdx];
      bool wasFm = radio.isFm;
      radio.isFm = (modeIdx == 4);

      if (radio.isFm && !wasFm) {
        radio.freqHz = 100000000;
        radio.digitPos = 2;
      } else if (!radio.isFm && wasFm) {
        radio.freqHz = 7050000;
        radio.digitPos = 4;
      }
      applyRadioSettings(true);
      uiDraw(radio, true);
      return;
    } 
    else if (ev == ENC_CLICK_3) {
      if (radio.isFm) {
        if (radio.si4732Online) {
          rx.seekStationUp();
          radio.freqHz = (uint32_t)rx.getFrequency() * 10000UL;
        }
      } else if (strcmp(radio.mode, "AM") == 0) {
        amBwIdx = (amBwIdx + 1) % 5;
        radio.bwHz = amBwValues[amBwIdx];
        if (radio.si4732Online) rx.setBandwidth(amBwCodes[amBwIdx], 1);
      } else {
        ssbBwIdx = (ssbBwIdx + 1) % 6;
        radio.bwHz = ssbBwValues[ssbBwIdx];
        if (radio.si4732Online) rx.setSSBAudioBandwidth(ssbBwCodes[ssbBwIdx]);
      }
    } 
    else if (ev == ENC_CLICK_4) {
      if (radio.isFm) {
        radio.freqHz = 100000000;
      } else {
        if (radio.freqHz < 3600000) radio.freqHz = 3650000;
        else if (radio.freqHz < 7000000) radio.freqHz = 7050000;
        else if (radio.freqHz < 14000000) radio.freqHz = 14150000;
        else radio.freqHz = 1850000;
      }
      applyRadioSettings(false);
    }

    uiDraw(radio, false);
  }

  if (now - lastPollTime > 350) {
    lastPollTime = now;
    if (radio.si4732Online) {
      rx.getCurrentReceivedSignalQuality();
      radio.snrDb = rx.getCurrentSNR();
      radio.rssiDbuv = rx.getCurrentRSSI();
      if (radio.isFm) {
        radio.stereo = rx.getCurrentPilot();
      }
    }
    int rawAdc = analogRead(BAT_ADC_PIN);
    if (rawAdc > 500) {
      radio.batVolt = (rawAdc / 4095.0f) * 3.3f * 2.0f;
    }
    uiDraw(radio, false);
  }

  if (needSave && (now - lastActionTime > 3000)) {
    needSave = false;
    prefs.putUInt("freq", radio.freqHz);
    prefs.putUChar("modeIdx", modeIdx);
  }

  delay(2);
}
