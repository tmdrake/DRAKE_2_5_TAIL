#include "commands.h"

#include "leds.h"
#include "mic.h"
#include "modes.h"
#include "pins.h"
#include "spectrum.h"
#include "state.h"

static int clampi(int v, int lo, int hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

String buildHback() {
  return "HBACK Seq:" + String(gState.hbSeq) + " U:" + String(millis() / 1000);
}

String buildStat() {
  String s = "STAT";
  s += " M:" + String(gState.mode);
  s += " B:" + String(gState.brightness);
  s += " V:" + String(gState.speed);
  s += " S:" + String(gState.amp);
  s += " G:" + String(gState.gate);
  s += " A:" + String(gState.preamp);
  s += " E:" + String(gState.soundOn ? 1 : 0);
  s += " C:" + String(gState.r) + "," + String(gState.g) + "," + String(gState.b);
  s += " T:" + String(gState.themeId);
  s += " Mic:" + String(micRaw());
  s += " K:" + String(gState.triggerBand);
  s += " HeadB:0 HeadT:0";
  s += " U:" + String(millis() / 1000);
  s += " Seq:" + String(gState.hbSeq);
  return s;
}

static void reply(const String& line) {
  Serial.println(line);
  notifyPhone(line);
}

static void handleThemeName(const String& name) {
  String n = name;
  n.toLowerCase();
  if (n == "purple") applyTheme(0);
  else if (n == "fire") applyTheme(1);
  else if (n == "ice") applyTheme(2);
  else if (n == "gold") applyTheme(3);
  else if (n == "emerald") applyTheme(4);
}

void processCommand(const String& raw) {
  String cmd = raw;
  cmd.trim();
  if (cmd.length() == 0) return;

  char c0 = cmd.charAt(0);

  if (cmd == "HB") {
    gState.hbSeq++;
    reply(buildHback());
    reply(buildStat());
    return;
  }
  if (cmd == "?") {
    reply(F("M0-10 B V S G A E/e C T K0-15 HB L R Z P  (UV reserved)"));
    reply(buildSpec());
    reply(buildStat());
    return;
  }
  if (cmd == "L") {
    ledsFlashWhite();
    reply(F("OK L"));
    return;
  }
  if (cmd == "R") {
    modesReset();
    reply(F("OK R"));
    return;
  }
  if (cmd == "Z") {
    reply(F("OK Z"));
    delay(50);
    ESP.restart();
    return;
  }
  if (cmd == "E") {
    gState.soundOn = true;
    gSettingsDirty = true;
    reply(buildStat());
    return;
  }
  if (cmd == "e") {
    gState.soundOn = false;
    gSettingsDirty = true;
    reply(buildStat());
    return;
  }
  if (cmd == "P") {
    gState.policeExtra = !gState.policeExtra;
    modesReset();
    reply(gState.policeExtra ? F("OK P on") : F("OK P off"));
    return;
  }
  if (cmd == "U") {
    reply(F("UV reserved"));
    return;
  }
  if (cmd == "u") {
    reply(F("UV reserved"));
    return;
  }
  if (c0 == 'v' && cmd.length() > 1) {
    reply(F("UV reserved"));
    return;
  }

  // Head leftovers — ignore quietly so Drake 2.0 APP sliders don't error.
  if (c0 == 'F' || c0 == 'I' || c0 == 'D') {
    reply(F("OK (no head)"));
    return;
  }

  if (c0 == 'M') {
    int n = cmd.substring(1).toInt();
    if (n >= 0 && n <= 10) {
      gState.mode = (uint8_t)n;
      gState.policeExtra = false;
      modesReset();
      gSettingsDirty = true;
    }
    reply(buildStat());
    return;
  }
  if (c0 == 'B') {
    gState.brightness = (uint8_t)clampi(cmd.substring(1).toInt(), 0, 100);
    gSettingsDirty = true;
    reply(buildStat());
    return;
  }
  if (c0 == 'V') {
    gState.speed = (uint8_t)clampi(cmd.substring(1).toInt(), 0, 100);
    gSettingsDirty = true;
    reply(buildStat());
    return;
  }
  if (c0 == 'S') {
    gState.amp = (uint16_t)clampi(cmd.substring(1).toInt(), 10, 400);
    gSettingsDirty = true;
    reply(buildStat());
    return;
  }
  if (c0 == 'G') {
    gState.gate = (uint16_t)clampi(cmd.substring(1).toInt(), 5, 2000);
    gSettingsDirty = true;
    reply(buildStat());
    return;
  }
  if (c0 == 'A') {
    gState.amp = gState.amp;  // keep amp
    gState.preamp = (uint16_t)clampi(cmd.substring(1).toInt(), 50, 300);
    gSettingsDirty = true;
    reply(buildStat());
    return;
  }
  if (c0 == 'C') {
    int r = 0, g = 0, b = 0;
    int n = sscanf(cmd.c_str() + 1, "%d,%d,%d", &r, &g, &b);
    if (n == 3) {
      applyCustomColor((uint8_t)clampi(r, 0, 255), (uint8_t)clampi(g, 0, 255),
                       (uint8_t)clampi(b, 0, 255));
      modesReset();
      gSettingsDirty = true;
    }
    reply(buildStat());
    return;
  }
  if (c0 == 'K') {
    int n = cmd.substring(1).toInt();
    if (n >= 0 && n < SPEC_BANDS) {
      gState.triggerBand = (uint8_t)n;
      gSettingsDirty = true;
    }
    reply(String("OK K") + String(gState.triggerBand) + " ~" +
          String(spectrumBandHz(gState.triggerBand)) + "Hz");
    reply(buildStat());
    return;
  }
  if (c0 == 'T') {
    String rest = cmd.substring(1);
    if (rest.length() && isDigit(rest.charAt(0))) {
      applyTheme(rest.toInt());
    } else {
      handleThemeName(rest);
    }
    modesReset();
    gSettingsDirty = true;
    reply(buildStat());
    return;
  }

  reply(F("Commands: M B V S G A E/e C T K0-15 HB L R Z P ?"));
}
