#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
P0-1  Identify an EtherCAT slave over CoE (object 0x1018).

The CoE mailbox cannot be reached through ADS directly on TwinCAT 3.1.4024,
so the read is proxied by a small PLC program (ECAT_SVC) that runs
FB_EcCoESdoRead.  This script only speaks ADS to the PLC.

Usage:
    python ecat_identify.py [slave_addr] [--raw]

    slave_addr  EtherCAT fixed station address, default 1001
    --raw       also print the raw DWORDs

Exit code 0 only if all four identity objects were read without error.
"""
import sys
import time
import pyads

AMS_NETID  = "10.73.57.37.1.1"
AMS_PORT   = 851
DEF_SLAVE  = 1001

IDX_IDENTITY = 0x1018
SUBS = [
    (0x01, "Vendor ID",   4),
    (0x02, "Product code", 4),
    (0x03, "Revision",     4),
    (0x04, "Serial number", 4),
]


class Agent:
    """Thin wrapper around the PLC-side ECAT_SVC SDO proxy."""

    def __init__(self, netid=AMS_NETID, port=AMS_PORT, slave=DEF_SLAVE):
        self.slave = slave
        self.plc = pyads.Connection(netid, port)
        self.plc.open()
        self.plc.set_timeout(3000)
        self.prefix = self._discover_prefix()

    def _discover_prefix(self):
        """Find how the PLC exposes ECAT_SVC.* (namespace may vary)."""
        syms = self.plc.get_all_symbols()
        for s in syms:
            if s.name.endswith("ECAT_SVC.nSeq"):
                return s.name[: -len("nSeq")]
        raise RuntimeError(
            "ECAT_SVC not found in PLC symbol table - "
            "is the agent program downloaded and running?"
        )

    def _rd(self, name, ptype):
        return self.plc.read_by_name(self.prefix + name, ptype)

    def _wr(self, name, value, ptype):
        self.plc.write_by_name(self.prefix + name, value, ptype)

    def sdo_read(self, index, sub, timeout=2.0):
        """One SDO upload. Returns (value, error_flag, valid_flag, ads_error_id)."""
        seq0 = self._rd("nSeq", pyads.PLCTYPE_UDINT)
        self._wr("nRdSlave", self.slave, pyads.PLCTYPE_UINT)
        self._wr("wRdIndex", index, pyads.PLCTYPE_WORD)
        self._wr("bRdSub", sub, pyads.PLCTYPE_BYTE)
        self._wr("xReqRead", True, pyads.PLCTYPE_BOOL)

        t0 = time.monotonic()
        while time.monotonic() - t0 < timeout:
            if self._rd("nSeq", pyads.PLCTYPE_UDINT) != seq0:
                val   = self._rd("dwReadVal", pyads.PLCTYPE_UDINT)
                err   = self._rd("xErr", pyads.PLCTYPE_BOOL)
                valid = self._rd("xValid", pyads.PLCTYPE_BOOL)
                errid = self._rd("nErrId", pyads.PLCTYPE_UDINT)
                return val, err, valid, errid
            time.sleep(0.001)
        raise TimeoutError(
            "no answer from PLC agent within %.1f s "
            "(PLC stopped? request bit stuck?)" % timeout
        )

    def close(self):
        try:
            self.plc.close()
        except Exception:
            pass


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    raw = "--raw" in sys.argv
    slave = int(args[0]) if args else DEF_SLAVE

    print("=" * 62)
    print(" Ethernet slave identification (CoE 0x1018)")
    print("=" * 62)
    print(" ADS target   : %s:%d" % (AMS_NETID, AMS_PORT))
    print(" slave addr   : %d" % slave)
    print(" path         : ADS -> PLC (ECAT_SVC) -> FB_EcCoESdoRead -> mailbox")
    print("-" * 62)

    ag = Agent(slave=slave)
    print(" agent prefix : %s" % ag.prefix)
    print("-" * 62)

    results = {}
    failures = 0
    for sub, label, size in SUBS:
        try:
            val, err, valid, errid = ag.sdo_read(IDX_IDENTITY, sub)
        except TimeoutError as e:
            print(" %-14s TIMEOUT  %s" % (label, e))
            failures += 1
            continue

        if not valid:
            print(" %-14s FAILED   ads_err=0x%08X" % (label, errid))
            failures += 1
        else:
            results[label] = val
            print(" %-14s 0x%08X  (%d)" % (label, val, val))

    ag.close()

    print("-" * 62)
    if failures:
        print(" RESULT: %d of %d objects could not be read." % (failures, len(SUBS)))
        return 1

    vendor = results["Vendor ID"]
    product = results["Product code"]
    rev = results["Revision"]
    serial = results["Serial number"]

    pc = bytes([(product >> s) & 0xFF for s in (0, 8, 16, 24)])
    pc_ascii = "".join(chr(c) if 32 <= c < 127 else "." for c in pc)

    print(" Vendor ID   : 0x%08X%s" % (vendor, "   <-- 0x00000000 is a placeholder!" if vendor == 0 else ""))
    print(" Product code: 0x%08X  ASCII \"%s\"" % (product, pc_ascii))
    print(" Revision    : 0x%08X  (v%d.%d)" % (rev, rev >> 16, rev & 0xFF))
    print(" Serial      : 0x%08X  (%d)" % (serial, serial))
    print("-" * 62)

    if product == 0x4E333248 and rev == 1:
        print(" MATCH: this is the N32H785EC board (Product \"N32H\", Rev 1).")
    else:
        print(" NOTE: identity does not match the expected dev placeholder.")
    print(" OK: all four identity objects read.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
