import 'dart:async';
import 'dart:convert';
import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:permission_handler/permission_handler.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'nus_constants.dart';
import 'tail_state.dart';

class TailLink extends ChangeNotifier {
  BluetoothDevice? _device;
  BluetoothCharacteristic? _rxChar;
  BluetoothCharacteristic? _txChar;
  StreamSubscription<List<int>>? _txSub;
  StreamSubscription<BluetoothConnectionState>? _connSub;
  StreamSubscription<List<ScanResult>>? _scanSub;
  Timer? _hbTimer;
  Timer? _staleTimer;
  Timer? _debounce;
  DateTime? _lastRxAt;
  DateTime? _lastReconnectAt;
  int _sessionGen = 0;
  int _reconnectAttempt = 0;
  bool _userDisconnect = false;
  bool _linkBusy = false;

  LinkState linkState = LinkState.off;
  String statusMsg = 'Scan for TMDrake_2.5';
  final TailState suit = TailState();
  final List<FoundTail> found = [];

  bool keepLinked = true;
  String? savedRemoteId;
  String? savedName;

  bool get isLinked =>
      linkState == LinkState.linked || linkState == LinkState.stale;

  Future<void> init() async {
    try {
      final prefs = await SharedPreferences.getInstance();
      keepLinked = prefs.getBool('keep_linked') ?? true;
      savedRemoteId = prefs.getString('tail_remote_id');
      savedName = prefs.getString('tail_name');
    } catch (_) {}
    notifyListeners();
  }

  Future<void> setKeepLinked(bool value) async {
    keepLinked = value;
    final prefs = await SharedPreferences.getInstance();
    await prefs.setBool('keep_linked', value);
    notifyListeners();
    if (!value) {
      await disconnect(userInitiated: true);
    } else if (savedRemoteId != null && savedRemoteId!.isNotEmpty) {
      await startLink(preferSaved: true);
    }
  }

  Future<void> forgetSaved() async {
    keepLinked = false;
    savedRemoteId = null;
    savedName = null;
    final prefs = await SharedPreferences.getInstance();
    await prefs.setBool('keep_linked', false);
    await prefs.remove('tail_remote_id');
    await prefs.remove('tail_name');
    await disconnect(userInitiated: true);
  }

  Future<void> _persistDevice(BluetoothDevice device) async {
    savedRemoteId = device.remoteId.str;
    savedName = device.platformName.isEmpty
        ? targetDeviceName
        : device.platformName;
    final prefs = await SharedPreferences.getInstance();
    await prefs.setString('tail_remote_id', savedRemoteId!);
    await prefs.setString('tail_name', savedName!);
  }

  Future<bool> requestPermissions() async {
    final statuses = await [
      Permission.bluetoothScan,
      Permission.bluetoothConnect,
      Permission.locationWhenInUse,
    ].request();
    final scanOk = statuses[Permission.bluetoothScan]?.isGranted ?? true;
    final connOk = statuses[Permission.bluetoothConnect]?.isGranted ?? true;
    return scanOk && connOk;
  }

  Future<void> startLink({bool preferSaved = false}) async {
    _userDisconnect = false;
    _reconnectAttempt = 0;
    final ok = await requestPermissions();
    if (!ok) {
      _set(LinkState.off, 'Bluetooth permissions denied');
      return;
    }
    if (!await _ensureAdapterOn()) return;
    if (preferSaved && savedRemoteId != null && savedRemoteId!.isNotEmpty) {
      await _connectById(savedRemoteId!);
      return;
    }
    await startScan();
  }

  Future<bool> _ensureAdapterOn() async {
    var adapter = FlutterBluePlus.adapterStateNow;
    if (adapter != BluetoothAdapterState.on) {
      try {
        await FlutterBluePlus.turnOn();
      } catch (_) {}
      try {
        adapter = await FlutterBluePlus.adapterState
            .firstWhere((s) => s == BluetoothAdapterState.on)
            .timeout(const Duration(seconds: 8));
      } catch (_) {
        adapter = FlutterBluePlus.adapterStateNow;
      }
    }
    if (adapter != BluetoothAdapterState.on) {
      _set(LinkState.off, 'Turn on Bluetooth');
      return false;
    }
    return true;
  }

  Future<void> startScan() async {
    final ok = await requestPermissions();
    if (!ok) {
      _set(LinkState.off, 'Bluetooth permissions denied');
      return;
    }
    if (!await _ensureAdapterOn()) return;

    found.clear();
    _set(LinkState.scanning, 'Scanning… tap a tail');
    try {
      await FlutterBluePlus.stopScan();
      await _scanSub?.cancel();
      _scanSub = FlutterBluePlus.scanResults.listen(_onScan);
      await FlutterBluePlus.startScan(
        withServices: [nusServiceUuid],
        timeout: scanTimeout,
        androidUsesFineLocation: false,
      );
      await Future<void>.delayed(scanTimeout);
      if (found.isEmpty && linkState == LinkState.scanning) {
        await FlutterBluePlus.stopScan();
        await FlutterBluePlus.startScan(
          timeout: scanTimeout,
          androidUsesFineLocation: false,
        );
        await Future<void>.delayed(scanTimeout);
      }
      await FlutterBluePlus.stopScan();
      if (linkState == LinkState.scanning) {
        if (found.isEmpty && keepLinked && !_userDisconnect) {
          unawaited(_scheduleReconnect(reason: 'scan timeout'));
        } else {
          _set(
            LinkState.off,
            found.isEmpty
                ? 'No tail found. Power the ESP32 and stay close.'
                : 'Pick a tail below',
          );
        }
      }
    } catch (e) {
      _set(LinkState.off, 'Scan error: $e');
    }
  }

  void _onScan(List<ScanResult> results) {
    for (final r in results) {
      final name = r.device.platformName.isNotEmpty
          ? r.device.platformName
          : r.advertisementData.advName;
      final hasNus = r.advertisementData.serviceUuids.contains(nusServiceUuid);
      final match = name == targetDeviceName ||
          name.contains('TMDrake') ||
          name.contains('Drake') ||
          hasNus;
      if (!match) continue;
      final id = r.device.remoteId.str;
      final idx = found.indexWhere((f) => f.device.remoteId.str == id);
      final hit = FoundTail(
        device: r.device,
        rssi: r.rssi,
        name: name.isEmpty ? 'NUS device' : name,
      );
      if (idx >= 0) {
        found[idx] = hit;
      } else {
        found.add(hit);
      }
    }
    found.sort((a, b) => b.rssi.compareTo(a.rssi));
    notifyListeners();
  }

  Future<void> _connectById(String remoteId) async {
    _set(LinkState.connecting, 'Connecting to saved tail…');
    try {
      await connect(BluetoothDevice.fromId(remoteId));
    } catch (e) {
      if (keepLinked && !_userDisconnect) {
        unawaited(_scheduleReconnect(reason: 'connect-by-id'));
      } else {
        _set(LinkState.off, 'Connect failed: $e');
      }
    }
  }

  Duration _backoffDelay() {
    final exp = math.min(_reconnectAttempt, 5);
    final sec = math.min(15.0, 1.5 * math.pow(1.7, exp));
    return Duration(milliseconds: (sec * 1000).round());
  }

  Future<void> _scheduleReconnect({String reason = 'retry'}) async {
    if (_userDisconnect || !keepLinked) return;
    if (_linkBusy) return;
    final now = DateTime.now();
    if (_lastReconnectAt != null) {
      final since = now.difference(_lastReconnectAt!);
      if (since < reconnectMinGap) {
        await Future<void>.delayed(reconnectMinGap - since);
      }
    }
    final delay = _backoffDelay();
    _reconnectAttempt++;
    final gen = _sessionGen;
    _set(LinkState.retrying, 'Reconnecting (try $_reconnectAttempt)…');
    await Future<void>.delayed(delay);
    if (gen != _sessionGen || _userDisconnect || !keepLinked) return;
    _lastReconnectAt = DateTime.now();
    if (savedRemoteId != null && savedRemoteId!.isNotEmpty) {
      await _connectById(savedRemoteId!);
    } else {
      await startScan();
    }
  }

  Future<void> connect(BluetoothDevice device) async {
    _sessionGen++;
    final gen = _sessionGen;
    _linkBusy = true;
    await FlutterBluePlus.stopScan();
    _set(LinkState.connecting, 'Connecting…');
    try {
      if (!device.isConnected) {
        await device.connect(
          autoConnect: false,
          mtu: 247,
          timeout: const Duration(seconds: 15),
        );
      }
      if (gen != _sessionGen) {
        _linkBusy = false;
        return;
      }
      _device = device;
      await _connSub?.cancel();
      _connSub = device.connectionState.listen((state) {
        if (state == BluetoothConnectionState.disconnected) {
          if (linkState == LinkState.connecting) return;
          _onDisconnected();
        }
      });

      await Future<void>.delayed(gattSettleDelay);
      if (gen != _sessionGen) {
        _linkBusy = false;
        return;
      }

      final services = await device.discoverServices();
      BluetoothService? nus;
      for (final s in services) {
        if (s.uuid == nusServiceUuid) {
          nus = s;
          break;
        }
      }
      if (nus == null) {
        _linkBusy = false;
        await device.disconnect();
        if (keepLinked && !_userDisconnect) {
          unawaited(_scheduleReconnect(reason: 'NUS missing'));
        } else {
          _set(LinkState.off, 'Connected but NUS missing');
        }
        return;
      }
      for (final c in nus.characteristics) {
        if (c.uuid == nusRxUuid) _rxChar = c;
        if (c.uuid == nusTxUuid) _txChar = c;
      }
      if (_rxChar == null || _txChar == null) {
        _linkBusy = false;
        await device.disconnect();
        if (keepLinked && !_userDisconnect) {
          unawaited(_scheduleReconnect(reason: 'NUS chars missing'));
        } else {
          _set(LinkState.off, 'NUS RX/TX missing');
        }
        return;
      }
      try {
        await device.requestConnectionPriority(
          connectionPriorityRequest: ConnectionPriority.high,
        );
      } catch (_) {}
      try {
        await device.requestMtu(247);
      } catch (_) {}

      await _txSub?.cancel();
      await _txChar!.setNotifyValue(true);
      _txSub = _txChar!.onValueReceived.listen(_onBleData);

      await _persistDevice(device);
      _lastRxAt = DateTime.now();
      _reconnectAttempt = 0;
      _linkBusy = false;
      final label = device.platformName.isEmpty
          ? targetDeviceName
          : device.platformName;
      _set(LinkState.linked, 'Linked to $label');
      await send('HB');
      await Future<void>.delayed(const Duration(milliseconds: 80));
      await send('?', logTx: false);
      _startTimers();
    } catch (e) {
      _linkBusy = false;
      try {
        await device.disconnect();
      } catch (_) {}
      if (keepLinked && !_userDisconnect && gen == _sessionGen) {
        unawaited(_scheduleReconnect(reason: 'connect failed'));
      } else {
        _set(LinkState.off, 'Connect failed: $e');
      }
    }
  }

  void _onDisconnected() {
    _stopTimers();
    _rxChar = null;
    _txChar = null;
    if (_userDisconnect || !keepLinked) {
      _set(LinkState.off, 'Disconnected');
      return;
    }
    if (linkState == LinkState.retrying || linkState == LinkState.scanning) {
      return;
    }
    _set(LinkState.retrying, 'Link lost — reconnecting…');
    unawaited(_scheduleReconnect(reason: 'link lost'));
  }

  Future<void> disconnect({bool userInitiated = true}) async {
    _userDisconnect = userInitiated;
    _sessionGen++;
    _linkBusy = false;
    _reconnectAttempt = 0;
    _stopTimers();
    await _txSub?.cancel();
    await _connSub?.cancel();
    try {
      await FlutterBluePlus.stopScan();
    } catch (_) {}
    try {
      await _device?.disconnect();
    } catch (_) {}
    _device = null;
    _rxChar = null;
    _txChar = null;
    _set(LinkState.off, userInitiated ? 'Disconnected' : 'Link stopped');
  }

  void onAppResumed() {
    if (linkState == LinkState.linked || linkState == LinkState.stale) {
      unawaited(send('HB'));
      unawaited(send('?', logTx: false));
    } else if (keepLinked && !_userDisconnect) {
      unawaited(startLink(preferSaved: true));
    }
  }

  void _startTimers() {
    _stopTimers();
    _hbTimer = Timer.periodic(hbInterval, (_) {
      if (isLinked) unawaited(send('HB', logTx: false));
    });
    _staleTimer = Timer.periodic(const Duration(seconds: 1), (_) {
      if (_lastRxAt == null || !isLinked) return;
      final age = DateTime.now().difference(_lastRxAt!);
      if (age > staleTimeout && age <= hardReconnectTimeout) {
        if (linkState != LinkState.stale) {
          linkState = LinkState.stale;
          statusMsg = 'Soft-stale — waiting for RX…';
          notifyListeners();
        }
        unawaited(send('HB', logTx: false));
        return;
      }
      if (age > hardReconnectTimeout && keepLinked && !_userDisconnect) {
        unawaited(() async {
          await disconnect(userInitiated: false);
          _userDisconnect = false;
          await _scheduleReconnect(reason: 'hard stale');
        }());
      }
    });
  }

  void _stopTimers() {
    _hbTimer?.cancel();
    _staleTimer?.cancel();
    _hbTimer = null;
    _staleTimer = null;
  }

  void _onBleData(List<int> bytes) {
    final text = utf8.decode(bytes, allowMalformed: true).trim();
    if (text.isEmpty) return;
    _lastRxAt = DateTime.now();
    if (linkState == LinkState.stale ||
        linkState == LinkState.connecting ||
        linkState == LinkState.retrying) {
      linkState = LinkState.linked;
      statusMsg = 'Linked to ${savedName ?? targetDeviceName}';
    }
    for (final line in text.split(RegExp(r'[\r\n]+'))) {
      final t = line.trim();
      if (t.startsWith('STAT')) {
        _parseStat(t);
      } else if (t.startsWith('HBACK')) {
        _parseHback(t);
      } else if (t.startsWith('SPEC')) {
        _parseSpec(t);
      } else if (t.startsWith('BHIST')) {
        _parseBhist(t);
      }
    }
    notifyListeners();
  }

  Map<String, String> _tokenMap(String line) {
    final map = <String, String>{};
    for (final p in line.split(RegExp(r'\s+'))) {
      if (p.contains(':')) {
        final kv = p.split(':');
        if (kv.length >= 2) map[kv[0]] = kv.sublist(1).join(':');
      }
    }
    return map;
  }

  void _parseSpec(String line) {
    final rest = line.startsWith('SPEC') ? line.substring(4).trim() : line;
    final parts = rest.split(RegExp(r'[, ]+'));
    final next = List<int>.from(suit.spec);
    var i = 0;
    for (final p in parts) {
      if (i >= 16) break;
      final v = int.tryParse(p);
      if (v == null) continue;
      next[i++] = v.clamp(0, 255);
    }
    if (i > 0) suit.spec = next;
  }

  void _parseBhist(String line) {
    final rest = line.startsWith('BHIST') ? line.substring(5).trim() : line;
    final parts = rest.split(RegExp(r'[, ]+'));
    final next = List<int>.from(suit.bhist);
    var i = 0;
    for (final p in parts) {
      if (i >= kBhistBars) break;
      final v = int.tryParse(p);
      if (v == null) continue;
      next[i++] = v.clamp(0, 255);
    }
    if (i > 0) suit.bhist = next;
  }

  void setTriggerBand(int id) {
    if (id < 0 || id > 15) return;
    suit.triggerBand = id;
    notifyListeners();
    unawaited(send('K$id'));
  }

  void setGainMode(int id) {
    if (id < 0 || id > 2) return;
    suit.gainMode = id;
    notifyListeners();
    unawaited(send('GN$id'));
  }

  void setArMode(int id) {
    if (id < 0 || id > 2) return;
    suit.arMode = id;
    notifyListeners();
    unawaited(send('AR$id'));
  }

  void setInjectSrc(int id) {
    if (id < 0 || id > 2) return;
    suit.injectSrc = id;
    notifyListeners();
    unawaited(send('SRC$id'));
  }

  void _parseHback(String line) {
    final map = _tokenMap(line);
    if (map.containsKey('Seq')) {
      suit.hbSeq = int.tryParse(map['Seq']!) ?? suit.hbSeq;
    }
    if (map.containsKey('U')) {
      suit.uptimeSec = int.tryParse(map['U']!) ?? suit.uptimeSec;
    }
  }

  void _parseStat(String line) {
    final map = _tokenMap(line);
    if (map.containsKey('M')) suit.mode = int.tryParse(map['M']!) ?? suit.mode;
    if (map.containsKey('B')) {
      suit.brightness = double.tryParse(map['B']!) ?? suit.brightness;
    }
    if (map.containsKey('V')) {
      suit.speed = double.tryParse(map['V']!) ?? suit.speed;
    }
    if (map.containsKey('S')) suit.amp = double.tryParse(map['S']!) ?? suit.amp;
    if (map.containsKey('G')) {
      suit.gate = double.tryParse(map['G']!) ?? suit.gate;
    }
    if (map.containsKey('A')) {
      suit.preamp = double.tryParse(map['A']!) ?? suit.preamp;
    }
    if (map.containsKey('E')) suit.soundOn = map['E'] == '1';
    if (map.containsKey('Mic')) {
      suit.micLevel = int.tryParse(map['Mic']!) ?? suit.micLevel;
    }
    if (map.containsKey('K')) {
      suit.triggerBand = int.tryParse(map['K']!) ?? suit.triggerBand;
    }
    if (map.containsKey('GN')) {
      final n = int.tryParse(map['GN']!);
      if (n != null) suit.gainMode = n.clamp(0, 2);
    }
    if (map.containsKey('AR')) {
      final n = int.tryParse(map['AR']!);
      if (n != null) suit.arMode = n.clamp(0, 2);
    }
    if (map.containsKey('EQ')) suit.eqOn = map['EQ'] == '1';
    if (map.containsKey('P')) suit.policeOn = map['P'] == '1';
    if (map.containsKey('BEAT')) suit.beatOn = map['BEAT'] == '1';
    if (map.containsKey('BPM')) {
      suit.bpm = int.tryParse(map['BPM']!) ?? suit.bpm;
    }
    if (map.containsKey('Conf')) {
      final n = int.tryParse(map['Conf']!);
      if (n != null) suit.bpmConf = n.clamp(0, 100);
    }
    if (map.containsKey('SRC')) {
      final n = int.tryParse(map['SRC']!);
      if (n != null) suit.injectSrc = n.clamp(0, 2);
    }
    if (map.containsKey('U')) {
      suit.uptimeSec = int.tryParse(map['U']!) ?? suit.uptimeSec;
    }
    if (map.containsKey('Seq')) {
      suit.hbSeq = int.tryParse(map['Seq']!) ?? suit.hbSeq;
    }
    if (map.containsKey('T')) {
      final t = int.tryParse(map['T']!);
      if (t != null) {
        suit.themeId = t;
        if (t >= 0 && t < kThemes.length) {
          suit.activeTheme = kThemes[t]['key'] as String;
          suit.baseColor = kThemes[t]['color'] as Color;
        } else {
          suit.activeTheme = 'custom';
          suit.themeId = -1;
        }
      }
    }
    if (map.containsKey('C')) {
      final rgb = map['C']!.split(',');
      if (rgb.length == 3 &&
          (suit.activeTheme == 'custom' || suit.themeId < 0)) {
        suit.baseColor = Color.fromRGBO(
          int.tryParse(rgb[0]) ?? 157,
          int.tryParse(rgb[1]) ?? 78,
          int.tryParse(rgb[2]) ?? 221,
          1,
        );
      }
    }
  }

  Future<void> send(String cmd, {bool logTx = true}) async {
    if (_rxChar == null) return;
    try {
      final bytes = utf8.encode(cmd);
      await _rxChar!.write(
        bytes,
        withoutResponse: _rxChar!.properties.writeWithoutResponse,
      );
    } catch (_) {}
  }

  void sendDebounced(String cmd) {
    _debounce?.cancel();
    _debounce = Timer(const Duration(milliseconds: 160), () {
      unawaited(send(cmd));
    });
  }

  void setMode(int id) {
    suit.mode = id;
    suit.eqOn = false;
    suit.policeOn = false;
    suit.beatOn = false;
    notifyListeners();
    unawaited(send('M$id'));
  }

  void setEqualizer() {
    suit.eqOn = true;
    suit.policeOn = false;
    suit.beatOn = false;
    notifyListeners();
    unawaited(send('EQ'));
  }

  void setPolice() {
    suit.policeOn = true;
    suit.eqOn = false;
    suit.beatOn = false;
    notifyListeners();
    unawaited(send('P1'));
  }

  void setBeat() {
    suit.beatOn = true;
    suit.eqOn = false;
    suit.policeOn = false;
    notifyListeners();
    unawaited(send('BEAT1'));
  }

  void toggleBeat() {
    if (suit.beatOn) {
      suit.beatOn = false;
      notifyListeners();
      unawaited(send('BEAT0'));
    } else {
      setBeat();
    }
  }

  void applyTheme(Map<String, dynamic> t) {
    suit.activeTheme = t['key'] as String;
    suit.themeId = t['id'] as int;
    suit.baseColor = t['color'] as Color;
    notifyListeners();
    unawaited(send('T${t['id']}'));
  }

  void applyCustomColor(Color c) {
    suit.baseColor = c;
    suit.activeTheme = 'custom';
    suit.themeId = -1;
    notifyListeners();
    final r = (c.r * 255.0).round().clamp(0, 255);
    final g = (c.g * 255.0).round().clamp(0, 255);
    final b = (c.b * 255.0).round().clamp(0, 255);
    sendDebounced('C$r,$g,$b');
  }

  void _set(LinkState s, String msg) {
    linkState = s;
    statusMsg = msg;
    notifyListeners();
  }

  @override
  void dispose() {
    _sessionGen++;
    _stopTimers();
    _debounce?.cancel();
    _txSub?.cancel();
    _connSub?.cancel();
    _scanSub?.cancel();
    try {
      _device?.disconnect();
    } catch (_) {}
    super.dispose();
  }
}
