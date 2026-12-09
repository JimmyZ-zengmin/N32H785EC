# EVIDENCE — remote IO profile (4 DI + 4 DO)

Date: 2026-12-09
Firmware: `soes_port` (SOES), commit `59f3a95` + this one
Master: TwinCAT 3.1.4024, PLC `PLC1` / `PlcTask` 10 ms

## What changed

The process image used to be the SOES demo: `Button` hard-wired to 0,
`Encoder` a per-frame counter, `0x7100` a dead parameter pair. Replaced with
a real 4-in / 4-out profile.

| Object | Type | Direction | Pin |
|---|---|---|---|
| `0x6000:1` DI | USINT, bit0..3 | TxPDO | PI3 / PI2 / PI9 / PI10 — H2 pin 17 / 18 / 21 / 22 |
| `0x6000:2` ADC0 | UDINT, low 16 bits | TxPDO | reserved, reads 0 |
| `0x7000:1` Outputs | USINT, bit0 = LED, bit1..4 = DO | RxPDO | PB2 + PG0 / PG1 / PG9 / PG10 — H2 pin 6 / 7 / 69 / 70 |
| `0x2001:1` FrameCounter | UDINT | SDO only | diagnostics (was `0x6000:2`) |
| `0x7100` | — | removed | no encoder hardware, so `encoder_scale` was meaningless |

**PDO sizes deliberately unchanged** (RxPDO 1 B, TxPDO 5 B; the struct keeps
`uint8 + uint32`). A master still holding the old configuration keeps the
slave in OP.

## Pin selection

All eight nets were traced in `99_原始导出/netlist.json`. Each carries exactly
two pins — the MCU pad and the header pin — no series resistor, no other load.
None is an ESC pin.

**Watch out**: `PG13`/`PG14` look like free GPIOG pins in the header table but
they go to U5 (PHY) `TXD[0]`/`TXD[1]` — they are ESC pins. This is how the
mistake would be made.

## Verification

### 1. Object dictionary reachable (SDO)

```
slave 0x6000:1 (DI)      = 0x0F  valid=True
slave 0x7000:1 (Outputs) = 0x12  valid=True
```

`0x0F` = four pull-up inputs floating. `0x12` = what the PLC wrote.

### 2. PDO both directions

PLC side (`MAIN.DI` / `MAIN.Out` linked to the PDOs):

```
MAIN.DI  = 0x0F
MAIN.Out = 0x12
```

Slave side read back over SDO gives the same two values, so the process data
is actually moving — not just sitting in the PLC image.

### 3. Pin level (SWD, no meter)

With `Out := 16#12` (DO0 + DO3):

```
GPIOG +0x10 (PID) = 0x00000401     pin level    : bit0 + bit10 high
GPIOG +0x14 (POD) = 0x00000401     output latch : PG0 + PG10
GPIOG +0x00       = 0xEBD7C005    mode: low 4 bits = 0b0101, PG0/PG1 output
```

`0x401` = bit0 (PG0) + bit10 (PG10) — exactly DO0 and DO3.

### 4. Measured

DO0 at H2 pin 6 reads 3.3 V with `Out = 0x12`. Confirmed with a meter.

## Dynamic PDO mapping (standard behaviour)

Originally `0x1600` / `0x1A00` / `0x1C12` / `0x1C13` were `ATYPE_RO`, and
`MAX_MAPPINGS_SM2` was 1. That made the process image a fixed 5-in / 1-out —
fine for one board, useless for a configurable remote IO.

Changed to:

```c
/* objectlist.c */
0x1600, 0x1A00, 0x1C12, 0x1C13  ->  ATYPE_RWpre

/* ecat_options.h */
MAX_MAPPINGS_SM2 1 -> 8
MAX_MAPPINGS_SM3 2 -> 8
```

`ATYPE_RWpre` means writable in PREOP only, which is what ETG expects.

### Why this works at all

SOES already implements the mechanism — it was just disabled:

- `esc.c`, `PREOP_TO_SAFEOP` branch calls
  `sizeOfPDO(RX_PDO_OBJIDX, &sm2mappings, SMmap2, MAX_MAPPINGS_SM2, ...)`
  and the same for SM3. So the stack **re-reads the mapping objects on every
  state transition** and rebuilds the SMmap.
- `esc_coe.c` `sizeOfPDO()` documents it: "A list of mapped objects is created
  for fast lookup of dynamically mapped process data. The max size of the list
  can be set to 0 if dynamic process data is not supported."
- `ecat_slv.c` `ESC_download_pre_objecthandler()` enforces the standard
  sequence: subindex 0 must be 0 before writing entries, otherwise
  `ABORT_SUBINDEX0_NOT_ZERO`.

So the required master sequence is the normal one:

```
write 0x1C12:0 = 0, write 0x1C12:1 = 0x1600, write 0x1C12:0 = 1
write 0x1600:0 = 0, write 0x1600:n = <mapping>, write 0x1600:0 = n
-> master requests PREOP, then SAFEOP; stack recomputes SM sizes
```

### Verified so far

Slave in OP:

```
0x6000:1 = 0x0F      object dictionary readable
0x1A00:0 = 2         two mapping entries

write 0x1A00:0 = 0   refused, errId 0x712
write 0x1A00:1       refused, errId 0x712
```

Refused while in OP is the correct behaviour for `ATYPE_RWpre`.

### Still to verify

Writing the mapping **while the slave is in PREOP** and seeing the process
image actually change size on the next SAFEOP. Requires putting the slave in
PREOP (TwinCAT Config Mode), which stops the running OP cycle.

## Gotchas

**1. `cbBufLen` must match the object size.**
`ECAT_SVC` originally hard-wired `cbBufLen := SIZEOF(dwWriteVal)` = 4. Writing
a 1-byte object returned `0x70D` (SDO length mismatch). Fixed by adding an
`nWrLen` input the host sets per transfer (1 for BYTE, 4 for UDINT).

**2. PDO overrides SDO writes within 1 ms.**
`0x7000:1` reads back 0 right after a successful SDO write if the master is
still sending 0 in the RxPDO. That is correct behaviour, not a fault — it
actually proves the PDO is refreshing the object.

**3. Header pin numbers are column-major.**
`HDR-TH_78P-P2.54-V-M-R2-C39` numbers pin 1/2 as the first column, 3/4 the
second, and so on. "pin 6" means the second pin of the third column, not the
sixth pin along a row. On H2 the first column (pin 1/2) is two GND pins —
use that as the anchor when locating a pin physically.

**4. `GPIO_ReadOutputData()` returns `POD`, not `ODR`.**
N32 names the registers `PID` / `POD`. Dumping the GPIO block and diffing is
faster than guessing offsets: write the output, re-dump, see which word moved.

## Not verified

- ADC0. The object exists and reads 0; no analog input is wired.
- Multiple slaves. Single-slave bench only.
- Long-run soak with this profile. The 30 s / 1 kHz run was on the old profile.
