import 'dart:math' as math;

import 'package:flutter_test/flutter_test.dart';
import 'package:th_app/geometry.dart';

double dist(double x1, double y1, double x2, double y2) =>
    math.sqrt((x1 - x2) * (x1 - x2) + (y1 - y2) * (y1 - y2));

void main() {
  test('RSSI -> khoang cach', () {
    expect(rssiToDistance(-59, -59, 2), closeTo(1.0, 1e-9));
    expect(rssiToDistance(-79, -59, 2), closeTo(10.0, 1e-9)); // -20 dB, n=2
  });

  test('trilaterate: diem that (3, 4) -> ~ (3, 4)', () {
    const boards = [(0.5, 0.5), (7.5, 1.0), (4.0, 7.5)];
    final pts = [
      for (final b in boards) (b.$1, b.$2, dist(b.$1, b.$2, 3, 4)),
    ];
    final p = trilaterate(pts)!;
    expect(p.$1, closeTo(3, 1e-6));
    expect(p.$2, closeTo(4, 1e-6));
  });

  test('trilaterate: 3 board thang hang -> null', () {
    final p = trilaterate([(0, 0, 1), (2, 0, 1), (4, 0, 3)]);
    expect(p, isNull);
  });

  test('locate: du 3 board -> dung phong', () {
    final dists = {
      for (final e in kBoardPos.entries)
        e.key: dist(e.value.$1, e.value.$2, 3, 4),
    };
    final rssi = {1: -60.0, 2: -70.0, 3: -75.0};
    final est = locate(dists, rssi)!;
    expect(est.x, closeTo(3, 1e-6));
    expect(est.y, closeTo(4, 1e-6));
    expect(est.lowConfidence, isFalse);
    expect(est.room!.name, 'Phòng 1');
  });

  test('locate: thieu board -> phong cua beacon manh nhat, do tin cay thap', () {
    final est = locate({1: 2.0, 2: 5.0}, {1: -55.0, 2: -80.0})!;
    expect(est.lowConfidence, isTrue);
    expect(est.room!.name, 'Phòng 1'); // TH-1 o (0.5, 0.5)
  });

  test('locate: ket qua qua xa luoi -> du phong', () {
    final est = locate({1: 0.1, 2: 0.1, 3: 30.0}, {1: -50.0, 2: -52.0, 3: -90.0})!;
    expect(est.x >= 0 && est.x <= kGridW, isTrue);
    expect(est.y >= 0 && est.y <= kGridH, isTrue);
  });
}
