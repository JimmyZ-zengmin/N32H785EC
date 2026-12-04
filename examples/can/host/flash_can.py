#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""烧写 firmware/can 固件并回读测试结果

用法:
  py -3 tools/flash_can.py firmware/can/can.elf
  py -3 tools/flash_can.py --read
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pyocd.core.helpers import ConnectHelper
from pyocd.flash.file_programmer import FileProgrammer

PACK = os.environ.get("N32_PACK") or os.path.join(
    os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
    "third_party", "packs", "Nationstech.N32H7xx_DFP.1.2.0.pack")

ST = 0x24010000
NROW = 32
ROW_W = 8
ROW_BASE = 48

TNAME = {1: "内部回环", 2: "板上总线", 3: "CAN FD", 4: "长跑", 5: "阴性对照", 6: "填充压力"}


def connect(freq=100000):
    for mode in ("attach", "under-reset", "pre-reset"):
        try:
            s = ConnectHelper.session_with_chosen_probe(
                target_override="n32h785xib7ec", pack=PACK,
                connect_mode=mode, frequency=freq)
            if s is None:
                continue
            s.open()
            print("连接: %s @ %d Hz OK" % (mode, freq))
            return s
        except Exception as e:
            print("连接: %s ✗ %s" % (mode, str(e)[:60]))
    return None


def read_block(t, n=340):
    d = bytes(t.read_memory_block8(ST, n * 4))
    return [int.from_bytes(d[i * 4:i * 4 + 4], "little") for i in range(n)]


def dump(t):
    w = read_block(t)
    print("magic=0x%08X  stage=%d  rows=%d  fails=%d"
          % (w[0], w[1], w[6], w[7]))
    print("FDCAN2 CREL = 0x%08X   FDCAN7 CREL = 0x%08X" % (w[3], w[4]))
    for i, tgt in ((0, 500000), (1, 1000000)):
        c0, c8, meas = w[10 + 3 * i: 13 + 3 * i]
        if meas:
            print("位速率差分实测[%d]: 目标 %7d -> 实测 %8.1f bps (%+.2f%%)  "
                  "[DLC0=%d cyc, DLC8=%d cyc]"
                  % (i, tgt, meas, (meas - tgt) * 100.0 / tgt, c0, c8))
    print("  调试: slot0 p=%d fclk=%d | slot1 p=%d fclk=%d | 反推 fclk=%d"
          % (w[20], w[21], w[24], w[25], w[19]))

    n = w[6]
    if not (0 < n <= NROW):
        print("无测试数据")
        return w

    print()
    hdr = ("%-4s %-9s %-24s %6s %6s %5s %4s %4s  %s"
           % ("#", "类型", "参数", "sent", "got", "bad", "TEC", "REC", "判定"))
    print(hdr)
    print("-" * 82)

    def psr_txt(v):
        act = (v >> 3) & 0x3
        act_s = {0: "Sync", 1: "Idle", 2: "Rx", 3: "Tx"}.get(act, "?")
        f = []
        if v & 0x20:
            f.append("EP")
        if v & 0x40:
            f.append("EW")
        if v & 0x80:
            f.append("BO")
        return act_s + ("/" + "+".join(f) if f else "")

    for k in range(n):
        o = ROW_BASE + ROW_W * k
        tid, param, sent, got, bad, tec, rec, flags = w[o:o + 8]
        name = TNAME.get(tid, str(tid))
        p = param
        if tid in (1, 2):
            baud = (p & 0xFFFF) * 1000
            ps = "%dk" % (baud // 1000)
            if p & 0x10000:
                ps += "/扩展"
            ps += "/%dB" % ((p >> 24) & 0xFF)
        elif tid == 3:
            byt = p & 0x7F
            nom = ((p >> 7) & 0x3FF) * 1000
            data = ((p >> 17) & 0x1FFF) * 1000
            brs = (p >> 30) & 1
            ps = "%dk→%dk/%dB%s" % (nom // 1000, data // 1000, byt,
                                    "/BRS" if brs else "")
        elif tid == 6:
            ps = "%dk/ID=0x%03X" % ((p & 0xFFFF), (p >> 16) & 0x7FF)
        else:
            ps = "%dk" % (p & 0xFFFF)

        if flags & 0x200:
            verdict = "FAIL"
        elif flags & 0x400:
            verdict = "OK(计数有响应)"
        else:
            verdict = "OK"
        print("%-4d %-9s %-24s %6d %6d %5d %4d %4d  %s  [%s]"
              % (k, name, ps, sent, got, bad, tec, rec, verdict, psr_txt(flags & 0xF8)))
    return w


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    only_read = "--read" in sys.argv

    s = connect() or connect(50000)
    if s is None:
        print("连不上目标")
        return 1

    if only_read:
        try:
            t = s.target
            try:
                t.halt()
            except Exception:
                pass
            dump(t)
            try:
                t.resume()
            except Exception:
                pass
        finally:
            s.close()
        return 0

    if not args:
        print("缺少 elf 路径")
        return 1
    elf = args[0]
    if not os.path.exists(elf):
        print("找不到", elf)
        return 1

    try:
        t = s.target
        try:
            t.halt()
        except Exception:
            pass
        print("擦除...")
        t.mass_erase()
        FileProgrammer(s).program(elf)
        print("烧录完成")
        try:
            t.write32(0xE000ED28, 0xFFFFFFFF)
        except Exception:
            pass
        t.write32(0xE000ED0C, 0x05FA0004)
        print("已复位")
    finally:
        try:
            s.close()
        except Exception:
            pass

    time.sleep(4.0)
    s2 = connect() or connect(50000)
    if s2 is None:
        print("复位后连不上（固件可能跑飞）")
        return 3
    try:
        t2 = s2.target
        try:
            t2.halt()
        except Exception:
            pass
        dump(t2)
        try:
            t2.resume()
        except Exception:
            pass
    finally:
        try:
            s2.close()
        except Exception:
            pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
