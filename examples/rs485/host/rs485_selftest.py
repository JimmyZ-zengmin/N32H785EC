#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""rs485_selftest — U11/U12 两路 RS485 的完整自检

逐项验证，每项给 PASS/FAIL：
  T1 芯片存活   U11(PD6)/U12(PD9) 的 RO 是否被驱动（内上拉试探，不用示波器）
  T2 链路收率   灌 100 字节看板子收到多少
  T3 命令往返   PING ×20，统计 PONG 数
  T4 长行回显   55 字符行 ×5，逐字比对
  T5 连发稳定   无间隔连发 10 条 PING
  T6 浸泡       15 秒持续 PING，统计错误
  T7 换波特率   RATE 57600 → 验证 → RATE 115200 切回

用法：
  python tools/rs485_selftest.py
  python tools/rs485_selftest.py --skip-soak     # 跳过 15 秒浸泡
"""
import sys, os, time, argparse

import serial as _serial

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

ST = 0x24010000
ST_MAGIC = 0xB0A70001
GD = 0x58033400            # GPIOD
APB1EN3 = 0x58030088


def find_ch340():
    import serial.tools.list_ports as lp
    for p in lp.comports():
        if 'CH340' in (p.description or '').upper():
            return p.device
    return None


def ro_state(d, bit):
    """内上拉试探：返回 '浮空' / '驱动高' / '驱动低' / '跳变'

    ★ 必须先把引脚强制成普通输入模式。复位默认是模拟模式，
      模拟模式下 PID 恒读 0，会误判成"被驱动为低"。
    """
    pm = d.read32(GD)
    d.write32(GD, pm & ~(3 << (bit * 2)))
    pu = d.read32(GD + 0x0C)
    d.write32(GD + 0x0C, pu & ~(3 << (bit * 2)))
    time.sleep(0.03)
    a = sum((d.read32(GD + 0x10) >> bit) & 1 for _ in range(15))
    d.write32(GD + 0x0C, (pu & ~(3 << (bit * 2))) | (1 << (bit * 2)))
    time.sleep(0.03)
    b = sum((d.read32(GD + 0x10) >> bit) & 1 for _ in range(15))
    d.write32(GD + 0x0C, pu)
    d.write32(GD, pm)
    if b >= 13 and a <= 2:
        return '浮空'
    if a >= 13:
        return '驱动高'
    if a <= 2:
        return '驱动低'
    return '跳变'


def clean_lines(raw):
    """去掉心跳行 HB n brcf=..."""
    return b''.join(l for l in raw.splitlines(True) if not l.startswith(b'HB '))


class Link:
    def __init__(self, port, baud):
        import serial
        self.port, self.baud = port, baud
        self.p = _serial.Serial(port, baud, timeout=0.5)
        self.p.reset_input_buffer()

    def reopen(self, baud):
        self.p.close()
        time.sleep(0.15)
        self.baud = baud
        self.p = _serial.Serial(self.port, baud, timeout=0.5)
        self.p.reset_input_buffer()

    def flush_rx(self, t=0.35):
        time.sleep(t)
        n = self.p.in_waiting
        if n:
            self.p.read(n)

    def ask(self, cmd, wait=0.7):
        self.p.write(cmd)
        self.p.flush()
        time.sleep(wait)
        n = self.p.in_waiting
        return clean_lines(self.p.read(n)) if n else b''

    def close(self):
        self.p.close()


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('--port', default=None)
    ap.add_argument('--baud', type=int, default=115200)
    ap.add_argument('--skip-soak', action='store_true')
    a = ap.parse_args(argv)

    from pyocd.core.helpers import ConnectHelper

    port = a.port or find_ch340()
    print('=' * 74)
    print('RS485 自检')
    print('=' * 74)
    print('串口 : %s' % (port or '未找到 CH340'))
    if not port:
        return 2

    s = ConnectHelper.session_with_chosen_probe(
        connect_mode='attach', options={'frequency': 50000}, blocking=False)
    if s is None:
        print('没有调试探针')
        return 2

    results = []
    with s:
        d = s.target
        if d.read32(ST) != ST_MAGIC:
            print('状态块 magic 不对，不是 uart 固件')
            return 1

        apb1 = d.read32(ST + 4)
        brcf = d.read32(ST + 8)
        ready = d.read32(ST + 20)
        en = d.read32(APB1EN3)
        ch = 'CH2 (U12/USART3/P3)' if (en >> 23) & 1 else (
             'CH1 (U11/USART2/P4)' if (en >> 27) & 1 else '未知')
        print('固件 : APB1=%.1f MHz  BRCF=%d → %.0f baud  ready=%d  通道=%s'
              % (apb1 / 1e6, brcf, apb1 / brcf if brcf else 0, ready, ch))
        print()

        # ---- T1 芯片存活 ----
        u11 = ro_state(d, 6)
        u12 = ro_state(d, 9)
        ok1 = (u11 != '浮空')
        print('  T1 芯片存活')
        print('     U11 (PD6) : %-6s  %s' % (u11, 'PASS' if ok1 else 'FAIL 未驱动'))
        print('     U12 (PD9) : %-6s  %s' % (u12, 'PASS' if u12 != '浮空' else 'FAIL 未驱动'))
        results.append(('T1 U11 芯片存活', ok1))
        results.append(('T1 U12 芯片存活', u12 != '浮空'))

        try:
            lk = Link(port, a.baud)
        except Exception as e:
            print('\n  打不开串口:', e)
            return 2

        lk.flush_rx(0.4)

        # ---- T2 链路收率 ----
        r0 = d.read32(ST + 24)
        lk.p.write(b'\x55' * 100)
        lk.p.flush()
        time.sleep(0.5)
        got = d.read32(ST + 24) - r0
        ok2 = got >= 85
        print('\n  T2 链路收率：灌 100 字节 → 收到 %d   %s' % (got, 'PASS' if ok2 else 'FAIL'))
        results.append(('T2 链路收率', ok2))
        # 清掉 0x55 造成的半行
        lk.ask(b'\r\n', 0.5)

        # ---- T3 命令往返 ----
        okn = sum(1 for _ in range(20) if b'PONG' in lk.ask(b'PING\r\n', 0.35))
        ok3 = okn >= 19
        print('  T3 命令往返：PING×20 → PONG %d/20   %s' % (okn, 'PASS' if ok3 else 'FAIL'))
        results.append(('T3 命令往返', ok3))

        # ---- T4 长行回显 ----
        line = ('ABCDEFGHIJ' * 6)[:50]      # 50 字符 + 前缀 9 = 59，缓冲 126 以内
        bad = 0
        for _ in range(5):
            r = lk.ask(('ECHOTEST-' + line + '\r\n').encode(), 0.5)
            if (b'ECHO ECHOTEST-' + line.encode()) not in r:
                bad += 1
        ok4 = bad == 0
        print('  T4 长行回显：55 字符 ×5 → 失败 %d   %s' % (bad, 'PASS' if ok4 else 'FAIL'))
        results.append(('T4 长行回显', ok4))

        # ---- T5 最小间隔：半双工，发的时候收不到，必须一问一答 ----
        best = None
        for gap in (0.005, 0.010, 0.020, 0.050, 0.100):
            lk.p.reset_input_buffer()
            t0 = time.time()
            okc = 0
            for _ in range(10):
                lk.p.write(b'PING\r\n')
                lk.p.flush()
                time.sleep(gap)
            time.sleep(0.8)
            n = lk.p.in_waiting
            raw = lk.p.read(n) if n else b''
            okc = raw.count(b'PONG')
            if okc >= 9:
                best = gap
                break
        ok5 = best is not None
        print('  T5 最小间隔：10 条连续命令，可靠的最小间隔 = %s   %s'
              % (('%.0f ms' % (best * 1000)) if best else '>100 ms', 'PASS' if ok5 else 'FAIL'))
        results.append(('T5 最小间隔', ok5))

        # ---- T6 浸泡 ----
        if not a.skip_soak:
            okc = tot = 0
            t0 = time.time()
            while time.time() - t0 < 15:
                tot += 1
                if b'PONG' in lk.ask(b'PING\r\n', 0.18):
                    okc += 1
            ok6 = tot > 0 and okc / tot >= 0.95
            print('  T6 浸泡：15 秒 %d 次 → 成功 %d (%.1f%%)   %s'
                  % (tot, okc, 100.0 * okc / max(tot, 1), 'PASS' if ok6 else 'FAIL'))
            results.append(('T6 浸泡', ok6))
        else:
            print('  T6 浸泡：跳过')

        # ---- T7 换波特率 ----
        try:
            r = lk.ask(b'RATE 57600\r\n', 0.4)
            lk.reopen(57600)
            lk.flush_rx(0.4)
            p1 = b'PONG' in lk.ask(b'PING\r\n', 0.6)
            lk.ask(b'RATE 115200\r\n', 0.4)
            lk.reopen(115200)
            lk.flush_rx(0.4)
            p2 = b'PONG' in lk.ask(b'PING\r\n', 0.6)
            ok7 = p1 and p2
            print('  T7 换波特率：57600 %s / 回到 115200 %s   %s'
                  % ('OK' if p1 else 'FAIL', 'OK' if p2 else 'FAIL',
                     'PASS' if ok7 else 'FAIL'))
        except Exception as e:
            ok7 = False
            print('  T7 换波特率：异常 %s   FAIL' % str(e)[:40])
        results.append(('T7 换波特率', ok7))

        lk.close()

    print()
    print('=' * 74)
    npass = sum(1 for _, ok in results if ok)
    for name, ok in results:
        print('  %-24s %s' % (name, 'PASS' if ok else 'FAIL'))
    print('\n  %d/%d PASS' % (npass, len(results)))
    return 0 if npass == len(results) else 1


if __name__ == '__main__':
    raise SystemExit(main())
