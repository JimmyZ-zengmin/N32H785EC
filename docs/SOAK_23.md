# 23:00 EtherCAT soak run

Purpose: run the 2 h / 1 kHz soak with **runtime** ESC counter reads, so the
link counters are not contaminated by stopping the master.

## Preconditions

- Board powered, J1 to PC, J2 open.
- PC does not sleep; Ethernet adapter `Selective Suspend` off if possible.
- No other EtherCAT master, Wireshark capture or VPN on the adapter.
- Firmware: `firmware/prebuilt/soes_port.elf` (or current release image).
- SII: `esi/N32H785EC_EtherCAT_IO_SII.bin`.

## Power-cycle first

Power-cycle the board to clear the saturated `0x030C` counter, then verify:

```bat
py -3 tools\ecat_counters.py
```

Expected: `DLSTS link0=1`, counters near 0.

## Start

```bat
tools\selftest\ecat_master_app.exe auto 1000 7200 --out 1 --no-csv ^
  > docs\evidence\SOAK_2H_2026-12-04.txt 2>&1
```

The tool prints at start and end:

```
counters start: 0300=... 0301=... 030C=... 030D=...
counters end  : ...
counter delta : ...
```

It reads them over EtherCAT **while the master is still running**. Do not stop
the master manually before it finishes.

## Pass criteria

- `cycles = 7200000`
- `WKC errors = 0`
- `state != OP = 0`
- `counter delta 0300 = 0`, `0301 = 0`, `030C = 0`, `030D = 0`
- final state `0x08`, AL code `0x0000`

Any `030C` delta > 0 is a link-layer event; capture NIC/link state and do not
call it a firmware pass.

## After

- Leave the log in `docs/evidence/`.
- If PASS, update `docs/TEST_PLAN.md` row 1 and `docs/evidence/SOAK_2H...`.
- If FAIL, stop and diagnose; do not re-run blindly.

The scheduled 23:05 run uses this file as the procedure.
