# Troubleshooting

## `selftest.bat` says "ecx_init failed"

1. Npcap not installed -> install from https://npcap.com, reboot.
2. No Ethernet adapter with a link -> plug J1 into the PC, check LED on the
   RJ45.
3. Another program is using the adapter (TwinCAT, Wireshark capture, VPN) ->
   close it.
4. Try an explicit interface:
   `tools\selftest\ecat_master_app.exe "\Device\NPF_{...}" 1000 5 --out 1`

## "no slaves found"

1. **J2 must be open** when using the board alone. The firmware closes P1
   internally.
2. Board not powered / firmware not running (LED1 off).
3. SII not loaded: run `eepromtool -i` or re-flash
   `esi/N32H785EC_EtherCAT_IO_SII.bin`.
4. ESI/SII mismatch: vendor/product in ESI must match SII.
5. Wrong NIC: use the adapter connected to J1.

## TwinCAT does not list the adapter as compatible

TwinCAT supports specific Intel chips only. Use I210 / I219 / I350 / 82574L.
Realtek, USB and Wi-Fi adapters are not supported for EtherCAT.

## TwinCAT scans but shows "unknown device"

- ESI not copied to `C:\TwinCAT\3.1\Config\Io\EtherCAT`, or XAE not restarted.
- Vendor/product in ESI does not match SII. Check with `slaveinfo`:
  `man=0x00000000 id=0x4E333248`.

## PREOP fails / AL code 0x0016 (invalid mailbox)

- SII SM0/SM1 section wrong, or EEPROM not loaded.
- Re-flash the SII image from this release, then power-cycle the board.

## SAFEOP fails / AL code 0x0017 (invalid SM configuration)

- Master PDO mapping does not match the ESI (1 byte out, 5 bytes in).
- Check SM2 = 0x1100, SM3 = 0x1180 in the master.

## OP fails / AL code 0x001B (watchdog)

- Master is not sending process data every cycle.
- Cycle too slow relative to the slave watchdog (default 1000 calls at ~1 ms).
- In TwinCAT, enable the EtherCAT master and let it run; in SOEM, call
  `ecx_send_processdata` every cycle.

## WKC errors

- Cable / connector / PHY link.
- NIC not dedicated (Windows background traffic).
- Cycle too fast for the PC (try 2 ms).
- Another master is on the same adapter.

## LED2 does not react

- Output PDO not mapped or not in OP.
- LED2 is active low: writing 1 lights it.
- Check `0x7000:1` is mapped to RxPDO `0x1600` (1 byte).

## Board resets / no heartbeat

- Power supply: 5 V, enough current.
- SWD still attached and halted? Release the debugger.
- Re-flash the prebuilt image from `firmware/prebuilt/`.
