#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""P0-2 verification: SDO write with read-back check on the SAME object,
plus a behaviour-observable write (reset counter -> encoder restarts)."""
import sys, time
import pyads

from ecat_identify import Agent

NETID, PORT = "10.73.57.37.1.1", 851

plc = pyads.Connection(NETID, PORT)
plc.open(); plc.set_timeout(3000)

def wr(name, val, t):
    plc.write_by_name("ECAT_SVC." + name, val, t)

def rd(name, t):
    return plc.read_by_name("ECAT_SVC." + name, t)

def sdo_write(slave, index, sub, value, timeout=3.0):
    seq0 = rd("nWrSeq", pyads.PLCTYPE_UDINT)
    wr("nWrSlave", slave, pyads.PLCTYPE_UINT)
    wr("wWrIndex", index, pyads.PLCTYPE_WORD)
    wr("bWrSub", sub, pyads.PLCTYPE_BYTE)
    wr("dwWriteVal", value, pyads.PLCTYPE_UDINT)
    t0 = time.monotonic()
    wr("xReqWrite", True, pyads.PLCTYPE_BOOL)
    while time.monotonic() - t0 < timeout:
        if rd("nWrSeq", pyads.PLCTYPE_UDINT) != seq0:
            return (rd("xWrValid", pyads.PLCTYPE_BOOL),
                    rd("nWrErrId", pyads.PLCTYPE_UDINT),
                    (time.monotonic() - t0) * 1000.0)
        time.sleep(0.002)
    raise TimeoutError("write timed out")

ag = Agent(slave=1001)
print("=" * 60)
print(" P0-2  SDO write with read-back verification")
print("=" * 60)

# ---------- test 1: 0x7100:1, write then read the same object ----------
print("\n[1] object 0x7100:1 (Encoder scale, RW)")
orig, _, v, _ = ag.sdo_read(0x7100, 1)
print("    before      : %d  (valid=%s)" % (orig, v))

TEST = 0x0000A5A5
ok, errid, ms = sdo_write(1001, 0x7100, 1, TEST)
print("    write 0xA5A5: valid=%s errId=0x%08X  (%.1f ms)" % (ok, errid, ms))

back, _, v, _ = ag.sdo_read(0x7100, 1)
print("    read back   : %d  (valid=%s)   %s"
      % (back, v, "MATCH" if back == TEST else "MISMATCH"))

ok, errid, ms = sdo_write(1001, 0x7100, 1, orig)
print("    restore %-4d: valid=%s errId=0x%08X  (%.1f ms)" % (orig, ok, errid, ms))
back2, _, v, _ = ag.sdo_read(0x7100, 1)
print("    final       : %d  (valid=%s)   %s"
      % (back2, v, "MATCH" if back2 == orig else "MISMATCH"))

# ---------- test 2: 0x8001:1, behaviour observable through the PDO ----------
print("\n[2] object 0x8001:1 (Reset counter, RW) - effect visible on the PDO")
e0 = plc.read_by_name("MAIN.Encoder", pyads.PLCTYPE_UDINT)
time.sleep(1.0)
e1 = plc.read_by_name("MAIN.Encoder", pyads.PLCTYPE_UDINT)
print("    encoder before write : %d -> %d  (running)" % (e0, e1))

ok, errid, ms = sdo_write(1001, 0x8001, 1, 1)
print("    write 1            : valid=%s errId=0x%08X  (%.1f ms)" % (ok, errid, ms))

time.sleep(0.3)
e2 = plc.read_by_name("MAIN.Encoder", pyads.PLCTYPE_UDINT)
time.sleep(1.0)
e3 = plc.read_by_name("MAIN.Encoder", pyads.PLCTYPE_UDINT)
print("    encoder after write: %d -> %d" % (e2, e3))
print("    %s" % ("RESET OBSERVED - counter restarted from a small value"
                 if e3 < e1 else "no visible reset"))

# ---------- test 3: error path ----------
print("\n[3] error path: write to a non-existent object 0x9999:1")
ok, errid, ms = sdo_write(1001, 0x9999, 1, 0)
print("    valid=%s errId=0x%08X  (%.1f ms)  -> rejected as expected" % (ok, errid, ms)
      if not ok else "    UNEXPECTED SUCCESS")

print("\n[4] error path: wrong slave address 1012")
ok, errid, ms = sdo_write(1012, 0x1018, 2, 0)
print("    valid=%s errId=0x%08X  (%.1f ms)  -> rejected as expected" % (ok, errid, ms)
      if not ok else "    UNEXPECTED SUCCESS")

# ---------- sanity: everything still alive ----------
print("\n[5] after all writes")
p, _, v, _ = ag.sdo_read(0x1018, 2)
print("    0x1018:2 = 0x%08X (valid=%s)" % (p, v))
e4 = plc.read_by_name("MAIN.Encoder", pyads.PLCTYPE_UDINT)
time.sleep(1.0)
e5 = plc.read_by_name("MAIN.Encoder", pyads.PLCTYPE_UDINT)
print("    encoder %d -> %d  (%s)" % (e4, e5, "PDO ALIVE" if e4 != e5 else "PDO DEAD"))

ag.close()
plc.close()
