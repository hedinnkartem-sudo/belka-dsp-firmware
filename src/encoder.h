#pragma once
#include <Arduino.h>

enum EncoderEvent {
  ENC_NONE = 0,
  ENC_STEP_UP,
  ENC_STEP_DOWN,
  ENC_PRESS_UP,
  ENC_PRESS_DOWN,
  ENC_CLICK_1,
  ENC_CLICK_2,
  ENC_HOLD_2S
};

class SingleEncoder {
  uint8_t pinA, pinB, pinBtn;
  int lastA = HIGH;
  bool btnState = HIGH;
  unsigned long pressTime = 0;
  unsigned long lastReleaseTime = 0;
  uint8_t clickCount = 0;
  bool actionTriggered = false;

public:
  SingleEncoder(uint8_t a, uint8_t b, uint8_t btn) : pinA(a), pinB(b), pinBtn(btn) {}

  void begin() {
    pinMode(pinA, INPUT_PULLUP);
    pinMode(pinB, INPUT_PULLUP);
    pinMode(pinBtn, INPUT_PULLUP);
    lastA = digitalRead(pinA);
  }

  EncoderEvent update() {
    unsigned long now = millis();
    bool curBtn = digitalRead(pinBtn);

    int curA = digitalRead(pinA);
    if (curA != lastA && curA == LOW) {
      lastA = curA;
      bool dirUp = (digitalRead(pinB) == HIGH);
      if (curBtn == LOW) {
        actionTriggered = true;
        clickCount = 0;
        return dirUp ? ENC_PRESS_UP : ENC_PRESS_DOWN;
      }
      return dirUp ? ENC_STEP_UP : ENC_STEP_DOWN;
    }
    lastA = curA;

    if (curBtn == LOW && btnState == HIGH) {
      pressTime = now;
      actionTriggered = false;
    }

    if (curBtn == LOW && !actionTriggered && (now - pressTime >= 2000)) {
      actionTriggered = true;
      clickCount = 0;
      btnState = curBtn;
      return ENC_HOLD_2S;
    }

    if (curBtn == HIGH && btnState == LOW) {
      if (!actionTriggered && (now - pressTime > 35)) {
        clickCount++;
        lastReleaseTime = now;
      }
    }
    btnState = curBtn;

    if (clickCount > 0 && (now - lastReleaseTime > 260)) {
      uint8_t c = clickCount;
      clickCount = 0;
      return (c == 1) ? ENC_CLICK_1 : ENC_CLICK_2;
    }

    return ENC_NONE;
  }
};
