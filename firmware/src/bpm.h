#pragma once

#include <Arduino.h>

#define BHIST_BARS 22  // 5 BPM each, 70–180

// Flux + IOI histogram on existing FFT frames. No second FFT.
void bpmOnFrame(float energy);
uint16_t bpmValue();  // 70–180, or 0 if unlocked
uint8_t bpmConf();    // 0–100
uint32_t bpmLastOnsetMs();  // millis of last flux onset (0 if none)
void bpmCopyHist(uint8_t out[BHIST_BARS]);
String buildBhist();
