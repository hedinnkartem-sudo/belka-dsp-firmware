#include "belka_ui.h"
#include <LovyanGFX.hpp>

// Конфигурация 8-битного параллельного экрана ST7789 (320x170) для ATS-Mini V4 (ESP32-S3)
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
      cfg.pin_rs = 7;   // DC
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

static LGFX_ATS_Mini tft;

// Фирменная палитра ЖКИ Belka-DSP (RGB565)
#define LCD_BG      0x9E71  // Рефлективный светло-зелёный ЖКИ
#define LCD_FG      0x1102  // Тёмно-графитовые сегменты
#define LCD_GHOST   0x8DF0  // Подложка неактивных сегментов

static RadioState prevSt;
static bool hasDrawnOnce = false;

static void draw7SegDigit(int x, int y, int w, int h, char ch) {
  static const uint8_t segMap[10] = {
    0b00111111, 0b00000110, 0b01011011, 0b01001111, 0b01100110,
    0b01101101, 0b01111101, 0b00000111, 0b01111111, 0b01101111
  };

  uint8_t mask = (ch >= '0' && ch <= '9') ? segMap[ch - '0'] : 0;
  int t = 5;
  int halfH = h / 2;

  tft.fillRect(x + t, y, w - 2 * t, t, (mask & 0x01) ? LCD_FG : LCD_GHOST);
  tft.fillRect(x + w - t, y + t, t, halfH - t - 1, (mask & 0x02) ? LCD_FG : LCD_GHOST);
  tft.fillRect(x + w - t, y + halfH + 1, t, halfH - t - 1, (mask & 0x04) ? LCD_FG : LCD_GHOST);
  tft.fillRect(x + t, y + h - t, w - 2 * t, t, (mask & 0x08) ? LCD_FG : LCD_GHOST);
  tft.fillRect(x, y + halfH + 1, t, halfH - t - 1, (mask & 0x10) ? LCD_FG : LCD_GHOST);
  tft.fillRect(x, y + t, t, halfH - t - 1, (mask & 0x20) ? LCD_FG : LCD_GHOST);
  tft.fillRect(x + t, y + halfH - t / 2, w - 2 * t, t, (mask & 0x40) ? LCD_FG : LCD_GHOST);
}

void uiBegin() {
  tft.init();
  tft.setRotation(1); // Горизонтально 320x170
  tft.setBrightness(200);
  tft.fillScreen(LCD_BG);
  hasDrawnOnce = false;
}

void uiShowSplash(const char* line1, const char* line2) {
  tft.fillScreen(LCD_BG);
  tft.drawRect(6, 6, 308, 158, LCD_FG);
  tft.setTextColor(LCD_FG, LCD_BG);
  tft.setTextSize(3);
  tft.setCursor(28, 48);
  tft.print(line1);
  tft.setTextSize(2);
  tft.setCursor(28, 96);
  tft.print(line2);
  hasDrawnOnce = false;
}

void uiDraw(const RadioState& st, bool fullRedraw) {
  if (!hasDrawnOnce || fullRedraw) {
    tft.fillScreen(LCD_BG);
    tft.drawLine(8, 26, 312, 26, LCD_FG);
    tft.drawLine(8, 108, 312, 108, LCD_FG);
    tft.drawRect(10, 138, 300, 20, LCD_FG);
    hasDrawnOnce = true;
    prevSt.freqHz = 0xFFFFFFFF;
    prevSt.snrDb = -99;
    prevSt.rssiDbuv = -99;
    prevSt.mode = "";
    prevSt.digitPos = 255;
    prevSt.digitSelectMode = !st.digitSelectMode;
  }

  tft.setTextColor(LCD_FG, LCD_BG);

  // 1. ВЕРХНЯЯ ПАНЕЛЬ (320x26)
  if (strcmp(prevSt.mode, st.mode) != 0 || prevSt.bwHz != st.bwHz || prevSt.stereo != st.stereo || fabsf(prevSt.batVolt - st.batVolt) > 0.05f) {
    tft.fillRect(8, 4, 304, 20, LCD_BG);
    tft.setTextSize(2);
    tft.setCursor(10, 6);
    if (st.isFm) {
      tft.printf("FM  %s", st.stereo ? "STEREO" : "MONO  ");
    } else {
      tft.printf("%-3s  BW:%dHz", st.mode, st.bwHz);
    }
    tft.setCursor(248, 6);
    tft.printf("%.1fV", st.batVolt);
  }

  // 2. ЦЕНТР: Крупная 7-сегментная частота (XX.XXX.XX)
  if (prevSt.freqHz != st.freqHz || prevSt.digitPos != st.digitPos || prevSt.digitSelectMode != st.digitSelectMode || prevSt.isFm != st.isFm) {
    tft.fillRect(8, 32, 304, 72, LCD_BG);

    char digits[8];
    if (st.isFm) {
      uint32_t khz = st.freqHz / 1000;
      snprintf(digits, sizeof(digits), "%06lu0", khz);
    } else {
      uint32_t hz10 = st.freqHz / 10;
      snprintf(digits, sizeof(digits), "%07lu", hz10);
    }

    const int xPos[7] = {12, 48, 96, 132, 168, 216, 252};
    int digitW = 30;
    int digitH = 56;
    int topY = 36;

    for (int i = 0; i < 7; i++) {
      if (i == 0 && digits[0] == '0') {
        draw7SegDigit(xPos[i], topY, digitW, digitH, ' ');
      } else {
        draw7SegDigit(xPos[i], topY, digitW, digitH, digits[i]);
      }
    }

    // Разделительные точки
    tft.fillRect(84, topY + digitH - 6, 6, 6, LCD_FG);
    tft.fillRect(204, topY + digitH - 6, 6, 6, LCD_FG);

    // Подчёркивание активного разряда
    uint8_t dIdx = constrain(st.digitPos, 0, 6);
    if (st.digitSelectMode) {
      tft.fillRect(xPos[dIdx], topY + digitH + 5, digitW, 5, LCD_FG);
    } else {
      tft.fillRect(xPos[dIdx] + 5, topY + digitH + 6, digitW - 10, 3, LCD_FG);
    }
  }

  // 3. НИЖНЯЯ ПАНЕЛЬ: S-метр / SNR в дБ
  if (prevSt.snrDb != st.snrDb || prevSt.rssiDbuv != st.rssiDbuv || prevSt.si4732Online != st.si4732Online) {
    tft.fillRect(8, 112, 304, 22, LCD_BG);
    tft.setTextSize(2);
    tft.setCursor(10, 114);
    if (!st.si4732Online) {
      tft.print("SI4732: NO RESPONSE");
    } else {
      tft.printf("SNR:%2ddB  RSSI:%2ddBuV", st.snrDb, st.rssiDbuv);
    }

    int barW = map(constrain(st.snrDb, 0, 40), 0, 40, 0, 296);
    tft.fillRect(12, 140, barW, 16, LCD_FG);
    if (barW < 296) {
      tft.fillRect(12 + barW, 140, 296 - barW, 16, LCD_BG);
    }
    for (int mark = 40; mark < 305; mark += 36) {
      tft.drawFastVLine(mark, 138, 20, LCD_BG);
    }
  }

  prevSt = st;
}
