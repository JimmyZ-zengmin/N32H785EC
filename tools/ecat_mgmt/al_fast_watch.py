#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""High-rate AL status watcher - only reads 0x0130, so sampling is ~100 ms.

Usage:  python al_fast_watch.py [seconds]
"""
import sys, time, datetime
from p03_monitor import RegReader, AL_STATES, AL_CODES


def ts():
    return datetime.datetime.now().strftime("%H:%M:%S.%f")[:-3]


def main():
    seconds = float(sys.argv[1]) if len(sys.argv) > 1 else 30.0

    r = RegReader()
    print("watching AL_STATUS @0x0130, %.0f s, ~100 ms per sample" % seconds)
    print("pull J1 and HOLD IT OUT for at least 3 s\n")

    prev = None
    fails = 0
    n = 0
    t_end = time.monotonic() + seconds
    while time.monotonic() < t_end:
        t0 = time.monotonic()
        try:
            b, v, e, wkc, ms = r.read(0x0130, 4, timeout=1.0)
            n += 1
            if not v:
                key = ("NOLINK", wkc)
                if prev != key:
                    print("%s  LOST  wkc=%d  (frame came back empty - link down)"
                          % (ts(), wkc))
                prev = key
            else:
                al = b[0] | (b[1] << 8)
                code = b[2] | (b[3] << 8)
                key = (al, code)
                if prev != key:
                    if prev is None:
                        print("%s  START AL=%s code=0x%04X"
                              % (ts(), AL_STATES.get(al, al), code))
                    else:
                        pa = prev[0] if isinstance(prev[0], int) else -1
                        pc = prev[1] if isinstance(prev[1], int) else -1
                        print("%s  EVENT AL %s -> %s   code 0x%04X -> 0x%04X (%s)"
                              % (ts(), AL_STATES.get(pa, pa), AL_STATES.get(al, al),
                                 pc, code, AL_CODES.get(code, "unknown")))
                prev = key
        except TimeoutError:
            fails += 1
            if prev != ("TIMEOUT", 0):
                print("%s  TIMEOUT  agent did not answer within 1 s" % ts())
            prev = ("TIMEOUT", 0)
        time.sleep(max(0.0, 0.05 - (time.monotonic() - t0)))

    print("\nsamples=%d  timeouts=%d  final=%s" % (n, fails, prev))
    r.close()


if __name__ == "__main__":
    main()
