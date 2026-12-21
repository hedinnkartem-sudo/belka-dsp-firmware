#include "belka_ui.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

#define TFT_CS   5
#define TFT_DC   2
#define TFT_RST  4

static Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

// Фирменная палитра ЖКИ Belka-DSP
#define LCD_BG      0x9E71  // Рефлективный светло-зелёный ЖКИ
#define LCD_FG      0x1102  // Тёмно-графитовые сегменты
#define LCD_GHOST   0x8DF0  // Еле заметная подложка неактивных сегментов

static RadioState prevSt;
static bool hasDrawnOnce = false;

// Отрисовка семисегментной цифры в стиле оригинального ЖКИ «Белки»
static void draw7SegDigit(int x, int y, int w, int h, char ch) {
  // Сегменты: 0=верх, 1=верх-прав, 2=низ-прав, 3=низ, 4=низ-лев, 5=верх-лев, 6=середина
  static const uint8_t segMap[10] = {
    0b00111111, // 0
    0b00000110, // 1
    0b01011011, // 2
    0b01001111, // 3
    0b01100110, // 4
    0b01101101, // 5
    0b01111101, // 6
    0b00000111, // 7
    0b01111111, // 8
    0b01101111  // 9
  };

  uint8_t mask = 0;
  if (ch >= '0' && ch <= '9') {
    mask = segMap[ch - '0'];
  }

  int t = 3; // толщина сегмента
  int halfH = h / 2;

  // Верхний горизонтальный (0)
  tft.fillRect(x + t, y, w - 2 * t, t, (mask & 0x01) ? LCD_FG : LCD_GHOST);
  // Верхний правый (1)
  tft.fillRect(x + w - t, y + t, t, halfH - t - 1, (mask & 0x02) ? LCD_FG : LCD_GHOST);
  // Нижний правый (2)
  tft.fillRect(x + w - t, y + halfH + 1, t, halfH - t - 1, (mask & 0x04) ? LCD_FG : LCD_GHOST);
  // Нижний горизонтальный (3)
  tft.fillRect(x + t, y + h - t, w - 2 * t, t, (mask & 0x08) ? LCD_FG : LCD_GHOST);
  // Нижний левый (4)
  tft.fillRect(x, y + halfH + 1, t, halfH - t - 1, (mask & 0x10) ? LCD_FG : LCD_GHOST);
  // Верхний левый (5)
  tft.fillRect(x, y + t, t, halfH - t - 1, (mask & 0x20) ? LCD_FG : LCD_GHOST);
  // Средний горизонтальный (6)
  tft.fillRect(x + t, y + halfH - t / 2, w - 2 * t, t, (mask & 0x40) ? LCD_FG : LCD_GHOST);
}

void uiBegin() {
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1); // 160x128
  tft.fillScreen(LCD_BG);
  hasDrawnOnce = false;
}

void uiShowSplash(const char* line1, const char* line2) {
  tft.fillScreen(LCD_BG);
  tft.drawRect(4, 4, 152, 120, LCD_FG);
  tft.setTextColor(LCD_FG, LCD_BG);
  tft.setTextSize(2);
  tft.setCursor(18, 36);
  tft.print(line1);
  tft.setTextSize(1);
  tft.setCursor(18, 68);
  tft.print(line2);
  hasDrawnOnce = false;
}

void uiDraw(const RadioState& st, bool fullRedraw) {
  if (!hasDrawnOnce || fullRedraw) {
    tft.fillScreen(LCD_BG);
    tft.drawLine(4, 18, 156, 18, LCD_FG);
    tft.drawLine(4, 78, 156, 78, LCD_FG);
    tft.drawRect(6, 102, 148, 14, LCD_FG);
    hasDrawnOnce = true;
    prevSt.freqHz = 0xFFFFFFFF;
    prevSt.snrDb = -99;
    prevSt.rssiDbuv = -99;
    prevSt.mode = "";
    prevSt.digitPos = 255;
    prevSt.digitSelectMode = !st.digitSelectMode;
  }

  tft.setTextColor(LCD_FG, LCD_BG);

  // 1. ВЕРХНЯЯ ПАНЕЛЬ: Модуляция | Полоса/Стерео | Батарея
  if (strcmp(prevSt.mode, st.mode) != 0 || prevSt.bwHz != st.bwHz || prevSt.stereo != st.stereo || fabsf(prevSt.batVolt - st.batVolt) > 0.05f) {
    tft.fillRect(4, 3, 152, 13, LCD_BG);
    tft.setTextSize(1);
    tft.setCursor(6, 6);
    if (st.isFm) {
      tft.printf("FM  %s", st.stereo ? "STEREO" : "MONO  ");
    } else {
      tft.printf("%-3s BW:%dHz", st.mode, st.bwHz);
    }
    tft.setCursor(122, 6);
    tft.printf("%.1fV", st.batVolt);
  }

  // 2. ЦЕНТР: 7-сегментная частота в точном стиле ЖКИ «Белки» (XX.XXX.XX)
  if (prevSt.freqHz != st.freqHz || prevSt.digitPos != st.digitPos || prevSt.digitSelectMode != st.digitSelectMode || prevSt.isFm != st.isFm) {
    tft.fillRect(4, 24, 152, 50, LCD_BG);

    char digits[8]; // 7 цифр без точек
    if (st.isFm) {
      // Например 104.800 МГц -> "1048000" (отобразим как 104.800)
      uint32_t khz = st.freqHz / 1000;
      snprintf(digits, sizeof(digits), "%06lu0", khz);
    } else {
      // Например 07.050.00 МГц (десятки Гц)
      uint32_t hz10 = st.freqHz / 10;
      snprintf(digits, sizeof(digits), "%07lu", hz10);
    }

    // Координаты X для 7 цифр с разделительными точками: XX . XXX . XX
    const int xPos[7] = {6, 25, 49, 68, 87, 111, 130};
    int digitW = 16;
    int digitH = 34;
    int topY = 28;

    for (int i = 0; i < 7; i++) {
      // Ведущий ноль в десятках МГц гасим на КВ (как в настоящей Белке: " 7.050.00")
      if (i == 0 && digits[0] == '0') {
        draw7SegDigit(xPos[i], topY, digitW, digitH, ' ');
      } else {
        draw7SegDigit(xPos[i], topY, digitW, digitH, digits[i]);
      }
    }

    // Разделительные точки (XX.XXX.XX)
    tft.fillRect(44, topY + digitH - 4, 3, 4, LCD_FG);
    tft.fillRect(106, topY + digitH - 4, 3, 4, LCD_FG);

    // Индикатор выбранного разряда под цифрой
    uint8_t dIdx = constrain(st.digitPos, 0, 6);
    if (st.digitSelectMode) {
      // Жирная рамка/подчёркивание при выборе разряда (удержание 3 сек)
      tft.fillRect(xPos[dIdx], topY + digitH + 4, digitW, 4, LCD_FG);
    } else {
      // Тонкая метка текущего шага перестройки
      tft.fillRect(xPos[dIdx] + 3, topY + digitH + 5, digitW - 6, 2, LCD_FG);
    }
  }

  // 3. НИЖНЯЯ ПАНЕЛЬ: S-метр / RSSI и шкала SNR в дБ
  if (prevSt.snrDb != st.snrDb || prevSt.rssiDbuv != st.rssiDbuv || prevSt.si4732Online != st.si4732Online) {
    tft.fillRect(4, 82, 152, 16, LCD_BG);
    tft.setTextSize(1);
    tft.setCursor(6, 86);
    if (!st.si4732Online) {
      tft.print("SI4732: NO I2C RESPONSE");
    } else {
      tft.printf("SNR:%2ddB  RSSI:%2ddBuV", st.snrDb, st.rssiDbuv);
    }

    // Графическая шкала SNR (0..40 дБ) с делениями
    int barW = map(constrain(st.snrDb, 0, 40), 0, 40, 0, 144);
    tft.fillRect(8, 104, barW, 10, LCD_FG);
    if (barW < 144) {
      tft.fillRect(8 + barW, 104, 144 - barW, 10, LCD_BG);
    }
    // Вертикальные риски поверх шкалы как на ЖКИ
    for (int mark = 24; mark < 150; mark += 18) {
      tft.drawFastVLine(mark, 102, 14, LCD_BG);
    }
  }

  prevSt = st;
}
