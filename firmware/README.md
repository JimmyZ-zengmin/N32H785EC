# Firmware

| Directory | Content |
|---|---|
| `soes_port/` | SOES slave application, board layer, GCC build |
| `prebuilt/soes_port.bin` | factory image (flash at `0x08000000`) |
| `esc_io_port/` | official ESC_IO board layer port (reference, no SSC stack) |

## Build

Requirements:

- `arm-none-eabi-gcc`
- Nations N32H7x5_EtherCAT 1.5.0 SDK (not included)
- SOES core (vendored in `../third_party/soes/soes`)

```bash
cd soes_port
build_soes.cmd
```

If the SDK is not at `../../third_party/Nations.N32H7x5_EtherCAT.1.5.0`,
set `N32_SDK` to its path.

Output: `soes_port.elf` / `soes_port.bin`.

## Application profile

Standard remote IO, no private protocol:

| Object | Type | PDO |
|---|---|---|
| `0x6000:1` Button | BOOL | TxPDO `0x1A00` |
| `0x6000:2` Encoder | UINT32 | TxPDO `0x1A00` |
| `0x7000:1` LED | BOOL | RxPDO `0x1600` |

- SM0/SM1: 128 B mailbox, CoE.
- SM2: 1 byte output at `0x1100`.
- SM3: 5 bytes input at `0x1180`.
- Cycle: `ecat_slv()` every ~1 ms; `watchdog_cnt = 1000`.

## Single-slave loopback

`main_soes.c` writes `DLCTRL = 0x0007CC01` at startup, closing P1 internally.
This is required when only J1 is connected. **Remove this line for a daisy
chain** and rely on the ESC auto-loop.

## Identity

The SII image is in `soes_port/eeprom.bin`. It must match
`../esi/N32H785EC_EtherCAT_IO.xml`. See `../esi/README.md`.
