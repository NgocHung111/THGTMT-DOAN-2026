/// Buoc 3: lam muot RSSI. Moi beacon giu cac mau trong 2 s gan nhat, lay trung vi.
/// Khong co mau nao trong 5 s -> coi nhu mat.
library;

const Duration kWindow = Duration(seconds: 2);
const Duration kLostAfter = Duration(seconds: 5);

double median(List<int> v) {
  final s = [...v]..sort();
  final n = s.length;
  if (n.isOdd) return s[n ~/ 2].toDouble();
  return (s[n ~/ 2 - 1] + s[n ~/ 2]) / 2;
}

class RssiFilter {
  final List<(DateTime, int)> _samples = [];
  DateTime? _lastSeen;
  double? _lastMedian;

  void add(int rssi, DateTime t) {
    _samples.add((t, rssi));
    _lastSeen = t;
  }

  /// RSSI da lam muot tai thoi diem [now]; null neu beacon da mat (> 5 s).
  double? smoothed(DateTime now) {
    final seen = _lastSeen;
    if (seen == null || now.difference(seen) > kLostAfter) return null;

    _samples.removeWhere((s) => now.difference(s.$1) > kWindow);
    if (_samples.isNotEmpty) {
      _lastMedian = median(_samples.map((s) => s.$2).toList());
    }
    // Cua so 2 s trong nhung con trong 5 s: giu gia tri trung vi gan nhat.
    return _lastMedian;
  }
}
