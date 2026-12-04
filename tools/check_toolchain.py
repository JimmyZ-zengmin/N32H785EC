#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Check the board firmware toolchain.

Usage:
  call tools\\env.cmd
  py -3 tools\\check_toolchain.py
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
FAIL = []


def ok(name, detail=""):
    print("[ OK ] %-14s %s" % (name, detail))


def bad(name, detail):
    print("[FAIL] %-14s %s" % (name, detail))
    FAIL.append(name)


def gcc_path():
    gccbin = os.environ.get("GCCBIN", "")
    exe = "arm-none-eabi-gcc.exe" if os.name == "nt" else "arm-none-eabi-gcc"
    if gccbin:
        p = os.path.join(gccbin, exe)
        if os.path.exists(p):
            return p
    return shutil.which("arm-none-eabi-gcc")


def main():
    gcc = gcc_path()
    if gcc:
        try:
            out = subprocess.check_output([gcc, "--version"], text=True,
                                          stderr=subprocess.STDOUT)
            ok("gcc", out.splitlines()[0])
        except Exception as e:
            bad("gcc", "cannot run: %s" % e)
    else:
        bad("gcc", "arm-none-eabi-gcc not found (set GCCBIN or PATH)")

    try:
        import pyocd
        ok("pyocd", getattr(pyocd, "__version__", "import ok"))
    except Exception as e:
        bad("pyocd", "pip install pyocd (%s)" % e)

    sdk = os.environ.get("N32_SDK") or os.path.join(
        ROOT, "third_party", "Nations.N32H7x5_EtherCAT.1.5.0")
    esc = os.path.join(sdk, "eschw", "n32h7x5ec_esc.c")
    if os.path.exists(esc):
        ok("N32_SDK", sdk)
    else:
        bad("N32_SDK", "missing eschw/n32h7x5ec_esc.c (set N32_SDK)")

    # Examples use the plain N32H7xx library; report it separately.
    lib = os.environ.get("N32_LIB") or os.path.join(
        ROOT, "third_party", "Nations.N32H7xx_Library.1.2.0")
    if os.path.exists(os.path.join(lib, "firmware", "CMSIS", "device", "n32h7xx.h")):
        ok("N32H7xx lib", lib)
    else:
        print("[INFO] %-14s %s" % ("N32H7xx lib", "not found (only needed for examples)"))

    pack = os.environ.get("N32_PACK") or os.path.join(
        ROOT, "third_party", "packs", "Nationstech.N32H7xx_DFP.1.2.0.pack")
    if os.path.exists(pack):
        ok("N32_PACK", pack)
    else:
        bad("N32_PACK", "DFP pack not found (set N32_PACK)")

    if os.name == "nt":
        cl = shutil.which("cl")
        if cl:
            ok("MSVC cl", cl)
        else:
            print("[INFO] %-14s %s" % ("MSVC cl", "not on PATH (only for master tools)"))
    else:
        print("[INFO] %-14s %s" % ("MSVC", "not applicable"))

    print()
    if FAIL:
        print("MISSING: %s" % ", ".join(FAIL))
        print("See docs/TOOLCHAIN.md.")
        return 1
    print("Toolchain OK.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
