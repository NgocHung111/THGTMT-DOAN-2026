/// Buoc 4-6 (phan toan): RSSI -> khoang cach -> trilateration -> phong.
/// Toan bo la ham thuan Dart, test duoc khong can BLE.
library;

import 'dart:math' as math;

/// d = 10 ^ ((txpow_1m - RSSI) / (10 * n))
double rssiToDistance(double rssi, int txpow1m, double n) =>
    math.pow(10, (txpow1m - rssi) / (10 * n)).toDouble();

/// Giai he tuyen tinh bang dinh thuc (Cramer). Moi phan tu: (x, y, d).
/// Tra ve null neu < 3 diem hoac 3 board gan thang hang (dinh thuc ~ 0).
(double, double)? trilaterate(List<(double x, double y, double d)> b) {
  if (b.length < 3) return null;
  final (x1, y1, d1) = b[0];
  final (x2, y2, d2) = b[1];
  final (x3, y3, d3) = b[2];

  final a11 = 2 * (x2 - x1), a12 = 2 * (y2 - y1);
  final a21 = 2 * (x3 - x1), a22 = 2 * (y3 - y1);
  final c1 = d1 * d1 - d2 * d2 - x1 * x1 + x2 * x2 - y1 * y1 + y2 * y2;
  final c2 = d1 * d1 - d3 * d3 - x1 * x1 + x3 * x3 - y1 * y1 + y3 * y3;

  final det = a11 * a22 - a12 * a21;
  if (det.abs() < 1e-6) return null;

  final x = (c1 * a22 - a12 * c2) / det;
  final y = (a11 * c2 - c1 * a21) / det;
  return (x, y);
}

class Room {
  final String name;
  final double x0, y0, x1, y1;
  const Room(this.name, this.x0, this.y0, this.x1, this.y1);

  bool contains(double x, double y) => x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

/// ====== KHAI BAO MAT BANG (sua cho khop phong thuc te, don vi met) ======
const double kGridW = 8, kGridH = 8;

const List<Room> kRooms = [
  Room('Phòng 1', 0, 0, 4, 4),
  Room('Phòng 2', 4, 0, 8, 4),
  Room('Phòng 3', 0, 4, 4, 8),
  Room('Phòng 4', 4, 4, 8, 8),
];

/// Toa do 3 board theo ma dev (1..3). Dung de 3 board thang hang.
const Map<int, (double, double)> kBoardPos = {
  1: (0.5, 0.5),
  2: (7.5, 1.0),
  3: (4.0, 7.5),
};
/// ========================================================================

Room? roomAt(double x, double y) {
  for (final r in kRooms) {
    if (r.contains(x, y)) return r;
  }
  return null;
}

double clampD(double v, double lo, double hi) => v < lo ? lo : (v > hi ? hi : v);

class Estimate {
  final double x, y;          // da kep vao luoi
  final Room? room;
  final bool lowConfidence;   // true: dung phuong an du phong (beacon manh nhat)
  const Estimate(this.x, this.y, this.room, this.lowConfidence);
}

/// [dist]: dev -> khoang cach (m) cua cac beacon con song.
/// [rssi]: dev -> RSSI lam muot (de chon beacon manh nhat khi du phong).
Estimate? locate(Map<int, double> dist, Map<int, double> rssi) {
  if (dist.isEmpty) return null;

  Estimate fallback() {
    final best = rssi.entries.reduce((a, b) => a.value >= b.value ? a : b).key;
    final p = kBoardPos[best]!;
    return Estimate(p.$1, p.$2, roomAt(p.$1, p.$2), true);
  }

  final ids = kBoardPos.keys.toList()..sort();
  if (!ids.every(dist.containsKey)) return fallback();

  final pts = [
    for (final id in ids) (kBoardPos[id]!.$1, kBoardPos[id]!.$2, dist[id]!),
  ];
  final p = trilaterate(pts);
  if (p == null) return fallback();

  // Nhay lung tung: ket qua nam xa ngoai luoi (> 2 m) -> do tin cay thap.
  const margin = 2.0;
  final outside = p.$1 < -margin || p.$1 > kGridW + margin ||
      p.$2 < -margin || p.$2 > kGridH + margin;
  if (outside) return fallback();

  final x = clampD(p.$1, 0, kGridW);
  final y = clampD(p.$2, 0, kGridH);
  return Estimate(x, y, roomAt(x, y), false);
}
