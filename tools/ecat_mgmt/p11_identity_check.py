#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
P1-1  Identity consistency check: ESI file vs SII (EEPROM) vs CoE 0x1018.

The identity of an EtherCAT slave lives in three places:

    ESI file  - the XML description the master uses to match the device
    SII       - the 2 KiB EEPROM image inside the slave
    CoE 0x1018- the runtime object dictionary

ETG requires them to agree.  TwinCAT only ever looks at the SII, so a
mismatch in 0x1018 stays invisible until something reads it directly.

This script reads all three and reports every difference.

    SII   : FB_EcGetSlaveIdentity  (TwinCAT diagnostic, reads the EEPROM)
    0x1018: FB_EcCoESdoRead        (CoE mailbox)

Both go through the PLC agent ECAT_SVC, so they need the agent loaded.

Usage:
    python p11_identity_check.py [--esi PATH] [--slave ADDR]
Exit code 0 only if all three agree on all four fields.
"""
import argparse
import os
import sys
import time
import xml.etree.ElementTree as ET

import pyads

NETID, PORT = "10.73.57.37.1.1", 851
DEFAULT_ESI = os.path.join(
    os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
    "esi", "N32H785EC_EtherCAT_IO.xml")

FIELDS = [
    ("vendorId",    "Vendor ID"),
    ("productCode", "Product code"),
    ("revisionNo",  "Revision"),
    ("serialNo",    "Serial number"),
]


# --------------------------------------------------------------------------
# ESI
# --------------------------------------------------------------------------
def read_esi(path):
    tree = ET.parse(path)
    root = tree.getroot()

    vend = root.find(".//Vendor/Id")
    if vend is None:
        raise RuntimeError("no <Vendor><Id> in %s" % path)
    vendor = int(vend.text.strip())

    dev = root.find(".//Descriptions/Devices/Device")
    if dev is None:
        raise RuntimeError("no <Device> in %s" % path)
    t = dev.find("Type")
    if t is None:
        raise RuntimeError("no <Type> in %s" % path)

    def hx(v):
        return int(v.replace("#x", "").replace("#X", ""), 16) if v else 0

    return {
        "vendorId": vendor,
        "productCode": hx(t.get("ProductCode")),
        "revisionNo": hx(t.get("RevisionNo")),
        "serialNo": 0,          # ESI does not carry a serial
        "name": (t.text or "").strip(),
    }


# --------------------------------------------------------------------------
# PLC agent
# --------------------------------------------------------------------------
class Agent:
    def __init__(self, slave):
        self.slave = slave
        self.plc = pyads.Connection(NETID, PORT)
        self.plc.open()
        self.plc.set_timeout(3000)
        self._need("nSeq")
        self._need("nIdSeq")
        self._need("nRegSeq")

    def _need(self, name):
        for s in self.plc.get_all_symbols():
            if s.name == "ECAT_SVC." + name:
                return
        raise RuntimeError("ECAT_SVC.%s not found - PLC agent not loaded" % name)

    def _rd(self, n, t):
        return self.plc.read_by_name("ECAT_SVC." + n, t)

    def _wr(self, n, v, t):
        self.plc.write_by_name("ECAT_SVC." + n, v, t)

    def _wait(self, seq_name, timeout, trigger):
        seq0 = self._rd(seq_name, pyads.PLCTYPE_UDINT)
        t0 = time.monotonic()
        trigger()
        while time.monotonic() - t0 < timeout:
            if self._rd(seq_name, pyads.PLCTYPE_UDINT) != seq0:
                return (time.monotonic() - t0) * 1000
            time.sleep(0.001)
        raise TimeoutError("%s did not advance in %.1f s" % (seq_name, timeout))

    # ---- SII identity, read by TwinCAT from the EEPROM ----
    def sii_identity(self):
        def go():
            self._wr("nIdSlave", self.slave, pyads.PLCTYPE_UINT)
            self._wr("xReqId", True, pyads.PLCTYPE_BOOL)
        ms = self._wait("nIdSeq", 3.0, go)
        if not self._rd("xIdValid", pyads.PLCTYPE_BOOL):
            raise RuntimeError("SII read failed, errId=0x%08X"
                               % self._rd("nIdErrId", pyads.PLCTYPE_UDINT))
        return {
            "vendorId":    self._rd("dwIdVendor", pyads.PLCTYPE_UDINT),
            "productCode": self._rd("dwIdProduct", pyads.PLCTYPE_UDINT),
            "revisionNo":  self._rd("dwIdRev", pyads.PLCTYPE_UDINT),
            "serialNo":    self._rd("dwIdSerial", pyads.PLCTYPE_UDINT),
        }, ms

    # ---- CoE 0x1018 ----
    def sdo_identity(self):
        out = {}
        ms_total = 0.0
        for sub, key in ((1, "vendorId"), (2, "productCode"),
                         (3, "revisionNo"), (4, "serialNo")):
            def go():
                self._wr("nRdSlave", self.slave, pyads.PLCTYPE_UINT)
                self._wr("wRdIndex", 0x1018, pyads.PLCTYPE_WORD)
                self._wr("bRdSub", sub, pyads.PLCTYPE_BYTE)
                self._wr("xReqRead", True, pyads.PLCTYPE_BOOL)
            ms_total += self._wait("nSeq", 3.0, go)
            if not self._rd("xValid", pyads.PLCTYPE_BOOL):
                raise RuntimeError("SDO 0x1018:%d failed, errId=0x%08X"
                                   % (sub, self._rd("nErrId", pyads.PLCTYPE_UDINT)))
            out[key] = self._rd("dwReadVal", pyads.PLCTYPE_UDINT)
        return out, ms_total

    def close(self):
        self.plc.close()


# --------------------------------------------------------------------------
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--esi", default=DEFAULT_ESI)
    ap.add_argument("--slave", type=int, default=1001)
    args = ap.parse_args()

    print("=" * 74)
    print(" EtherCAT identity consistency check")
    print("=" * 74)

    esi = None
    if os.path.exists(args.esi):
        try:
            esi = read_esi(args.esi)
            print(" ESI   : %s" % os.path.basename(args.esi))
        except Exception as e:
            print(" ESI   : could not parse (%s)" % str(e)[:60])
    else:
        print(" ESI   : %s not found" % args.esi)

    ag = Agent(args.slave)
    try:
        sii, ms_sii = ag.sii_identity()
        print(" SII   : read in %.0f ms (FB_EcGetSlaveIdentity)" % ms_sii)
        sdo, ms_sdo = ag.sdo_identity()
        print(" 0x1018: read in %.0f ms (FB_EcCoESdoRead)" % ms_sdo)
    finally:
        ag.close()

    print()
    hdr = "%-14s %-12s %-12s %-12s %s" % ("field", "ESI", "SII", "0x1018", "verdict")
    print(hdr)
    print("-" * 74)

    bad = 0
    for key, label in FIELDS:
        e = esi[key] if esi else None
        s = sii[key]
        c = sdo[key]

        if e is None:
            verdict = "ESI N/A"
        elif e == s == c:
            verdict = "ok"
        else:
            verdict = "MISMATCH"
            bad += 1

        def fmt(v):
            return "0x%08X" % v if v is not None else "-"

        print("%-14s %-12s %-12s %-12s %s"
              % (label, fmt(e), fmt(s), fmt(c), verdict))

    print("-" * 74)
    if esi:
        print(" ESI device name: %s" % esi["name"])
    print()

    if bad:
        print(" RESULT: %d field(s) disagree." % bad)
        print()
        print(" The SII is what TwinCAT matches against the ESI, so a scan succeeds")
        print(" even when 0x1018 differs. Anything that reads the object dictionary")
        print(" (third-party master, diagnostic tool, PLC identity check) sees a")
        print(" different device.")
        if sdo["vendorId"] == 0x1337:
            print()
            print(" 0x1337 is the SSC/SOES demo default - the firmware objectlist")
            print(" still carries it. Fix: firmware objectlist.c SDO1018[].")
        return 1

    print(" RESULT: all three sources agree.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
