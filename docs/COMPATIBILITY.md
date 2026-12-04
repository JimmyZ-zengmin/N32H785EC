# Compatibility matrix

**Do not read "expected" as "supported".** Only rows marked `verified` have
been measured on this board.

| Master | Status | Environment | Notes |
|---|---|---|---|
| SOEM 2.x (Windows) | **verified** | Win 11, Realtek PCIe GbE, Npcap | 1 kHz, 5000 cycles, WKC 0 |
| TwinCAT 3 XAE | expected, not verified | needs Intel NIC | ESI is standard ETG.2000; trial runtime |
| CODESYS Control Win + EtherCAT Master SL | expected, not verified | Intel NIC recommended | standard ESI/PDO |
| IgH EtherCAT Master | expected, not verified | Linux PREEMPT_RT | needs NIC binding |
| Zmotion / Leadshine / Googol motion controllers | expected, not verified | vendor controller | standard ESI/PDO; borrow a unit to test |
| Omron / Delta / Beckhoff controllers | expected, not verified | vendor controller | standard ESI/PDO |

## What "verified" means here

For SOEM:

- SII read: Vendor `0x00000000`, Product `0x4E333248`
- AL: INIT -> PREOP -> SAFEOP -> OP
- PDO: 1 byte out / 5 bytes in, 1000 cycles, WKC = 0
- Watchdog: master stops 3 s -> `0x14 / 0x1B`, recovery to OP
- Cycle: 1 ms; jitter avg < 1 us, max < 1 ms (Windows, non-RT)

## How to add a row

Record:

- master name and exact version
- OS and build
- NIC model
- cycle time
- result: SII / PREOP / SAFEOP / OP / PDO / WKC
- date and tester

Keep the raw CSV and a screenshot of the master's slave tree in `docs/evidence/`.

## Known limitations

- Vendor ID is a development placeholder (`0x00000000`). Masters may show a
  warning or group it under "unknown vendor". Replace with an ETG Vendor ID
  before release.
- Single-slave loopback: the firmware closes P1 internally. Do not use this
  image in a daisy chain; see `firmware/README.md`.
- No DC SYNC0 yet. Masters that require DC for OP will need extra work.
- TwinCAT/CODESYS need an Intel NIC; Realtek is not a valid verification
  platform for them.
