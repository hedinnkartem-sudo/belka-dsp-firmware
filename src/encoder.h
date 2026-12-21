#pragma once
#include <Arduino.h>

enum EncoderEvent {
  ENC_NONE = 0,
  ENC_STEP_UP,
  ENC_STEP_DOWN,
  ENC_CLICK_1,
  ENC_CLICK_2,
  ENC_CLICK_3,
  ENC_CLICK_4,
  ENC_HOLD_3S
};

class SingleEncoder {
  uint8_t pinA, pinB, pinBtn;
  int lastA = HIGH;
  bool btnState = HIGH;
  unsigned long pressTime = 0;
  unsigned long lastReleaseTime = 0;
  uint8_t clickCount = 0;
  bool holdTriggered = false;

public:
  SingleEncoder(uint8_t a, uint8_t b, uint8_t btn) : pinA(a), pinB(b), pinBtn(btn) {}

  void begin() {
    pinMode(pinA, INPUT_PULLUP);
    pinMode(pinB, INPUT_PULLUP);
    pinMode(pinBtn, INPUT_PULLUP);
    lastA = digitalRead(pinA);
  }

  EncoderEvent update() {
    int curA = digitalRead(pinA);
    if (curA != lastA && curA == LOW) {
      lastA = curA;
      return (digitalRead(pinB) == HIGH) ? ENC_STEP_UP : ENC_STEP_DOWN;
    }
    lastA = curA;

    bool curBtn = digitalRead(pinBtn);
    unsigned long now = millis();

    if (curBtn == LOW && btnState == HIGH) {
      pressTime = now;
      holdTriggered = false;
    }

    if (curBtn == LOW && !holdTriggered && (now - pressTime >= 3000)) {
      holdTriggered = true;
      clickCount = 0;
      btnState = curBtn;
      return ENC_HOLD_3S;
    }

    if (curBtn == HIGH && btnState == LOW) {
      if (!holdTriggered && (now - pressTime > 40)) {
        clickCount++;
        lastReleaseTime = now;
      }
    }
    btnState = curBtn;

    if (clickCount > 0 && (now - lastReleaseTime > 350)) {
      uint8_t c = clickCount;
      clickCount = 0;
      if (c == 1) return ENC_CLICK_1;
      if (c == 2) return ENC_CLICK_2;
      if (c == 3) return ENC_CLICK_3;
      if (c >= 4) return ENC_CLICK_4;
    }

    return ENC_NONE;
  }
};
