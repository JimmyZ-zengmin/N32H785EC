# EtherCAT 2 h soak — 2026-12-04 (aborted)

Status: **ABORTED at ~20 min at user request**. Not a pass, not a fail.

Setup:

- J1 to PC, J2 cable still connected (link1 up, no downstream slave)
- 1 kHz, 1 byte output
- `ecat_master_app.exe auto 1000 7200 --out 1 --no-csv`
- Start 20:09:50, stop ~20:29:58 (about 20 min, nominal ~1.2 M cycles)

## Counters

Before (20:08):

```
DLSTS=0x5A37  link0=1 link1=1
0x0300 RX err port0     = 0
0x0301 RX err port1     = 0
0x030C lost link port0  = 101
0x030D lost link port1  = 0
```

After stop (20:30):

```
DLSTS=0x5E37  link0=1 link1=1
0x0300 RX err port0     = 0
0x0301 RX err port1     = 0
0x030C lost link port0  = 255  (8-bit saturated)
0x030D lost link port1  = 0
```

`0x030C` went from 101 to 255, so at least 154 lost-link events. It is
saturated, so the exact count is unknown.

## Interpretation

- `0x0300`/`0x0301` stayed 0: no RX/CRC error evidence.
- `0x030C` (P0 lost link) saturated: this is a link-layer event, not a PDO
  data error. It could be cable/NIC link flap, or events caused by stopping
  the master / SWD attach; with an 8-bit counter we cannot separate them.
- The process was killed before printing its summary, so **WKC/jitter for the
  full 20 min are not available**. Do not quote a 20 min zero-error result.
- After the stop, ALSTS was `0x14` (SAFEOP+ERROR, watchdog) and heartbeat was
  still running; a 5 s selftest went to OP and PASSed.

## What changed before the next run

`ecat_master_app` now reads `0x0300/0x0301/0x030C/0x030D` over EtherCAT at
start and at end **while the master is still running**, and prints the delta.
This removes the "stop the master before reading" contamination.

Before a real 2 h run:

1. Power-cycle the board to clear the saturated counter.
2. Start the soak.
3. Let it finish; the tool prints start/end counters and delta itself.
4. If `0x030C` delta > 0, capture the NIC/link state and cable/PHY before
   blaming firmware.

## Result

No PASS/FAIL. Treat as "20 min interrupted, no RX errors seen, link counter
saturated and needs a clean rerun".
