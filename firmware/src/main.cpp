#include <Arduino.h>

#include "ble_nus.h"
#include "bpm.h"
#include "commands.h"
#include "leds.h"
#include "mic.h"
#include "modes.h"
#include "pins.h"
#include "spectrum.h"
#include "state.h"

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
  pinMode(ONBOARD_LED_PIN, OUTPUT);
  digitalWrite(ONBOARD_LED_PIN, HIGH);

  Serial.begin(115200);
  delay(200);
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

  digitalWrite(ONBOARD_LED_PIN, LOW);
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

  // Heartbeat LED while advertising / running.
  digitalWrite(ONBOARD_LED_PIN, (now / 400) % 2);
}
