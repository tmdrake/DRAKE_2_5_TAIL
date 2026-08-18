#include "state.h"

#include <Preferences.h>

TailState gState;
bool gSettingsDirty = false;
static Preferences prefs;

static const uint8_t kTheme[5][3] = {
    {157, 78, 221},  // purple
    {255, 60, 0},    // fire
    {80, 180, 255},  // ice
    {255, 180, 40},  // gold
    {20, 200, 100},  // emerald
};

void applyTheme(int id) {
  if (id < 0 || id > 4) return;
  gState.themeId = (int8_t)id;
  gState.r = kTheme[id][0];
  gState.g = kTheme[id][1];
  gState.b = kTheme[id][2];
}

void applyCustomColor(uint8_t r, uint8_t g, uint8_t b) {
  gState.r = r;
  gState.g = g;
  gState.b = b;
  gState.themeId = -1;
}

void settingsLoad() {
  prefs.begin("drake25", true);
  gState.mode = prefs.getUChar("mode", 5);
  gState.brightness = prefs.getUChar("B", 80);
  gState.speed = prefs.getUChar("V", 50);
  gState.amp = prefs.getUShort("S", 100);
  gState.gate = prefs.getUShort("G", 40);
  gState.preamp = prefs.getUShort("A", 100);
  gState.soundOn = prefs.getBool("E", true);
  gState.r = prefs.getUChar("r", 157);
  gState.g = prefs.getUChar("g", 78);
  gState.b = prefs.getUChar("b", 221);
  gState.themeId = (int8_t)prefs.getChar("T", 0);
  gState.triggerBand = prefs.getUChar("K", 2);
  gState.gainMode = prefs.getUChar("GN", 0);
  gState.arMode = prefs.getUChar("AR", 0);
  gState.injectSrc = prefs.getUChar("SRC", 1);
  prefs.end();
  if (gState.mode > 10) gState.mode = 5;
  if (gState.triggerBand > 15) gState.triggerBand = 2;
  if (gState.gainMode > 2) gState.gainMode = 0;
  if (gState.arMode > 2) gState.arMode = 0;
  if (gState.injectSrc > 2) gState.injectSrc = 1;
  // Old 2.5 default G=300 was FFT-scale. New envelope is 2.0 units.
  if (gState.gate == 300) {
    gState.gate = 40;
    gSettingsDirty = true;
  }
}

void settingsSave() {
  prefs.begin("drake25", false);
  prefs.putUChar("mode", gState.mode);
  prefs.putUChar("B", gState.brightness);
  prefs.putUChar("V", gState.speed);
  prefs.putUShort("S", gState.amp);
  prefs.putUShort("G", gState.gate);
  prefs.putUShort("A", gState.preamp);
  prefs.putBool("E", gState.soundOn);
  prefs.putUChar("r", gState.r);
  prefs.putUChar("g", gState.g);
  prefs.putUChar("b", gState.b);
  prefs.putChar("T", (char)gState.themeId);
  prefs.putUChar("K", gState.triggerBand);
  prefs.putUChar("GN", gState.gainMode);
  prefs.putUChar("AR", gState.arMode);
  prefs.putUChar("SRC", gState.injectSrc);
  prefs.end();
}
