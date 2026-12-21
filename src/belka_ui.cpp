#include "belka_ui.h"
#include <LovyanGFX.hpp>

class LGFX_ATS_Mini : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 _panel_instance;
  lgfx::Bus_Parallel8 _bus_instance;
  lgfx::Light_PWM _light_instance;

public:
  LGFX_ATS_Mini(void) {
    {
      auto cfg = _bus_instance.config();
      cfg.freq_write = 16000000;
      cfg.pin_wr = 8;
      cfg.pin_rd = 9;
      cfg.pin_rs = 7;
      cfg.pin_d0 = 39;
      cfg.pin_d1 = 40;
      cfg.pin_d2 = 41;
      cfg.pin_d3 = 42;
      cfg.pin_d4 = 45;
      cfg.pin_d5 = 46;
      cfg.pin_d6 = 47;
      cfg.pin_d7 = 48;
      _bus_instance.config(cfg);
      _panel_instance.setBus(&_bus_instance);
    }
    {
      auto cfg = _panel_instance.config();
      cfg.pin_cs = 6;
      cfg.pin_rst = 5;
      cfg.pin_busy = -1;
      cfg.panel_width = 170;
      cfg.panel_height = 320;
      cfg.offset_x = 35;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits = 1;
      cfg.readable = false;
      cfg.invert = true;
      cfg.rgb_order = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;
      _panel_instance.config(cfg);
    }
    {
      auto cfg = _light_instance.config();
      cfg.pin_bl = 38;
      cfg.invert = false;
      cfg.freq = 44100;
      cfg.pwm_channel = 7;
      _light_instance.config(cfg);
      _panel_instance.setLight(&_light_instance);
    }
    setPanel(&_panel_instance);
  }
};

static LGFX_ATS_Mini lcd;

// Аутентичная палитра матричного ЖКИ Belka-DX с бело-лунной подсветкой
static const uint16_t LCD_BG    = 0xBDD7; // Светлый бело-лунный/голубоватый фон ЖКИ Белки
static const uint16_t LCD_FG    = 0x10A3; // Контрастные тёмные символы
static const uint16_t LCD_GHOST = 0xAD55; // Мягкий тон для рамок и шкалы

// Отрисовка округлых цифр в стиле оригинального матричного дисплея «Белки»
static void drawBelkaRoundedDigit(int x, int y, int w, int h, int t, int digit, uint16_t fg, uint16_t bg) {
  if (digit < 0 || digit > 9) return;
  int r = w / 2;
  int midY = y + h / 2;

  switch (digit) {
    case 0:
      lcd.fillRoundRect(x, y, w, h, r, fg);
      lcd.fillRoundRect(x + t, y + t, w - 2 * t, h - 2 * t, r - t, bg);
      break;

    case 1: {
      int cx = x + w / 2 + 2;
      lcd.fillRoundRect(cx - t / 2, y, t, h, t / 2, fg);
      lcd.fillRoundRect(x + 4, y + 4, w / 2, t, t / 2, fg);
      lcd.fillRoundRect(x + 4, y + h - t, w - 8, t, t / 2, fg);
      break;
    }

    case 2:
      lcd.fillRoundRect(x, y, w, h / 2 + t / 2, r, fg);
      lcd.fillRoundRect(x + t, y + t, w - 2 * t, h / 2 - t, r - t, bg);
      lcd.fillRect(x, y + t + 4, w - t, h / 2 - t - 2, bg);
      // Нижняя диагональ-дуга и основание
      lcd.fillRoundRect(x, midY - t / 2, w, h / 2 + t / 2, r, fg);
      lcd.fillRoundRect(x + t, midY + t / 2, w - t, h / 2 - t, r - t, bg);
      lcd.fillRect(x + t, midY + t / 2, w - t, h / 2 - t, bg);
      lcd.fillRoundRect(x, y + h - t, w, t, t / 2, fg);
      break;

    case 3:
      lcd.fillRoundRect(x, y, w, h / 2 + t / 2, r, fg);
      lcd.fillRoundRect(x + t, y + t, w - 2 * t, h / 2 - t, r - t, bg);
      lcd.fillRoundRect(x, midY - t / 2, w, h / 2 + t / 2, r, fg);
      lcd.fillRoundRect(x + t, midY + t / 2, w - 2 * t, h / 2 - t, r - t, bg);
      lcd.fillRect(x, y + t + 2, w / 2, h - 2 * t - 4, bg);
      lcd.fillRoundRect(x + 6, midY - t / 2, w - 10, t, t / 2, fg);
      break;

    case 4:
      lcd.fillRoundRect(x + w - t - 2, y, t, h, t / 2, fg);
      lcd.fillRoundRect(x, y, t, h / 2 + t, t / 2, fg);
      lcd.fillRoundRect(x, midY + 2, w, t, t / 2, fg);
      break;

    case 5:
      lcd.fillRoundRect(x, y, w, t, t / 2, fg);
      lcd.fillRoundRect(x, y, t, h / 2 + t / 2, t / 2, fg);
      lcd.fillRoundRect(x, midY - t / 2, w, h / 2 + t / 2, r, fg);
      lcd.fillRoundRect(x + t, midY + t / 2, w - 2 * t, h / 2 - t, r - t, bg);
      lcd.fillRect(x, midY + t + 2, w / 2, h / 2 - 2 * t - 2, bg);
      break;

    case 6:
      lcd.fillRoundRect(x, y, w, h, r, fg);
      lcd.fillRoundRect(x + t, y + t, w - 2 * t, h - 2 * t, r - t, bg);
      lcd.fillRect(x + t, y + t + 2, w - t, h / 2 - t - 2, bg);
      lcd.fillRoundRect(x, midY - t / 2, w, h / 2 + t / 2, r, fg);
      lcd.fillRoundRect(x + t, midY + t / 2, w - 2 * t, h / 2 - t, r - t, bg);
      break;

    case 7:
      lcd.fillRoundRect(x, y, w, t, t / 2, fg);
      lcd.fillRoundRect(x + w - t, y, t, h / 2, t / 2, fg);
      lcd.fillRoundRect(x + w / 2 - t / 2, midY - 4, t, h / 2 + 4, t / 2, fg);
      break;

    case 8:
      lcd.fillRoundRect(x, y, w, h / 2 + t / 2, r, fg);
      lcd.fillRoundRect(x + t, y + t, w - 2 * t, h / 2 - t, r - t, bg);
      lcd.fillRoundRect(x, midY - t / 2, w, h / 2 + t / 2, r, fg);
      lcd.fillRoundRect(x + t, midY + t / 2, w - 2 * t, h / 2 - t, r - t, bg);
      break;

    case 9:
      lcd.fillRoundRect(x, y, w, h, r, fg);
      lcd.fillRoundRect(x + t, y + t, w - 2 * t, h - 2 * t, r - t, bg);
      lcd.fillRect(x, midY + 2, w - t, h / 2 - t - 2, bg);
      lcd.fillRoundRect(x, y, w, h / 2 + t / 2, r, fg);
      lcd.fillRoundRect(x + t, y + t, w - 2 * t, h / 2 - t, r - t, bg);
      break;
  }
}

static void drawTopBar(const RadioState& st) {
  lcd.setTextSize(2);
  lcd.fillRoundRect(8, 6, 52, 24, 5, LCD_FG);
  lcd.setTextColor(LCD_BG, LCD_FG);
  lcd.setCursor(14, 10);
  lcd.print(st.mode);

  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setCursor(68, 10);
  if (st.isFm) {
    lcd.print(st.stereo ? "STEREO" : "MONO  ");
  } else {
    if (st.bwHz >= 1000) lcd.printf("BW:%.1fk", st.bwHz / 1000.0f);
    else lcd.printf("BW:%d", st.bwHz);
  }

  lcd.setCursor(166, 10);
  lcd.printf("V:%02d", st.volume);

  lcd.setCursor(232, 10);
  lcd.printf("%.1fV", st.batVolt);
  lcd.drawRoundRect(290, 9, 22, 16, 3, LCD_FG);
  lcd.fillRect(312, 13, 3, 8, LCD_FG);
  int batFill = map(constrain((int)(st.batVolt * 100), 330, 420), 330, 420, 2, 18);
  lcd.fillRoundRect(292, 11, batFill, 12, 2, LCD_FG);

  lcd.drawFastHLine(8, 34, 304, LCD_FG);
}

static void drawFreqArea(const RadioState& st) {
  int digits[7];
  if (st.isFm) {
    uint32_t f10k = st.freqHz / 10000;
    digits[0] = (f10k >= 10000) ? (f10k / 10000) % 10 : 10;
    digits[1] = (f10k / 1000) % 10;
    digits[2] = (f10k / 100) % 10;
    digits[3] = (f10k / 10) % 10;
    digits[4] = f10k % 10;
    digits[5] = 10;
    digits[6] = 10;
  } else {
    uint32_t f10 = st.freqHz / 10;
    digits[0] = (f10 >= 1000000) ? (f10 / 1000000) % 10 : 10;
    digits[1] = (f10 / 100000) % 10;
    digits[2] = (f10 / 10000) % 10;
    digits[3] = (f10 / 1000) % 10;
    digits[4] = (f10 / 100) % 10;
    digits[5] = (f10 / 10) % 10;
    digits[6] = f10 % 10;
  }

  int startX = 12, topY = 44, dW = 30, dH = 56, thick = 6, gap = 7;
  int xPos[7];
  int curX = startX;

  for (int i = 0; i < 7; i++) {
    xPos[i] = curX;
    if (!st.isFm || i < 5) {
      drawBelkaRoundedDigit(curX, topY, dW, dH, thick, digits[i], LCD_FG, LCD_BG);
    }
    curX += dW + gap;
    if (!st.isFm && (i == 1 || i == 4)) {
      lcd.fillCircle(curX - 2, topY + dH - 4, 3, LCD_FG);
      curX += 8;
    }
    if (st.isFm && i == 2) {
      lcd.fillCircle(curX - 2, topY + dH - 4, 3, LCD_FG);
      curX += 8;
    }
  }

  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setTextSize(2);
  if (st.isFm) {
    lcd.setCursor(215, 82);
    lcd.print("MHz");
  } else {
    lcd.setCursor(280, 82);
    lcd.print("kHz");
  }

  // Округлый маркер активного разряда под цифрой
  int sel = constrain(st.digitPos, 0, st.isFm ? 4 : 6);
  int cx = xPos[sel];
  if (st.digitSelectMode) {
    lcd.fillRoundRect(cx, topY + dH + 5, dW, 6, 3, LCD_FG);
  } else {
    lcd.fillRoundRect(cx + 4, topY + dH + 6, dW - 8, 3, 2, LCD_FG);
  }
}

static void drawBottomMeter(const RadioState& st) {
  lcd.drawFastHLine(8, 122, 304, LCD_FG);
  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setTextSize(2);
  lcd.setCursor(8, 128);
  lcd.printf("SNR:%2ddB", st.snrDb);

  lcd.setCursor(135, 128);
  if (st.agcAtt == 0) lcd.print("AGC:ON ");
  else lcd.printf("ATT:%2ddB", st.agcAtt);

  lcd.setCursor(245, 128);
  lcd.printf("%2ddBu", st.rssiDbuv);

  int barX = 8, barY = 150, totalSegs = 30;
  int activeSegs = map(constrain(st.snrDb, 0, 45), 0, 45, 0, totalSegs);
  for (int i = 0; i < totalSegs; i++) {
    int sx = barX + i * 10;
    if (i < activeSegs) lcd.fillRoundRect(sx, barY, 7, 12, 2, LCD_FG);
    else lcd.drawRoundRect(sx, barY, 7, 12, 2, LCD_GHOST);
  }
}

static void drawMenuOverlay(const RadioState& st) {
  int bx = 18, by = 38, bw = 284, bh = 118;
  lcd.fillRoundRect(bx, by, bw, bh, 8, LCD_BG);
  lcd.drawRoundRect(bx, by, bw, bh, 8, LCD_FG);
  lcd.drawRoundRect(bx + 2, by + 2, bw - 4, bh - 4, 6, LCD_FG);

  const char* titles[MENU_COUNT] = {
    "VOLUME", "STEP DIGIT", "MODE", "FILTER BW", "AGC / ATT", "SSB BFO"
  };

  char valBuf[24];
  switch (st.menuIndex) {
    case MENU_VOL:  snprintf(valBuf, sizeof(valBuf), "%d / 63", st.volume); break;
    case MENU_STEP: {
      const char* stepsFm[] = {"10MHz", "1MHz", "100kHz", "10kHz", "1kHz"};
      const char* stepsAm[] = {"10MHz", "1MHz", "100kHz", "10kHz", "1kHz", "100Hz", "10Hz"};
      snprintf(valBuf, sizeof(valBuf), "%s", st.isFm ? stepsFm[constrain(st.digitPos,0,4)] : stepsAm[constrain(st.digitPos,0,6)]);
      break;
    }
    case MENU_MODE: snprintf(valBuf, sizeof(valBuf), "%s", st.mode); break;
    case MENU_BW:
      if (st.isFm) snprintf(valBuf, sizeof(valBuf), "SEEK UP >>");
      else snprintf(valBuf, sizeof(valBuf), "%d Hz", st.bwHz);
      break;
    case MENU_AGC:
      if (st.agcAtt == 0) snprintf(valBuf, sizeof(valBuf), "AGC AUTO");
      else snprintf(valBuf, sizeof(valBuf), "ATT -%d dB", st.agcAtt);
      break;
    case MENU_BFO:  snprintf(valBuf, sizeof(valBuf), "%+d Hz", st.bfoHz); break;
  }

  lcd.setTextSize(2);
  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setCursor(bx + 14, by + 12);
  lcd.printf("< %s >", titles[st.menuIndex]);

  if (st.menuEditing) {
    lcd.fillRoundRect(bx + 14, by + 44, bw - 28, 36, 6, LCD_FG);
    lcd.setTextColor(LCD_BG, LCD_FG);
  } else {
    lcd.drawRoundRect(bx + 14, by + 44, bw - 28, 36, 6, LCD_FG);
    lcd.setTextColor(LCD_FG, LCD_BG);
  }
  lcd.setTextSize(3);
  lcd.setCursor(bx + 26, by + 51);
  lcd.print(valBuf);

  lcd.setTextSize(1);
  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setCursor(bx + 14, by + 94);
  lcd.print(st.menuEditing ? "ROTATE: CHANGE   1-CLICK: OK" : "ROTATE: SELECT   1-CLICK: EDIT   HOLD: EXIT");
}

static void drawVolPopup(const RadioState& st) {
  int bx = 50, by = 56, bw = 220, bh = 58;
  lcd.fillRoundRect(bx, by, bw, bh, 8, LCD_BG);
  lcd.drawRoundRect(bx, by, bw, bh, 8, LCD_FG);
  lcd.drawRoundRect(bx + 2, by + 2, bw - 4, bh - 4, 6, LCD_FG);
  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setTextSize(2);
  lcd.setCursor(bx + 16, by + 10);
  lcd.printf("VOLUME: %2d / 63", st.volume);
  int w = map(st.volume, 0, 63, 0, bw - 32);
  lcd.drawRoundRect(bx + 16, by + 34, bw - 32, 12, 4, LCD_FG);
  lcd.fillRoundRect(bx + 16, by + 34, w, 12, 4, LCD_FG);
}

void uiBegin() {
  pinMode(38, OUTPUT);
  digitalWrite(38, HIGH);
  lcd.init();
  lcd.setRotation(1);
  lcd.setBrightness(220);
  lcd.fillScreen(LCD_BG);
}

void uiShowSplash(const char* title, const char* subtitle) {
  lcd.fillScreen(LCD_BG);
  lcd.drawRoundRect(8, 8, 304, 154, 8, LCD_FG);
  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setTextSize(3);
  lcd.setCursor(45, 48);
  lcd.print(title);
  lcd.setTextSize(2);
  lcd.setCursor(45, 95);
  lcd.print(subtitle);
}

void uiDraw(const RadioState& st, bool forceFull) {
  lcd.startWrite();
  lcd.fillScreen(LCD_BG);
  drawTopBar(st);
  drawFreqArea(st);
  drawBottomMeter(st);

  if (st.menuOpen) {
    drawMenuOverlay(st);
  } else if (millis() < st.volPopupUntil) {
    drawVolPopup(st);
  }
  lcd.endWrite();
}
