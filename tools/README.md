# Tools

## selftest/

`ecat_master_app.exe` — Windows link tester built from SOEM + two patches.

```
ecat_master_app.exe auto 1000 5 --out 1
```

- `auto`: pick the first Ethernet adapter (Realtek works)
- `1000`: 1 ms cycle
- `5`: 5 seconds
- `--out 1`: write 1 to the first output byte (LED)
- CSV: `data/ecat/link_*.csv`
- `--no-csv`: long-run mode, summary only (2 h would be millions of rows)

`ecat_master_app.exe` also reads ESC `0x0300/0x0301/0x030C/0x030D` at start
and end **while the master is still running**, and prints the delta.

`ecat_counters.py` is the SWD fallback; it reads the same counters when no
master is available.

`slaveinfo_full.exe` — standard SOEM slaveinfo with the same patches, useful
for SII/SM/FMMU inspection.

Requires **Npcap** (https://npcap.com).

## flash/

Portable pyocd flashing. `flash_elf.py` resolves the DFP pack from `--pack`,
`%N32_PACK%`, or `third_party/packs/`. Example-specific scripts are in
`examples/*/host/`.

## SOEM toolchain

`third_party/soem/SOEM/` contains the full SOEM source used by the test
tools, including the Windows OSAL/NIC layer and the Npcap SDK headers/import
libs. This is what makes the test tools rebuildable, not just prebuilt.

One-click rebuild (MSVC x64):

```bat
tools\build_selftest.cmd
```

It produces `tools\selftest\ecat_master_app.exe` and `slaveinfo_full.exe`.

## soem_patch/

Source and build scripts for the two patches:

| Patch | Why |
|---|---|
| `ec_config_patch.c` | SOEM writes `DLCTL=1`, clearing the P1 loopback on a single-slave setup. Preserve `0x0C01` before detection and configuration. |
| `nicdrv_patch.c` | Npcap may deliver our own outgoing frame; drop WKC=0 frames in `ecx_inframe`. |

Build (MSVC x64):

```bat
build_master_app.bat
build_slaveinfo_full.bat
```

## make_identity.py

Change Vendor ID / Product Code / Revision in both ESI and SII:

```bash
python make_identity.py --esi ../esi/N32H785EC_EtherCAT_IO.xml \
  --sii ../esi/N32H785EC_EtherCAT_IO_SII.bin \
  --vendor 0x00000E17 --product 0x4E333248 --rev 1 \
  --outdir build/identity
```

## ecat_link_report.py

Analyze a CSV from `ecat_master_app.exe`:

```bash
python ecat_link_report.py data/ecat/link_*.csv
```

Reports cycles, WKC errors, state changes, jitter percentiles, encoder
monotonicity, and fault-window rows (`sent=0`).

## ecat_mgmt/

Windows host-side management over pyads — identity, SDO read/write, health
monitor. Requires the `ECAT_SVC` PLC agent shipped in `ecat_mgmt/plc/`:
TwinCAT 3.1 serves no CoE over ADS, so the mailbox transaction has to be
issued from a PLC task.

```bash
python ecat_mgmt/ecat_identify.py          # CoE 0x1018
python ecat_mgmt/p03_monitor.py 10 300     # AL/SM/IFCV/LOST_LINK
```

See `ecat_mgmt/README.md` for the TwinCAT import steps and the three
measured pitfalls (`bError` vs `wkc`, SM status semantics, out-of-range
registers).
