#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

#include "ble_nus.h"
#include "bpm.h"
#include "commands.h"
#include "leds.h"
#include "mic.h"
#include "modes.h"
#include "pins.h"
#include "spectrum.h"
#include "state.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3)
// SuperMini RGB is a WS2812 on GPIO48. digitalWrite() will not blink it
// and can glitch the pixel. Drive it as a one-pixel strip instead.
static Adafruit_NeoPixel statusLed(1, STATUS_LED_PIN, STATUS_LED_TYPE);
static uint8_t lastStatus = 0xFF;

static void statusShow(uint8_t g) {
  if (g == lastStatus) return;
  lastStatus = g;
  statusLed.setPixelColor(0, 0, g, 0);
  statusLed.show();
}
#endif

static String usbBuf;
static uint32_t lastStatMs = 0;
static uint32_t lastSpecMs = 0;
static uint32_t lastBhistMs = 0;
static uint32_t lastSaveMs = 0;

static void pollUsb() {
  while (Serial.available() > 0) {
    char ch = (char)Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (usbBuf.length()) {
        processCommand(usbBuf);
        usbBuf = "";
      }
    } else if (usbBuf.length() < 80) {
      usbBuf += ch;
    }
  }
}

void setup() {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  statusLed.begin();
  statusLed.clear();
  statusShow(24);  // dim green while coming up

  Serial.begin(115200);
  // Native USB CDC is not up until the host opens the port. Do not
  // block boot on it — BLE still has to advertise if nobody is attached.
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 1500) {
    delay(10);
  }
  delay(50);
#else
  pinMode(ONBOARD_LED_PIN, OUTPUT);
  digitalWrite(ONBOARD_LED_PIN, HIGH);

  Serial.begin(115200);
  delay(200);
#endif
  Serial.println();
  Serial.println(F("Drake 2.5 Tail"));
  Serial.println(F("USB 115200 · BLE TMDrake_2.5 · BPM on · type ?"));

  randomSeed(esp_random());
  settingsLoad();
  ledsBegin();
  micBegin();
  spectrumBegin();
  modesReset();
  bleBegin();

#if defined(CONFIG_IDF_TARGET_ESP32S3)
  statusShow(0);
#else
  digitalWrite(ONBOARD_LED_PIN, LOW);
#endif
}

void loop() {
  pollUsb();
  micTick();
  modesTick();
  bleTick();

  uint32_t now = millis();
  if (phoneSubscribed() && now - lastStatMs >= 500) {
    lastStatMs = now;
    notifyPhone(buildStat());
  }
  // ~30 Hz (3× the old 100 ms / 10 Hz push). FFT frame is ~26 ms @ 20 kHz / 512.
  if (now - lastSpecMs >= 33) {
    lastSpecMs = now;
    String spec = buildSpec();
    Serial.println(spec);
    if (phoneSubscribed()) notifyPhone(spec);
  }
  if (now - lastBhistMs >= 200) {
    lastBhistMs = now;
    String bh = buildBhist();
    Serial.println(bh);
    if (phoneSubscribed()) notifyPhone(bh);
  }

  if (gSettingsDirty && now - lastSaveMs > 1500) {
    lastSaveMs = now;
    gSettingsDirty = false;
    settingsSave();
  }

#if defined(CONFIG_IDF_TARGET_ESP32S3)
  // Heartbeat on the onboard WS2812 (dim green).
  statusShow(((now / 400) % 2) ? 20 : 0);
#else
  // Heartbeat LED while advertising / running.
  digitalWrite(ONBOARD_LED_PIN, (now / 400) % 2);
#endif
}
