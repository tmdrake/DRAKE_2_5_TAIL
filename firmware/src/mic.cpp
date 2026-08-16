#include "mic.h"

#include "pins.h"
#include "state.h"

// 12-bit ADC, Adafruit electret ~1.25 V bias on 3.3 V.
static const int kOffset = 1551;
static const int kDeadband = 12;
static const uint32_t kTickMs = 2;  // 500 Hz

static uint16_t rawCached = 0;
static float env = 0;
static float peak = 80;
static uint32_t lastTick = 0;
static uint32_t lastHotMs = 0;

void micBegin() {
  pinMode(MIC_PWR_PIN, OUTPUT);
  digitalWrite(MIC_PWR_PIN, HIGH);
  analogReadResolution(12);
  analogSetPinAttenuation(MIC_PIN, ADC_11db);
  analogRead(MIC_PIN);
}

void micTick() {
  uint32_t now = millis();
  if (now - lastTick < kTickMs) return;
  lastTick = now;

  int sample = analogRead(MIC_PIN);
  int delta = sample - kOffset;
  if (delta < 0) delta = -delta;
  if (delta < kDeadband) delta = 0;

  float level = (float)delta * (gState.preamp / 100.0f) * (gState.amp / 100.0f);
  // Fast attack, slow release.
  if (level > env)
    env = env * 0.35f + level * 0.65f;
  else
    env = env * 0.92f + level * 0.08f;

  rawCached = (uint16_t)constrain((int)env, 0, 4000);

  if (env > peak) peak = env;
  peak *= 0.9992f;
  if (peak < 40) peak = 40;

  if (gState.soundOn && rawCached > gState.gate) lastHotMs = now;
}

uint16_t micRaw() { return rawCached; }

float micNorm01() {
  float n = env / peak;
  if (n < 0) n = 0;
  if (n > 1) n = 1;
  return n;
}

bool micHot() { return gState.soundOn && rawCached > gState.gate; }

void micNoteQuietClock() {
  if (micHot()) lastHotMs = millis();
}

bool micQuietLong(uint32_t holdMs) {
  return (millis() - lastHotMs) > holdMs;
}
