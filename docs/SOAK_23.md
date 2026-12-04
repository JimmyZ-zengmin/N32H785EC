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

Expected: `DLSTS link0=1`, `0x030C` near 0.

The master now **refuses to start** if `0x030C` is 255:

```
ERROR: 0x030C is saturated at 255. Power-cycle the board to clear it, then rerun.
```

Do not bypass this; a 255→255 delta is not a measurement.

## NIC statistics before / after

Windows drops and NIC errors must be captured, otherwise a WKC error cannot be
attributed. Before the run:

```powershell
Get-NetAdapterStatistics -Name "以太网" | Format-List `
  ReceivedDiscardedPackets,OutboundDiscardedPackets,ReceivedPacketErrors,OutboundPacketErrors
```

Save the output to `docs/evidence/SOAK_2H_2026-12-04_nic_before.txt`.
Repeat after the run to `..._nic_after.txt`.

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

Even with `--no-csv`, the tool writes an **error-only CSV**:

```
data/ecat/errors_YYYYMMDD_HHMMSS.csv
columns: cycle,elapsed_us,proc_us,jitter_us,wkc,state,alcode,flags
```

`flags` contains `WKC` and/or `LATE` and/or `STATE`. This is what makes it
possible to tell whether the 70 WKC errors happened at the 525 ms host stall
or were spread across the run.

## Pass criteria

- `cycles = 7200000`
- `WKC errors = 0`
- `state != OP = 0`
- `counter delta 0300 = 0`, `0301 = 0`, `030C = 0`, `030D = 0`
- final state `0x08`, AL code `0x0000`

Any `030C` delta > 0 is a link-layer event; capture NIC/link state and do not
call it a firmware pass.

If `WKC errors > 0`, inspect the error CSV and correlate `cycle/elapsed_us`
with the `LATE` rows. If all `WKC` rows sit within a few 100 ms of a `LATE`
row, the host/NIC dropped frames; if they are spread across the run with no
`LATE` nearby, treat it as a link/ESC problem.

Also compare NIC `ReceivedDiscardedPackets` / `ReceivedPacketErrors` before
and after. A positive delta is direct evidence of host-side drop.

## After

- Leave the log and error CSV in `docs/evidence/`.
- If PASS, update `docs/TEST_PLAN.md` row 1 and `docs/evidence/SOAK_2H...`.
- If FAIL, diagnose from the error CSV; do not re-run blindly.

The scheduled 23:05 run uses this file as the procedure.
