#include "modes.h"

#include <cmath>
#include <cstring>

#include "leds.h"
#include "mic.h"
#include "spectrum.h"
#include "state.h"

static uint16_t hue = 0;
static uint8_t pulseCol = 0;
static float breath = 0;
static bool breathDown = false;
static uint8_t fireHeat[16];
static uint8_t vuPeak = 0;
static uint32_t lastFrame = 0;
static uint8_t sparkleAge[16];
static int policePos = 0;
static bool policeDir = false;

static const uint8_t kPulse[6][3] = {
    {255, 0, 0},   {128, 128, 0}, {0, 255, 0},
    {0, 128, 128}, {0, 0, 255},   {128, 0, 128},
};

static uint32_t frameMs() {
  // speed 0 = slow, 100 = fast
  int s = constrain((int)gState.speed, 0, 100);
  return (uint32_t)map(s, 0, 100, 80, 12);
}

void modesReset() {
  hue = 0;
  pulseCol = 0;
  breath = 0;
  breathDown = false;
  vuPeak = 0;
  policePos = 0;
  policeDir = false;
  memset(fireHeat, 0, sizeof(fireHeat));
  memset(sparkleAge, 0, sizeof(sparkleAge));
  lastFrame = 0;
}

static void idleBreathe() {
  if (breathDown)
    breath -= 1.2f;
  else
    breath += 1.2f;
  if (breath >= 70) breathDown = true;
  if (breath <= 8) breathDown = false;
  float k = breath / 100.0f;
  ledsFill((uint8_t)(gState.r * k), (uint8_t)(gState.g * k),
           (uint8_t)(gState.b * k));
  ledsShow();
}

static void modeSoundPhase() {
  if (!micHot() && micQuietLong(2500)) {
    idleBreathe();
    return;
  }
  float n = micNorm01();
  hue += (uint16_t)(1 + n * 8);
  uint32_t c = ledsWheel((uint8_t)(hue & 255));
  uint8_t r, g, b;
  ledsUnpack(c, &r, &g, &b);
  r = (uint8_t)(r * n);
  g = (uint8_t)(g * n);
  b = (uint8_t)(b * n);
  if (n < 0.08f) {
    idleBreathe();
    return;
  }
  ledsFill(r, g, b);
  ledsShow();
}

static void modeSoundPulse() {
  if (!micHot() && micQuietLong(2500)) {
    idleBreathe();
    return;
  }
  float n = micNorm01();
  static uint32_t lastShift = 0;
  uint32_t now = millis();
  if (now - lastShift >= frameMs()) {
    lastShift = now;
    ledsShiftDown();
    const uint8_t* p = kPulse[pulseCol];
    ledsSet(0, (uint8_t)(p[0] * n), (uint8_t)(p[1] * n), (uint8_t)(p[2] * n));
    if ((hue++ % ledsCount()) == 0) pulseCol = (pulseCol + 1) % 6;
    ledsShow();
  }
}

static void modeVu() {
  uint16_t nled = ledsCount();
  ledsClear();
  if (spectrumReady()) {
    uint8_t b[SPEC_BANDS];
    spectrumCopyBands(b);
    uint8_t sel = gState.triggerBand;
    if (sel >= SPEC_BANDS) sel = 0;
    for (uint16_t i = 0; i < nled; i++) {
      uint8_t src = (uint8_t)(i * SPEC_BANDS / nled);
      if (src >= SPEC_BANDS) src = SPEC_BANDS - 1;
      float n = b[src] / 255.0f;
      bool pick = (src == sel);
      if (pick)
        ledsSet(i, 255, (uint8_t)(80 + 140 * n), 0);
      else
        ledsSet(i, (uint8_t)(40 + 80 * n), (uint8_t)(20 * n),
                (uint8_t)(80 + 175 * n));
    }
    ledsShow();
    return;
  }
  float n = micNorm01();
  uint16_t lit = (uint16_t)(n * nled + 0.4f);
  if (lit > nled) lit = nled;
  if (lit > vuPeak) vuPeak = (uint8_t)lit;
  static uint32_t lastDecay = 0;
  if (millis() - lastDecay > 80) {
    lastDecay = millis();
    if (vuPeak > 0) vuPeak--;
  }
  for (uint16_t i = 0; i < lit && i < nled; i++) {
    uint8_t t = (uint8_t)(i * 255 / nled);
    ledsSet(i, t, 40, 255 - t);
  }
  if (vuPeak > 0 && vuPeak <= nled) ledsSet(vuPeak - 1, 255, 80, 0);
  ledsShow();
}

static void modeRainbow() {
  hue += 2;
  for (uint16_t i = 0; i < ledsCount(); i++) {
    uint32_t c = ledsWheel((uint8_t)((i * 256 / ledsCount() + hue) & 255));
    uint8_t r, g, b;
    ledsUnpack(c, &r, &g, &b);
    ledsSet(i, r, g, b);
  }
  ledsShow();
}

static void modeComet() {
  ledsShiftDown();
  ledsSet(0, random(40, 220), random(20, 180), random(80, 255));
  ledsShow();
}

static void modeBreathe() { idleBreathe(); }

static void modeFire() {
  uint16_t n = ledsCount();
  for (uint16_t i = 0; i < n; i++) {
    int cool = random(0, 18);
    fireHeat[i] = (fireHeat[i] > cool) ? fireHeat[i] - cool : 0;
  }
  for (int k = n - 1; k >= 2; k--) {
    fireHeat[k] = (fireHeat[k - 1] + fireHeat[k - 2] + fireHeat[k - 2]) / 3;
  }
  fireHeat[0] = random(140, 255);
  fireHeat[1] = random(80, 200);
  for (uint16_t i = 0; i < n; i++) {
    uint8_t t = fireHeat[i];
    uint8_t r = t;
    uint8_t g = t > 80 ? (uint8_t)((t - 80) * 1.4f) : 0;
    uint8_t b = t > 200 ? (uint8_t)(t - 200) : 0;
    ledsSet(i, r, g > 160 ? 160 : g, b);
  }
  ledsShow();
}

static void modeSparkle() {
  uint16_t n = ledsCount();
  for (uint16_t i = 0; i < n; i++) {
    if (sparkleAge[i] > 0) sparkleAge[i]--;
    if (sparkleAge[i] == 0 && random(0, 18) == 0) sparkleAge[i] = 12;
    float k = sparkleAge[i] / 12.0f;
    ledsSet(i, (uint8_t)(gState.r * k), (uint8_t)(gState.g * k),
            (uint8_t)(gState.b * k));
  }
  ledsShow();
}

static void modeWave() {
  hue += 4;
  uint16_t n = ledsCount();
  for (uint16_t i = 0; i < n; i++) {
    float s = (sinf((i / (float)n) * 6.28318f + hue * 0.04f) + 1.0f) * 0.5f;
    s = 0.15f + s * 0.85f;
    ledsSet(i, (uint8_t)(gState.r * s), (uint8_t)(gState.g * s),
            (uint8_t)(gState.b * s));
  }
  ledsShow();
}

static void modeSolid() {
  ledsFill(gState.r, gState.g, gState.b);
  ledsShow();
}

static void modeBlackout() {
  ledsClear();
  ledsShow();
}

static void modePolice() {
  uint16_t n = ledsCount();
  ledsClear();
  int a = policePos;
  int b = (int)n - 1 - policePos;
  if (a >= 0 && a < (int)n) ledsSet((uint16_t)a, 255, 0, 0);
  if (b >= 0 && b < (int)n && b != a) ledsSet((uint16_t)b, 0, 0, 255);
  if (policeDir)
    policePos--;
  else
    policePos++;
  if (policePos >= (int)n - 1) policeDir = true;
  if (policePos <= 0) policeDir = false;
  ledsShow();
}

void modesTick() {
  if (ledsFlashActive()) {
    ledsTickFlash();
    return;
  }

  uint32_t now = millis();
  uint8_t m = gState.policeExtra ? 11 : gState.mode;

  // Sound / VU run every loop so the envelope stays live.
  bool always = (m == 0 || m == 1 || m == 2);
  if (!always && now - lastFrame < frameMs()) return;
  if (m == 0 || m == 5) {
    if (now - lastFrame < 40) return;
  }
  lastFrame = now;

  switch (m) {
    case 0:
      modeSoundPhase();
      break;
    case 1:
      modeSoundPulse();
      break;
    case 2:
      modeVu();
      break;
    case 3:
      modeRainbow();
      break;
    case 4:
      modeComet();
      break;
    case 5:
      modeBreathe();
      break;
    case 6:
      modeFire();
      break;
    case 7:
      modeSparkle();
      break;
    case 8:
      modeWave();
      break;
    case 9:
      modeSolid();
      break;
    case 10:
      modeBlackout();
      break;
    case 11:
      modePolice();
      break;
    default:
      modeBreathe();
      break;
  }
}
