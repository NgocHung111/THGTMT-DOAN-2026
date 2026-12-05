import 'dart:async';

import 'package:flutter/material.dart';

import 'ble_service.dart';
import 'geometry.dart';
import 'map_painter.dart';

void main() => runApp(const MaterialApp(
      title: 'TH Indoor',
      debugShowCheckedModeBanner: false,
      home: HomePage(),
    ));

class HomePage extends StatefulWidget {
  const HomePage({super.key});

  @override
  State<HomePage> createState() => _HomePageState();
}

class _HomePageState extends State<HomePage> {
  final BleService _ble = BleService();
  Timer? _tick;
  String? _error;
  double _n = 2.5; // he so suy hao, chinh tren giao dien

  @override
  void initState() {
    super.initState();
    _ble.start().then((e) => setState(() => _error = e));
    _tick = Timer.periodic(const Duration(milliseconds: 500), (_) => setState(() {}));
  }

  @override
  void dispose() {
    _tick?.cancel();
    _ble.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final now = DateTime.now();
    final store = _ble.store;

    // Tinh RSSI lam muot + khoang cach cho cac board con song.
    final rssi = <int, double>{};
    final dist = <int, double>{};
    for (final dev in kBoardPos.keys) {
      final s = store.smoothedRssi(dev, now);
      final b = store.beacons[dev];
      if (s == null || b == null) continue;
      rssi[dev] = s;
      dist[dev] = rssiToDistance(s, b.txpow1m, _n);
    }
    final est = locate(dist, rssi);

    return Scaffold(
      appBar: AppBar(title: const Text('Định vị trong nhà (TH)')),
      body: ListView(
        padding: const EdgeInsets.all(12),
        children: [
          if (_error != null)
            Card(
              color: Colors.red.shade50,
              child: Padding(padding: const EdgeInsets.all(12), child: Text(_error!)),
            ),
          Row(children: [
            Text('n = ${_n.toStringAsFixed(1)}'),
            Expanded(
              child: Slider(
                min: 1.5,
                max: 4.5,
                divisions: 30,
                value: _n,
                onChanged: (v) => setState(() => _n = v),
              ),
            ),
          ]),
          AspectRatio(
            aspectRatio: kGridW / kGridH,
            child: CustomPaint(painter: MapPainter(est, rssi.keys.toSet())),
          ),
          const SizedBox(height: 8),
          Text(
            est == null
                ? 'Chưa nhận được beacon nào.'
                : 'Vị trí: (${est.x.toStringAsFixed(2)}; ${est.y.toStringAsFixed(2)}) m'
                    ' – ${est.room?.name ?? "ngoài phòng"}'
                    '${est.lowConfidence ? "  (độ tin cậy thấp)" : ""}',
            style: Theme.of(context).textTheme.titleMedium,
          ),
          const SizedBox(height: 8),
          for (final dev in kBoardPos.keys) _card(dev, now, rssi[dev], dist[dev]),
        ],
      ),
    );
  }

  Widget _card(int dev, DateTime now, double? rssi, double? d) {
    final b = _ble.store.beacons[dev];
    String f(double? v, String u) => v == null ? '--' : '${v.toStringAsFixed(1)} $u';

    if (b == null) {
      return Card(child: ListTile(title: Text('TH-$dev'), subtitle: const Text('Chưa thấy')));
    }
    final ago = now.difference(b.last).inMilliseconds / 1000;
    final lost = rssi == null;
    return Card(
      color: lost ? Colors.grey.shade200 : null,
      child: ListTile(
        title: Text('TH-$dev${lost ? "  (mất tín hiệu)" : ""}'),
        subtitle: Text(
          'Cảm biến 1: T ${f(b.t1, "°C")}  H ${f(b.h1, "%")}\n'
          'Cảm biến 2: T ${f(b.t2, "°C")}  H ${f(b.h2, "%")}\n'
          'RSSI ${f(rssi, "dBm")} (tx@1m ${b.txpow1m})  d ≈ ${f(d, "m")}\n'
          'seq ${b.seq}  •  nhận cuối ${ago.toStringAsFixed(1)} s trước',
        ),
        isThreeLine: true,
      ),
    );
  }
}
