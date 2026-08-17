#include "spectrum.h"

#include <cstring>

#include <arduinoFFT.h>
#include <driver/adc.h>
#include <driver/i2s.h>

#include "pins.h"
#include "state.h"

// I2S ADC @ 20 kHz on GPIO36 (ADC1_CH0). FFT task pinned to core 0
// (radio also lives there — priority 1 so NimBLE wins). Loop stays on core 1.

static const uint16_t kBandHz[SPEC_BANDS] = {
    50,  75,   110,  165,  250,  375,  560,  840,
    1250, 1900, 2800, 4200, 5600, 7000, 8400, 9800};

static double vReal[SPEC_FFT_N];
static double vImag[SPEC_FFT_N];
static arduinoFFT FFT = arduinoFFT(vReal, vImag, SPEC_FFT_N, SPEC_SAMPLE_HZ);

static uint8_t bands[SPEC_BANDS];
static float trigger01 = 0;
static uint16_t triggerRaw = 0;
static float bandPeak[SPEC_BANDS];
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
    if (mag > bandPeak[i])
      bandPeak[i] = mag;
    else
      bandPeak[i] *= 0.985f;
    if (bandPeak[i] < 8) bandPeak[i] = 8;
    float nrm = mag / bandPeak[i];
    if (nrm < 0) nrm = 0;
    if (nrm > 1) nrm = 1;
    bands[i] = (uint8_t)(nrm * 255.0f);
  }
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

static bool readFrame() {
  int16_t raw[SPEC_FFT_N];
  size_t got = 0;
  if (i2s_read(I2S_NUM_0, raw, sizeof(raw), &got, pdMS_TO_TICKS(80)) != ESP_OK) {
    return false;
  }
  int n = (int)(got / sizeof(int16_t));
  if (n < SPEC_FFT_N) return false;

  double mean = 0;
  for (int i = 0; i < SPEC_FFT_N; i++) {
    int s = raw[i] & 0x0FFF;
    mean += s;
  }
  mean /= SPEC_FFT_N;
  for (int i = 0; i < SPEC_FFT_N; i++) {
    vReal[i] = (double)((raw[i] & 0x0FFF) - mean);
    vImag[i] = 0;
  }
  return true;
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
    portEXIT_CRITICAL(&mux);
    vTaskDelay(1);
  }
}

void spectrumBegin() {
  for (int i = 0; i < SPEC_BANDS; i++) bandPeak[i] = 40;
  pinMode(MIC_PWR_PIN, OUTPUT);
  digitalWrite(MIC_PWR_PIN, HIGH);
  if (!i2sBegin()) {
    Serial.println(F("I2S ADC failed — spectrum off"));
    return;
  }
  // Core 0 = "other" core (Arduino loop is core 1). Low priority vs NimBLE.
  xTaskCreatePinnedToCore(spectrumTask, "fft", 8192, nullptr, 1, nullptr, 0);
  Serial.println(F("FFT core0 @ 20 kHz / 512 / 16-band"));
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
