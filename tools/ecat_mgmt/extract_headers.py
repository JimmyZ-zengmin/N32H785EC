#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
H1/H2 full pin table, following series passives to find the MCU pin.

Output is written to headers.txt so it can be diffed / grepped later.
"""
import json
import re
from collections import defaultdict

PATH = r"C:\Users\min\Desktop\PCB\国民技术N32H785EC开发板\99_原始导出\netlist.json"
OUT = r"C:\Users\min\ecat_build\headers.txt"

with open(PATH, "r", encoding="utf-8") as f:
    data = json.load(f)
comps = data["components"]

# index: designator -> component
by_des = {}
for cid, c in comps.items():
    des = c.get("props", {}).get("Designator")
    if des:
        by_des[des] = c

# MCU nets
mcu_net = {}
for num, pi in by_des["U1"].get("pinInfoMap", {}).items():
    if pi.get("net"):
        mcu_net.setdefault(pi["net"], []).append((num, pi.get("name")))

# net -> list of 2-pin passives touching it
net_passives = defaultdict(list)
for des, c in by_des.items():
    pins = c.get("pinInfoMap", {})
    if len(pins) == 2 and re.match(r"^[RCL]\d", des):
        for pi in pins.values():
            if pi.get("net"):
                net_passives[pi["net"]].append(des)

def other_net(des, net):
    for pi in by_des[des].get("pinInfoMap", {}).values():
        n = pi.get("net")
        if n and n != net:
            return n
    return None

def trace(net, depth=0, seen=None):
    """Follow series passives; return (mcu_net, path_descriptions)."""
    if seen is None:
        seen = set()
    if not net or net in seen or depth > 4:
        return None, []
    seen.add(net)
    if net in mcu_net:
        return net, []
    for des in net_passives.get(net, []):
        nxt = other_net(des, net)
        hit, path = trace(nxt, depth + 1, seen)
        if hit:
            return hit, [des] + path
    return None, []

ESC_PINS = set("""PA0 PA1 PB0 PB1 PB7 PB10 PB11 PC3 PF8 PF9 PG13 PG14 PE2
PF4 PF14 PF15 PH12 PH13 PH15 PG2 PG3 PG4 PG5 PG6 PI8 PC7 PF6 PE5 PE6""".split())
RC_PINS = set("PF2 PF5 PF3 PC2 PC0 PF10 PA2 PI15 PC4".split())
POWER = {"Host5V", "5V", "GND", "3V3", "A3V3", "VBAT", "VCORE", "VDD", "VSS"}

lines = []
def out(s=""):
    lines.append(s)
    print(s)

for hdr in ("H1", "H2"):
    c = by_des.get(hdr)
    if not c:
        out("%s: not found" % hdr)
        continue
    pins = c.get("pinInfoMap", {})
    out("=" * 82)
    out("%s   %d pins" % (hdr, len(pins)))
    out("=" * 82)
    out("%-4s %-14s %-10s %-8s %s" % ("pin", "net", "mcu", "via", "class"))

    def key(k):
        m = re.search(r"\d+", k)
        return int(m.group()) if m else 0

    for pnum in sorted(pins, key=key):
        net = pins[pnum].get("net") or ""
        if not net:
            out("%-4s %-14s %-10s %-8s %s" % (pnum, "-", "-", "-", "NC"))
            continue
        if net in POWER or net.upper().startswith("GND"):
            out("%-4s %-14s %-10s %-8s %s" % (pnum, net, "-", "-", "POWER"))
            continue
        mcu, path = trace(net)
        if mcu:
            cls = "direct" if not path else "RC/R"
            if mcu in ESC_PINS:
                cls += "/ESC"
            elif mcu in RC_PINS:
                cls += "/RCnet"
            via = ",".join(path) if path else ""
            out("%-4s %-14s %-10s %-8s %s" % (pnum, net, mcu, via, cls))
        else:
            out("%-4s %-14s %-10s %-8s %s" % (pnum, net, "?", "-", "unresolved"))
    out()

with open(OUT, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
print("\nwritten to", OUT)
