/// Giai ma goi quang ba cua board (xem 00_GIAO_UOC_CHUNG.md muc 4).
///
/// `m` la payload cua manufacturerData[0xFFFF] da BO 2 byte company id, nen
/// offset o day = offset trong bang giao uoc - 2:
///   0 ver | 1 dev | 2-3 seq | 4-5 t1 | 6-7 h1 | 8-9 t2 | 10-11 h2 | 12 txpow | 13 status
library;

class Beacon {
  int dev;
  int rssi;
  int txpow1m;
  int seq;
  double? t1, h1, t2, h2;
  DateTime last;

  Beacon({
    required this.dev,
    required this.rssi,
    required this.txpow1m,
    required this.seq,
    this.t1,
    this.h1,
    this.t2,
    this.h2,
    required this.last,
  });
}

const int kCompanyId = 0xFFFF;
const int kPayloadLen = 14;
const int kVersion = 1;

int s16(List<int> b, int i) {
  final v = b[i] | (b[i + 1] << 8);
  return v >= 0x8000 ? v - 0x10000 : v;
}

int u16(List<int> b, int i) => b[i] | (b[i + 1] << 8);

int s8(int v) => v >= 0x80 ? v - 0x100 : v;

/// Tra ve null neu goi sai do dai / sai version (khong phai board cua minh).
Beacon? decodeBeacon(List<int> m, int rssi, {DateTime? now}) {
  if (m.length != kPayloadLen || m[0] != kVersion) return null;

  final status = m[13];
  final ok1 = (status & 1) != 0;
  final ok2 = (status & 2) != 0;
  final h2raw = u16(m, 10);

  return Beacon(
    dev: m[1],
    rssi: rssi,
    txpow1m: s8(m[12]),
    seq: u16(m, 2),
    t1: ok1 ? s16(m, 4) / 100 : null,
    h1: ok1 ? u16(m, 6) / 100 : null,
    t2: ok2 ? s16(m, 8) / 100 : null,
    h2: ok2 && h2raw != 0xFFFF ? h2raw / 100 : null,
    last: now ?? DateTime.now(),
  );
}
