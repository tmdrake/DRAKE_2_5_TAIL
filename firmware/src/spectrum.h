#pragma once

#include <Arduino.h>

#define SPEC_BANDS 16
#define SPEC_SAMPLE_HZ 20000
#define SPEC_FFT_N 512

void spectrumBegin();
void micHwApply();  // drive GAIN/AR from gState (float / GND / VDD)
bool spectrumReady();
void spectrumCopyBands(uint8_t out[SPEC_BANDS]);
uint8_t spectrumBand(uint8_t i);
float spectrumTrigger01();
uint16_t spectrumTriggerRaw();
uint16_t spectrumEnvPeak();  // max |sample − 1.25 V mid| this FFT frame
uint16_t spectrumDcMean();   // measured ADC DC, 12-bit counts (expect ~1551)
uint16_t spectrumBandHz(uint8_t i);
String buildSpec();
