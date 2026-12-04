# Examples / experience packages

Two verified board-level examples. Each has hardware wiring, build/flash
steps, test method and measured results — not just source code.

| Example | Hardware | What it proves |
|---|---|---|
| [`rs485/`](rs485/README.md) | 2 x SP3485EN, terminals P3/P4 | dual-channel RS485 up to 18.73 Mbaud |
| [`can/`](can/README.md) | 2 x SN65HVD230, terminals P1/P2 | classic CAN + CAN FD, 1M x 5000 frames, watchdog/negative control |

## Common build requirements

- `arm-none-eabi-gcc`
- Nations N32H7xx_Library 1.2.0 (not included; set `N32_SDK`)

Both examples use the same board startup/linker files in their `src/`
directory, so they build standalone.

## Common flash requirements

- pyocd + Nations N32H7xx DFP pack
- or any SWD programmer that accepts ELF/HEX

## A note on "experience package"

The code is the exact firmware used for the measurements in
[`docs/evidence/EVIDENCE_RS485.md`](../docs/evidence/EVIDENCE_RS485.md) and
[`docs/evidence/EVIDENCE_CAN.md`](../docs/evidence/EVIDENCE_CAN.md). The extra
commands (NN/ordcls in RS485, FD modes in CAN) are part of that test image;
you can strip them, but then you are no longer running the measured binary.
