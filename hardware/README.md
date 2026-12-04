# Hardware

## Included

| File | Content |
|---|---|
| `easyeda/N32H785EC_Board_2026-12-04.epro2` | EasyEDA Pro 4.1.60 source project, hand-tuned revision 2026-12-04 |

Project metadata: title `开发板001`, editor `4.1.60`, note `手工精修版本`.
The `.epro2` is a zip container with `project2.json`, the `.epru` design and
the embedded images. Open it with EasyEDA Pro 4.1.60 or newer.

The **old 2026-11-05 Gerber was removed** — it does not match this revision.

## Still to add

| File | Why |
|---|---|
| `gerber/` | export Gerber **from the 2026-12-04 project** |
| `schematic/N32H785EC_EtherCAT_IO.pdf` | review without EasyEDA |
| `bom/N32H785EC_EtherCAT_IO_BOM.csv` | assembly / sourcing |
| `assembly/` | top/bottom assembly drawings |
| `3d/` | STEP model |

Put the schematic PDF in `hardware/schematic/`, BOM in `hardware/bom/`.

## Board facts for reviewers

- MCU: N32H785XKB7EC, BGA-265, Cortex-M7
- ESC: on-chip, 2 x MII
- PHY: YT8512H x2 (U5 -> J1/P0 addr 2, U6 -> J2/P1 addr 3)
- SII EEPROM: AT24C32 (PE5/PE6, ESC EEPROM master)
- Debug: 10-pin SWD header (H3), USART1 on PA9/PA10
- Power: 5 V -> 3.3 V (TMI3411)
- Terminals: P1 = CAN1, P2 = CAN2, P3 = RS485-2, P4 = RS485-1
- LEDs: LED1 red (PE15), LED2 green (PB2, active low)
- Switches: SW5/SW6 = 120 ohm CAN termination, SW3 = BOOT0, SW4 = NRST

## Photos

- `docs/images/board_top.jpg`
- `docs/images/board_angle.jpg`

## License

Add the open-hardware license you choose (CERN-OHL-S/W, TAPR, etc.) here.
