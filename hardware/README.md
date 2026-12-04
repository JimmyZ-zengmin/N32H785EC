# Hardware

## Included

| File | Content |
|---|---|
| `gerber/Gerber_PCB3_2026-11-05.zip` | JLC / EasyEDA Gerber export, 4-layer, 2026-11-05 |

The Gerber zip is the fabrication output. It contains copper, mask, silkscreen,
board outline, drill files and JLC's flying-probe data.

## Still to add

| File | Why |
|---|---|
| EasyEDA Pro source project (`.epro`) | editable schematic + PCB |
| `schematic/N32H785EC_EtherCAT_IO.pdf` | review without EasyEDA |
| `bom/N32H785EC_EtherCAT_IO_BOM.csv` | assembly / sourcing |
| `assembly/` | top/bottom assembly drawings |
| `3d/` | STEP model |

Put the source project in `hardware/easyeda/` and the PDF in
`hardware/schematic/`.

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
