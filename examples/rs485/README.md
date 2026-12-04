# RS485 example: dual-channel loopback

Two RS485 transceivers on the board, both verified up to the USART limit.

## Hardware

| | U11 (SP3485EN) | U12 (SP3485EN) |
|---|---|---|
| RO | PD9 / USART3_RX (AF5) | PB15 / USART1_RX (AF9) |
| DI | PD8 / USART3_TX (AF6) | PB14 / USART1_TX (AF9) |
| RE#/DE | PD12 (GPIO, high = transmit) | PD11 (GPIO, high = transmit) |
| A/B | terminal **P4** | terminal **P3** |
| USART | `0x4000CC00`, APB1EN3 bit23 | `0x4000C400`, APB1EN3 bit31 |

Both USARTs are on APB1 (299.7 MHz measured), so the same baud divisor gives
the same baud rate.

## Wiring

### A. Board-internal loopback (what the evidence used)

Short the two terminals pin-to-pin:

```
P4 A  ─────  P3 A
P4 B  ─────  P3 B
P4 GND─────  P3 GND
```

U12 transmits, U11 receives. The link never leaves the board, so the measured
limit is the SP3485 + USART, not the USB-UART bridge.

### B. PC test with a USB-RS485 adapter

```
PC USB-RS485 A/B/GND  ─────  P4 A/B/GND
```

Use 115200 8N1, no flow control. Send `PING` followed by CR or LF.

## Build and flash

```bat
build_rs485.cmd 3
py -3 host\flash_uart.py uart3.elf
```

`3` = dual loop (U11 + U12). `1` = U11 only, `2` = U12 only.

The build produces `uart3.elf` and `uart3.hex`. Use the ELF with pyocd, or the
HEX with any SWD programmer.

## Serial commands

| Command | Meaning |
|---|---|
| `PING` | replies `PONG` |
| `INFO` | clock / APB1 / pin summary |
| `PINS` | read back PMODE/AF/DE of the four pins |
| `LOOP [n] [baud]` | one internal loopback run |
| `SWEEP` | baud sweep 115200 .. 12 Mbps |

## Measured results (2026-12-03)

Firmware `uart.c` with `CHANNEL=3`, 2000 bytes x 3 rounds per rate:

| Target | Measured | Result |
|---|---|---|
| 115200 | 0.115 Mbps | 2000/2000 OK |
| 921600 | 0.921 Mbps | 2000/2000 OK |
| 2 Mbps | 1.996 Mbps | 2000/2000 OK |
| 3 Mbps | 2.994 Mbps | 2000/2000 OK |
| 6 Mbps | 5.987 Mbps | 2000/2000 OK |
| 12 Mbps | 11.972 Mbps | 2000/2000 OK |
| 18 Mbps | 17.606 Mbps | 2000/2000 OK |
| **18.73 Mbps** | **18.705 Mbps** | **2000/2000 OK** |

Pass criteria for every rate:

1. `got == sent`
2. `bad == 0` (pattern `p(i) = (37*i + 11) & 0xFF`)
3. `OE/FE/NE/PE == 0`

18.73 Mbaud is the hard limit: APB1 299.70 MHz / 16 = 18.73 Mbaud.

## Notes

- `uart.c` also contains NN/ordcls commands used by another experiment. They
  are unrelated to RS485 and can be ignored; `ordcls.c` is included only to
  keep the original tested image buildable.
- DE/RE are driven by GPIO; the firmware switches direction around each frame.
  If you port this to interrupt/DMA, keep the DE timing.
