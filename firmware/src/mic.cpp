#include "mic.h"

#include "spectrum.h"
#include "state.h"

// Drake 2.0 ballistics: |sample − 1.25 V| → EMA → noise floor → excess / peak.
// The sampler owns MIC_PIN (GPIO36 on the WROOM-32, GPIO1 on the SuperMini),
// so the abs-peak comes from the FFT core's last frame.

static uint16_t rawCached = 0;
static float ema = 0;
static float noiseFloor = 0;
static float scalePeak = 80;
static float lastNorm = 0;
static uint32_t lastTick = 0;
static uint32_t lastHotMs = 0;

static const uint32_t kTickMs = 5;  // 2.0 MIC_STREAM_MS
static const int kDeadband = 12;
static const float kScaleMin = 60.0f;

void micBegin() {
  ema = 0;
  noiseFloor = 0;
  scalePeak = 80;
  lastNorm = 0;
  rawCached = 0;
}

void micTick() {
  uint32_t now = millis();
  if (now - lastTick < kTickMs) return;
  lastTick = now;

  float peak = 0;
  if (spectrumReady()) peak = (float)spectrumEnvPeak();
  if (peak < kDeadband) peak = 0;

  float gain = (gState.preamp / 100.0f) * (gState.amp / 100.0f);
  peak *= gain;

  if (peak > ema)
    ema = 0.55f * peak + 0.45f * ema;
  else
    ema = 0.20f * peak + 0.80f * ema;

  long smoothed = (long)(ema + 0.5f);
  if (smoothed < 2) {
    smoothed = 0;
    ema = 0;
  }
  rawCached = (uint16_t)constrain((int)smoothed, 0, 4000);

  float sf = (float)smoothed;
  if (noiseFloor < 1.0f)
    noiseFloor = sf;
  else if (sf < noiseFloor)
    noiseFloor = 0.20f * sf + 0.80f * noiseFloor;
  else
    noiseFloor = 0.0015f * sf + 0.9985f * noiseFloor;

  long floorI = (long)(noiseFloor + 0.5f);
  long margin = 12 + floorI / 20;
  long excess = (long)rawCached - floorI - margin;
  if (excess < 0) excess = 0;

  if (excess > (long)scalePeak)
    scalePeak = (float)excess;
  else if (scalePeak > kScaleMin)
    scalePeak = scalePeak * 0.99f;
  if (scalePeak < kScaleMin) scalePeak = kScaleMin;

  float n = (float)excess / scalePeak;
  if (n > 1) n = 1;
  if (n < 0.04f) n = 0;
  lastNorm = n;

  if (micHot()) lastHotMs = now;
}

uint16_t micRaw() { return rawCached; }

float micNorm01() { return lastNorm; }

bool micHot() {
  // Drake 2.0: enableSound && micLevelCached > micGate (raw envelope).
  return gState.soundOn && rawCached > gState.gate;
}

void micNoteQuietClock() {
  if (micHot()) lastHotMs = millis();
}

void micForceIdle() { lastHotMs = 0; }

bool micQuietLong(uint32_t holdMs) {
  return (millis() - lastHotMs) > holdMs;
}
