#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Change Vendor ID / Product Code / Revision in both ESI and SII.

The SII is patched in place: words 8..13 + checksum word 7.  The ESI is
patched by regex.  String names are not changed here; edit the XML/SII
strings if you need a different product name.

Usage:
  python tools/make_identity.py \
      --esi esi/N32H785EC_EtherCAT_IO.xml \
      --sii esi/N32H785EC_EtherCAT_IO_SII.bin \
      --vendor 0x00000E17 --product 0x4E333248 --rev 0x00000001 \
      --outdir build/identity
"""
import argparse
import os
import re
import struct


def sii_crc(data):
    c = 0xFF
    for byte in data[:14]:
        c ^= byte
        for _ in range(8):
            c = ((c << 1) ^ 0x07) & 0xFF if c & 0x80 else (c << 1) & 0xFF
    return c


def patch_sii(path, vendor, product, rev):
    b = bytearray(open(path, "rb").read())
    if len(b) < 32:
        raise SystemExit("SII too short")
    struct.pack_into("<H", b, 8 * 2, vendor & 0xFFFF)
    struct.pack_into("<H", b, 9 * 2, (vendor >> 16) & 0xFFFF)
    struct.pack_into("<H", b, 10 * 2, product & 0xFFFF)
    struct.pack_into("<H", b, 11 * 2, (product >> 16) & 0xFFFF)
    struct.pack_into("<H", b, 12 * 2, rev & 0xFFFF)
    struct.pack_into("<H", b, 13 * 2, (rev >> 16) & 0xFFFF)
    struct.pack_into("<H", b, 7 * 2, sii_crc(b))
    return bytes(b)


def patch_esi(path, vendor, product, rev):
    text = open(path, "r", encoding="utf-8").read()
    text = re.sub(r"<Id>[^<]*</Id>", "<Id>%d</Id>" % vendor, text, count=1)
    text = re.sub(
        r'ProductCode="#x[0-9A-Fa-f]+"',
        'ProductCode="#x%08X"' % product, text, count=1)
    text = re.sub(
        r'RevisionNo="#x[0-9A-Fa-f]+"',
        'RevisionNo="#x%08X"' % rev, text, count=1)
    return text


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--esi", required=True)
    ap.add_argument("--sii", required=True)
    ap.add_argument("--vendor", required=True, type=lambda x: int(x, 0))
    ap.add_argument("--product", required=True, type=lambda x: int(x, 0))
    ap.add_argument("--rev", default=1, type=lambda x: int(x, 0))
    ap.add_argument("--outdir", default="build/identity")
    args = ap.parse_args()

    os.makedirs(args.outdir, exist_ok=True)
    sii = patch_sii(args.sii, args.vendor, args.product, args.rev)
    esi = patch_esi(args.esi, args.vendor, args.product, args.rev)

    base = os.path.splitext(os.path.basename(args.esi))[0]
    esi_out = os.path.join(args.outdir, base + ".xml")
    sii_out = os.path.join(args.outdir, base + "_SII.bin")
    open(esi_out, "w", encoding="utf-8", newline="\n").write(esi)
    open(sii_out, "wb").write(sii)

    print("vendor  = 0x%08X" % args.vendor)
    print("product = 0x%08X" % args.product)
    print("rev     = 0x%08X" % args.rev)
    print("ESI     ->", esi_out)
    print("SII     ->", sii_out)
    print("checksum= 0x%04X" % struct.unpack_from("<H", sii, 14)[0])


if __name__ == "__main__":
    main()
