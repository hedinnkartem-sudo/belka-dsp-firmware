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

// Фирменная палитра ЖКИ приёмника «Белка»
static const uint16_t LCD_BG    = 0xA6D2; // Светло-зелёный фон рефлективного ЖКИ
static const uint16_t LCD_FG    = 0x10A2; // Глубокий тёмно-серый/чёрный сегмент
static const uint16_t LCD_GHOST = 0x9650; // Еле заметная подложка неактивных сегментов

static RadioState prevSt;
static bool firstDraw = true;

static void draw7SegDigit(int x, int y, int w, int h, int thick, int digit, uint16_t fg, uint16_t ghost) {
  static const uint8_t segMap[11] = {
    0b00111111, // 0
    0b00000110, // 1
    0b01011011, // 2
    0b01001111, // 3
    0b01100110, // 4
    0b01101101, // 5
    0b01111101, // 6
    0b00000111, // 7
    0b01111111, // 8
    0b01101111, // 9
    0b00000000  // 10 (пусто)
  };
  uint8_t mask = (digit >= 0 && digit <= 10) ? segMap[digit] : 0;
  int halfH = h / 2;

  lcd.fillRoundRect(x + thick, y, w - 2 * thick, thick, 2, (mask & 0x01) ? fg : ghost);
  lcd.fillRoundRect(x + w - thick, y + thick, thick, halfH - thick - 1, 2, (mask & 0x02) ? fg : ghost);
  lcd.fillRoundRect(x + w - thick, y + halfH + 1, thick, halfH - thick - 1, 2, (mask & 0x04) ? fg : ghost);
  lcd.fillRoundRect(x + thick, y + h - thick, w - 2 * thick, thick, 2, (mask & 0x08) ? fg : ghost);
  lcd.fillRoundRect(x, y + halfH + 1, thick, halfH - thick - 1, 2, (mask & 0x10) ? fg : ghost);
  lcd.fillRoundRect(x, y + thick, thick, halfH - thick - 1, 2, (mask & 0x20) ? fg : ghost);
  lcd.fillRoundRect(x + thick, y + halfH - thick / 2, w - 2 * thick, thick, 2, (mask & 0x40) ? fg : ghost);
}

static void drawTopBar(const RadioState& st) {
  lcd.fillRect(0, 0, 320, 34, LCD_BG);
  lcd.setTextSize(2);

  // Плашка модуляции в стиле «Белки»
  lcd.fillRoundRect(8, 6, 54, 24, 3, LCD_FG);
  lcd.setTextColor(LCD_BG, LCD_FG);
  lcd.setCursor(15, 10);
  lcd.print(st.mode);

  // Полоса фильтра / Stereo
  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setCursor(72, 10);
  if (st.isFm) {
    lcd.print(st.stereo ? "STEREO" : "MONO  ");
  } else {
    if (st.bwHz >= 1000) {
      lcd.printf("BW %.1fk", st.bwHz / 1000.0f);
    } else {
      lcd.printf("BW %dHz", st.bwHz);
    }
  }

  // Вольтметр батареи + иконка АКБ
  lcd.setCursor(220, 10);
  lcd.printf("%.2fV", st.batVolt);
  lcd.drawRect(290, 9, 22, 16, LCD_FG);
  lcd.fillRect(312, 13, 3, 8, LCD_FG);
  int batFill = map(constrain((int)(st.batVolt * 100), 330, 420), 330, 420, 2, 18);
  lcd.fillRect(292, 11, batFill, 12, LCD_FG);

  lcd.drawFastHLine(8, 34, 304, LCD_FG);
  lcd.drawFastHLine(8, 35, 304, LCD_FG);
}

static void drawFreqArea(const RadioState& st) {
  lcd.fillRect(0, 38, 320, 82, LCD_BG);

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

  int startX = 12;
  int topY = 44;
  int dW = 30;
  int dH = 56;
  int thick = 5;
  int gap = 7;

  int xPos[7];
  int curX = startX;

  for (int i = 0; i < 7; i++) {
    xPos[i] = curX;
    if (!st.isFm || i < 5) {
      draw7SegDigit(curX, topY, dW, dH, thick, digits[i], LCD_FG, LCD_GHOST);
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

  // Подпись единиц измерения (kHz / MHz)
  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setTextSize(2);
  if (st.isFm) {
    lcd.setCursor(215, 82);
    lcd.print("MHz");
  } else {
    lcd.setCursor(280, 82);
    lcd.print("kHz");
  }

  // Курсор выбранного разряда
  int sel = constrain(st.digitPos, 0, st.isFm ? 4 : 6);
  int cx = xPos[sel];
  if (st.digitSelectMode) {
    lcd.fillRect(cx - 2, topY + dH + 5, dW + 4, 6, LCD_FG);
  } else {
    lcd.fillRect(cx + 4, topY + dH + 6, dW - 8, 3, LCD_FG);
  }
}

static void drawBottomMeter(const RadioState& st) {
  lcd.fillRect(0, 122, 320, 48, LCD_BG);
  lcd.drawFastHLine(8, 122, 304, LCD_FG);

  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setTextSize(2);
  lcd.setCursor(8, 128);
  lcd.printf("SNR:%2ddB", st.snrDb);

  lcd.setCursor(165, 128);
  lcd.printf("RSSI:%2ddBuV", st.rssiDbuv);

  // Сегментированная шкала уровня сигнала в стиле «Белки»
  int barX = 8;
  int barY = 150;
  int totalSegs = 30;
  int activeSegs = map(constrain(st.snrDb, 0, 45), 0, 45, 0, totalSegs);
  for (int i = 0; i < totalSegs; i++) {
    int sx = barX + i * 10;
    if (i < activeSegs) {
      lcd.fillRect(sx, barY, 7, 12, LCD_FG);
    } else {
      lcd.drawRect(sx, barY, 7, 12, LCD_GHOST);
    }
  }
}

void uiBegin() {
  pinMode(38, OUTPUT);
  digitalWrite(38, HIGH);

  lcd.init();
  lcd.setRotation(1);
  lcd.setBrightness(220);
  lcd.fillScreen(LCD_BG);
  firstDraw = true;
}

void uiShowSplash(const char* title, const char* subtitle) {
  lcd.fillScreen(LCD_BG);
  lcd.drawRect(8, 8, 304, 154, LCD_FG);
  lcd.drawRect(10, 10, 300, 150, LCD_FG);
  lcd.setTextColor(LCD_FG, LCD_BG);
  lcd.setTextSize(3);
  lcd.setCursor(45, 48);
  lcd.print(title);
  lcd.setTextSize(2);
  lcd.setCursor(45, 95);
  lcd.print(subtitle);
  firstDraw = true;
}

void uiDraw(const RadioState& st, bool forceFull) {
  if (firstDraw || forceFull) {
    lcd.fillScreen(LCD_BG);
    drawTopBar(st);
    drawFreqArea(st);
    drawBottomMeter(st);
    prevSt = st;
    firstDraw = false;
    return;
  }

  if (strcmp(st.mode, prevSt.mode) != 0 || st.bwHz != prevSt.bwHz ||
      st.stereo != prevSt.stereo || fabs(st.batVolt - prevSt.batVolt) > 0.05f) {
    drawTopBar(st);
  }

  if (st.freqHz != prevSt.freqHz || st.digitPos != prevSt.digitPos ||
      st.digitSelectMode != prevSt.digitSelectMode || st.isFm != prevSt.isFm) {
    drawFreqArea(st);
  }

  if (st.snrDb != prevSt.snrDb || st.rssiDbuv != prevSt.rssiDbuv) {
    drawBottomMeter(st);
  }

  prevSt = st;
}
