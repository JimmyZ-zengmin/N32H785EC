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
- `ecat_slv()` every ~1 ms; `watchdog_cnt = 1000`.
- Watchdog / OP loss -> `safeoutput_override` turns LED off.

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
