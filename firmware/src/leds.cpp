#include "leds.h"

#include "pins.h"
#include "state.h"

static Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, LED_PIXEL_TYPE);
static uint32_t flashUntil = 0;

void ledsBegin() {
  strip.begin();
  strip.setBrightness(255);
  strip.clear();
  strip.show();
}

uint16_t ledsCount() { return NUM_LEDS; }

static uint8_t scale(uint8_t v) {
  return (uint8_t)((uint16_t)v * gState.brightness / 100);
}

void ledsSet(uint16_t i, uint8_t r, uint8_t g, uint8_t b) {
  if (i >= NUM_LEDS) return;
  strip.setPixelColor(i, scale(r), scale(g), scale(b));
}

void ledsFill(uint8_t r, uint8_t g, uint8_t b) {
  for (uint16_t i = 0; i < NUM_LEDS; i++) ledsSet(i, r, g, b);
}

void ledsClear() { strip.clear(); }

void ledsShow() { strip.show(); }

uint32_t ledsGet(uint16_t i) { return strip.getPixelColor(i); }

void ledsUnpack(uint32_t c, uint8_t* r, uint8_t* g, uint8_t* b) {
  *r = (uint8_t)((c >> 16) & 0xFF);
  *g = (uint8_t)((c >> 8) & 0xFF);
  *b = (uint8_t)(c & 0xFF);
}

void ledsShiftDown() {
  for (int i = NUM_LEDS - 1; i > 0; i--) {
    strip.setPixelColor(i, strip.getPixelColor(i - 1));
  }
}

uint32_t ledsWheel(uint8_t pos) {
  pos = 255 - pos;
  if (pos < 85) {
    return ((uint32_t)(255 - pos * 3) << 16) | (pos * 3);
  }
  if (pos < 170) {
    pos -= 85;
    return ((uint32_t)(pos * 3) << 8) | (255 - pos * 3);
  }
  pos -= 170;
  return ((uint32_t)(pos * 3) << 16) | ((uint32_t)(255 - pos * 3) << 8);
}

void ledsSetFlash(uint32_t ms) { flashUntil = millis() + ms; }

bool ledsFlashActive() {
  return flashUntil != 0 && (int32_t)(millis() - flashUntil) < 0;
}

void ledsTickFlash() {
  if (!ledsFlashActive()) {
    flashUntil = 0;
    return;
  }
  // L flash is always full-bright white — ignore master B.
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    strip.setPixelColor(i, 255, 255, 255);
  }
  strip.show();
}

void ledsFlashWhite() { ledsSetFlash(120); }
