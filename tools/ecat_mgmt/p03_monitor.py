#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
P0-3  EtherCAT slave health monitor.

Reads ESC diagnostic registers through the PLC agent:
    0x0130/0x0134  AL status + AL status code
    0x0804 + 8n    sync-manager control/status
    0x0300..       error counters (IFCV at 0x0300, lost link at 0x0310)
Prints a timestamped event whenever anything changes.

Usage:
    python p03_monitor.py [seconds] [interval_ms]
"""
import ctypes
import sys
import time
import datetime
import pyads

NETID, PORT = "10.73.57.37.1.1", 851
SLAVE = 1001

AL_STATES = {1: "INIT", 2: "PREOP", 3: "BOOT", 4: "SAFEOP", 8: "OP"}

AL_CODES = {
    0x0000: "No error",
    0x0011: "Invalid requested state change",
    0x0012: "Unknown requested state",
    0x0013: "Bootstrap not supported",
    0x0014: "No valid firmware",
    0x0015: "Invalid mailbox configuration",
    0x0016: "Invalid mailbox configuration (bootstrap)",
    0x0017: "Invalid sync manager configuration",
    0x0018: "No valid inputs available",
    0x0019: "No valid outputs",
    0x001A: "Synchronization error",
    0x001B: "Sync manager watchdog",
    0x001C: "Invalid sync manager types",
    0x001D: "Invalid output configuration",
    0x001E: "Invalid input configuration",
    0x001F: "Invalid watchdog configuration",
    0x0020: "Slave needs cold start",
    0x0021: "Slave needs INIT",
    0x0022: "Slave needs PREOP",
    0x0023: "Slave needs SAFEOP",
    0x0024: "Invalid input mapping",
    0x0025: "Invalid output mapping",
    0x0026: "Inconsistent settings",
    0x0027: "Freerun not supported",
    0x0028: "Syncmode not supported",
    0x0029: "Freerun needs 3 buffer mode",
    0x002A: "Background watchdog",
    0x002B: "No valid inputs and outputs",
    0x002C: "Fatal sync error",
    0x002D: "No sync error (only DC)",
    0x0030: "Invalid DC SYNC configuration",
    0x0031: "Invalid DC latch configuration",
    0x0032: "PLL error",
    0x0033: "DC sync IO error",
    0x0034: "DC sync timeout error",
    0x0035: "DC invalid sync cycle time",
    0x0036: "DC invalid sync0 cycle time",
    0x0037: "DC invalid sync1 cycle time",
    0x0050: "EEPROM no access",
    0x0051: "EEPROM error",
    0x0052: "Slave restarted locally",
    0x0053: "Device ident invalid",
    0x0054: "Invalid SM IN cfg / out cfg",
    0x0055: "Invalid SM In/Out cfg",
}

COUNTER_NAMES = {
    0x0300: "IFCV   (invalid frame)",
    0x0301: "RX Error",
    0x0302: "Fwd RX Error",
    0x0303: "Fwd Lost Link",
    0x0304: "MBX Error",
    0x0305: "PDI Error",
    0x0310: "LOST_LINK port 0",
    0x0311: "LOST_LINK port 1",
    0x0312: "LOST_LINK port 2",
    0x0313: "LOST_LINK port 3",
}


def ts():
    return datetime.datetime.now().strftime("%H:%M:%S.%f")[:-3]


class RegReader:
    def __init__(self, slave=SLAVE):
        self.plc = pyads.Connection(NETID, PORT)
        self.plc.open()
        self.plc.set_timeout(3000)
        self.slave = slave
        self._sym = None
        self._arr = ctypes.c_ubyte * 32

    def _buffer_symbol(self):
        if self._sym is None:
            for s in self.plc.get_all_symbols():
                if s.name == "ECAT_SVC.abRegBuf":
                    self._sym = s
                    break
            if self._sym is None:
                raise RuntimeError("ECAT_SVC.abRegBuf not found - PLC agent not loaded")
        return self._sym

    def read(self, addr, length, timeout=3.0):
        """One ESC register read. Returns (bytes, valid, errid, wkc, elapsed_ms)."""
        seq0 = self.plc.read_by_name("ECAT_SVC.nRegSeq", pyads.PLCTYPE_UDINT)
        self.plc.write_by_name("ECAT_SVC.nRegSlave", self.slave, pyads.PLCTYPE_UINT)
        self.plc.write_by_name("ECAT_SVC.wRegAddr", addr, pyads.PLCTYPE_UINT)
        self.plc.write_by_name("ECAT_SVC.nRegLen", length, pyads.PLCTYPE_UINT)
        t0 = time.monotonic()
        self.plc.write_by_name("ECAT_SVC.xReqReg", True, pyads.PLCTYPE_BOOL)
        while time.monotonic() - t0 < timeout:
            if self.plc.read_by_name("ECAT_SVC.nRegSeq", pyads.PLCTYPE_UDINT) != seq0:
                valid = self.plc.read_by_name("ECAT_SVC.xRegValid", pyads.PLCTYPE_BOOL)
                errid = self.plc.read_by_name("ECAT_SVC.nRegErrId", pyads.PLCTYPE_UDINT)
                wkc = self.plc.read_by_name("ECAT_SVC.nRegWkc", pyads.PLCTYPE_UINT)
                sym = self._buffer_symbol()
                raw = self.plc.read(sym.index_group, sym.index_offset,
                                    self._arr, return_ctypes=True)
                return (bytes(raw)[:length], valid, errid, wkc,
                        (time.monotonic() - t0) * 1000)
            time.sleep(0.001)
        raise TimeoutError("register read timed out")

    def close(self):
        self.plc.close()


def snapshot(r):
    """Full state snapshot as a flat dict."""
    out = {}
    b, v, e, wkc, ms = r.read(0x0130, 4)
    out["wkc"] = wkc
    if not v:
        raise RuntimeError("AL read failed, errId=0x%08X wkc=%d" % (e, wkc))
    out["al"] = b[0] | (b[1] << 8)
    out["al_code"] = b[2] | (b[3] << 8)

    b, v, e, wkc, ms = r.read(0x0804, 32)
    out["sm_ok"] = v
    if v:
        for n in range(4):
            out["sm%d_ctrl" % n] = b[8 * n]
            out["sm%d_stat" % n] = b[8 * n + 1]

    b, v, e, wkc, ms = r.read(0x0300, 6)
    if v:
        out["ifcv"] = b[0]
        out["rx_err"] = b[1]
        out["fwd_err"] = b[2]
        out["fwd_lost"] = b[3]
        out["mbx_err"] = b[4]
        out["pdi_err"] = b[5]

    b, v, e, wkc, ms = r.read(0x0310, 4)
    if v:
        for n in range(4):
            out["lost_link%d" % n] = b[n]

    return out


def main():
    seconds = float(sys.argv[1]) if len(sys.argv) > 1 else 5.0
    interval = float(sys.argv[2]) / 1000.0 if len(sys.argv) > 2 else 0.3

    r = RegReader()
    print("=" * 66)
    print(" EtherCAT slave health monitor   (slave %d, %s:%d)" % (SLAVE, NETID, PORT))
    print("=" * 66)

    s0 = snapshot(r)
    print("\n[initial snapshot]")
    print("  AL_STATUS      : %d (%s)" % (s0["al"], AL_STATES.get(s0["al"], "?")))
    print("  AL_STATUS_CODE : 0x%04X (%s)"
          % (s0["al_code"], AL_CODES.get(s0["al_code"], "unknown")))
    for n in range(4):
        if "sm%d_ctrl" % n in s0:
            print("  SM%d            : ctrl=0x%02X status=0x%02X"
                  % (n, s0["sm%d_ctrl" % n], s0["sm%d_stat" % n]))
    print("  IFCV           : %d" % s0.get("ifcv", -1))
    print("  lost link      : P0=%d P1=%d P2=%d P3=%d"
          % tuple(s0.get("lost_link%d" % n, -1) for n in range(4)))

    prev = s0
    changes = 0
    samples = 0
    t_end = time.monotonic() + seconds
    print("\n[monitoring %.1f s, interval %.0f ms]" % (seconds, interval * 1000))

    while time.monotonic() < t_end:
        time.sleep(interval)
        try:
            cur = snapshot(r)
        except Exception as e:
            print("%s  ERROR  %s" % (ts(), str(e)[:70]))
            continue
        samples += 1
        for k in sorted(cur):
            if k.startswith("sm"):
                continue   # SM status low bits are buffer flags - they toggle every frame
            if k in prev and prev[k] != cur[k]:
                changes += 1
                if k == "al":
                    print("%s  EVENT  AL_STATUS %s -> %s"
                          % (ts(), AL_STATES.get(prev[k], prev[k]),
                             AL_STATES.get(cur[k], cur[k])))
                elif k == "al_code":
                    print("%s  EVENT  AL_CODE 0x%04X -> 0x%04X (%s)"
                          % (ts(), prev[k], cur[k], AL_CODES.get(cur[k], "unknown")))
                else:
                    print("%s  EVENT  %-10s %s -> %s" % (ts(), k, prev[k], cur[k]))
        prev = cur

    print("\n[summary]")
    print("  samples        : %d" % samples)
    print("  state changes  : %d" % changes)
    print("  AL at end      : %d (%s)"
          % (prev["al"], AL_STATES.get(prev["al"], "?")))
    print("  AL_CODE at end : 0x%04X" % prev["al_code"])
    print("  IFCV / lost    : %d / %d"
          % (prev.get("ifcv", -1), prev.get("lost_link0", -1)))
    r.close()


if __name__ == "__main__":
    main()
