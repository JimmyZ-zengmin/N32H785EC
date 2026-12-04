# CAN example: CAN1 <-> CAN2 on-board test

Two classic CAN / CAN FD channels, tested against each other on the board.

## Hardware

| | CAN1 (U9, SN65HVD230) | CAN2 (U10, SN65HVD230) |
|---|---|---|
| TX | PB13 / FDCAN2_TX (AF10) | PH6 / FDCAN7_TX (AF10) |
| RX | PB12 / FDCAN2_RX (AF10) | PH7 / FDCAN7_RX (AF8) |
| A/B | terminal **P1** | terminal **P2** |
| Termination | SW5 closes 120 ohm across H-L | SW6 closes 120 ohm across H-L |
| Peripheral | FDCAN2 `0x40000400`, APB1EN5 bit27 | FDCAN7 `0x400D0800`, APB2EN4 bit23 |

Terminal pinout (per board silkscreen): `1 = H`, `2 = L`, `3 = GND`.

## Wiring

For the on-board bus test, connect the two terminals:

```
P1 H  ─────  P2 H
P1 L  ─────  P2 L
P1 GND─────  P2 GND
```

Close **SW5 and SW6** (120 ohm at both ends of the short bus).

For a single channel with an external adapter, connect P1 or P2 to the
adapter and close only the corresponding termination switch.

## Build and flash

```bat
build_can.cmd
py -3 host\flash_can.py can.elf
```

Read back the test result block with:

```bat
py -3 host\flash_can.py --read
```

The build produces `can.elf` and `can.hex`.

## What the firmware tests

Results are written to the status block at `0x24010000`, so no serial port is
needed:

| Test | Content |
|---|---|
| A | Peripheral alive: CREL version |
| B | Internal loopback, 125k/500k, standard/extended, DLC 0..8 |
| C | On-board bus CAN2 -> CAN1: 125k/250k/500k/1M |
| D | On-board bus CAN1 -> CAN2: 500k/1M |
| E | CAN FD: 500k/2M (no BRS), 500k/5M (BRS) |
| F | Long run: 1M, 5000 frames |
| G | Negative control: peer stopped, error counters must rise |

## Measured results (2026-12-03)

- 30 test items, **0 failures**
- Classic CAN 100k .. 1M
- CAN FD 5M with 64-byte payload
- 1M x 5000 frames, zero lost
- Negative control: TEC = 128 with peer stopped

The FDCAN kernel clock is **not** APB1 (299.7 MHz); measured about
**360.7 MHz**. Bit timing is calculated for that clock. Do not copy the
prescaler from an APB1-based example.

## Notes

- SN65HVD230 is a classic CAN transceiver. CAN FD at 5 Mbps was measured on
  this board, but for a product check the transceiver datasheet and your
  bus length/termination.
- CAN1 and CAN2 share message RAM at `0x30050000`; FDCAN7 starts at word
  offset `0x800`. Do not overlap.
- TXBTO first-index is not always 0; the test code scans the buffer flags.
