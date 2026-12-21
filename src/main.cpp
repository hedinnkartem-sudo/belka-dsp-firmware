#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <SI4735.h>
#include <patch_init.h>  // Официальный SSB-патч для SI4732/SI4735 (LSB/USB/CW)
#include "encoder.h"
#include "belka_ui.h"

#define SI4732_RESET_PIN 14
#define I2C_SDA_PIN      21
#define I2C_SCL_PIN      22
#define BAT_ADC_PIN      34

SingleEncoder enc(32, 33, 25);
SI4735 rx;
Preferences prefs;
RadioState radio;

// Шаги для 7 разрядов (0=10МГц, 1=1МГц, 2=100кГц, 3=10кГц, 4=1кГц, 5=100Гц, 6=10Гц)
const uint32_t stepTable[7] = {10000000, 1000000, 100000, 10000, 1000, 100, 10};

const char* modes[] = {"LSB", "USB", "CW", "AM", "FM"};
uint8_t modeIdx = 0;

// Полосы фильтров SSB: 0=1.2кГц, 1=2.2кГц, 2=3.0кГц, 3=4.0кГц, 4=0.5кГц, 5=1.0кГц
const uint8_t ssbBwCodes[]  = {4, 5, 0, 1, 2, 3};
const uint16_t ssbBwValues[] = {500, 1000, 1200, 2200, 3000, 4000};
uint8_t ssbBwIdx = 3; // По умолчанию 2200 Гц

// Полосы фильтров AM: 0=6кГц, 1=4кГц, 2=3кГц, 3=2кГц, 4=1кГц, 6=1.8кГц
const uint8_t amBwCodes[]  = {4, 3, 2, 1, 0};
const uint16_t amBwValues[] = {1000, 2000, 3000, 4000, 6000};
uint8_t amBwIdx = 3; // По умолчанию 4000 Гц

unsigned long lastActionTime = 0;
bool needSave = false;
unsigned long lastPollTime = 0;
uint16_t lastTunedKhz = 0;

// Загрузка SSB-патча в ОЗУ чипа SI4732 (обязательно для приёма LSB/USB/CW)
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
    // Выход из SSB в обычный FM режим
    radio.ssbLoaded = false;
    uint16_t fmFreq10k = radio.freqHz / 10000; // Например 10480 для 104.80 МГц
    if (modeChanged) {
      rx.setFM(6400, 10800, fmFreq10k, 5);
      rx.setFmBandwidth(0); // Авто полоса FM
      rx.setFmStereoOn();
    } else {
      rx.setFrequency(fmFreq10k);
    }
  } 
  else if (strcmp(radio.mode, "AM") == 0) {
    // Выход из SSB в стандартный AM (ДВ / СВ / КВ)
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
    // Режимы LSB / USB / CW через загруженный SSB-патч
    if (!radio.ssbLoaded) {
      loadSsbPatch();
      modeChanged = true;
    }

    uint16_t ssbKhz = radio.freqHz / 1000;
    int16_t bfoHz = (int16_t)(radio.freqHz % 1000);
    // 1 = LSB, 2 = USB (для CW используем LSB с узким фильтром 500 Гц)
    uint8_t ssbSideband = (strcmp(radio.mode, "USB") == 0) ? 2 : 1;

    if (modeChanged || ssbKhz != lastTunedKhz) {
      rx.setSSB(150, 30000, ssbKhz, 1, ssbSideband);
      lastTunedKhz = ssbKhz;
      if (strcmp(radio.mode, "CW") == 0) {
        rx.setSSBAudioBandwidth(4); // 500 Гц для телеграфа
        radio.bwHz = 500;
      } else {
        rx.setSSBAudioBandwidth(ssbBwCodes[ssbBwIdx]);
        radio.bwHz = ssbBwValues[ssbBwIdx];
      }
      rx.setSSBBfo(bfoHz);
    } else {
      // Плавная перестройка внутри 1 кГц с шагом 10/100 Гц без щелчков синтезатора
      rx.setSSBBfo(bfoHz);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(150);

  enc.begin();
  uiBegin();
  uiShowSplash("BELKA-DSP", "Init SI4732...");

  prefs.begin("belka", false);
  radio.freqHz = prefs.getUInt("freq", 7050000);
  modeIdx = prefs.getUChar("modeIdx", 0) % 5;
  radio.mode = modes[modeIdx];
  radio.isFm = (modeIdx == 4);
  radio.digitPos = radio.isFm ? 2 : 4; // В FM шаг 100 кГц, на КВ шаг 1 кГц

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.setClock(100000);

  int16_t i2cAddr = rx.getDeviceI2CAddress(SI4732_RESET_PIN);
  if (i2cAddr != 0) {
    radio.si4732Online = true;
    rx.setup(SI4732_RESET_PIN, 0);
    rx.setVolume(52);
    rx.setAutomaticGainControl(0, 0); // Включаем АРУ (AGC)
    applyRadioSettings(true);
  } else {
    radio.si4732Online = false;
  }

  uiDraw(radio, true);
}

void loop() {
  unsigned long now = millis();
  EncoderEvent ev = enc.update();

  if (ev != ENC_NONE) {
    lastActionTime = now;
    needSave = true;

    if (ev == ENC_HOLD_3S) {
      // Удержание 3 сек: режим выбора разряда
      radio.digitSelectMode = !radio.digitSelectMode;
    } 
    else if (ev == ENC_STEP_UP || ev == ENC_STEP_DOWN) {
      int dir = (ev == ENC_STEP_UP) ? 1 : -1;
      if (radio.digitSelectMode) {
        int next = (int)radio.digitPos + dir;
        uint8_t maxPos = radio.isFm ? 3 : 6; // В FM шаг до 50/100 кГц
        radio.digitPos = constrain(next, 0, maxPos);
      } else {
        uint32_t step = stepTable[constrain(radio.digitPos, 0, 6)];
        if (radio.isFm && step < 50000) step = 50000; // Минимальный шаг FM = 50 кГц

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
      // 1 клик: подтвердить выбор разряда
      radio.digitSelectMode = false;
    } 
    else if (ev == ENC_CLICK_2) {
      // 2 клика: переключение LSB -> USB -> CW -> AM -> FM
      modeIdx = (modeIdx + 1) % 5;
      radio.mode = modes[modeIdx];
      bool wasFm = radio.isFm;
      radio.isFm = (modeIdx == 4);

      if (radio.isFm && !wasFm) {
        radio.freqHz = 100000000; // 100.00 МГц
        radio.digitPos = 2;       // Шаг 100 кГц
      } else if (!radio.isFm && wasFm) {
        radio.freqHz = 7050000;   // 7.050.00 МГц
        radio.digitPos = 4;       // Шаг 1 кГц
      }
      applyRadioSettings(true);
      uiDraw(radio, true);
      return;
    } 
    else if (ev == ENC_CLICK_3) {
      // 3 клика: смена полосы фильтра (на КВ/СВ) или автопоиск станции вверх (в FM)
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
      // 4 клика: быстрый переход по любительским диапазонам (КВ) или 100 МГц (FM)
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

  // Опрос S-метра / SNR и батареи каждые 350 мс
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

  // Отложенное сохранение в энергонезависимую память
  if (needSave && (now - lastActionTime > 3000)) {
    needSave = false;
    prefs.putUInt("freq", radio.freqHz);
    prefs.putUChar("modeIdx", modeIdx);
  }

  delay(2);
}
