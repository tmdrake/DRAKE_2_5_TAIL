#pragma once

#include <Arduino.h>

struct TailState {
  uint8_t mode = 5;
  uint8_t brightness = 80;
  uint8_t speed = 50;
  uint16_t amp = 100;      // S 10–400
  uint16_t gate = 40;      // G 5–2000 (2.0 default; envelope units)
  uint16_t preamp = 100;   // A 50–300
  bool soundOn = true;
  uint8_t r = 157;
  uint8_t g = 78;
  uint8_t b = 221;
  int8_t themeId = 0;      // -1 custom
  bool policeExtra = false;
  bool eqExtra = false;     // 2.5 16-band paint on 11 spikes (not a 0–10 id)
  bool beatExtra = false;   // 2.5 extra — pulse spikes on locked BPM grid
  uint8_t triggerBand = 2;  // K0–K15, default bass body
  uint8_t gainMode = 0;     // GN0–2: 0 float 60dB, 1 GND 50dB, 2 VDD 40dB
  uint8_t arMode = 0;       // AR0–2: 0 float 1:4000, 1 GND 1:2000, 2 VDD 1:500
  uint8_t injectSrc = 1;    // SRC0 mic · SRC1 mix · SRC2 K-band (NVS)
  uint32_t hbSeq = 0;
};

extern TailState gState;
extern bool gSettingsDirty;

void settingsLoad();
void settingsSave();
void applyTheme(int id);
void applyCustomColor(uint8_t r, uint8_t g, uint8_t b);
