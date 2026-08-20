import 'package:flutter_blue_plus/flutter_blue_plus.dart';

final Guid nusServiceUuid = Guid('6E400001-B5A3-F393-E0A9-E50E24DCCA9E');
final Guid nusRxUuid = Guid('6E400002-B5A3-F393-E0A9-E50E24DCCA9E');
final Guid nusTxUuid = Guid('6E400003-B5A3-F393-E0A9-E50E24DCCA9E');

const String targetDeviceName = 'TMDrake_2.5';
const String appVersionLabel = '0.3.2';

const Duration hbInterval = Duration(seconds: 2);
const Duration staleTimeout = Duration(seconds: 12);
const Duration hardReconnectTimeout = Duration(seconds: 22);
const Duration scanTimeout = Duration(seconds: 10);
const Duration gattSettleDelay = Duration(milliseconds: 450);
const Duration reconnectMinGap = Duration(seconds: 2);
