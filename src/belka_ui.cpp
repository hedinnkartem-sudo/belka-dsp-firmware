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
static LGFX_Sprite canvas(&lcd); // Кадровый буфер без единого мерцания!

// Фирменная палитра матричного ЖКИ Belka-DX
static const uint16_t LCD_BG    = 0xBDD7; // Бело-лунный / светло-голубой фон ЖКИ
static const uint16_t LCD_FG    = 0x10A3; // Контрастные тёмные символы
static const uint16_t LCD_GHOST = 0xAD55; // Тон неактивных делений шкалы

static void drawTopBar(const RadioState& st) {
  canvas.setFont(&fonts::DejaVu18);

  // Плашка модуляции
  canvas.fillRoundRect(8, 5, 56, 24, 5, LCD_FG);
  canvas.setTextColor(LCD_BG, LCD_FG);
  canvas.setCursor(15, 9);
  canvas.print(st.mode);

  // Полоса фильтра / Stereo
  canvas.setTextColor(LCD_FG, LCD_BG);
  canvas.setCursor(72, 9);
  if (st.isFm) {
    canvas.print(st.stereo ? "STEREO" : "MONO");
  } else {
    if (st.bwHz >= 1000) canvas.printf("BW %.1fk", st.bwHz / 1000.0f);
    else canvas.printf("BW %d", st.bwHz);
  }

  // Громкость
  canvas.setCursor(168, 9);
  canvas.printf("V:%02d", st.volume);

  // Напряжение и иконка батареи
  canvas.setCursor(230, 9);
  canvas.printf("%.1fV", st.batVolt);
  canvas.drawRoundRect(290, 9, 22, 16, 3, LCD_FG);
  canvas.fillRect(312, 13, 3, 8, LCD_FG);
  int batFill = map(constrain((int)(st.batVolt * 100), 330, 420), 330, 420, 2, 18);
  canvas.fillRoundRect(292, 11, batFill, 12, 2, LCD_FG);

  canvas.drawFastHLine(8, 33, 304, LCD_FG);
}

static void drawFreqArea(const RadioState& st) {
  canvas.setFont(&fonts::DejaVu56);
  canvas.setTextColor(LCD_FG, LCD_BG);

  char freqStr[16];
  if (st.isFm) {
    // Формат FM: 104.80 (шаг 10 кГц)
    uint32_t mhz = st.freqHz / 1000000UL;
    uint32_t khz10 = (st.freqHz % 1000000UL) / 10000UL;
    snprintf(freqStr, sizeof(freqStr), "%3lu.%02lu", mhz, khz10);
  } else {
    // Формат КВ/СВ как на Belka-DX: 07.050.00 (или с пробелом вместо ведущего нуля)
    uint32_t mhz = st.freqHz / 1000000UL;
    uint32_t khz = (st.freqHz % 1000000UL) / 1000UL;
    uint32_t hz10 = (st.freqHz % 1000UL) / 10UL;
    if (mhz >= 10) {
      snprintf(freqStr, sizeof(freqStr), "%2lu.%03lu.%02lu", mhz, khz, hz10);
    } else {
      snprintf(freqStr, sizeof(freqStr), " %1lu.%03lu.%02lu", mhz, khz, hz10);
    }
  }

  int startX = st.isFm ? 26 : 10;
  int topY = 44;
  canvas.drawString(freqStr, startX, topY);

  // Подпись единиц измерения справа
  canvas.setFont(&fonts::DejaVu18);
  if (st.isFm) {
    canvas.drawString("MHz", 242, 82);
  } else {
    canvas.drawString("kHz", 282, 82);
  }

  // Точное позиционирование маркера под выбранным разрядом
  // В шрифте DejaVu56 ширина цифры = 34 px, ширина точки '.' = 16 px
  const int digitW = 34;
  const int dotW = 16;
  int cursorX = startX;

  if (st.isFm) {
    // Строка "XXX.XX" -> индексы разрядов: 0(100М), 1(10М), 2(1М), 3(100к), 4(10к)
    int sel = constrain(st.digitPos, 0, 4);
    cursorX += sel * digitW + (sel >= 3 ? dotW : 0);
  } else {
    // Строка "XX.XXX.XX" -> индексы разрядов: 0(10М), 1(1М), 2(100к), 3(10к), 4(1к), 5(100Г), 6(10Г)
    int sel = constrain(st.digitPos, 0, 6);
    cursorX += sel * digitW;
    if (sel >= 2) cursorX += dotW;
    if (sel >= 5) cursorX += dotW;
  }

  if (st.digitSelectMode) {
    canvas.fillRoundRect(cursorX + 1, topY + 56, digitW - 2, 6, 3, LCD_FG);
  } else {
    canvas.fillRoundRect(cursorX + 4, topY + 57, digitW - 8, 3, 2, LCD_FG);
  }
}

static void drawBottomMeter(const RadioState& st) {
  canvas.drawFastHLine(8, 121, 304, LCD_FG);
  canvas.setFont(&fonts::DejaVu18);
  canvas.setTextColor(LCD_FG, LCD_BG);

  canvas.setCursor(8, 127);
  canvas.printf("SNR:%2ddB", st.snrDb);

  canvas.setCursor(132, 127);
  if (st.agcAtt == 0) canvas.print("AGC:ON");
  else canvas.printf("ATT:%2ddB", st.agcAtt);

  canvas.setCursor(240, 127);
  canvas.printf("%2ddBu", st.rssiDbuv);

  int barX = 8, barY = 150, totalSegs = 30;
  int activeSegs = map(constrain(st.snrDb, 0, 45), 0, 45, 0, totalSegs);
  for (int i = 0; i < totalSegs; i++) {
    int sx = barX + i * 10;
    if (i < activeSegs) canvas.fillRoundRect(sx, barY, 7, 12, 2, LCD_FG);
    else canvas.drawRoundRect(sx, barY, 7, 12, 2, LCD_GHOST);
  }
}

static void drawMenuOverlay(const RadioState& st) {
  int bx = 18, by = 36, bw = 284, bh = 122;
  canvas.fillRoundRect(bx, by, bw, bh, 8, LCD_BG);
  canvas.drawRoundRect(bx, by, bw, bh, 8, LCD_FG);
  canvas.drawRoundRect(bx + 2, by + 2, bw - 4, bh - 4, 6, LCD_FG);

  const char* titles[MENU_COUNT] = {
    "VOLUME", "STEP DIGIT", "MODE", "FILTER BW", "AGC / ATT", "SSB BFO"
  };

  char valBuf[24];
  switch (st.menuIndex) {
    case MENU_VOL:  snprintf(valBuf, sizeof(valBuf), "%d / 63", st.volume); break;
    case MENU_STEP: {
      const char* stepsFm[] = {"100 MHz", "10 MHz", "1 MHz", "100 kHz", "10 kHz"};
      const char* stepsAm[] = {"10 MHz", "1 MHz", "100 kHz", "10 kHz", "1 kHz", "100 Hz", "10 Hz"};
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

  canvas.setFont(&fonts::DejaVu18);
  canvas.setTextColor(LCD_FG, LCD_BG);
  canvas.setCursor(bx + 14, by + 12);
  canvas.printf("< %s >", titles[st.menuIndex]);

  if (st.menuEditing) {
    canvas.fillRoundRect(bx + 14, by + 40, bw - 28, 44, 6, LCD_FG);
    canvas.setTextColor(LCD_BG, LCD_FG);
  } else {
    canvas.drawRoundRect(bx + 14, by + 40, bw - 28, 44, 6, LCD_FG);
    canvas.setTextColor(LCD_FG, LCD_BG);
  }
  canvas.setFont(&fonts::DejaVu24);
  canvas.setCursor(bx + 26, by + 50);
  canvas.print(valBuf);

  canvas.setFont(&fonts::DejaVu12);
  canvas.setTextColor(LCD_FG, LCD_BG);
  canvas.setCursor(bx + 14, by + 98);
  canvas.print(st.menuEditing ? "ROTATE: CHANGE    1-CLICK: OK" : "ROTATE: SELECT    1-CLICK: EDIT");
}

static void drawVolPopup(const RadioState& st) {
  int bx = 50, by = 52, bw = 220, bh = 64;
  canvas.fillRoundRect(bx, by, bw, bh, 8, LCD_BG);
  canvas.drawRoundRect(bx, by, bw, bh, 8, LCD_FG);
  canvas.drawRoundRect(bx + 2, by + 2, bw - 4, bh - 4, 6, LCD_FG);
  canvas.setTextColor(LCD_FG, LCD_BG);
  canvas.setFont(&fonts::DejaVu18);
  canvas.setCursor(bx + 16, by + 10);
  canvas.printf("VOLUME: %2d / 63", st.volume);
  int w = map(st.volume, 0, 63, 0, bw - 32);
  canvas.drawRoundRect(bx + 16, by + 38, bw - 32, 14, 4, LCD_FG);
  canvas.fillRoundRect(bx + 16, by + 38, w, 14, 4, LCD_FG);
}

void uiBegin() {
  pinMode(38, OUTPUT);
  digitalWrite(38, HIGH);
  lcd.init();
  lcd.setRotation(3); // Правильная ориентация для ATS-Mini V4
  lcd.setBrightness(220);

  canvas.setColorDepth(16);
  canvas.createSprite(320, 170);
  canvas.fillSprite(LCD_BG);
  canvas.pushSprite(0, 0);
}

void uiShowSplash(const char* title, const char* subtitle) {
  canvas.fillSprite(LCD_BG);
  canvas.drawRoundRect(8, 8, 304, 154, 8, LCD_FG);
  canvas.drawRoundRect(10, 10, 300, 150, 6, LCD_FG);
  canvas.setTextColor(LCD_FG, LCD_BG);
  canvas.setFont(&fonts::DejaVu24);
  canvas.drawCenterString(title, 160, 48);
  canvas.setFont(&fonts::DejaVu18);
  canvas.drawCenterString(subtitle, 160, 95);
  canvas.pushSprite(0, 0);
}

void uiDraw(const RadioState& st, bool forceFull) {
  canvas.fillSprite(LCD_BG);
  drawTopBar(st);
  drawFreqArea(st);
  drawBottomMeter(st);

  if (st.menuOpen) {
    drawMenuOverlay(st);
  } else if (millis() < st.volPopupUntil) {
    drawVolPopup(st);
  }

  canvas.pushSprite(0, 0);
}
