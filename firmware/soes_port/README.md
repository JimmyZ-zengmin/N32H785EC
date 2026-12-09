# SOES slave firmware

Standard EtherCAT remote IO, no private protocol.

## Profile

| Object | Type | PDO |
|---|---|---|
| `0x6000:1` Button | BOOL | TxPDO `0x1A00` |
| `0x6000:2` Encoder | UINT32 | TxPDO `0x1A00` |
| `0x7000:1` LED | BOOL | RxPDO `0x1600` |

- SM0/SM1: 128 B mailbox, CoE.
- SM2: 1 B output at `0x1100`; SM3: 5 B input at `0x1180`.
- `ecat_slv()` every **50 µs** (20 kHz); `watchdog_cnt = 20000` (= 1 s).
- Watchdog / OP loss -> `safeoutput_override` turns LED off.

## Performance (measured 2026-12-09, TwinCAT 3.1 master)

| Master cycle | Slave frame rate | Theory | Verdict |
|---|---|---|---|
| 1 ms | 1000 /s | 1000 | OK |
| 500 µs | 1996 /s | 2000 | OK |
| 250 µs | 3976 /s | 4000 | OK |
| 100 µs | 8 /s | 10000 | FAIL (frequency locking) |

**Design rule: the slave main loop must run at 1/4 ~ 1/5 of the master cycle.**
At 1:1 the master writes SM2 exactly as the slave reads it, and almost every
frame lands inside `ecat_slv()` and gets overwritten (measured: 8 frames/s).
At 1:10 (old 1 ms loop vs 100 µs master) nine of ten frames are dropped.

If you change the loop period, change `watchdog_cnt` too — SOES counts
**calls**, not time (`watchdog_cnt = 1000000 / loop_period_us`).

## Status block (`0x24010000`, 32 x UINT32)

Readable over SWD while the board runs; not part of the PDO image.

| Word | Content |
|---|---|
| `st[0]` | magic `0x534F4553` ("SOES") |
| `st[1]` | AL_STATUS, `st[2]` DLSTS, `st[3]` IFCV |
| `st[5]` / `st[6]` | `ESCvar.ALstatus` / `ALerror` |
| `st[15]` | heartbeat, +1 per `ecat_slv()` call (→ measures loop rate) |
| `st[16]` | detected frame edges |
| `st[17]` / `st[18]` / `st[19]` | min / max / avg frame interval (ns) |
| `st[20..31]` | last 12 raw intervals |
| `st[30]` | valid interval samples |
| `st[31]` | firmware tag (`0x4A495435` = "JIT5") |

## Build

Requirements: `arm-none-eabi-gcc`, Nations N32H7x5_EtherCAT 1.5.0 SDK,
SOES core (vendored in `../../third_party/soes/soes`).

```bash
build_soes.cmd
```

If the SDK is elsewhere, set `N32_SDK` to its path.

Output: `soes_port.elf` / `soes_port.hex`.

## Flash

Use your SWD tool. Factory image: `../prebuilt/soes_port.elf` or `.hex`.

## SII

`eeprom.bin` is the SII image; it must match
`../../esi/N32H785EC_EtherCAT_IO.xml`. See `../../esi/README.md`.

## Single-slave loopback

`main_soes.c` writes `DLCTRL = 0x0007CC01` at startup. This closes P1
internally for a single-slave setup (J1 -> PC, J2 open). **Remove it for a
daisy chain.**
