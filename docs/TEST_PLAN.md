# Board verification test plan

Status: in progress, started 2026-12-04.

Scope: verify the board as a product, not just "it enumerates". Each test has a
pass criterion and a record file. Tests that need equipment or a second slave
are marked **BLOCKED**, not skipped silently.

---

## 0. Status board

| # | Test | Status | Evidence |
|---|---|---|---|
| 1 | EtherCAT 2 h soak + ESC error counters | **FAIL** — full 7200 s completed, WKC errors 70 / state!=OP 0; host-side attribution; `0x030C` unreadable (saturated at start); needs power-cycle rerun | `docs/TEST_REPORT.md`, `docs/evidence/SOAK_2H_2026-12-04_evidence.zip` |
| 2 | Power / clock / reset | planned, needs DMM + scope | `docs/evidence/POWER_*.md` |
| 3 | Production flash + blank SII recovery | ready | `docs/evidence/PROGRAMMING_*.md` |
| 4 | DC SYNC0 feasibility | ready, firmware not DC-capable | `docs/evidence/DC_*.md` |
| 5 | J2/P1 data + two-slave chain | **BLOCKED** (no second slave) | `docs/evidence/PORT_TEST_2026-12-04.md` |
| 6 | RS485/CAN external cable + fault | **BLOCKED** (no USB-RS485 / second CAN node) | existing evidence |
| 7 | EMC / ESD / thermal | out of scope, test house only | disclaimer |

---

## 1. EtherCAT 2 h soak + ESC error counters

**Goal:** catch the historical `0x030C` +1 and any CRC/forwarding error that a
30 s run hides.

**Setup:**

- J1 to PC, J2 open; board powered.
- 1 kHz cycle, 1 byte output.
- No CSV (2 h would be millions of rows); the tool prints a summary.

**Procedure:**

1. Power-cycle the board to clear the saturated link counter.
2. Start:
   ```bat
   tools\selftest\ecat_master_app.exe auto 1000 7200 --out 1 --no-csv
   ```
   The tool now reads `0x0300/0x0301/0x030C/0x030D` over EtherCAT at start
   and at end **while the master is still running**, and prints the delta.
3. Do not stop the master before it prints the end counters.
4. Save the console output to `docs/evidence/SOAK_2H_2026-12-04.txt`.

**Pass:**

- `WKC errors = 0`
- `state != OP = 0`
- all four counters unchanged
- no lost link / no watchdog event

**If `0x030C` increments:**

- stop, capture the CSV with a short run, and check `0x0300`/`0x0301` too;
- check whether J2 link is up (open port can count link changes);
- check cable/PHY before blaming firmware.

Record template:

```
date:
duration:
cycle:
WKC errors:
state != OP:
late:
jitter avg/p99/max:
counters before: 0300= 0301= 030C= 030D=
counters after :
result: PASS/FAIL
```

---

## 2. Power / clock / reset

**Needs:** DMM, oscilloscope (≥100 MHz), adjustable 5 V supply, USB-SWD.

### 2.1 5 V input range

- Set 5.0 V, measure board current idle and at 1 kHz EtherCAT.
- Sweep 4.75 / 5.0 / 5.25 V; firmware must stay in OP, no reset.
- Slow ramp 0→5 V and 5→0 V; check no latch-up / no brownout reboot loop.

Pass: OP stable in 4.75–5.25 V; current recorded; no unexpected reset.

### 2.2 3.3 V rail

- Scope AC-coupled at 3.3 V test point: ripple ≤ 50 mVpp (target; confirm
  against TMI3411 datasheet).
- Load step: EtherCAT active vs idle; no droop below 3.1 V.

### 2.3 VCORE

- Measure VCORE (L3 output); confirm within MCU spec.
- Check startup sequence: 5 V → 3.3 V → VCORE → NRST release.

### 2.4 NRST / BOOT0

- Press SW4: MCU resets, firmware restarts, EtherCAT returns to OP.
- SW3 BOOT0: confirm boot mode; do not leave floating.
- Power-on with SWD attached and detached; no "connect under reset only" issue.

### 2.5 HSE 25 MHz / 32.768 kHz

- Scope both crystals; check startup time and steady amplitude.
- Measure HSE frequency with a counter or scope; record ppm.
- 32.768 kHz: startup < 2 s, stable.

Pass: both start every cold boot (10/10), HSE within TCXO spec (±1 ppm
nominal), 32.768 kHz stable.

Record: `docs/evidence/POWER_2026-12-04.md`.

---

## 3. Production flash + blank SII recovery

**Goal:** prove a blank board can be recovered without the author's laptop.

**Procedure:**

1. Backup current SII (`esi/N32H785EC_EtherCAT_IO_SII.bin`).
2. Erase AT24C32 (or write 0xFF); power-cycle.
3. Confirm `slaveinfo` shows no valid SII / no slave.
4. Flash firmware with `tools/flash/flash_elf.py`.
5. Write SII with `eepromtool` (or the production programmer).
6. Power-cycle; `selftest.bat` must PASS.
7. Repeat 3 times.

Pass: 3/3 recovery, same identity (`0x00000000 / 0x4E333248 / rev 1`).

Record: `docs/evidence/PROGRAMMING_2026-12-04.md`.

---

## 4. DC SYNC0 feasibility

**Current state:** ESC has DC (`Has DC: 1`), but ESI is `DcOff` and the firmware
does not enable SYNC0. This test only checks whether the hardware/stack can be
made to sync; it is not a product accuracy claim until the app uses SYNC0.

**Procedure (bench):**

1. Add a temporary ESI `DcSync` op mode (SYNC0 cycle 1 ms, shift 0).
2. In the master, call `ecx_dcsync0(slave, TRUE, 1000000, 0)` after SAFEOP.
3. Read `0x092C` (system time difference) and `0x098E` (SYNC0 status) over
   60 s; log min/max/mean.
4. If stable, record; if not, document the blocker.

Pass for "feasible": SYNC0 status toggles, `0x092C` bounded and recorded.
Pass for "product DC": application output updates on SYNC0; separate test.

**Do not** put a DC accuracy number in the README until this passes and the
application is SYNC0-triggered.

---

## 5. J2/P1 chain (blocked)

Need a second EtherCAT slave:

```
PC -- J1(P0) -- board -- J2(P1) -- slave 2
```

Pass: `slaves=2`, both OP, WKC=6, 1 kHz 10 min no errors. Until then J2 is
"link 100 Mbps verified, data pending".

---

## 6. RS485 / CAN external (blocked)

- RS485: USB-RS485 + 120 Ω at both ends + 10 m/100 m cable + common ground;
  test 115200/1M/10M, count errors.
- CAN: second node/analyzer, 120 Ω, 1M/5M FD, short/open bus fault, check TEC.

No equipment now; keep existing board-internal evidence only.

---

## 7. Out of scope

- EMC/ESD: test house; until then README says "not certified".
- Thermal: measure MCU/PHY case temperature at 1 kHz for 1 h; target < 70 °C.
- ETG conformance: optional, customer-driven.
