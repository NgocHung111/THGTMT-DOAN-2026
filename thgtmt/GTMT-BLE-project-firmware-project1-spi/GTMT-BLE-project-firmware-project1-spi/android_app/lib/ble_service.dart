/// Buoc 1: quet BLE mot lan duy nhat va giu nguyen (Android chan neu start/stop > 5 lan / 30 s).
library;

import 'dart:async';

import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:permission_handler/permission_handler.dart';

import 'beacon.dart';
import 'rssi_filter.dart';

class BeaconStore {
  final Map<int, Beacon> beacons = {};
  final Map<int, RssiFilter> filters = {};

  void onPacket(List<int> m, int rssi, {DateTime? now}) {
    final t = now ?? DateTime.now();
    final b = decodeBeacon(m, rssi, now: t);
    if (b == null) return;
    beacons[b.dev] = b;
    filters.putIfAbsent(b.dev, RssiFilter.new).add(rssi, t);
  }

  /// RSSI lam muot cua beacon `dev`, null neu mat.
  double? smoothedRssi(int dev, DateTime now) => filters[dev]?.smoothed(now);
}

class BleService {
  final BeaconStore store = BeaconStore();
  StreamSubscription<List<ScanResult>>? _sub;
  String? error;

  /// Xin quyen, kiem tra Bluetooth, bat dau quet. Tra ve chuoi loi hoac null.
  Future<String?> start() async {
    final st = await [
      Permission.bluetoothScan,
      Permission.bluetoothConnect,
      Permission.locationWhenInUse,
    ].request();
    if (st.values.any((s) => !s.isGranted)) {
      return 'Thiếu quyền Bluetooth/Vị trí. Cấp quyền trong Cài đặt.';
    }

    if (await FlutterBluePlus.isSupported == false) {
      return 'Thiết bị không hỗ trợ Bluetooth.';
    }
    if (FlutterBluePlus.adapterStateNow != BluetoothAdapterState.on) {
      return 'Hãy bật Bluetooth và Vị trí (GPS) rồi mở lại app.';
    }

    _sub = FlutterBluePlus.scanResults.listen((results) {
      for (final r in results) {
        final m = r.advertisementData.manufacturerData[kCompanyId];
        if (m == null) continue; // khong phai board cua minh
        store.onPacket(m, r.rssi);
      }
    });

    await FlutterBluePlus.startScan(
      continuousUpdates: true,
      androidScanMode: AndroidScanMode.lowLatency,
    );
    return null;
  }

  Future<void> dispose() async {
    await _sub?.cancel();
    await FlutterBluePlus.stopScan();
  }
}
