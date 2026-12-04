# Self-test tools (SOEM)

Two Windows executables built from the vendored SOEM source:

| Tool | Purpose |
|---|---|
| `ecat_master_app.exe` | scan, configure, OP, cyclic PDO, CSV, fault injection |
| `slaveinfo_full.exe` | standard SOEM slaveinfo (SII / SM / FMMU dump) |

## Runtime requirement

Install **Npcap** (WinPcap API compatible): https://npcap.com

No other DLL is required.

## Run

From the repository root:

```bat
selftest.bat
```

or manually:

```bat
tools\selftest\ecat_master_app.exe auto 1000 5 --out 1
```

`auto` picks the first usable Ethernet adapter. Realtek works for this tool.
TwinCAT/CODESYS are different: they require an Intel NIC.

## Build from source

Requirements:

- Visual Studio 2022 (MSVC x64)
- Npcap SDK headers/libs: already vendored under
  `third_party/soem/SOEM/oshw/win32/wpcap/`

```bat
tools\build_selftest.cmd
```

It compiles:

- vendored SOEM core (`third_party/soem/SOEM/src`)
- Windows OSAL / NIC driver (`osal/win32`, `oshw/win32`)
- our two patches (`ec_config_patch.c`, `nicdrv_patch.c`)
- `ecat_master_app.c` / `slaveinfo.c`

The scripts set the default VS2022/MSVC paths. If your compiler is elsewhere,
edit `VCTOOLS` / `SDKINC` / `SDKLIB` at the top of the build scripts.

## Patches (why the stock SOEM fails on this board)

1. **`ec_config_patch.c`** — stock SOEM writes `DLCTL=1`, which clears the P1
   loopback. A single board with only J1 connected then has no return path.
   The patch preserves `0x0C01` before detection and configuration.
2. **`nicdrv_patch.c`** — Npcap may deliver our own outgoing frame; `ecx_inframe`
   would treat it as a response (WKC=0). The patch drops WKC=0 frames.

Both are documented in `tools/README.md` and the top-level README.
