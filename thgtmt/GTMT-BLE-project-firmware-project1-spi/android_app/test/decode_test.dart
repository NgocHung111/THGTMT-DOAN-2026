import 'package:flutter_test/flutter_test.dart';
import 'package:th_app/beacon.dart';
import 'package:th_app/rssi_filter.dart';

void main() {
  // ver=1 dev=2 seq=0x0102 t1=25.00 h1=60.50 t2=-5.25 h2=0xFFFF(khong co) txpow=-59 status=3
  final m = <int>[1, 2, 2, 1, 0xC4, 0x09, 0xA2, 0x17, 0xF3, 0xFD, 0xFF, 0xFF, 0xC5, 3];

  test('giai ma goi mau tu dong tay', () {
    final b = decodeBeacon(m, -70)!;
    expect(b.dev, 2);
    expect(b.seq, 258);
    expect(b.t1, 25.0);
    expect(b.h1, 60.5);
    expect(b.t2, -5.25);
    expect(b.h2, isNull); // 0xFFFF
    expect(b.txpow1m, -59);
    expect(b.rssi, -70);
  });

  test('status bit0 = 0 -> sensor 1 null', () {
    final b = decodeBeacon([...m.take(13), 2], -60)!;
    expect(b.t1, isNull);
    expect(b.h1, isNull);
    expect(b.t2, -5.25);
  });

  test('tung truong thieu (0x7FFF / 0xFFFF) -> null, khong phai 327.67 / 655.35', () {
    // t1 thieu (0x7FFF), h1 = 60.50, sensor 2 khong co
    final p = <int>[1, 2, 2, 1, 0xFF, 0x7F, 0xA2, 0x17, 0xFF, 0x7F, 0xFF, 0xFF, 0xC5, 1];
    final b = decodeBeacon(p, -60)!;
    expect(b.t1, isNull);
    expect(b.h1, 60.5);
    // h1 thieu (0xFFFF), t1 = 25.00
    final q = decodeBeacon([1, 2, 2, 1, 0xC4, 0x09, 0xFF, 0xFF, ...p.skip(8)], -60)!;
    expect(q.t1, 25.0);
    expect(q.h1, isNull);
  });

  test('sai do dai / version -> null', () {
    expect(decodeBeacon(m.take(13).toList(), -60), isNull);
    expect(decodeBeacon([2, ...m.skip(1)], -60), isNull);
  });

  test('trung vi', () {
    expect(median([-70, -60, -80]), -70);
    expect(median([-70, -60]), -65);
  });

  test('loc RSSI: trung vi trong 2 s, mat sau 5 s', () {
    final f = RssiFilter();
    final t0 = DateTime(2026, 1, 1, 0, 0, 0);
    f.add(-60, t0);
    f.add(-90, t0.add(const Duration(milliseconds: 500)));
    f.add(-62, t0.add(const Duration(seconds: 1)));
    expect(f.smoothed(t0.add(const Duration(seconds: 1))), -62);
    // sau 2.6 s: mau dau + mau thu hai roi khoi cua so, con -62
    expect(f.smoothed(t0.add(const Duration(milliseconds: 3200))), -62);
    // qua 5 s ke tu mau cuoi -> mat
    expect(f.smoothed(t0.add(const Duration(seconds: 7))), isNull);
  });
}
