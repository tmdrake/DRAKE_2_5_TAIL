#include "mic.h"

#include "spectrum.h"
#include "state.h"

static uint16_t rawCached = 0;
static float env = 0;
static float peak = 80;
static uint32_t lastTick = 0;
static uint32_t lastHotMs = 0;
static const uint32_t kTickMs = 2;
static const int kDeadband = 4;

void micBegin() {
  env = 0;
  peak = 80;
  rawCached = 0;
}

void micTick() {
  uint32_t now = millis();
  if (now - lastTick < kTickMs) return;
  lastTick = now;

  float level;
  if (spectrumReady()) {
    rawCached = spectrumTriggerRaw();
    level = (float)rawCached;
  } else {
    rawCached = 0;
    level = 0;
  }
  if (level < kDeadband) level = 0;

  if (level > env)
    env = env * 0.35f + level * 0.65f;
  else
    env = env * 0.90f + level * 0.10f;

  rawCached = (uint16_t)constrain((int)env, 0, 4000);

  if (env > peak) peak = env;
  peak *= 0.9985f;
  if (peak < 30) peak = 30;

  if (gState.soundOn && rawCached > gState.gate) lastHotMs = now;
}

uint16_t micRaw() { return rawCached; }

float micNorm01() {
  if (spectrumReady()) {
    float n = spectrumTrigger01();
    if (n < 0) n = 0;
    if (n > 1) n = 1;
    return n;
  }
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
