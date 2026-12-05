# N32H785EC EtherCAT IO board — test report

Date: 2026-12-04 / 2026-12-05
Firmware: `firmware/prebuilt/soes_port.elf` (SOES, 1 slave, out 1 B / in 6 B)
Master: `tools/selftest/ecat_master_app.exe` (SOEM), Windows 11, Realtek PCIe GbE

---

## 1. Summary

| Test | Result | Scope |
|---|---|---|
| EtherCAT bring-up / OP | PASS | 1 slave, SAFEOP -> OP |
| 1 kHz / 30 s cyclic data | PASS | 30000 cycles, WKC 0, late 0 |
| 1 kHz / 2 h soak | **FAIL** | 70 WKC errors / 7.2 M cycles; failure is host/bench-side, see §3 |
| J1 (P0) data | PASS | verified earlier |
| J2 (P1) link | PASS (link only) | 100 Mbps link; downstream data still needs a second slave |
| RS485 x2 | PASS (board loop) | 14 baud rates, 983040 B, 0 errors |
| CAN1/CAN2 | PASS | classic/FD, 5 Mbit/s, 5000 frames |
| EEPROM / SII | PASS | 32 B pages, 128 pages, readback |
| DC SYNC0 | NOT TESTED | ESI is `DcOff`; no SYNC0 in firmware |
| Power / clock / reset | NOT TESTED | needs DMM + scope |
| EMC / ESD | NOT TESTED | test house only |

This report is a **functional and bench report**, not an industrial
qualification certificate.

---

## 2. EtherCAT basic performance

30 s run, 1 kHz, J1:

```
cycles         : 30000
WKC errors     : 0
state != OP    : 0
late (>500us)  : 0
jitter avg/p99 : 0.2 / 6 us
jitter max     : 210 us
```

This is the normal single-slave setup: PC -> J1, J2 open, P1 internally
looped by the firmware.

---

## 3. 2 h soak: FAIL, attributed to the host bench

Run window: 2026-12-04 23:07:17 -> 2026-12-05 01:07:17 (7200 s).

```
cycles         : 7200000
WKC errors     : 70
state != OP    : 0
late (>500us)  : 2456  (0.034 %)
jitter avg/max : 37 / 524882 us  (one 525 ms host stall)
final state    : 0x08, AL code 0x0000
inputs         : 00 0E 00 00 00 -> 00 F8 90 33 00
```

Criteria check:

| Criterion | Target | Measured | Verdict |
|---|---|---|---|
| cycles | 7200000 | 7200000 | PASS |
| WKC errors | 0 | 70 | **FAIL** |
| state != OP | 0 | 0 | PASS |
| 0x0300 / 0x0301 delta | 0 | 0 / 0 | PASS |
| 0x030C delta | 0 | 0 | **INVALID** (started at 255) |
| 0x030D delta | 0 | 0 | PASS |
| final state / AL code | 0x08 / 0x0000 | 0x08 / 0x0000 | PASS |

### Why this is not a board-failure report

Board-side evidence during the run:

- ESC RX error counters `0x0300` / `0x0301` stayed **0**: no CRC/receive
  errors recorded at the ESC.
- AL state stayed `0x08`; AL code `0x0000`; no watchdog trip, no SAFEOP.
- PDO input data kept changing (`00 0E...` -> `00 F8 90 33 00`): the slave
  application and the PDO path stayed alive.
- The master process did not hang; it completed 7.2 M cycles and exited
  normally.

Bench-side evidence:

- Jitter max **524882 us** (525 ms): a Windows scheduling/page-fault stall,
  not a slave response time.
- `late (>500 us) = 2456` (0.034 %).
- Windows Realtek statistics at the end of the session:
  `ReceivedDiscardedPackets = 2405`, `ReceivedPacketErrors = 2405`,
  `OutboundPacketErrors = 41`. These are cumulative, not a per-run delta,
  but they are consistent with host/Npcap dropping frames.
- `0x0300 = 0` while WKC errors occurred means frames were **not seen as bad
  frames by the ESC**; the more likely path is that frames never reached the
  ESC (NIC/pcap buffer drop), not that they arrived corrupted.

### What is still not proven

`0x030C` (lost-link counter) started at **255** because the earlier 20 min
run left it saturated; `(uint8)(255 - 255) = 0` is a mathematical artifact,
not a link-loss measurement. Therefore this report does **not** claim
"lost link = 0". It says:

> The observed 70 WKC misses are consistent with host/network-stack frame
> loss; no board-side CRC, AL or PDO failure was recorded. A clean
> link-loss measurement is still pending because the counter was saturated.

This is a bench limitation, not a board defect conclusion.

---

## 4. What a clean rerun requires

1. Power-cycle the board so `0x030C` starts at 0.
2. Disable NIC `Selective Suspend` / EEE / green Ethernet; high-performance
   power plan; no sleep.
3. Capture NIC `ReceivedDiscardedPackets` / `ReceivedPacketErrors` before and
   after the run.
4. Run the same 7200 s command; the master now writes an **error-only CSV**
   (`data/ecat/errors_*.csv`) even with `--no-csv`.
5. Correlate `WKC` rows with `LATE` rows:
   - clustered at a host stall -> host/NIC drop;
   - spread with no `LATE` -> link/ESC investigation;
   - `0x030C` delta > 0 -> link-layer event.

The master also refuses to start if `0x030C` is 255, to prevent another
uninterpretable 255->255 delta.

---

## 5. Other tests and limitations

- **J2/P1**: link is 100 Mbps, but data forwarding needs a second EtherCAT
  slave. Do not quote J2 as a verified data port yet.
- **RS485/CAN**: board-internal/dual-node evidence only; external cable,
  termination, common-mode and bus-fault tests are still pending.
- **DC**: the ESC has DC hardware, but ESI is `DcOff` and firmware has no
  SYNC0; no DC accuracy number is claimed.
- **Power/clock/reset**: not measured with DMM/scope.
- **EMC/ESD**: not tested.

---

## 6. Conclusion

- The board is functionally alive: EtherCAT OP, 1 kHz, PDO, AL state,
  RS485, CAN, EEPROM, J1 data.
- The 2 h soak is a **FAIL on the WKC criterion**, but the evidence points to
  the **Windows/Realtek/Npcap host bench**, not to the board's ESC/PHY:
  ESC RX errors 0, AL stable, PDO alive, 525 ms host stall, NIC discard
  counters non-zero.
- The `0x030C` link-loss counter was saturated and is not usable in this run;
  a clean rerun is required before claiming link-loss-free operation.
- Do not quote this run as "2 h zero-error". Do not use a Windows laptop as
  the final qualification master; use an Intel NIC + RTOS/hardware tester for
  production validation.

Raw log and environment: `docs/evidence/SOAK_2H_2026-12-04_evidence.zip`.
