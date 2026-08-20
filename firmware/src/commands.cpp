#include "commands.h"

#include "bpm.h"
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
  s += " GN:" + String(gState.gainMode);
  s += " AR:" + String(gState.arMode);
  s += " SRC:" + String(gState.injectSrc);
  s += " EQ:" + String(gState.eqExtra ? 1 : 0);
  s += " P:" + String(gState.policeExtra ? 1 : 0);
  s += " BEAT:" + String(gState.beatExtra ? 1 : 0);
  s += " BPM:" + String(bpmValue());
  s += " Conf:" + String(bpmConf());
  s += " HeadB:0 HeadT:0";
  s += " U:" + String(millis() / 1000);
  s += " Seq:" + String(gState.hbSeq);
  return s;
}

static void reply(const String& line) {
  Serial.println(line);
  notifyPhone(line);
}

static const char* gainLabel(uint8_t n) {
  if (n == 1) return "50dB GND";
  if (n == 2) return "40dB VDD";
  return "60dB float";
}

static const char* arLabel(uint8_t n) {
  if (n == 1) return "1:2000 GND";
  if (n == 2) return "1:500 VDD";
  return "1:4000 float";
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
    reply(F("M0-10 B V S G A E/e C T K0-15 SRC0-2 GN0-2 AR0-2 EQ P BEAT HB L R Z"));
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
    micForceIdle();
    gSettingsDirty = true;
    reply(buildStat());
    return;
  }
  if (cmd == "P" || cmd.startsWith("P")) {
    bool on = !gState.policeExtra;
    if (cmd.length() > 1 && isDigit(cmd.charAt(1))) on = cmd.charAt(1) != '0';
    gState.policeExtra = on;
    if (on) {
      gState.eqExtra = false;
      gState.beatExtra = false;
    }
    modesReset();
    reply(gState.policeExtra ? F("OK P on") : F("OK P off"));
    reply(buildStat());
    return;
  }
  if (cmd == "EQ" || cmd.startsWith("EQ")) {
    bool on = true;
    if (cmd.length() > 2 && isDigit(cmd.charAt(2))) on = cmd.charAt(2) != '0';
    gState.eqExtra = on;
    if (on) {
      gState.policeExtra = false;
      gState.beatExtra = false;
    }
    modesReset();
    reply(gState.eqExtra ? F("OK EQ on") : F("OK EQ off"));
    reply(buildStat());
    return;
  }
  // BEAT before B (brightness). Extra, not a 0–10 mode. Not NVS.
  if (cmd.startsWith("BEAT")) {
    bool on = !gState.beatExtra;
    if (cmd.length() > 4 && isDigit(cmd.charAt(4))) on = cmd.charAt(4) != '0';
    gState.beatExtra = on;
    if (on) {
      gState.policeExtra = false;
      gState.eqExtra = false;
    }
    modesReset();
    reply(gState.beatExtra ? F("OK BEAT on") : F("OK BEAT off"));
    reply(buildStat());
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

  // SRC before S (amp). Gate stays mic; this is M0/M1 inject only.
  if (cmd.startsWith("SRC")) {
    if (cmd.length() > 3 && isDigit(cmd.charAt(3))) {
      int n = cmd.substring(3).toInt();
      if (n >= 0 && n <= 2) {
        gState.injectSrc = (uint8_t)n;
        gSettingsDirty = true;
      }
    }
    const char* lab = "mix";
    if (gState.injectSrc == 0) lab = "mic";
    else if (gState.injectSrc == 2) lab = "K";
    reply(String("OK SRC") + String(gState.injectSrc) + " " + lab);
    reply(buildStat());
    return;
  }

  // GN/AR before single-letter G (gate) and A (preamp).
  if (cmd.startsWith("GN")) {
    if (cmd.length() > 2 && isDigit(cmd.charAt(2))) {
      int n = cmd.substring(2).toInt();
      if (n >= 0 && n <= 2) {
        gState.gainMode = (uint8_t)n;
        micHwApply();
        gSettingsDirty = true;
      }
    }
    reply(String("OK GN") + String(gState.gainMode) + " " +
          gainLabel(gState.gainMode));
    reply(buildStat());
    return;
  }
  if (cmd.startsWith("AR")) {
    if (cmd.length() > 2 && isDigit(cmd.charAt(2))) {
      int n = cmd.substring(2).toInt();
      if (n >= 0 && n <= 2) {
        gState.arMode = (uint8_t)n;
        micHwApply();
        gSettingsDirty = true;
      }
    }
    reply(String("OK AR") + String(gState.arMode) + " " + arLabel(gState.arMode));
    reply(buildStat());
    return;
  }

  if (c0 == 'M') {
    int n = cmd.substring(1).toInt();
    if (n >= 0 && n <= 10) {
      gState.mode = (uint8_t)n;
      gState.policeExtra = false;
      gState.eqExtra = false;
      gState.beatExtra = false;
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
    gSettingsDirty = true;
    reply(buildStat());
    return;
  }

  reply(F("Commands: M B V S G A E/e C T K0-15 SRC0-2 GN0-2 AR0-2 EQ HB L R Z P ?"));
}
