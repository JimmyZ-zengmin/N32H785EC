# N32H785EC EtherCAT IO Board

A small, open EtherCAT slave board based on the **Nations N32H785EC** MCU
(Cortex-M7, on-chip ESC) and two **YT8512H** PHYs.

This repository contains the firmware, ESI/SII device description, and a
one-click self-test. The goal is simple: **plug it in, import the ESI, and it
works with a standard EtherCAT master.**

---

## Hardware

| Item | Value |
|---|---|
| MCU | N32H785XKB7EC, BGA-265, Cortex-M7 |
| ESC | on-chip, `0x400B0000`, 2 x MII |
| PHY | YT8512H x2, U5 = P0/J1 (addr 2), U6 = P1/J2 (addr 3) |
| Port status | J1 data verified at 1 kHz; J2 link verified at 100 Mbps, chain data pending |
| EEPROM | AT24C32, SII image |
| IO | LED2 (PB2) output, encoder counter input |
| Board size | 100 x 100 mm |

| Top | Angle |
|---|---|
| ![Board top](docs/images/board_top.jpg) | ![Board angle](docs/images/board_angle.jpg) |

Hardware files currently included:

- `hardware/easyeda/N32H785EC_Board_2026-12-04.epro2` — EasyEDA Pro 4.1.60
  source project, hand-tuned revision 2026-12-04.
- `hardware/gerber/Gerber_N32H785EC_6L_2026-12-04.zip` — 6-layer Gerber
  and drill files.
- `hardware/schematic/N32H785EC_SCH_2026-12-04.pdf` — schematic PDF.
- `hardware/bom/N32H785EC_BOM_2026-12-04.xlsx` — BOM.

Still to add: top/bottom assembly drawings and a STEP model.
See `hardware/README.md`.

---

## What is implemented

- EtherCAT slave stack: **SOES 2.x** (GPLv2), running on the on-chip ESC.
- Standard object dictionary:
  - `0x6000 sub1` Button (BOOL)
  - `0x6000 sub2` Encoder (UINT32)
  - `0x7000 sub1` LED (BOOL)
- SM0/SM1: 128 B mailbox, CoE.
- SM2: 1 byte output; SM3: 5 bytes input.
- AL state machine: INIT / PREOP / SAFEOP / OP, error acknowledge.
- Watchdog: master stops -> SAFEOP + ERROR (0x1B), safe output.
- **50 µs application loop** (20 kHz `ecat_slv`); supports master cycles down to 250 µs. Verified: 1000 / 1996 / 3976 frames/s at 1 ms / 500 µs / 250 µs.

## Measured performance

| Metric | Value | Scope |
|---|---|---|
| EtherCAT cycle | 1 kHz, 30k cycles, WKC 0, 0 late | measured, J1 |
| Host cycle jitter | avg 0.2 us, p99 6 us, max 210 us | measured, Windows/Npcap |
| Host round-trip | avg 145 us, p99 363 us | measured, **not** wire latency |
| 2 h soak | **FAIL**: 70 WKC / 7.2 M, host-side; `0x030C` invalid | not a board qualification |
| DC sync accuracy | not tested / not enabled | not claimed |
| J2 data | link 100 Mbps, chain data pending | partial |
| **TwinCAT 3 cycle** | **250 µs / 500 µs / 1 ms verified** — 3976 / 1996 / 1000 frames/s | measured, Realtek NIC |
| **TwinCAT task jitter** | 117 / 197 / 320 µs span at 250 / 500 / 1000 µs (32–47 %) | measured, **this PC only** — see evidence |

2 h soak detail and host-bench attribution:
[`docs/TEST_REPORT.md`](docs/TEST_REPORT.md). It is a FAIL, not a hidden pass.

**DC caveat:** the ESC has DC hardware (`Has DC: 1`), but the ESI declares
`DcOff` and the firmware does not enable SYNC0. There is no DC accuracy number
yet. Details: [`docs/evidence/PERF_TEST_2026-12-04.md`](docs/evidence/PERF_TEST_2026-12-04.md).

---

## Board examples (RS485 / CAN)

The four terminals on the board are covered by two verified examples:

- **RS485** (`examples/rs485/`): P3/P4, dual SP3485EN, measured up to
  18.73 Mbaud.
- **CAN** (`examples/can/`): P1/P2, CAN1/CAN2, classic CAN + FD, 1M x 5000
  frames, negative control.

Each example includes wiring, build/flash steps and measured results.

## Quick start (3 steps)

### 1. Connect

- **J1 -> PC Ethernet port**
- **J2 left open** (single slave; P1 is looped internally by the firmware)
- Power the board; LED1 should be on.

### 2. Run the self-test (Windows)

Install [Npcap](https://npcap.com) first, then double-click:

```
selftest.bat
```

Expected:

```
slave1 name='N32H785EC EtherCAT' man=0x00000000 id=0x4E333248
OP reached
cycles 5000, WKC errors 0
[PASS]
```

### 3. Connect your master

- **TwinCAT 3**: follow [`docs/TWINCAT_QUICKSTART.md`](docs/TWINCAT_QUICKSTART.md) —
  five steps, each with a "you should see" check.
  Short version: copy `esi/N32H785EC_EtherCAT_IO.xml` to
  `C:\TwinCAT\3.1\Config\Io\EtherCAT`, **restart XAE**, scan.
- **CODESYS**: install EtherCAT Master SL, import the ESI, scan.
- **SOEM**: already covered by `selftest.bat`.

Detailed steps: [`docs/QUICKSTART.md`](docs/QUICKSTART.md).

---

## Repository layout

```
firmware/
  soes_port/        SOES slave application + board layer + build script
  prebuilt/         prebuilt firmware (ELF/HEX, factory image)
  esc_io_port/      official ESC_IO board layer port (reference)
esi/
  N32H785EC_EtherCAT_IO.xml       ESI for masters
  N32H785EC_EtherCAT_IO_SII.bin   matching SII EEPROM image
examples/
  rs485/            verified dual RS485 example + wiring + results
  can/              verified CAN1/CAN2 example + wiring + results
fixed_time_ai/      fixed inference-time AI framework on 1MB TCM
                    (framework unnamed; see its README)
  SPEC.md           plugin contract v0.1
  firmware/         runtime, TCM layout, board WCET test
  host/             weight export, real-data selftest, MAT reader
  tests/            selftest report + board WCET measurements
tools/
  selftest/         prebuilt Windows link tester + source
  flash/            portable pyocd ELF flashing
  soem_patch/       SOEM patches (single-slave loopback, WKC filter)
docs/               quick start, TwinCAT guide + evidence, toolchain,
                    compatibility, troubleshooting
hardware/           schematic / PCB / BOM (to be added)
third_party/        vendored SOES (GPLv2) + SOEM (GPLv3, for selftest);
                    Nations SDK not included
```

---

## SOEM master toolchain (for quick testing)

The package includes both the **prebuilt** tools and the **full SOEM source**
needed to rebuild them:

- `third_party/soem/SOEM/` — SOEM core, Windows OSAL/NIC layer, Npcap SDK
  headers/import libs.
- `tools/selftest/ecat_master_app.exe` — scan, OP, cyclic PDO, CSV, fault
  injection.
- `tools/selftest/slaveinfo_full.exe` — standard SII/SM/FMMU dump.
- `tools/build_selftest.cmd` — rebuild both from the vendored source (MSVC
  x64 required).

Users who only want to test the board install **Npcap**, then run
`selftest.bat`. Users who want to modify the master code build it with
`tools\build_selftest.cmd`.

## Board toolchain

Building the firmware/examples needs:

- `arm-none-eabi-gcc` (tested 7.3.1)
- Nations N32H7xx Library 1.2.0 (examples)
- Nations N32H7x5_EtherCAT 1.5.0 (SOES firmware)
- pyocd + Nations DFP 1.2.0 (flashing)

The SDKs/pack are not redistributed. See
[`docs/TOOLCHAIN.md`](docs/TOOLCHAIN.md) for versions, download sources,
directory layout and environment variables. Quick check:

```bat
call tools\env.cmd
py -3 tools\check_toolchain.py
```

## Build firmware

Requirements:

1. `arm-none-eabi-gcc`
2. Nations **N32H7x5_EtherCAT 1.5.0** SDK (not redistributed here).
   Extract to `third_party/Nations.N32H7x5_EtherCAT.1.5.0/` or set `N32_SDK`.
3. SOES core already vendored under `third_party/soes/soes/`.

```bash
cd firmware/soes_port
build_soes.cmd
```

Output: `soes_port.elf` / `soes_port.hex`.

Flash with your SWD tool (the factory image is in `firmware/prebuilt/`).

---

## Device identity (important)

The current ESI/SII uses a **development identity**:

```
Vendor ID    : 0x00000000   (placeholder, not an assigned ETG ID)
Product Code : 0x4E333248
Revision     : 0x00000001
Name         : N32H785EC EtherCAT
```

Before selling or claiming conformance, replace it with your own
**ETG Vendor ID** and regenerate **both** ESI and SII from the same profile.
See [`esi/README.md`](esi/README.md).

---

## Compatibility

| Master | Status | Notes |
|---|---|---|
| SOEM (Windows) | **verified** | Realtek NIC, Npcap, 1 kHz, WKC 0 |
| **TwinCAT 3.1** | **verified** | Realtek NIC works; 1 ms / 500 µs / 250 µs measured. Step-by-step: [`docs/TWINCAT_QUICKSTART.md`](docs/TWINCAT_QUICKSTART.md) |
| CODESYS Control Win | expected, not verified here | EtherCAT Master SL; Intel NIC recommended |
| IgH (Linux) | expected, not verified here | PREEMPT_RT |

Do not read "expected" as "supported". See
[`docs/COMPATIBILITY.md`](docs/COMPATIBILITY.md).

---

## Fixed inference-time AI framework (`fixed_time_ai/`)

The N32H785EC has 1 MB of TCM. `fixed_time_ai/` is a platform for running
third-party models with a **measurable, bounded inference time** — not a
single model. The framework is unnamed; the directory name is a working name.

- `SPEC.md` defines the plugin contract: 128-float input, N-class logits,
  fixed-loop inference, no dynamic allocation, weights in DTCM, code in ITCM.
- `firmware/ft_runtime.c` runs fixed ticks and records DWT cycle statistics
  (min / max / spread / overrun).
- `host/ft_export.py` exports trained weights to C arrays (DTCM section) with
  a 2 ppm round-trip check.
- `host/ft_selftest.py` runs a real-data (Ottawa bearing) pipeline check.
- `tests/BOARD_WCET.md` records on-board measurements: 4096 ticks,
  max 2369 cycles, spread 15 cycles (0.63%). S3 is marked **PARTIAL**,
  not PASS — the remaining jitter source is not yet located.

Hour-of-truth facts, stated plainly:

- DTCM access cycles are fixed on this board; ITCM used for data is not
  (255/256 rounds differed). The layout rule follows that measurement.
- The DWT clock frequency must be calibrated per clock tree
  (`ft_runtime_set_dwt_mhz()`); 200 MHz is one measured point, not a constant.
- The selftest does **not** claim order-domain beats time-domain — the
  available Ottawa export has no encoder channel, so no true order
  resampling was done. See `fixed_time_ai/tests/selftest_report.md`.

Licensing note: the AI framework has its OWN license. See
`fixed_time_ai/LICENSE` and the License section below.

---

## License

**Project firmware, hardware design files and documentation: MIT.** See
[`LICENSE`](LICENSE). You can use, modify and redistribute them, including in
commercial products, as long as the copyright notice and permission notice are
retained.

**The `fixed_time_ai/` framework is NOT under MIT.** It has its own
attribution-required license: [`fixed_time_ai/LICENSE`](fixed_time_ai/LICENSE).
You may use it commercially, including in closed-source products, but you MUST
attribute JimmyZ-zengmin and link this repository in your product documentation
or About material. Removing the attribution is not permitted. Board hardware
and EtherCAT firmware stay MIT; only the AI framework is affected.

If you use this board or design in a product, please keep the attribution and
cite the repository — see [`CITATION.cff`](CITATION.cff).

Third-party components keep their own licenses:

- **SOES** is GPLv2 with a linking exception: `third_party/soes/LICENSE`.
  If you distribute a product that links SOES, comply with that license.
- **SOEM** (used by the Windows self-test tools) is GPLv3: `third_party/soem/`.
  If you redistribute the binaries, comply with GPLv3.
- EtherCAT is a registered trademark of Beckhoff Automation GmbH & Co. KG.

No warranty; this is a development board, not a certified industrial product.

---

## Status / roadmap

- [x] SOES slave, ESI/SII, selftest, 1 kHz cyclic data
- [x] Watchdog + safe output + recovery
- [x] TwinCAT 3.1 verified (Realtek NIC, 250 µs floor) — see `docs/EVIDENCE_TWINCAT.md`
- [ ] DC SYNC0 support
- [ ] Multi-slave daisy chain (remove single-slave loopback patch)
- [x] Hardware design files (EasyEDA source, Gerber, schematic, BOM)
- [x] Fixed-inference-time AI framework on the 1MB TCM (unnamed, v0.1, see `fixed_time_ai/`)
