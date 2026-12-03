#pragma once

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

// Wiring lives here. The active map follows the chip: classic ESP32
// (env:esp32dev) or ESP32-S3 SuperMini (env:esp32-s3-supermini).

#define LED_PIN 13          // spike data (WS2812). Same number on both boards.
#define NUM_LEDS 11         // this build: 11 spikes (2.0 hub was 12)
// 2014 tail was NEO_RGB + NEO_KHZ400 (WS2811). Default assumes WS2812.
#define LED_PIXEL_TYPE (NEO_GRB + NEO_KHZ800)

// MAX9814 DC bias ~1.25 V on a 0–3.3 V rail. 12-bit mid ≈ 1551.
// Same formula as Drake 2.0 (manual 1600 clipped the bottom half-wave).
#define MIC_VCC_MV 3300
#define MIC_BIAS_MV 1250
#define MIC_BIAS_COUNTS ((4095L * MIC_BIAS_MV) / MIC_VCC_MV)
#define MIC_PWR_PIN 4       // MAX9814 VDD, driven HIGH at boot. 3.3 V only.

#if defined(CONFIG_IDF_TARGET_ESP32S3)

// ESP32-S3 SuperMini (ESP32-S3FH4R2). Live signals are on the side
// headers (GPIO1–13 and 43/44). Leave strapping pins 0, 3, 45, 46
// alone, and leave GPIO19/20 to native USB.
// GPIO22–25 do not exist. GPIO36 is not an ADC pin. ADC1 is GPIO1–10.

#define MIC_PIN 1           // MAX9814 OUT — ADC1_CH0 (was GPIO36)
#define MIC_GAIN_PIN 5      // Hi-Z / GND / 3.3 V (was 32, not broken out)
#define MIC_AR_PIN 6        // Hi-Z / GND / 3.3 V (was 33, not on the headers)
#define UV_PIN 7            // reserved (was 25)
#define IMU_SDA_PIN 8       // reserved, Arduino S3 default SDA (was 21)
#define IMU_SCL_PIN 9       // reserved, Arduino S3 default SCL (was 22)

// Onboard status LED is a WS2812 on GPIO48, not a GPIO. Do not
// digitalWrite(48). Some HW747 V0.0.2 boards need NEO_RGB.
#define STATUS_LED_PIN 48
#define STATUS_LED_TYPE (NEO_GRB + NEO_KHZ800)

#else

// DORHEA ESP32-WROOM-32 30-pin DevKit.

#define MIC_PIN 36          // MAX9814 OUT — ADC1_CH0 / VP (not ADC2)
#define MIC_GAIN_PIN 32     // MAX9814 GAIN — output + Hi-Z (not 34)
#define MIC_AR_PIN 33       // MAX9814 AR   — output + Hi-Z (not 35)
#define UV_PIN 25           // reserved
#define IMU_SDA_PIN 21      // reserved
#define IMU_SCL_PIN 22      // reserved
#define ONBOARD_LED_PIN 2

#endif

#define DEVICE_NAME "TMDrake_2.5"

#define NUS_SERVICE_UUID "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_RX_UUID "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_TX_UUID "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
