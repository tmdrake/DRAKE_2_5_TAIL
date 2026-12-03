#include "spectrum.h"

#include <cstring>
#include <math.h>

#include <arduinoFFT.h>
#include <driver/adc.h>
#include <driver/gpio.h>
#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#include <driver/i2s.h>
#endif

#include "bpm.h"
#include "pins.h"
#include "state.h"

// 20 kHz / 512-sample / 16-band FFT on core 0 (radio also lives there —
// priority 1 so NimBLE wins). Loop stays on core 1.
// Classic ESP32: I2S built-in ADC, GPIO36 / ADC1_CH0.
// ESP32-S3 has no I2S_MODE_ADC_BUILT_IN. Continuous ADC DMA instead,
// GPIO1 / ADC1_CH0. Both paths scale back to 12-bit counts so
// MIC_BIAS_COUNTS (~1551) and the FFT / VU math stay the same.

#if defined(CONFIG_IDF_TARGET_ESP32S3)
#if MIC_PIN != 1
#error "adcBegin() is wired for GPIO1 / ADC1_CHANNEL_0 — update pins.h and spectrum.cpp together"
#endif
#else
#if MIC_PIN != 36
#error "i2sBegin() is wired for GPIO36 / ADC1_CHANNEL_0 — update pins.h and spectrum.cpp together"
#endif
#endif

static const uint16_t kBandHz[SPEC_BANDS] = {
    50,  75,   110,  165,  250,  375,  560,  840,
    1250, 1900, 2800, 4200, 5600, 7000, 8400, 9800};

static double vReal[SPEC_FFT_N];
static double vImag[SPEC_FFT_N];
static arduinoFFT FFT = arduinoFFT(vReal, vImag, SPEC_FFT_N, SPEC_SAMPLE_HZ);

static uint8_t bands[SPEC_BANDS];
static float trigger01 = 0;
static uint16_t triggerRaw = 0;
static uint16_t envPeakAbs = 0;
static uint16_t dcMean = 0;
static float bandPeak[SPEC_BANDS];
static float bandFloor[SPEC_BANDS];
static float bassEnergy = 0;
static volatile bool ready = false;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

static int binForHz(float hz) {
  int b = (int)(hz * SPEC_FFT_N / (float)SPEC_SAMPLE_HZ + 0.5f);
  if (b < 1) b = 1;
  if (b > SPEC_FFT_N / 2 - 1) b = SPEC_FFT_N / 2 - 1;
  return b;
}

static void foldBands() {
  int prev = 1;
  float bassAcc = 0;
  for (int i = 0; i < SPEC_BANDS; i++) {
    float hiHz = (i + 1 < SPEC_BANDS)
                     ? (kBandHz[i] + kBandHz[i + 1]) * 0.5f
                     : (SPEC_SAMPLE_HZ * 0.5f);
    int hi = binForHz(hiHz);
    if (hi <= prev) hi = prev + 1;
    double acc = 0;
    int n = 0;
    for (int b = prev; b < hi && b < SPEC_FFT_N / 2; b++) {
      acc += vReal[b];
      n++;
    }
    prev = hi;
    float mag = (n > 0) ? (float)(acc / n) : 0;
    // Per-band floor (2.0-style). Adaptive peak-of-mag made idle hiss
    // look like a dancing EQ — especially at GN0 60 dB + no LPF + BLE hash.
    if (bandFloor[i] < 1.0f)
      bandFloor[i] = mag;
    else if (mag < bandFloor[i])
      bandFloor[i] = 0.18f * mag + 0.82f * bandFloor[i];
    else
      bandFloor[i] = 0.002f * mag + 0.998f * bandFloor[i];

    float margin = bandFloor[i] * 1.85f + 16.0f;
    float excess = mag - margin;
    if (excess < 0) excess = 0;
    // Whole-frame silence (|sample−1.25V| deadband) → bars off.
    if (envPeakAbs < 12) excess = 0;

    if (excess > bandPeak[i])
      bandPeak[i] = excess;
    else
      bandPeak[i] *= 0.985f;
    if (bandPeak[i] < 24) bandPeak[i] = 24;
    float nrm = excess / bandPeak[i];
    if (nrm < 0.07f) nrm = 0;
    if (nrm > 1) nrm = 1;
    bands[i] = (uint8_t)(nrm * 255.0f);
    if (i < 3) bassAcc += excess;
  }
  bassEnergy = bassAcc * (1.0f / 3.0f);
}

static void applyTrigger() {
  uint8_t k = gState.triggerBand;
  if (k >= SPEC_BANDS) k = 0;
  float n = bands[k] / 255.0f;
  float gain = (gState.preamp / 100.0f) * (gState.amp / 100.0f);
  n *= gain;
  if (n > 1) n = 1;
  trigger01 = n;
  triggerRaw = (uint16_t)(n * 2000.0f);
}

#if defined(CONFIG_IDF_TARGET_ESP32S3)

// IDF 4.4 S3 DMA records are 4 bytes, type2:
//   bits 11:0  data (12-bit field)
//   bit  12    called "reserved"; on this silicon it is the MSB of a
//              13-bit result (0–8191). 12-bit mode leaves it clear.
//   bits 16:13 channel (values >= ADC_CHANNEL_MAX are invalid)
//   bit  17    unit (0 = ADC1)
static const uint32_t kAdcResultBytes = SOC_ADC_DIGI_RESULT_BYTES;

static bool adcBegin() {
  adc_digi_init_config_t init = {};
  init.max_store_buf_size = 4096;
  init.conv_num_each_intr = 256;
  init.adc1_chan_mask = 1UL << ADC1_CHANNEL_0;
  init.adc2_chan_mask = 0;
  if (adc_digi_initialize(&init) != ESP_OK) return false;

  // Pattern .unit is adc_ll_num_t (ADC_NUM_1 == 0), not adc_unit_t.
  // ADC_UNIT_1 is 1, and adc_digi_controller_configure() rejects it on
  // the S3: SOC_ADC_DIG_SUPPORTED_UNIT() is true only for unit 0.
  adc_digi_pattern_config_t pattern = {};
  pattern.atten = ADC_ATTEN_DB_12;
  pattern.channel = ADC1_CHANNEL_0;
  pattern.unit = 0;
  pattern.bit_width = SOC_ADC_DIGI_MAX_BITWIDTH;

  adc_digi_configuration_t cfg = {};
  cfg.conv_limit_en = false;
  cfg.conv_limit_num = 0;
  cfg.pattern_num = 1;
  cfg.adc_pattern = &pattern;
  cfg.sample_freq_hz = SPEC_SAMPLE_HZ;
  cfg.conv_mode = ADC_CONV_SINGLE_UNIT_1;
  cfg.format = ADC_DIGI_OUTPUT_FORMAT_TYPE2;
  if (adc_digi_controller_configure(&cfg) != ESP_OK) {
    adc_digi_deinitialize();
    return false;
  }
  if (adc_digi_start() != ESP_OK) {
    adc_digi_deinitialize();
    return false;
  }
  return true;
}

static bool readFrameS3() {
  // Static so the 8 KB FFT task stack is not also holding the DMA chunk.
  static uint16_t raw[SPEC_FFT_N];
  alignas(4) static uint8_t buf[1024];
  int have = 0;
  TickType_t deadline = xTaskGetTickCount() + pdMS_TO_TICKS(80);

  while (have < SPEC_FFT_N) {
    if ((int32_t)(xTaskGetTickCount() - deadline) >= 0) return false;
    uint32_t got = 0;
    esp_err_t err = adc_digi_read_bytes(buf, sizeof(buf), &got, 20);
    // INVALID_STATE means the ring buffer overflowed. The bytes just
    // returned are still a contiguous chunk, but they do not continue
    // the samples already stored in raw[]. Start the frame over.
    if (err == ESP_ERR_INVALID_STATE) {
      have = 0;
    } else if (err == ESP_ERR_TIMEOUT) {
      continue;
    } else if (err != ESP_OK) {
      return false;
    }
    for (uint32_t i = 0; i + kAdcResultBytes <= got && have < SPEC_FFT_N;
         i += kAdcResultBytes) {
      const adc_digi_output_data_t* p =
          reinterpret_cast<const adc_digi_output_data_t*>(&buf[i]);
      if (p->type2.unit != 0) continue;
      if (p->type2.channel != ADC1_CHANNEL_0) continue;
      raw[have++] = (uint16_t)(p->val & 0x1FFF);
    }
  }

  // Pick the scaling whose mean is closer to the MAX9814 1.25 V mid
  // (~1551 in 12-bit). 13-bit results are >> 1 so the rest of the
  // FFT / VU math keeps seeing 12-bit counts.
  const int mid = (int)MIC_BIAS_COUNTS;
  double mean12 = 0, mean13 = 0;
  for (int i = 0; i < SPEC_FFT_N; i++) {
    mean12 += (raw[i] & 0x0FFF);
    mean13 += (raw[i] >> 1);
  }
  mean12 /= SPEC_FFT_N;
  mean13 /= SPEC_FFT_N;
  int use13 = (fabs(mean13 - mid) < fabs(mean12 - mid)) ? 1 : 0;
  double mean = use13 ? mean13 : mean12;

  int peakAbs = 0;
  for (int i = 0; i < SPEC_FFT_N; i++) {
    int s = use13 ? (int)(raw[i] >> 1) : (int)(raw[i] & 0x0FFF);
    int d = s - (int)(mean + 0.5);  // AC vs measured DC (1.25 V-ish)
    if (d < 0) d = -d;
    if (d > peakAbs) peakAbs = d;
    vReal[i] = (double)s - mean;
    vImag[i] = 0;
  }
  envPeakAbs = (uint16_t)peakAbs;
  dcMean = (uint16_t)(mean + 0.5);
  return true;
}

#else

static bool i2sBegin() {
  i2s_config_t cfg = {
      .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_ADC_BUILT_IN),
      .sample_rate = SPEC_SAMPLE_HZ,
      .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
      .channel_format = I2S_CHANNEL_FMT_ONLY_RIGHT,
      .communication_format = I2S_COMM_FORMAT_STAND_I2S,
      .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
      .dma_buf_count = 4,
      .dma_buf_len = 256,
      .use_apll = false,
      .tx_desc_auto_clear = false,
      .fixed_mclk = 0,
  };
  if (i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL) != ESP_OK) return false;
  if (i2s_set_adc_mode(ADC_UNIT_1, ADC1_CHANNEL_0) != ESP_OK) return false;
  adc1_config_channel_atten(ADC1_CHANNEL_0, ADC_ATTEN_DB_12);
  if (i2s_adc_enable(I2S_NUM_0) != ESP_OK) return false;
  return true;
}

static bool readFrameI2s() {
  int16_t raw[SPEC_FFT_N];
  size_t got = 0;
  if (i2s_read(I2S_NUM_0, raw, sizeof(raw), &got, pdMS_TO_TICKS(80)) != ESP_OK) {
    return false;
  }
  int n = (int)(got / sizeof(int16_t));
  if (n < SPEC_FFT_N) return false;

  // I2S ADC 12-bit may sit in bits 11:0 or 15:4. Pick the packing
  // whose mean is closer to the MAX9814 1.25 V mid (~1551).
  const int mid = (int)MIC_BIAS_COUNTS;
  double mean0 = 0, mean4 = 0;
  for (int i = 0; i < SPEC_FFT_N; i++) {
    mean0 += (raw[i] & 0x0FFF);
    mean4 += ((raw[i] >> 4) & 0x0FFF);
  }
  mean0 /= SPEC_FFT_N;
  mean4 /= SPEC_FFT_N;
  int shift = (fabs(mean4 - mid) < fabs(mean0 - mid)) ? 4 : 0;
  double mean = (shift == 4) ? mean4 : mean0;

  int peakAbs = 0;
  for (int i = 0; i < SPEC_FFT_N; i++) {
    int s = (raw[i] >> shift) & 0x0FFF;
    int d = s - (int)(mean + 0.5);  // AC vs measured DC (1.25 V-ish)
    if (d < 0) d = -d;
    if (d > peakAbs) peakAbs = d;
    vReal[i] = (double)s - mean;
    vImag[i] = 0;
  }
  envPeakAbs = (uint16_t)peakAbs;
  dcMean = (uint16_t)(mean + 0.5);
  return true;
}

#endif

static bool readFrame() {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  return readFrameS3();
#else
  return readFrameI2s();
#endif
}

static void spectrumTask(void*) {
  for (;;) {
    if (!readFrame()) {
      vTaskDelay(pdMS_TO_TICKS(5));
      continue;
    }
    FFT.Windowing(FFT_WIN_TYP_HAMMING, FFT_FORWARD);
    FFT.Compute(FFT_FORWARD);
    FFT.ComplexToMagnitude();

    portENTER_CRITICAL(&mux);
    foldBands();
    applyTrigger();
    ready = true;
    float e = bassEnergy;
    portEXIT_CRITICAL(&mux);
    bpmOnFrame(e);
    vTaskDelay(1);
  }
}

static void setTriState(int pin, uint8_t sel) {
  // 0 = Hi-Z (MAX9814 float), 1 = GND, 2 = VDD.
  // Any output-capable GPIO. WROOM-32 uses 32/33 (34/35 are input-only).
  gpio_num_t gp = (gpio_num_t)pin;
  if (sel == 1) {
    gpio_set_direction(gp, GPIO_MODE_OUTPUT);
    gpio_set_level(gp, 0);
  } else if (sel == 2) {
    gpio_set_direction(gp, GPIO_MODE_OUTPUT);
    gpio_set_level(gp, 1);
  } else {
    gpio_set_direction(gp, GPIO_MODE_INPUT);
    gpio_pulldown_dis(gp);
    gpio_pullup_dis(gp);
  }
}

void micHwApply() {
  uint8_t gn = gState.gainMode > 2 ? 0 : gState.gainMode;
  uint8_t ar = gState.arMode > 2 ? 0 : gState.arMode;
  setTriState(MIC_GAIN_PIN, gn);
  setTriState(MIC_AR_PIN, ar);
}

void spectrumBegin() {
  for (int i = 0; i < SPEC_BANDS; i++) {
    bandPeak[i] = 40;
    bandFloor[i] = 0;
  }
  pinMode(MIC_PWR_PIN, OUTPUT);
  digitalWrite(MIC_PWR_PIN, HIGH);
  micHwApply();
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  if (!adcBegin()) {
    Serial.println(F("ADC DMA failed — spectrum off"));
    return;
  }
#else
  if (!i2sBegin()) {
    Serial.println(F("I2S ADC failed — spectrum off"));
    return;
  }
#endif
  // Core 0 = "other" core (Arduino loop is core 1). Low priority vs NimBLE.
  xTaskCreatePinnedToCore(spectrumTask, "fft", 8192, nullptr, 1, nullptr, 0);
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  Serial.println(F("FFT core0 @ 20 kHz / 512 / 16-band (S3 ADC DMA)"));
#else
  Serial.println(F("FFT core0 @ 20 kHz / 512 / 16-band"));
#endif
}

bool spectrumReady() { return ready; }

void spectrumCopyBands(uint8_t out[SPEC_BANDS]) {
  portENTER_CRITICAL(&mux);
  memcpy(out, bands, SPEC_BANDS);
  portEXIT_CRITICAL(&mux);
}

uint8_t spectrumBand(uint8_t i) {
  if (i >= SPEC_BANDS) return 0;
  portENTER_CRITICAL(&mux);
  uint8_t v = bands[i];
  portEXIT_CRITICAL(&mux);
  return v;
}

float spectrumTrigger01() {
  portENTER_CRITICAL(&mux);
  float v = trigger01;
  portEXIT_CRITICAL(&mux);
  return v;
}

uint16_t spectrumTriggerRaw() {
  portENTER_CRITICAL(&mux);
  uint16_t v = triggerRaw;
  portEXIT_CRITICAL(&mux);
  return v;
}

uint16_t spectrumEnvPeak() { return envPeakAbs; }

uint16_t spectrumDcMean() { return dcMean; }

uint16_t spectrumBandHz(uint8_t i) {
  if (i >= SPEC_BANDS) return 0;
  return kBandHz[i];
}

String buildSpec() {
  uint8_t b[SPEC_BANDS];
  spectrumCopyBands(b);
  String s = "SPEC";
  for (int i = 0; i < SPEC_BANDS; i++) {
    s += (i == 0) ? ' ' : ',';
    s += String(b[i]);
  }
  return s;
}
