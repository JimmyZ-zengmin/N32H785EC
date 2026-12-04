#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Flash an ELF to the N32H785EC board with pyocd.

Usage:
  py -3 tools\\flash\\flash_elf.py firmware\\prebuilt\\soes_port.elf
  py -3 tools\\flash\\flash_elf.py build\\app.elf --pack path\\to\\pack --freq 100000
"""
import argparse
import os
import sys

try:
    from pyocd.core.helpers import ConnectHelper
    from pyocd.flash.file_programmer import FileProgrammer
except Exception as e:
    print("pyocd is required: pip install pyocd (%s)" % e)
    sys.exit(2)

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
DEFAULT_PACK = os.path.join(
    ROOT, "third_party", "packs", "Nationstech.N32H7xx_DFP.1.2.0.pack")


def find_pack(arg):
    for p in (arg, os.environ.get("N32_PACK"), DEFAULT_PACK):
        if p and os.path.exists(p):
            return p
    return None


def connect(pack, freq):
    for mode in ("attach", "under-reset", "pre-reset"):
        try:
            s = ConnectHelper.session_with_chosen_probe(
                target_override="n32h785xib7ec", pack=pack,
                connect_mode=mode, frequency=freq)
            if s is None:
                continue
            s.open()
            print("connected: %s @ %d Hz" % (mode, freq))
            return s
        except Exception as e:
            print("connect %s failed: %s" % (mode, str(e)[:80]))
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("elf")
    ap.add_argument("--pack", default=None)
    ap.add_argument("--freq", type=int, default=100000)
    args = ap.parse_args()

    if not os.path.exists(args.elf):
        print("ELF not found:", args.elf)
        return 2
    pack = find_pack(args.pack)
    if not pack:
        print("DFP pack not found. Set N32_PACK or put it at:")
        print("  " + DEFAULT_PACK)
        return 2

    s = connect(pack, args.freq)
    if s is None:
        print("no probe / target")
        return 3
    try:
        print("flashing", args.elf)
        FileProgrammer(s).program(args.elf)
        print("OK")
        return 0
    finally:
        s.close()


if __name__ == "__main__":
    sys.exit(main())
