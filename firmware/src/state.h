#pragma once

#include <Arduino.h>

struct TailState {
  uint8_t mode = 5;
  uint8_t brightness = 80;
  uint8_t speed = 50;
  uint16_t amp = 100;      // S 10–400
  uint16_t gate = 300;     // G 5–2000
  uint16_t preamp = 100;   // A 50–300
  bool soundOn = true;
  uint8_t r = 157;
  uint8_t g = 78;
  uint8_t b = 221;
  int8_t themeId = 0;      // -1 custom
  bool policeExtra = false;
  uint8_t triggerBand = 2;  // K0–K15, default bass body
  uint32_t hbSeq = 0;
};

extern TailState gState;
extern bool gSettingsDirty;

void settingsLoad();
void settingsSave();
void applyTheme(int id);
void applyCustomColor(uint8_t r, uint8_t g, uint8_t b);
