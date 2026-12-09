# TwinCAT 3 Evidence — 2026-12-09

Everything below was measured on the reference setup. **Negative results are
kept** — the jitter numbers are not flattering, and that is the point.

---

## Setup

| Item | Value |
|---|---|
| Master | TwinCAT 3.1.4024.79 (TcXaeShell) on Windows |
| CPU | Intel i5-12450H (4 P-cores + 4 E-cores), 12 logical |
| NIC | Realtek PCIe GbE (on-board), TwinCAT real-time compatible |
| Slave | N32H785EC board, firmware tag `0x4A495435` ("JIT5") |
| Slave loop | 50 µs (`ecat_slv()` every 50 µs, `watchdog_cnt = 20000`) |
| Topology | J1 → PC, J2 open (single slave, internal P1 loopback) |

---

## 1. Cycle stress test

Master task cycle swept; slave frame rate read from its own status block
(`st[16]`, edges of SM2 buffer state). "Theory" = 1 / master cycle.

| Master cycle | Time base | AL | Slave frames/s | Theory | Verdict |
|---|---|---|---|---|---|
| 1 ms | 1 ms | OP | **1000** | 1000 | OK |
| 500 µs | 100 µs | OP | **1996** | 2000 | OK |
| 250 µs | 50 µs | OP | **3976** | 4000 | OK |
| 100 µs | 50 µs | OP → PREOP | **8** | 10000 | FAIL |

**Error counters at every passing point**: `IFCV = 0`, `LOST_LINK = 0`,
`AL_STATUS_CODE = 0x0000`.

### Why 100 µs fails

Frequency locking. At a 100 µs master cycle the slave loop must not also be
100 µs — the master then writes SM2 exactly while the slave is inside
`ecat_slv()`, and the frame is overwritten before it is ever seen.

| Slave loop | Master cycle | Ratio | AL | Frames/s |
|---|---|---|---|---|
| 100 µs | 100 µs | 1:1 | OP | **8** |
| 50 µs | 100 µs | 2:1 | **PREOP** | 0 |
| 50 µs | 250 µs | 1:5 | OP | **3976** |

**Rule**: slave loop = master cycle / 4 … / 5.

---

## 2. Jitter

### Method

`Tc2_System.GETCPUCOUNTER` — a free-running 64-bit counter, **100 ns** unit.
Only the low 32 bits are used (429 s wrap, far beyond any task cycle).

```pascal
fbCpu : GETCPUCOUNTER;          // function block, must be instantiated
fbCpu();
udiNow   := fbCpu.cpuCntLoDW;
udiDelta := udiNow - udiPrev;   // UDINT subtraction handles wrap
```

**Why this and not `F_GetSystemTime()`**: the latter returns the task's
*target* start time, which is by definition a multiple of the cycle — the
difference is always exactly the period. That is circular reasoning, not
measurement. `GETCPUCOUNTER` returns a free-running count; if the task is
late, the delta grows. Verified: deltas are not constant.

### Results (includes start-up transient — see caveat)

| Master cycle | Range | **Jitter span** | **% of cycle** |
|---|---|---|---|
| 250 µs | 194.8 ~ 312.2 µs | **117.4 µs** | **47.0 %** |
| 500 µs | 400.2 ~ 597.4 µs | **197.2 µs** | **39.4 %** |
| 1 ms | 846.2 ~ 1166.4 µs | **320.2 µs** | **32.0 %** |

**Two counter-intuitive facts**:

1. **Absolute jitter grows with the cycle** (117 → 197 → 320 µs). It is not a
   fixed disturbance — TwinCAT's cycle compensation propagates a late task
   into the following cycles, and a longer cycle amplifies the rebound.
2. **The ratio falls** (47 % → 39 % → 32 %) only because the denominator grows.

### What this means

Industrial closed-loop control typically wants jitter **< 10 % of the cycle**.
Every measured point is far above that.

**This reference PC is not a hard-real-time platform.** The RT task is pinned
to CPU 0 (TwinCAT 3.1.4024 base configuration allows exactly one real-time
CPU), which is also the core Windows runs its interrupts and DPCs on. Adding
a second RT CPU is rejected (`Activated CPU exceeds the available cores!`),
and hand-editing the `tsproj` to add one is silently ignored.

**Appropriate use**: cyclic IO, slow analogue signals, supervisory control.
**Not appropriate**: closed-loop motion, high-rate control.

### Caveat on the numbers

`min` / `max` accumulate from PLC start, so they include the start-up
transient. Steady-state jitter should be *lower* than the table. To obtain a
clean steady-state figure the statistics must be reset after warm-up — the
current PLC code has no reset, so the table is an upper bound.

---

## 3. Stability (250 µs)

60 s run, 6 × 10 s segments, PLC task cycle measured by the task itself:

```
segment  PLC cycles/10s   rate (Hz)
   1        40012          4001.2
   2        40015          4001.5
   3        40013          4001.3
   4        40015          4001.5
   5        40013          4001.3
   6        40015          4001.5
```

Average **4001.4 Hz**, spread **0.01 %**.

Overrun / RT-violation polling (100 ms interval, 30 s): **0 occurrences** of
`CycleTimeExceeded` or `RTViolation`.

---

## 4. What was NOT verified

| Item | Status |
|---|---|
| DC (SYNC0) accuracy | **not enabled.** ESI declares only `DcOff` (`AssignActivate=#x0000`); firmware has no SYNC0 handler. |
| CODESYS / IgH master | not tested |
| Multi-slave daisy chain | not tested (single-slave loopback active) |
| Wire-level latency | not measured — no probe/analyser available |
| µs-level frame timing at the slave | **not possible on this ESC**: no Receive Time register (0x0900 reads ASCII "EtherCAT"), no interrupt output to the MCU |

The last point matters: **the slave itself cannot time-stamp a frame.** Any
µs-level jitter figure must come from the master side or from external
instrumentation.
