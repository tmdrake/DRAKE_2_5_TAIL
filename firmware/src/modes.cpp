#include "modes.h"

#include <cmath>
#include <cstring>

#include "bpm.h"
#include "leds.h"
#include "mic.h"
#include "spectrum.h"
#include "state.h"

static uint16_t hue = 0;
static float breath = 0;
static bool breathDown = false;
static uint8_t fireHeat[16];
static uint8_t vuPeak = 0;
static uint32_t lastFrame = 0;
static uint8_t sparkleAge[16];
static int policePos = 0;
static bool policeDir = false;

// 2.0 soundloop wheel (sound_activate.ino)
static float cR = 1.0f, cG = 0.0f, cB = 0.0f;
static uint16_t wheelHue = 0;
static int floodK = 0;
static int floodCol = 0;
static bool floodInited = false;
static uint32_t floodLast = 0;
static bool wasFlooding = false;
static int idleBri = 0;
static bool idleDown = false;
static uint32_t idleLast = 0;
static uint32_t beatOrigin = 0;

static uint32_t frameMs() {
  // Drake 2.0: V 0 = 40 ms flood, V 100 = 8 ms. Wider so the slider is obvious.
  int s = constrain((int)gState.speed, 0, 100);
  return (uint32_t)map(s, 0, 100, 100, 8);
}

void modesReset() {
  hue = 0;
  breath = 0;
  breathDown = false;
  vuPeak = 0;
  policePos = 0;
  policeDir = false;
  cR = 1.0f;
  cG = 0.0f;
  cB = 0.0f;
  wheelHue = 0;
  floodK = 0;
  floodCol = 0;
  floodInited = false;
  floodLast = 0;
  wasFlooding = false;
  idleBri = 0;
  idleDown = false;
  idleLast = 0;
  beatOrigin = 0;
  memset(fireHeat, 0, sizeof(fireHeat));
  memset(sparkleAge, 0, sizeof(sparkleAge));
  lastFrame = 0;
}

// Mode 5 (Solid-adjacent theme pulse). Not the M0/M1 keep-alive.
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

// Drake 2.0 fading() — M0/M1 idle only.
// 50 ms ticks, 0→75→0, fixed purple-blue (150,0,255). Not Speed.
static void resetIdlePulse() {
  idleBri = 0;
  idleDown = false;
  idleLast = 0;
}

static void idlePurplePulse() {
  uint32_t now = millis();
  if (now - idleLast < 50) return;
  idleLast = now;
  if (idleDown)
    idleBri--;
  else
    idleBri++;
  if (idleBri >= 75)
    idleDown = true;
  else if (idleBri <= 0) {
    idleDown = false;
    idleBri = 0;
  }
  float k = idleBri / 100.0f;
  ledsFill((uint8_t)(150.0f * k), 0, (uint8_t)(255.0f * k));
  ledsShow();
}

static bool soundIdle() {
  if (!gState.soundOn) return true;
  return !micHot() && micQuietLong(2500);
}

static void hueToRgb(uint16_t h, float* r, float* g, float* b) {
  uint8_t sextant = (uint8_t)(h / 10923);
  uint16_t rem = h % 10923;
  float t = rem / 10923.0f;
  switch (sextant % 6) {
    case 0:
      *r = 1;
      *g = t;
      *b = 0;
      break;
    case 1:
      *r = 1 - t;
      *g = 1;
      *b = 0;
      break;
    case 2:
      *r = 0;
      *g = 1;
      *b = t;
      break;
    case 3:
      *r = 0;
      *g = 1 - t;
      *b = 1;
      break;
    case 4:
      *r = t;
      *g = 0;
      *b = 1;
      break;
    default:
      *r = 1;
      *g = 0;
      *b = 1 - t;
      break;
  }
}

static void cycleRgb(int col) {
  switch (col) {
    case 0:
      cR = 1;
      cG = 0;
      cB = 0;
      break;
    case 1:
      cR = 1;
      cG = 0.55f;
      cB = 0;
      break;
    case 2:
      cR = 0;
      cG = 1;
      cB = 0;
      break;
    case 3:
      cR = 0;
      cG = 0.7f;
      cB = 1;
      break;
    case 4:
      cR = 0.15f;
      cG = 0;
      cB = 1;
      break;
    case 5:
      cR = 0.85f;
      cG = 0;
      cB = 0.7f;
      break;
    default:
      cR = 1;
      cG = 0;
      cB = 0;
      break;
  }
}

// G always wakes on broadband mic. Inject source is SRC0/1/2 (NVS).
static float injectBright() {
  float n = micNorm01();
  float k = spectrumReady() ? spectrumTrigger01() : n;
  switch (gState.injectSrc) {
    case 0:
      return n;  // mic / 2.0
    case 2:
      return k;  // selected FFT band only
    default:
      return n * (0.45f + 0.55f * k);  // mix
  }
}

// Drake 2.0 soundloop: shift + inject. Phase = HSV wheel; Pulse = 6-step.
static void soundFlood(bool stepped) {
  uint32_t now = millis();
  uint32_t refresh = frameMs();
  if (refresh < 8) refresh = 8;
  if (now - floodLast < refresh) return;
  floodLast = now;

  if (!floodInited) {
    if (stepped)
      cycleRgb(0);
    else
      hueToRgb(wheelHue, &cR, &cG, &cB);
    floodInited = true;
  }

  float bright = injectBright();
  uint16_t n = ledsCount();
  ledsShiftDown();
  if (bright < 0.04f)
    ledsSet(0, 0, 0, 0);
  else
    ledsSet(0, (uint8_t)(bright * cR * 255.0f + 0.5f),
            (uint8_t)(bright * cG * 255.0f + 0.5f),
            (uint8_t)(bright * cB * 255.0f + 0.5f));
  ledsShow();

  if (!stepped) {
    // 2.0: 400 + loud*1400 per tick. V also scales the spin so Speed is visible.
    float v = constrain((int)gState.speed, 0, 100) / 100.0f;
    uint16_t step = (uint16_t)((400.0f + bright * 1400.0f) * (0.35f + 1.65f * v));
    wheelHue = (uint16_t)(wheelHue + step);
    hueToRgb(wheelHue, &cR, &cG, &cB);
  }

  floodK++;
  if (floodK >= (int)n) {
    floodCol = (floodCol + 1) % 6;
    if (stepped) cycleRgb(floodCol);
    floodK = 0;
  }
}

static void modeSoundPhase() {
  if (soundIdle()) {
    if (wasFlooding) {
      resetIdlePulse();
      floodInited = false;
      wasFlooding = false;
    }
    idlePurplePulse();
    return;
  }
  wasFlooding = true;
  soundFlood(false);
}

static void modeSoundPulse() {
  if (soundIdle()) {
    if (wasFlooding) {
      resetIdlePulse();
      floodInited = false;
      wasFlooding = false;
    }
    idlePurplePulse();
    return;
  }
  wasFlooding = true;
  soundFlood(true);
}

static void modeVu() {
  // Drake 2.0 soundcheck / vugraph — rising bar + peak hold on 11 spikes.
  static float bar = 0;
  static float hold = 0;
  float n = micNorm01();
  if (n > bar)
    bar = n;
  else
    bar = bar * 0.70f + n * 0.30f;
  if (n > hold)
    hold = n;
  else {
    hold -= 0.012f;
    if (hold < bar) hold = bar;
  }
  if (hold < 0) hold = 0;

  int nPix = (int)ledsCount();
  int lit = (int)(bar * nPix + 0.5f);
  if (lit < 0) lit = 0;
  if (lit > nPix) lit = nPix;
  int peakIdx = (int)(hold * (nPix - 1) + 0.5f);
  if (peakIdx < 0) peakIdx = 0;
  if (peakIdx > nPix - 1) peakIdx = nPix - 1;

  ledsClear();
  for (int i = 0; i < lit; i++) {
    uint8_t t = (lit <= 1) ? 0 : (uint8_t)((i * 255) / (lit - 1));
    ledsSet((uint16_t)i, (uint8_t)(150 + t / 4), 0, (uint8_t)(255 - t / 3));
  }
  if ((int)(hold * 100 + 0.5f) >= 3 && peakIdx >= lit - 1)
    ledsSet((uint16_t)peakIdx, 255, 200, 255);
  vuPeak = (uint8_t)lit;
  ledsShow();
}

static void modeEqualizer() {
  // 16 log bands → 11 spikes. Gold = selected trigger (K). Idle is gated in FFT.
  uint16_t nled = ledsCount();
  ledsClear();
  if (!spectrumReady()) {
    ledsShow();
    return;
  }
  uint8_t b[SPEC_BANDS];
  spectrumCopyBands(b);
  uint8_t sel = gState.triggerBand;
  if (sel >= SPEC_BANDS) sel = 0;
  for (uint16_t i = 0; i < nled; i++) {
    uint8_t src = (uint8_t)(i * SPEC_BANDS / nled);
    if (src >= SPEC_BANDS) src = SPEC_BANDS - 1;
    float n = b[src] / 255.0f;
    if (src == sel)
      ledsSet(i, 255, (uint8_t)(80 + 140 * n), 0);
    else
      ledsSet(i, (uint8_t)(40 + 80 * n), (uint8_t)(20 * n),
              (uint8_t)(80 + 175 * n));
  }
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

static void modeBeat() {
  uint16_t bpm = bpmValue();
  uint32_t now = millis();
  uint32_t onset = bpmLastOnsetMs();
  if (onset && (now - onset) < 35) {
    beatOrigin = onset;
  }
  if (bpm < 70) {
    beatOrigin = 0;
    float k = 0.12f;
    ledsFill((uint8_t)(gState.r * k), (uint8_t)(gState.g * k),
             (uint8_t)(gState.b * k));
    ledsShow();
    return;
  }
  uint32_t period = 60000UL / bpm;
  if (beatOrigin == 0) beatOrigin = now;
  uint32_t age = (now - beatOrigin) % period;
  uint32_t decay = period / 4;
  if (decay < 70) decay = 70;
  if (decay > 160) decay = 160;
  float k = 0;
  if (age < decay) k = 1.0f - (float)age / (float)decay;
  k = 0.06f + 0.94f * k;
  ledsFill((uint8_t)(gState.r * k + 0.5f), (uint8_t)(gState.g * k + 0.5f),
           (uint8_t)(gState.b * k + 0.5f));
  ledsShow();
}

void modesTick() {
  if (ledsFlashActive()) {
    ledsTickFlash();
    return;
  }

  uint32_t now = millis();
  uint8_t m = gState.policeExtra ? 11
                                : (gState.eqExtra ? 12
                                                 : (gState.beatExtra ? 13
                                                                     : gState.mode));

  // Sound / VU / EQ / BEAT run every loop so the envelope stays live.
  bool always = (m == 0 || m == 1 || m == 2 || m == 12 || m == 13);
  if (!always && now - lastFrame < frameMs()) return;
  if (m == 5) {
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
    case 12:
      modeEqualizer();
      break;
    case 13:
      modeBeat();
      break;
    default:
      modeBreathe();
      break;
  }
}
