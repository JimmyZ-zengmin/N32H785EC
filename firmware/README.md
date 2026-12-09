# Firmware

| Directory | Content |
|---|---|
| `soes_port/` | SOES slave application, board layer, GCC build |
| `prebuilt/soes_port.elf` / `.hex` | factory image |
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

Output: `soes_port.elf` / `soes_port.hex`.

## Application profile

Remote IO, no private protocol:

| Object | Type | PDO | Pin |
|---|---|---|---|
| `0x6000:1` DI | USINT, bit0..3 | TxPDO `0x1A00` | PI3 / PI2 / PI9 / PI10 — H2 pin 17/18/21/22 |
| `0x6000:2` ADC0 | UDINT, low 16 bits | TxPDO `0x1A00` | reserved, reads 0 |
| `0x7000:1` Outputs | USINT, bit0 = LED, bit1..4 = DO | RxPDO `0x1600` | PB2 + PG0 / PG1 / PG9 / PG10 — H2 pin 6/7/69/70 |
| `0x2001:1` FrameCounter | UDINT | SDO only | diagnostics |

- PDO sizes are unchanged from the previous profile: **RxPDO 1 byte, TxPDO 5 bytes**
  (the struct keeps `uint8 + uint32`). This lets a master that still holds the old
  configuration keep the slave in OP.
- DI pins are pull-up inputs: floating reads 1, grounding reads 0.
- DO pins drive 0..3.3 V push-pull, 2 mA.
- All eight pins were checked against the netlist: each net carries only the MCU
  pin and the header pin, no series resistor, no other load, and none of them is
  an ESC pin.
- SM0/SM1: 128 B mailbox, CoE.
- SM2: 1 byte output at `0x1100`.
- SM3: 5 bytes input at `0x1180`.
- Cycle: `ecat_slv()` every 50 us; `watchdog_cnt = 20000` (= 1 s).

## Single-slave loopback

`main_soes.c` writes `DLCTRL = 0x0007CC01` at startup, closing P1 internally.
This is required when only J1 is connected. **Remove this line for a daisy
chain** and rely on the ESC auto-loop.

## Identity

The SII image is in `soes_port/eeprom.bin`. It must match
`../esi/N32H785EC_EtherCAT_IO.xml`. See `../esi/README.md`.
