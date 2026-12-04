# Quick start: connect to a master

Board: N32H785EC EtherCAT IO
Firmware: factory image in `firmware/prebuilt/soes_port.elf` (or `.hex`)
ESI: `esi/N32H785EC_EtherCAT_IO.xml`
SII: `esi/N32H785EC_EtherCAT_IO_SII.bin` (already programmed on the board)

---

## 0. Wiring

```
PC Ethernet  ──────  J1 (P0)
                     J2 (P1)  left open
```

Single slave: P1 is looped internally by the firmware. Do **not** connect J2
to anything when using the board alone.

Power on. LED1 (red) should be on. LED2 (green) is the process-data output.

---

## 1. Self-test first (recommended)

Install [Npcap](https://npcap.com) on Windows, then double-click:

```
selftest.bat
```

It auto-selects the Ethernet adapter and runs 5 s at 1 kHz. A passing board
prints:

```
slave1 name='N32H785EC EtherCAT' man=0x00000000 id=0x4E333248
OP reached
cycles         : 5000
WKC errors     : 0
[PASS]
```

If it fails, see `TROUBLESHOOTING.md` before trying a PLC master.

---

## 2. TwinCAT 3

TwinCAT is the industry reference master. The engineering IDE is free;
the runtime has a renewable 7-day trial.

### Requirements

- TwinCAT 3 XAE (Windows)
- **Intel Ethernet NIC** (I210 / I219 / I350 / 82574L ...).
  Realtek is not officially supported. Use a dedicated NIC, not Wi-Fi/USB.

### Steps

1. Install TwinCAT 3 XAE and reboot.
2. Copy `esi/N32H785EC_EtherCAT_IO.xml` to:
   ```
   C:\TwinCAT\3.1\Config\Io\EtherCAT\
   ```
   Restart TwinCAT XAE.
3. Connect J1 to the Intel NIC.
4. In TwinCAT: `I/O` -> `Devices` -> right-click -> **Scan Devices**.
5. Select the Intel adapter (it must be marked compatible).
6. TwinCAT finds `N32H785EC EtherCAT IO Board`.
   Right-click -> **Add to project** (or drag into the tree).
7. Expand the Box:
   - `Outputs` -> LED (1 byte)
   - `Inputs` -> Button (1 byte) + Encoder (4 bytes)
8. Set the EtherCAT master to **OP** (or let TwinCAT do it on activation).
9. Write `1` to the LED output -> LED2 lights.
   The Encoder input should increase continuously.

If the scan finds nothing, check the NIC first, then J2 is open, then the SII
image.

---

## 3. CODESYS

CODESYS is common on third-party and Chinese controllers.

### Requirements

- CODESYS Development System (free)
- CODESYS Control Win runtime
- **CODESYS EtherCAT Master SL** (paid add-on, ~€150/device; demo available)
- Intel NIC recommended

### Steps

1. Install CODESYS Development System and Control Win.
2. Install `CODESYS EtherCAT Master SL` from the CODESYS Store.
3. In CODESYS: `Tools` -> `Device Repository` -> **Install** ->
   select `esi/N32H785EC_EtherCAT_IO.xml`.
4. Add an **EtherCAT Master** to the device tree.
5. Select the Ethernet adapter (Intel recommended).
6. Right-click the master -> **Scan for Devices**.
7. Add `N32H785EC EtherCAT IO Board`.
8. Map the PDOs:
   - RxPDO 0x1600: LED (1 byte)
   - TxPDO 0x1A00: Button (1 byte) + Encoder (4 bytes)
9. Login, start, set OP.
10. Write the LED output, read the encoder.

---

## 4. SOEM (free, no IDE)

Already wrapped by `selftest.bat`. Manual form:

```bat
tools\selftest\ecat_master_app.exe auto 1000 5 --out 1
```

- `auto` selects the first Ethernet adapter (Realtek works).
- `1000` = 1 ms cycle, `5` = 5 seconds.
- `--out 1` writes 1 to the LED output.
- CSV is written to `data/ecat/`.

To run a longer test:

```bat
tools\selftest\ecat_master_app.exe auto 1000 60 --out 1
python tools\ecat_link_report.py data\ecat\link_*.csv
```

---

## 5. Expected identity

| Field | Value |
|---|---|
| Vendor ID | `0x00000000` (development placeholder) |
| Product Code | `0x4E333248` |
| Revision | `0x00000001` |
| Name | `N32H785EC EtherCAT` |
| RxPDO | `0x1600`, 1 byte (0x7000:1 LED) |
| TxPDO | `0x1A00`, 5 bytes (0x6000:1 Button, 0x6000:2 Encoder) |
| Mailbox | SM0 0x1000 / SM1 0x1080, 128 B, CoE |

The vendor ID is a placeholder. Replace it with your ETG Vendor ID before
production; see `esi/README.md`.
