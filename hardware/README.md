# Hardware

## Included

| File | Content |
|---|---|
| `easyeda/N32H785EC_Board_2026-12-04.epro2` | EasyEDA Pro 4.1.60 source project, hand-tuned revision 2026-12-04 |
| `gerber/Gerber_N32H785EC_6L_2026-12-04.zip` | 6-layer Gerber + drill, exported 2026-12-04 |
| `schematic/N32H785EC_SCH_2026-12-04.pdf` | schematic PDF, all pages |
| `bom/N32H785EC_BOM_2026-12-04.xlsx` | BOM, board `Board1` / N32H785EC 265BGA |

Project metadata: title `开发板001`, editor `4.1.60`, note `手工精修版本`.
The `.epro2` is a zip container with `project2.json`, the `.epru` design and
the embedded images. Open it with EasyEDA Pro 4.1.60 or newer.

Gerber layer set:

```
Top / Bottom
Inner1..Inner4      -> 6 layers total
Top/Bottom mask, paste, silkscreen, document
Board outline + PTH/NPTH/via drill
```

The **old 2026-11-05 Gerber was removed** — it does not match this revision.

## Still to add

| File | Why |
|---|---|
| `assembly/N32H785EC_ASSY_TOP_2026-12-04.pdf` | top assembly drawing |
| `assembly/N32H785EC_ASSY_BOTTOM_2026-12-04.pdf` | bottom assembly drawing |
| `3d/` | STEP model |

The assembly PDFs are not in the schematic or Gerber zip; export them
separately from the PCB editor.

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

MIT, same as the repository (see root `LICENSE`). You can use and modify the
hardware design files, including commercially, as long as the copyright and
permission notice are retained. Attribution/citation is appreciated.
