#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""rs485_perf — 板载 RS485 性能测试（纯软件，不需要额外硬件）

四项：
  P1 波特率上限   从 9600 扫到 921600，每档测收率，找出最高可靠速率
  P2 往返延迟     PING 往返时间分布（min / 中位 / 最坏）
  P3 吞吐率       连续一问一答，测实际可用字节率
  P4 误码率       随机数据回显比对，逐字节统计错误

每档测完自动切回 115200；测挂了用 SWD 复位兜底。

用法：
  python tools/rs485_perf.py
  python tools/rs485_perf.py --skip-ber
"""
import sys, os, time, random, argparse

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import serial as _serial

# 实测阶梯：到 3 Mbps 都可靠；4 Mbps 起 CH340 驱动拒绝（板子本身还能更高）
BAUDS = [9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600,
         1000000, 1152000, 1500000, 2000000, 2500000, 3000000]
BASE = 115200
ST = 0x24010000


def find_ch340():
    import serial.tools.list_ports as lp
    for p in lp.comports():
        if 'CH340' in (p.description or '').upper():
            return p.device
    return None


def openp(port, baud):
    p = _serial.Serial(port, baud, timeout=0.6)
    p.reset_input_buffer()
    return p


def drain(p, t=0.35):
    time.sleep(t)
    n = p.in_waiting
    return p.read(n) if n else b''


def clean(raw):
    return b''.join(l for l in raw.splitlines(True) if not l.startswith(b'HB '))


def read_echo(p, timeout=1.2):
    """读到一条完整的 ECHO 行为止；心跳行直接跳过。
    固定等待时间会被心跳打断，读到半行 'HB ...' 碎片 —— 那是误码率虚高的真凶。"""
    t0 = time.perf_counter()
    buf = b''
    while time.perf_counter() - t0 < timeout:
        n = p.in_waiting
        if n:
            buf += p.read(n)
            # 找到完整的一行
            while b'\n' in buf:
                line, buf = buf.split(b'\n', 1)
                line = line.rstrip(b'\r')
                if line.startswith(b'HB '):
                    continue
                if line:
                    return line
        time.sleep(0.002)
    return b''

def ask(p, cmd, wait=0.8):
    p.reset_input_buffer()
    p.write(cmd)
    p.flush()
    time.sleep(wait)
    n = p.in_waiting
    return clean(p.read(n)) if n else b''


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('--port', default=None)
    ap.add_argument('--skip-ber', action='store_true')
    a = ap.parse_args(argv)

    from pyocd.core.helpers import ConnectHelper

    port = a.port or find_ch340()
    print('=' * 72)
    print('板载 RS485 性能测试')
    print('=' * 72)
    print('串口 : %s' % (port or '未找到 CH340'))
    if not port:
        return 2

    sess = ConnectHelper.session_with_chosen_probe(
        connect_mode='attach', options={'frequency': 50000}, blocking=False)
    if sess is None:
        print('没有调试探针（切换波特率失败时无法复位兜底）')
        return 2

    sess.open()
    tgt = sess.target

    def cnt():
        return tgt.read32(ST + 24)

    def recover():
        tgt.write32(0xE000ED0C, 0x05FA0004)
        time.sleep(1.5)

    try:
        p = openp(port, BASE)
        drain(p, 0.4)
        if b'PONG' not in ask(p, b'PING\r\n', 0.6):
            print('板子没有响应，先确认链路')
            p.close()
            return 1
        # 关掉心跳：它每秒占用总线 1.4 ms，会和测试行抢总线，
        # 造成"误码率"虚高（实测 200 行里能造成 4 行错误）
        ask(p, b'HB 0\r\n', 0.4)
        print('心跳已关闭（测完恢复）')

        # ---------------- P1 波特率上限 ----------------
        print()
        print('P1 波特率上限')
        print('  波特率     收到/1000  收率     判定')
        print('  ' + '-' * 44)
        best = None
        for baud in BAUDS:
            ask(p, ('RATE %d\r\n' % baud).encode(), 0.5)
            p.close()
            time.sleep(0.2)
            try:
                p = openp(port, baud)
            except Exception:
                print('  %-9d 打不开' % baud)
                p = openp(port, BASE)
                continue
            drain(p, 0.45)

            c0 = cnt()
            p.write(b'\x55' * 1000)
            p.flush()
            time.sleep(0.6)
            got = cnt() - c0
            ok = got >= 950
            if ok:
                best = baud
            print('  %-9d %-10d %5.1f%%   %s' % (baud, got, got / 10.0, 'OK' if ok else 'FAIL'))

            # 清半行 + 切回基准
            p.write(b'\r\n'); p.flush(); time.sleep(0.4)
            ask(p, ('RATE %d\r\n' % BASE).encode(), 0.4)
            p.close()
            time.sleep(0.15)
            p = openp(port, BASE)
            drain(p, 0.3)
            if b'PONG' not in ask(p, b'PING\r\n', 0.6):
                print('  %-9d 切回失败，SWD 复位' % baud)
                p.close()
                recover()
                p = openp(port, BASE)
                drain(p, 0.5)

        if best is None:
            print('\n  没有一档通过，中止')
            p.close()
            return 1
        print('\n  → 最高可靠波特率：%d' % best)

        # ---------------- P2 往返延迟 ----------------
        print()
        print('P2 往返延迟（115200，50 次 PING）')
        lat = []
        for _ in range(50):
            p.reset_input_buffer()
            t0 = time.perf_counter()
            p.write(b'PING\r\n'); p.flush()
            buf = b''
            while time.perf_counter() - t0 < 0.5:
                n = p.in_waiting
                if n:
                    buf += p.read(n)
                    if b'PONG' in buf:
                        break
                time.sleep(0.0005)
            if b'PONG' in buf:
                lat.append((time.perf_counter() - t0) * 1000.0)
        if lat:
            lat.sort()
            print('  成功 %d/50   min %.2f ms   中位 %.2f ms   最坏 %.2f ms'
                  % (len(lat), lat[0], lat[len(lat) // 2], lat[-1]))
            print('  注：固件每条命令有 1 ms 的"等主站释放"延时，是延迟主因')

        # ---------------- P3 吞吐率 ----------------
        print()
        print('P3 吞吐率（115200，连续一问一答 5 秒）')
        line = b'T' * 100 + b'\r\n'
        sent = recv = 0
        t0 = time.perf_counter()
        while time.perf_counter() - t0 < 5.0:
            p.write(line); p.flush()
            sent += len(line)
            time.sleep(0.002)
            n = p.in_waiting
            if n:
                recv += len(clean(p.read(n)))
        dur = time.perf_counter() - t0
        print('  发 %d / 收 %d 字节，%.2f s' % (sent, recv, dur))
        print('  发送 %.0f B/s  接收 %.0f B/s  （115200 8N1 理论上限 11520 B/s）'
              % (sent / dur, recv / dur))

        # ---------------- P4 误码率 ----------------
        if not a.skip_ber:
            print()
            print('P4 误码率（115200，200 行随机 100 字符）')
            rnd = random.Random(12345)
            alpha = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'
            tot_bytes = tot_err = bad_lines = 0
            for _ in range(200):
                sl = ''.join(rnd.choice(alpha) for _ in range(100))
                exp = ('ECHO ' + sl).encode()
                p.reset_input_buffer()
                p.write((sl + '\r\n').encode()); p.flush()
                r = read_echo(p)
                tot_bytes += len(exp)
                if r != exp:
                    bad_lines += 1
                    m = min(len(r), len(exp))
                    tot_err += sum(1 for i in range(m) if r[i] != exp[i])
                    tot_err += abs(len(r) - len(exp))
            print('  比对 %d 字节，错误 %d 字节，错误行 %d/200'
                  % (tot_bytes, tot_err, bad_lines))
            if tot_bytes:
                print('  误码率 %.2e' % (tot_err / tot_bytes))

        ask(p, b'HB 1\r\n', 0.4)
        p.close()
    finally:
        try:
            sess.close()
        except Exception:
            pass

    print()
    print('=' * 72)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
