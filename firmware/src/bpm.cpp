#include "bpm.h"

#include <cstring>

// Onset flux → IOI histogram → 70–180 BPM + hold.
// Called once per FFT frame (~39 Hz) from spectrum task.

static const int kBpmLo = 70;
static const int kBpmHi = 180;
static const int kHistN = kBpmHi - kBpmLo + 1;  // 111
static const uint32_t kMinGapMs = 200;
static const uint32_t kHoldMs = 4000;

static float lastE = 0;
static float fluxEma = 8;
static uint32_t lastOnsetMs = 0;
static uint16_t hist[kHistN];
static uint16_t held = 0;
static uint8_t conf = 0;
static uint32_t lastGoodMs = 0;
static uint8_t decayCtr = 0;

static int foldBpm(int b) {
  if (b <= 0) return 0;
  while (b < kBpmLo) b *= 2;
  while (b > kBpmHi) b = (b + 1) / 2;
  if (b < kBpmLo || b > kBpmHi) return 0;
  return b;
}

void bpmOnFrame(float energy) {
  float flux = energy - lastE;
  if (flux < 0) flux = 0;
  lastE = energy;

  fluxEma = 0.92f * fluxEma + 0.08f * flux;
  float thr = fluxEma * 2.4f + 6.0f;

  uint32_t now = millis();
  if (flux > thr && (now - lastOnsetMs) >= kMinGapMs) {
    uint32_t ioi = lastOnsetMs ? (now - lastOnsetMs) : 0;
    lastOnsetMs = now;
    if (ioi >= 167 && ioi <= 1714) {
      int b = foldBpm((int)(60000.0f / (float)ioi + 0.5f));
      if (b) {
        int i = b - kBpmLo;
        uint16_t v = hist[i] + 5;
        if (v > 80) v = 80;
        hist[i] = v;
        if (i > 0) hist[i - 1] = (uint16_t)(hist[i - 1] + 1);
        if (i + 1 < kHistN) hist[i + 1] = (uint16_t)(hist[i + 1] + 1);
      }
    }
  }

  if (++decayCtr >= 10) {
    decayCtr = 0;
    for (int i = 0; i < kHistN; i++) {
      if (hist[i] > 0) hist[i]--;
    }
  }

  int bestI = 0, bestV = 0, second = 0, sum = 0;
  for (int i = 0; i < kHistN; i++) {
    int v = hist[i];
    sum += v;
    if (v > bestV) {
      second = bestV;
      bestV = v;
      bestI = i;
    } else if (v > second) {
      second = v;
    }
  }

  int cand = bestI + kBpmLo;
  uint8_t c = 0;
  if (sum >= 8 && bestV >= 4) {
    c = (uint8_t)((bestV * 100) / (sum + 1));
    if (c > 100) c = 100;
    if (second > 0 && bestV * 100 < second * 140) {
      c = (uint8_t)((c * 2) / 3);
    }
  }

  if (c >= 28) {
    if (held == 0 || abs(cand - (int)held) <= 8 || c + 8 >= conf) {
      held = (uint16_t)cand;
      lastGoodMs = now;
    }
    conf = c;
  } else if (now - lastGoodMs > kHoldMs) {
    held = 0;
    conf = 0;
  } else if (conf > 0) {
    conf--;
  }
}

uint16_t bpmValue() { return held; }

uint8_t bpmConf() { return conf; }

uint32_t bpmLastOnsetMs() { return lastOnsetMs; }

void bpmCopyHist(uint8_t out[BHIST_BARS]) {
  uint16_t acc[BHIST_BARS];
  memset(acc, 0, sizeof(acc));
  for (int i = 0; i < kHistN; i++) {
    int bar = i / 5;
    if (bar >= BHIST_BARS) bar = BHIST_BARS - 1;
    uint16_t s = acc[bar] + hist[i];
    if (s < acc[bar]) s = 65535;
    acc[bar] = s;
  }
  uint16_t peak = 1;
  for (int i = 0; i < BHIST_BARS; i++) {
    if (acc[i] > peak) peak = acc[i];
  }
  for (int i = 0; i < BHIST_BARS; i++) {
    out[i] = (uint8_t)((acc[i] * 255UL) / peak);
  }
}

String buildBhist() {
  uint8_t b[BHIST_BARS];
  bpmCopyHist(b);
  String s = "BHIST";
  for (int i = 0; i < BHIST_BARS; i++) {
    s += (i == 0) ? ' ' : ',';
    s += String(b[i]);
  }
  return s;
}
