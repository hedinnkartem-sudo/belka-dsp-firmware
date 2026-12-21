#include "belka_ui.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

#define TFT_CS   5
#define TFT_DC   2
#define TFT_RST  4

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

#define LCD_BG   0x9E71
#define LCD_FG   0x1102

void uiBegin() {
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(LCD_BG);
}

void uiDraw(const RadioState& st) {
  tft.fillScreen(LCD_BG);
  tft.setTextColor(LCD_FG);

  tft.setTextSize(1);
  tft.setCursor(6, 6);
  tft.printf("%s  BW:%dHz", st.mode, st.bwHz);
  tft.setCursor(118, 6);
  tft.printf("%.1fV", st.batVolt);
  tft.drawLine(4, 18, 156, 18, LCD_FG);

  char buf[16];
  uint32_t khz = st.freqHz / 1000;
  uint32_t hz10 = (st.freqHz % 1000) / 10;
  snprintf(buf, sizeof(buf), "%05lu.%02lu", khz, hz10);

  tft.setTextSize(3);
  tft.setCursor(8, 38);
  tft.print(buf);

  if (st.digitSelectMode) {
    int x = 8 + st.digitPos * 18;
    tft.fillRect(x, 65, 16, 3, LCD_FG);
  }

  tft.drawLine(4, 82, 156, 82, LCD_FG);
  tft.setTextSize(1);
  tft.setCursor(6, 88);
  tft.printf("SNR:%2ddB  RSSI:%2ddBuV", st.snrDb, st.rssiDb);

  tft.drawRect(6, 102, 148, 14, LCD_FG);
  int barW = map(constrain(st.snrDb, 0, 40), 0, 40, 0, 144);
  tft.fillRect(8, 104, barW, 10, LCD_FG);
}
