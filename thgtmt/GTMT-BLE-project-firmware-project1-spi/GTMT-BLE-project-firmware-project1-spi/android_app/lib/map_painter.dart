/// Buoc 6: ve ban do bang CustomPaint (truc y huong len).
library;

import 'package:flutter/material.dart';

import 'geometry.dart';

class MapPainter extends CustomPainter {
  final Estimate? estimate;
  final Set<int> aliveBoards;

  MapPainter(this.estimate, this.aliveBoards);

  @override
  void paint(Canvas canvas, Size size) {
    final sx = size.width / kGridW;
    final sy = size.height / kGridH;
    Offset p(double x, double y) => Offset(x * sx, size.height - y * sy);

    final border = Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 2
      ..color = Colors.black54;
    final current = estimate?.room;

    for (final r in kRooms) {
      final rect = Rect.fromPoints(p(r.x0, r.y0), p(r.x1, r.y1));
      if (r == current) {
        canvas.drawRect(
          rect,
          Paint()..color = Colors.amber.withValues(alpha: 0.45),
        );
      }
      canvas.drawRect(rect, border);
      _text(canvas, r.name, rect.topLeft + const Offset(6, 4), 12, Colors.black87);
    }

    kBoardPos.forEach((dev, pos) {
      final alive = aliveBoards.contains(dev);
      final c = p(pos.$1, pos.$2);
      canvas.drawCircle(c, 7, Paint()..color = alive ? Colors.blue : Colors.grey);
      _text(canvas, 'TH-$dev', c + const Offset(9, -7), 11, Colors.blue.shade900);
    });

    final e = estimate;
    if (e != null) {
      final c = p(e.x, e.y);
      canvas.drawCircle(c, 9, Paint()..color = e.lowConfidence ? Colors.orange : Colors.red);
      canvas.drawCircle(c, 9, Paint()
        ..style = PaintingStyle.stroke
        ..strokeWidth = 2
        ..color = Colors.white);
    }
  }

  void _text(Canvas c, String s, Offset o, double fs, Color col) {
    final tp = TextPainter(
      text: TextSpan(text: s, style: TextStyle(fontSize: fs, color: col)),
      textDirection: TextDirection.ltr,
    )..layout();
    tp.paint(c, o);
  }

  @override
  bool shouldRepaint(MapPainter old) => true;
}
