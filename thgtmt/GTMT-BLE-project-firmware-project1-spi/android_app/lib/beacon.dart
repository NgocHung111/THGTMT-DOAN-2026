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

  // Each field has its own "missing" marker (0x7FFF temp, 0xFFFF hum): the status bit
  // only says the sensor sent at least one value (e.g. $SET,FIELDS can hide one).
  double? t(bool ok, int i) => ok && u16(m, i) != 0x7FFF ? s16(m, i) / 100 : null;
  double? h(bool ok, int i) => ok && u16(m, i) != 0xFFFF ? u16(m, i) / 100 : null;

  return Beacon(
    dev: m[1],
    rssi: rssi,
    txpow1m: s8(m[12]),
    seq: u16(m, 2),
    t1: t(ok1, 4),
    h1: h(ok1, 6),
    t2: t(ok2, 8),
    h2: h(ok2, 10),
    last: now ?? DateTime.now(),
  );
}
