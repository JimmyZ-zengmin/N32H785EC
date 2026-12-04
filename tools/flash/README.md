# Flashing

## Generic ELF

```bat
py -3 tools\flash\flash_elf.py firmware\prebuilt\soes_port.elf
```

Pack resolution order:

1. `--pack <path>`
2. `%N32_PACK%`
3. `third_party\packs\Nationstech.N32H7xx_DFP.1.2.0.pack`

No absolute author paths. If the pack is missing, download
`Nationstech.N32H7xx_DFP.1.2.0.pack` and put it in `third_party\packs\`.

## Example-specific scripts

- `examples/rs485/host/flash_uart.py` — flash + read RS485 status block
- `examples/can/host/flash_can.py` — flash + read CAN test matrix

Both read `N32_PACK` first, then the same `third_party\packs` path.

## Probe

The scripts use pyocd with `target_override=n32h785xib7ec` and try
`attach`, `under-reset`, `pre-reset` in that order. Tested with pyocd 0.44.1.

If SWD fails at 100 kHz, check:

- board powered (5 V)
- SWDIO/SWCLK/GND connected (H3)
- no other debugger holding the target
