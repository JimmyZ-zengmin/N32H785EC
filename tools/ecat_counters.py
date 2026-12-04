#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Read ESC error / link counters over SWD.

Usage:
  py -3 tools\\ecat_counters.py
"""
import os
import sys

try:
    from pyocd.core.helpers import ConnectHelper
except Exception as e:
    print("pyocd required:", e)
    sys.exit(2)

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PACK = os.environ.get("N32_PACK") or os.path.join(
    ROOT, "third_party", "packs", "Nationstech.N32H7xx_DFP.1.2.0.pack")

NAMES = {
    0x0300: "RX err port0",
    0x0301: "RX err port1",
    0x0302: "RX err port2",
    0x0303: "RX err port3",
    0x030C: "lost link port0",
    0x030D: "lost link port1",
    0x030E: "lost link port2",
    0x030F: "lost link port3",
}


def main():
    s = ConnectHelper.session_with_chosen_probe(
        target_override="n32h785xib7ec", pack=PACK,
        connect_mode="attach", frequency=50000)
    if s is None:
        print("no probe")
        return 2
    s.open()
    t = s.target
    t.halt()
    try:
        dlsts = t.read16(0x400B0110)
        print("DLSTS=0x%04X  link0=%d link1=%d" %
              (dlsts, (dlsts >> 4) & 1, (dlsts >> 5) & 1))
        for addr, name in sorted(NAMES.items()):
            print("0x%04X %-16s = %d" % (addr, name, t.read8(0x400B0000 + addr)))
    finally:
        t.resume()
        s.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
