#pragma once

#include <Adafruit_NeoPixel.h>

// DORHEA ESP32-WROOM-32 30-pin DevKit. Edit this file only for wiring changes.

#define LED_PIN 13
#define NUM_LEDS 11
// 2014 tail was NEO_RGB + NEO_KHZ400 (WS2811). Default assumes WS2812.
#define LED_PIXEL_TYPE (NEO_GRB + NEO_KHZ800)

#define MIC_PIN 36          // MAX9814 OUT — ADC1_CH0 / VP (not ADC2)
#define MIC_PWR_PIN 4       // MAX9814 VDD, driven HIGH at boot
#define UV_PIN 25           // reserved
#define IMU_SDA_PIN 21      // reserved
#define IMU_SCL_PIN 22      // reserved
#define ONBOARD_LED_PIN 2

#define DEVICE_NAME "TMDrake_2.5"

#define NUS_SERVICE_UUID "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_RX_UUID "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_TX_UUID "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
