#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""rs485_test — U11(SP3485) 链路测试

自动找 CH340 的 COM 口，读板子状态块里的接收计数，
发 100 字节看收到多少，再试 PING/INFO。

判据：
  >80/100  → 链路正常，继续看命令回显
  1~80     → 极性/波特率问题（最可能是 A/B 接反）
  0        → 完全收不到：接线、终端电阻、或适配器不是 RS485

用法：
  python tools/rs485_test.py
  python tools/rs485_test.py --port COM12 --baud 115200
"""
import sys, os, time, argparse

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

ST = 0x24010000
ST_MAGIC = 0xB0A70001


def find_ch340():
    """返回 (com, 描述) 或 (None, None)"""
    try:
        import serial.tools.list_ports as lp
    except Exception:
        return None, None
    for p in lp.comports():
        if 'CH340' in (p.description or '').upper():
            return p.device, p.description
    return None, None


def board_state(d):
    v = [d.read32(ST + 4 * i) for i in range(8)]
    return {
        'magic': v[0], 'apb1': v[1], 'brcf': v[2], 'cyc': v[3],
        'ready': v[5], 'rxcnt': v[6],
    }


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('--port', default=None)
    ap.add_argument('--baud', type=int, default=115200)
    ap.add_argument('--n', type=int, default=100)
    a = ap.parse_args(argv)

    import serial
    from pyocd.core.helpers import ConnectHelper

    port = a.port
    desc = ''
    if not port:
        port, desc = find_ch340()
        if not port:
            print('没找到 CH340 串口。当前可用端口：')
            for p in serial.tools.list_ports.comports():
                print('   %-8s %s' % (p.device, p.description))
            return 2
    print('端口 : %s  %s' % (port, desc))

    s = ConnectHelper.session_with_chosen_probe(
        connect_mode='attach', options={'frequency': 50000}, blocking=False)
    if s is None:
        print('没找到调试探针（读不到板子计数）')
        return 2

    with s:
        d = s.target
        b = board_state(d)
        if b['magic'] != ST_MAGIC:
            print('状态块 magic 不对：0x%08X（不是 uart 固件？）' % b['magic'])
            return 1
        baud_board = b['apb1'] / b['brcf'] if b['brcf'] else 0
        print('板子 : APB1=%.1f MHz  BRCF=%d  → 波特率 %.0f  ready=%d'
              % (b['apb1'] / 1e6, b['brcf'], baud_board, b['ready']))
        print()

        # ---- 1. 灌字节，看接收计数 ----
        try:
            p = serial.Serial(port, a.baud, timeout=0.4)
        except Exception as e:
            print('打不开串口:', e)
            return 2
        p.reset_input_buffer()
        time.sleep(0.2)

        before = d.read32(ST + 4 * 6)
        p.write(b'\x55' * a.n)
        p.flush()
        time.sleep(0.5)
        after = d.read32(ST + 4 * 6)
        got = after - before
        p.reset_input_buffer()

        print('  链路  : 发 %d 字节 → 板子收到 %d' % (a.n, got))
        if got > a.n * 0.8:
            print('         ✓ 链路正常')
        elif got > 0:
            print('         ✗ 只收到 %.1f%%，最可能是 A/B 接反（换一下 P4 的两根线）'
                  % (100.0 * got / a.n))
        else:
            print('         ✗ 一个都没收到：查接线 / 终端电阻 / 适配器是否真是 RS485')

        # ---- 2. 命令 ----
        # 先发换行，把前面灌的 0x55 形成的半行清掉（行缓冲 62 字节）
        p.write(b'\r\n')
        p.flush()
        time.sleep(0.5)
        p.reset_input_buffer()

        print()
        print('  命令测试（含心跳过滤）:')
        for cmd in (b'PING\r\n', b'INFO\r\n', b'HELLO WORLD\r\n'):
            p.write(cmd)
            p.flush()
            time.sleep(0.7)
            n = p.in_waiting
            r = p.read(n) if n else b''
            # 心跳行不算响应
            clean = b''.join(l for l in r.splitlines(True) if not l.startswith(b'HB '))
            print('    发 %-12s -> %r' % (cmd.strip().decode(), clean))
        p.close()

    return 0


if __name__ == '__main__':
    raise SystemExit(main())
