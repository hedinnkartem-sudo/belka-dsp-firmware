#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <SI4735.h>
#include <patch_init.h>
#include "encoder.h"
#include "belka_ui.h"

#define PIN_POWER_ON   15
#define PIN_AMP_EN     10
#define PIN_MUTE       3
#define PIN_SI_RESET   16
#define PIN_I2C_SDA    18
#define PIN_I2C_SCL    17
#define PIN_ENC_A      2
#define PIN_ENC_B      1
#define PIN_ENC_BTN    21
#define PIN_BAT_ADC    4

SingleEncoder enc(PIN_ENC_A, PIN_ENC_B, PIN_ENC_BTN);
SI4735 rx;
Preferences prefs;
RadioState radio;

const uint32_t stepAm[] = {10000000, 1000000, 100000, 10000, 1000, 100, 10};
const uint32_t stepFm[] = {10000000, 1000000, 100000, 10000, 1000};
const char* modes[] = {"LSB", "USB", "CW", "AM", "FM"};
uint8_t modeIdx = 0;

const uint16_t ssbBwVals[]  = {500, 1000, 1200, 2200, 3000, 4000};
const uint8_t  ssbBwCodes[] = {4, 5, 0, 1, 2, 3};
uint8_t ssbBwIdx = 4;

const uint16_t amBwVals[]   = {1000, 1800, 2000, 2500, 3000, 4000, 6000};
const uint8_t  amBwCodes[]  = {4, 5, 3, 6, 2, 1, 0};
uint8_t amBwIdx = 4;

bool needSave = false;
uint32_t lastChangeMs = 0;

void setAmpState(bool active) {
  // На ATS-Mini V4 усилитель динамика включается по HIGH на GPIO 10, а MUTE снимается по HIGH на GPIO 3
  digitalWrite(PIN_AMP_EN, active ? HIGH : LOW);
  digitalWrite(PIN_MUTE, active ? HIGH : LOW);
}

void applyVolume() {
  if (!radio.si4732Online) return;
  if (radio.volume == 0) {
    rx.setHardwareAudioMute(true);
    setAmpState(false);
  } else {
    rx.setHardwareAudioMute(false);
    setAmpState(true);
    rx.setVolume(radio.volume);
  }
}

void applyAgc() {
  if (!radio.si4732Online) return;
  if (radio.agcAtt == 0) {
    rx.setAutomaticGainControl(0, 0);
  } else {
    rx.setAutomaticGainControl(1, radio.agcAtt);
  }
}

void loadSsbPatch() {
  if (!radio.si4732Online || radio.ssbLoaded) return;
  uiShowSplash("BELKA-DSP", "Loading SSB patch...");
  rx.setI2CFastModeCustom(400000);
  rx.loadPatch(ssb_patch_content, sizeof(ssb_patch_content));
  rx.setI2CStandardMode();
  radio.ssbLoaded = true;
}

void applyRadioSettings(bool fullReset = false) {
  if (!radio.si4732Online) return;

  if (modeIdx == 4) { // FM
    radio.isFm = true;
    radio.ssbLoaded = false;
    radio.freqHz = constrain(radio.freqHz, 64000000UL, 108000000UL);
    if (fullReset) {
      rx.setFM(6400, 10800, radio.freqHz / 10000, 10);
      rx.setFmStereoOn();
    } else {
      rx.setFrequency(radio.freqHz / 10000);
    }
  } else if (modeIdx == 3) { // AM
    radio.isFm = false;
    radio.ssbLoaded = false;
    radio.freqHz = constrain(radio.freqHz, 150000UL, 30000000UL);
    if (fullReset) {
      rx.setAM(150, 30000, radio.freqHz / 1000, 1);
      rx.setBandwidth(amBwCodes[amBwIdx], 1);
    } else {
      rx.setFrequency(radio.freqHz / 1000);
    }
  } else { // LSB / USB / CW
    radio.isFm = false;
    radio.freqHz = constrain(radio.freqHz, 150000UL, 30000000UL);
    uint8_t usblsb = (modeIdx == 1) ? 2 : 1;
    if (!radio.ssbLoaded) {
      loadSsbPatch();
      rx.setSSB(150, 30000, radio.freqHz / 1000, 1, usblsb);
      rx.setSSBAudioBandwidth(ssbBwCodes[ssbBwIdx]);
      rx.setSBBSidebandCutoffFilter((ssbBwVals[ssbBwIdx] >= 3000) ? 1 : 0);
      rx.setSSBDspAfc(0);
      rx.setSSBAvcDivider(3);
    } else if (fullReset) {
      rx.setSSB(150, 30000, radio.freqHz / 1000, 1, usblsb);
      rx.setSSBAudioBandwidth(ssbBwCodes[ssbBwIdx]);
    } else {
      rx.setFrequency(radio.freqHz / 1000);
    }
    int16_t fineOffset = (int16_t)(radio.freqHz % 1000) + radio.bfoHz;
    rx.setSSBBfo(fineOffset);
  }

  applyAgc();
  applyVolume();
}

void changeMenuValue(int dir) {
  switch (radio.menuIndex) {
    case MENU_VOL:
      radio.volume = constrain((int)radio.volume + dir * 2, 0, 63);
      applyVolume();
      break;
    case MENU_STEP:
      radio.digitPos = constrain((int)radio.digitPos + dir, 0, radio.isFm ? 4 : 6);
      break;
    case MENU_MODE:
      modeIdx = (modeIdx + 5 + dir) % 5;
      radio.mode = modes[modeIdx];
      if (modeIdx == 4) {
        if (radio.freqHz < 64000000UL) radio.freqHz = 100000000UL;
        radio.digitPos = 2;
      } else {
        if (radio.freqHz > 30000000UL) radio.freqHz = 7050000UL;
        radio.digitPos = 3;
      }
      applyRadioSettings(true);
      break;
    case MENU_BW:
      if (radio.isFm) {
        if (radio.si4732Online) {
          if (dir > 0) rx.seekStationUp();
          else rx.seekStationDown();
          radio.freqHz = (uint32_t)rx.getFrequency() * 10000UL;
          applyVolume();
        }
      } else if (modeIdx == 3) {
        amBwIdx = (amBwIdx + 7 + dir) % 7;
        radio.bwHz = amBwVals[amBwIdx];
        if (radio.si4732Online) rx.setBandwidth(amBwCodes[amBwIdx], 1);
      } else {
        ssbBwIdx = (ssbBwIdx + 6 + dir) % 6;
        radio.bwHz = ssbBwVals[ssbBwIdx];
        if (radio.si4732Online) rx.setSSBAudioBandwidth(ssbBwCodes[ssbBwIdx]);
      }
      break;
    case MENU_AGC:
      radio.agcAtt = constrain((int)radio.agcAtt + dir * 2, 0, 26);
      applyAgc();
      break;
    case MENU_BFO:
      radio.bfoHz = constrain((int)radio.bfoHz + dir * 10, -990, 990);
      applyRadioSettings(false);
      break;
  }
}

void setup() {
  pinMode(PIN_POWER_ON, OUTPUT);
  digitalWrite(PIN_POWER_ON, HIGH);
  pinMode(PIN_AMP_EN, OUTPUT);
  pinMode(PIN_MUTE, OUTPUT);
  setAmpState(true);

  Serial.begin(115200);
  enc.begin();
  uiBegin();
  uiShowSplash("BELKA-DSP", "ATS-Mini V4");
  delay(400);

  prefs.begin("belka_s3", false);
  radio.freqHz = prefs.getUInt("freq", 100000000UL); // Старт на FM 100.00 МГц для проверки звука
  modeIdx = prefs.getUChar("mode", 4) % 5;           // По умолчанию FM
  radio.volume = prefs.getUChar("vol", 58);          // Высокая громкость по умолчанию
  radio.mode = modes[modeIdx];
  radio.isFm = (modeIdx == 4);
  radio.digitPos = radio.isFm ? 2 : 3;

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  int16_t addr = rx.getDeviceI2CAddress(PIN_SI_RESET);
  if (addr != 0) {
    // Явно задаём аналоговый аудиовыход LOUT/ROUT (SI473X_ANALOG_AUDIO = 0x05)
    rx.setup(PIN_SI_RESET, -1, 1, SI473X_ANALOG_AUDIO);
    radio.si4732Online = true;
    applyRadioSettings(true);
  }

  uiDraw(radio, true);
}

void loop() {
  EncoderEvent ev = enc.update();
  bool dirty = false;

  if (ev != ENC_NONE) {
    needSave = true;
    lastChangeMs = millis();

    if (ev == ENC_PRESS_UP || ev == ENC_PRESS_DOWN) {
      int dir = (ev == ENC_PRESS_UP) ? 1 : -1;
      radio.volume = constrain((int)radio.volume + dir * 2, 0, 63);
      radio.volPopupUntil = millis() + 1500;
      applyVolume();
      dirty = true;
    }
    else if (ev == ENC_HOLD_2S) {
      if (radio.menuOpen) {
        radio.menuOpen = false;
        radio.menuEditing = false;
      } else {
        radio.digitSelectMode = !radio.digitSelectMode;
      }
      dirty = true;
    }
    else if (ev == ENC_CLICK_1) {
      if (radio.digitSelectMode) {
        radio.digitSelectMode = false;
      } else if (!radio.menuOpen) {
        radio.menuOpen = true;
        radio.menuEditing = false;
      } else {
        radio.menuEditing = !radio.menuEditing;
      }
      dirty = true;
    }
    else if (ev == ENC_CLICK_2) {
      radio.menuOpen = false;
      radio.menuEditing = false;
      radio.digitSelectMode = false;
      dirty = true;
    }
    else if (ev == ENC_STEP_UP || ev == ENC_STEP_DOWN) {
      int dir = (ev == ENC_STEP_UP) ? 1 : -1;

      if (radio.menuOpen) {
        if (radio.menuEditing) changeMenuValue(dir);
        else radio.menuIndex = (radio.menuIndex + MENU_COUNT + dir) % MENU_COUNT;
      } else if (radio.digitSelectMode) {
        radio.digitPos = constrain((int)radio.digitPos + dir, 0, radio.isFm ? 4 : 6);
      } else {
        if (radio.isFm) {
          uint32_t step = stepFm[constrain(radio.digitPos, 0, 4)];
          radio.freqHz = constrain((int64_t)radio.freqHz + (int64_t)dir * step, 64000000LL, 108000000LL);
        } else {
          uint32_t step = stepAm[constrain(radio.digitPos, 0, 6)];
          radio.freqHz = constrain((int64_t)radio.freqHz + (int64_t)dir * step, 150000LL, 30000000LL);
        }
        applyRadioSettings(false);
      }
      dirty = true;
    }
  }

  static uint32_t lastPoll = 0;
  if (millis() - lastPoll >= 300) {
    lastPoll = millis();
    if (radio.si4732Online) {
      rx.getCurrentReceivedSignalQuality();
      radio.snrDb = rx.getCurrentSNR();
      radio.rssiDbuv = rx.getCurrentRSSI();
      if (radio.isFm) radio.stereo = rx.getCurrentPilot();
    }
    int raw = analogRead(PIN_BAT_ADC);
    if (raw > 500) radio.batVolt = (raw / 4095.0f) * 3.3f * 2.0f;
    dirty = true;
  }

  if (needSave && (millis() - lastChangeMs > 3000)) {
    prefs.putUInt("freq", radio.freqHz);
    prefs.putUChar("mode", modeIdx);
    prefs.putUChar("vol", radio.volume);
    needSave = false;
  }

  if (dirty) uiDraw(radio, false);
  delay(2);
}
