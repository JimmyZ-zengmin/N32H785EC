#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""分析 ecat_master_app 生成的链路 CSV，输出确定性/健康度报告。

用法：
  python tools/ecat_link_report.py data/ecat/link_xxx.csv [more.csv]
"""
import csv
import sys
import statistics


def analyze(path):
    rows = []
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            rows.append({
                "cycle": int(r["cycle"]),
                "proc": int(r["proc_us"]),
                "jitter": int(r["jitter_us"]),
                "wkc": int(r["wkc"]),
                "state": int(r["state"]),
                "alcode": int(r["alcode"]),
                "sent": int(r.get("sent", "1")),
                "in_hex": r.get("in_hex", ""),
            })
    if not rows:
        print("%s: empty" % path)
        return

    n = len(rows)
    jit = sorted(r["jitter"] for r in rows if r["sent"])
    proc = sorted(r["proc"] for r in rows if r["sent"])

    def pct(v, p):
        return v[min(len(v) - 1, int(len(v) * p / 100))]

    states = {}
    for r in rows:
        states[r["state"]] = states.get(r["state"], 0) + 1
    sent_n = sum(1 for r in rows if r["sent"])
    drop_n = n - sent_n
    wkc_bad = sum(1 for r in rows if r["sent"] and r["wkc"] < 3)
    al_bad = sum(1 for r in rows if r["sent"] and r["alcode"] != 0)
    al_bad_all = sum(1 for r in rows if r["alcode"] != 0)

    # 输入计数是否单调（encoder 在 byte1..4，小端）
    enc = []
    for r in rows:
        b = bytes.fromhex(r["in_hex"]) if r["in_hex"] else b""
        if len(b) >= 5:
            enc.append(int.from_bytes(b[1:5], "little"))
    jumps = sum(1 for a, b in zip(enc, enc[1:]) if b < a or b - a > 10)

    print("=" * 72)
    print(path)
    print("-" * 72)
    print("cycles          : %d  (sent %d, dropped %d)" % (n, sent_n, drop_n))
    print("cycle proc  us  : avg %.1f  p95 %d  p99 %d  max %d"
          % (statistics.mean(proc), pct(proc, 95), pct(proc, 99), proc[-1]))
    print("jitter      us  : avg %.1f  p50 %d  p95 %d  p99 %d  max %d"
          % (statistics.mean(jit), pct(jit, 50), pct(jit, 95),
             pct(jit, 99), jit[-1]))
    print("late >500us     : %d (%.3f%%)"
          % (sum(1 for x in jit if x > 500),
             100.0 * sum(1 for x in jit if x > 500) / n))
    print("WKC < 3         : %d" % wkc_bad)
    print("AL code != 0    : %d (含停发窗口 %d)" % (al_bad, al_bad_all))
    print("states          : %s" % ", ".join(
        "0x%02X:%d" % (k, v) for k, v in sorted(states.items())))
    if enc:
        print("encoder         : %d -> %d  (delta %d), jumps %d"
              % (enc[0], enc[-1], enc[-1] - enc[0], jumps))
    print()


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    for p in sys.argv[1:]:
        analyze(p)
