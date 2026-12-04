#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""烧写 firmware/uart 固件，并回读状态块

用法:
  python tools/flash_uart.py firmware/uart/uart3.elf [--no-erase] [--keep]
  python tools/flash_uart.py --read        # 只读状态块，不烧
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


def connect(freq=100000):
    s = None
    for mode in ("attach", "under-reset", "pre-reset"):
        try:
            s = ConnectHelper.session_with_chosen_probe(
                target_override="n32h785xib7ec", pack=PACK,
                connect_mode=mode, frequency=freq)
            if s is None:
                continue
            s.open()
            print("连接: %s @ %d Hz  OK" % (mode, freq))
            return s
        except Exception as e:
            print("连接: %s @ %d Hz  ✗ %s" % (mode, freq, str(e)[:70]))
            s = None
    return None


def read_block(t, n=200):
    data = bytes(t.read_memory_block8(ST, n * 4))
    return [int.from_bytes(data[i * 4:i * 4 + 4], "little") for i in range(n)]


def dump(t):
    w = read_block(t)
    print("状态块 0x%08X:" % ST)
    print("  magic=0x%08X  apb1=%u (%.2f MHz)  brcf=%u  cal_cyc=%u  rdback=%u"
          % (w[0], w[1], w[1] / 1e6, w[2], w[3], w[4]))
    print("  stage=%u  rx=%u  hb=%u  sweep_n=%u" % (w[5], w[6], w[7], w[8]))
    n = w[8]
    if 0 < n <= 16:
        print("  板内回环扫描:")
        for k in range(n):
            b, sent, got, bad, cyc = w[9 + 5 * k: 14 + 5 * k]
            bps = int(got * 10 * 600000000 / cyc) if cyc else 0
            verdict = "OK" if (got == sent and sent and bad == 0) else \
                      ("DEAD" if got == 0 else "BAD")
            print("    %9u baud  sent=%-5u got=%-5u bad=%-4u wire=%8.3f Mbps  %s"
                  % (b, sent, got, bad, bps / 1e6, verdict))

    nd = w[80]
    if 0 < nd <= 8:
        print("  字节级诊断 (0x55 流):")
        for k in range(nd):
            o = 81 + 10 * k
            b, real, bt, sent, got, bad, err, p2, p3, p4 = w[o:o + 10]
            oe, fe, ne, pe = err & 0xFF, (err >> 8) & 0xFF, (err >> 16) & 0xFF, err >> 24
            print("    %9u (real %9u) bt_exp=%-7u sent=%-4u got=%-4u bad=%-4u "
                  "OE=%u FE=%u NE=%u PE=%u" % (b, real, bt, sent, got, bad, oe, fe, ne, pe))
            print("              per = %u %u %u   (期望 ≈ %u)" % (p2, p3, p4, bt))

    ns = w[130]
    if 0 < ns <= 8:
        print("  长跑压力 (每档 n×reps 字节):")
        tot_b = tot_e = 0
        for k in range(ns):
            o = 131 + 6 * k
            b, by, bad, lost, err, ps = w[o:o + 6]
            tot_b += by
            tot_e += bad + lost
            print("    %9u baud  bytes=%-7u bad=%-3u lost=%-3u err=%-4u pass=%u"
                  % (b, by, bad, lost, err, ps))
        if tot_b:
            print("    合计 %d 字节 = %.2f Mbit，错误 %d 个"
                  % (tot_b, tot_b * 10 / 1e6, tot_e))

    for base in (170, 178):
        o = w[base:base + 7]
        if o[0]:
            bt = o[2]
            mn = (o[3] - bt) * 1e9 / 600e6 if o[3] > bt else 0
            me = (o[4] - bt) * 1e9 / 600e6 if o[4] > bt else 0
            mx = (o[5] - bt) * 1e9 / 600e6 if o[5] > bt else 0
            print("  往返延迟 %9u baud: 净延迟 min/mean/max = %.0f / %.0f / %.0f ns"
                  " (miss=%u)" % (o[0], mn, me, mx, o[6]))
    return w


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    no_erase = "--no-erase" in sys.argv
    only_read = "--read" in sys.argv

    s = connect()
    if s is None:
        s = connect(50000)
    if s is None:
        print("连不上目标")
        return 1

    try:
        t = s.target
        if only_read:
            try:
                t.halt()
            except Exception:
                pass
            dump(t)
            try:
                t.resume()
            except Exception:
                pass
            return 0

        if not args:
            print("缺少 elf 路径")
            return 1
        elf = args[0]
        if not os.path.exists(elf):
            print("找不到", elf)
            return 1

        try:
            t.halt()
        except Exception:
            pass
        if not no_erase:
            print("整片擦除...")
            t.mass_erase()
        FileProgrammer(s).program(elf)
        print("烧录完成")

        # 清 fault 状态 + 复位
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

    # ★ 复位后 pyocd 会话会失效（No ACK），必须重连再读
    time.sleep(3.0)
    s2 = connect()
    if s2 is None:
        s2 = connect(50000)
    if s2 is None:
        print("复位后连不上（固件可能跑飞），无法回读状态块")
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
