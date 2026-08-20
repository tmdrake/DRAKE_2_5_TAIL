import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';

enum LinkState { off, scanning, connecting, linked, stale, retrying }

extension LinkStateX on LinkState {
  String get label {
    switch (this) {
      case LinkState.off:
        return 'OFF';
      case LinkState.scanning:
        return 'SCAN';
      case LinkState.connecting:
        return 'CONNECTING';
      case LinkState.linked:
        return 'LINKED';
      case LinkState.stale:
        return 'STALE';
      case LinkState.retrying:
        return 'RETRY';
    }
  }
}

/// IOI histogram folded to 22 bars × 5 BPM (70–180; last bar 175–180).
const int kBhistBars = 22;
const int kBhistLo = 70;
const int kBhistHi = 180;

int bhistBarLo(int i) => kBhistLo + i * 5;

int bhistBarHi(int i) =>
    i >= kBhistBars - 1 ? kBhistHi : kBhistLo + i * 5 + 4;

class FoundTail {
  FoundTail({required this.device, required this.rssi, required this.name});
  final BluetoothDevice device;
  final int rssi;
  final String name;
}

class TailState {
  int mode = 5;
  double brightness = 80;
  double speed = 50;
  double amp = 100;
  double gate = 40;
  double preamp = 100;
  bool soundOn = true;
  int micLevel = 0;
  Color baseColor = const Color.fromRGBO(157, 78, 221, 1);
  String activeTheme = 'purple';
  int themeId = 0;
  int uptimeSec = 0;
  int hbSeq = 0;
  int triggerBand = 2;
  int gainMode = 0; // 0 float 60dB, 1 GND 50dB, 2 VDD 40dB
  int arMode = 0; // 0 float 1:4000, 1 GND 1:2000, 2 VDD 1:500
  bool eqOn = false; // 2.5 extra — 16-band paint, not a 0–10 id
  bool policeOn = false; // 2.5 extra — red/blue bounce, not mode 6
  bool beatOn = false; // 2.5 extra — pulse on locked BPM grid
  int injectSrc = 1; // 0 mic · 1 mix · 2 K-band
  int bpm = 0;
  int bpmConf = 0;
  List<int> spec = List<int>.filled(16, 0);
  List<int> bhist = List<int>.filled(kBhistBars, 0);
}

const List<String> kInjectSrc = ['Mic', 'Mix', 'Spectrum'];
const List<String> kInjectHint = ['2.0 envelope', 'mic × K', 'selected K'];

const List<String> kGainDb = ['60 dB', '50 dB', '40 dB'];
const List<String> kGainHint = ['float', 'GND', 'VDD'];
const List<String> kArRatio = ['1:4000', '1:2000', '1:500'];
const List<String> kArHint = ['float', 'GND', 'VDD'];

/// Center Hz for the 16 log bands (20 kHz sample → Nyquist 10 kHz).
const List<int> kBandHz = [
  50, 75, 110, 165, 250, 375, 560, 840,
  1250, 1900, 2800, 4200, 5600, 7000, 8400, 9800,
];

const List<Map<String, dynamic>> kModes = [
  {'id': 0, 'name': 'Sound Phase', 'icon': Icons.graphic_eq},
  {'id': 1, 'name': 'Sound Pulse', 'icon': Icons.equalizer},
  {'id': 2, 'name': 'VU Meter', 'icon': Icons.bar_chart},
  {'id': 3, 'name': 'Rainbow', 'icon': Icons.gradient},
  {'id': 4, 'name': 'Comet', 'icon': Icons.rocket_launch},
  {'id': 5, 'name': 'Breathe', 'icon': Icons.air},
  {'id': 6, 'name': 'Dragonfire', 'icon': Icons.local_fire_department},
  {'id': 7, 'name': 'Sparkle', 'icon': Icons.auto_awesome},
  {'id': 8, 'name': 'Wave', 'icon': Icons.waves},
  {'id': 9, 'name': 'Solid', 'icon': Icons.circle},
  {'id': 10, 'name': 'Blackout', 'icon': Icons.power_settings_new},
];

const List<Map<String, dynamic>> kThemes = [
  {
    'id': 0,
    'key': 'purple',
    'name': 'Purple',
    'color': Color.fromRGBO(157, 78, 221, 1),
  },
  {
    'id': 1,
    'key': 'fire',
    'name': 'Fire',
    'color': Color.fromRGBO(255, 60, 0, 1),
  },
  {
    'id': 2,
    'key': 'ice',
    'name': 'Ice',
    'color': Color.fromRGBO(80, 180, 255, 1),
  },
  {
    'id': 3,
    'key': 'gold',
    'name': 'Gold',
    'color': Color.fromRGBO(255, 180, 40, 1),
  },
  {
    'id': 4,
    'key': 'emerald',
    'name': 'Emerald',
    'color': Color.fromRGBO(20, 200, 100, 1),
  },
];
