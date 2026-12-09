#pragma once

#include <Adafruit_NeoPixel.h>

// DORHEA ESP32-WROOM-32 30-pin DevKit. Edit this file only for wiring changes.
// Clock: stay 240 MHz unless the enclosed tail runs hot (then underclock).
// Next PCB: break out touch / hall (not GPIO 36 — mic). Die TSENS needs no pin.

#define LED_PIN 13
#define NUM_LEDS 11         // this build: 11 spikes (2.0 hub was 12)
// 2014 tail was NEO_RGB + NEO_KHZ400 (WS2811). Default assumes WS2812.
#define LED_PIXEL_TYPE (NEO_GRB + NEO_KHZ800)

#define MIC_PIN 36          // MAX9814 OUT — ADC1_CH0 / VP (not ADC2)
// MAX9814 DC bias ~1.25 V on a 0–3.3 V rail. 12-bit mid ≈ 1551.
// Same formula as Drake 2.0 (manual 1600 clipped the bottom half-wave).
#define MIC_VCC_MV 3300
#define MIC_BIAS_MV 1250
#define MIC_BIAS_COUNTS ((4095L * MIC_BIAS_MV) / MIC_VCC_MV)
#define MIC_PWR_PIN 4       // MAX9814 VDD, driven HIGH at boot
#define MIC_GAIN_PIN 32     // MAX9814 GAIN — output + Hi-Z (not 34)
#define MIC_AR_PIN 33       // MAX9814 AR   — output + Hi-Z (not 35)
#define UV_PIN 25           // reserved
#define IMU_SDA_PIN 21      // reserved
#define IMU_SCL_PIN 22      // reserved
#define ONBOARD_LED_PIN 2

#define DEVICE_NAME "TMDrake_2.5"

#define NUS_SERVICE_UUID "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_RX_UUID "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_TX_UUID "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
