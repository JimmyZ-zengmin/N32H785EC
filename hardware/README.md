# Hardware

Placeholder — add the board design files here before publishing.

Suggested layout:

```
hardware/
  schematic/N32H785EC_EtherCAT_IO.pdf
  pcb/N32H785EC_EtherCAT_IO.kicad_pcb   (or Altium/LCEDA source)
  gerber/
  bom/N32H785EC_EtherCAT_IO_BOM.csv
  pdf/assembly.pdf
```

Key facts for reviewers:

- MCU: N32H785XKB7EC, BGA-265
- ESC: on-chip, 2 x MII
- PHY: YT8512H x2 (U5 -> J1/P0, U6 -> J2/P1), PHY addresses 2/3
- SII EEPROM: AT24C32 (PE5/PE6, ESC EEPROM master)
- Debug: 10-pin SWD header (H3), USART1 on PA9/PA10
- Power: 5 V -> 3.3 V (TMI3411)

Add the open-hardware license you choose (CERN-OHL-S/W, TAPR, etc.) here.
