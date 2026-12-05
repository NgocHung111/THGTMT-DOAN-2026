#!/usr/bin/env python3
"""Fake EFR32 board, to test pcapp without hardware. Needs: pip install pyserial

Linux:
  socat -d -d pty,raw,echo=0,link=/tmp/board pty,raw,echo=0,link=/tmp/pc &
  python3 fake_board.py /tmp/board &
  ./pcapp /tmp/pc
Windows (com0com virtual pair, e.g. COM20 <-> COM21):
  python fake_board.py COM20
  pcapp_gui.exe COM21

Sends DATA every period and HB every 1 s. Every 5th DATA is corrupted (checksum test),
every 7th is sent twice (duplicate test). Sensor 2 reports nan (missing sensor test).
"""
import random
import sys
import time

import serial


def cs(body):
    x = 0
    for c in body.encode():
        x ^= c
    return x


def frame(body):
    return f"${body}*{cs(body):02X}\n".encode()


port = serial.Serial(sys.argv[1], 115200, timeout=0.05)
dev, seq, period, filter_mode, advint, txcal = 1, 0, 2000, 0, 100, -59
next_hb = next_data = 0.0
buf = b""

while True:
    buf += port.read(256)              # waits at most 50 ms
    while b"\n" in buf:
        raw, buf = buf.split(b"\n", 1)
        line = raw.decode(errors="replace").strip()
        if not line.startswith("$") or "*" not in line:
            continue
        body, c = line[1:].rsplit("*", 1)
        if int(c, 16) != cs(body):
            port.write(frame("NAK,CRC"))
            continue
        f = body.split(",")
        if f[0] == "SET" and len(f) == 3:
            if f[1] == "PERIOD" and f[2].isdigit() and 2000 <= int(f[2]) <= 3600000:
                period = int(f[2])
            elif f[1] == "FILTER" and f[2].isdigit() and 0 <= int(f[2]) <= 2:
                filter_mode = int(f[2])
            elif f[1] == "ADVINT" and f[2].isdigit() and 20 <= int(f[2]) <= 10000:
                advint = int(f[2])
            else:
                port.write(frame("NAK,ARG"))
                continue
            port.write(frame("ACK,SET"))
        elif f[0] == "GET":
            port.write(frame(f"CFG,{dev},{period},{filter_mode},{advint},{txcal}"))

    now = time.monotonic()
    if now >= next_hb:
        port.write(frame("HB"))
        next_hb = now + 1
    if now >= next_data:
        seq += 1
        next_data = now + period / 1000
        out = frame(f"DATA,{dev},{seq},{25 + random.random():.2f},{60 + 5 * random.random():.2f},nan,nan,{period}")
        if seq % 5 == 0:
            out = out.replace(b"DATA", b"DATb")
        port.write(out)
        if seq % 7 == 0:
            port.write(out)
