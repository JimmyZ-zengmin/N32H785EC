# Toolchain

Two different toolchains are involved. Do not mix them up:

1. **Board firmware toolchain** — builds `firmware/` and `examples/`.
2. **Master test toolchain** — builds the Windows SOEM tools in `tools/`.

End users who only run the prebuilt firmware/self-test do **not** need either.

---

## 1. Board firmware toolchain

| Component | Tested version | Purpose | Where to get it |
|---|---|---|---|
| `arm-none-eabi-gcc` | 7.3.1 (GNU Tools for STM32 7-2018-q2-update) | compile firmware | bundled with STM32CubeIDE 1.5.1, or xPack GNU Arm Embedded GCC |
| Nations N32H7xx Library | 1.2.0 | CMSIS device + std periph (GPIO/RCC/PWR/USART/FDCAN) | Nations / FAE package |
| Nations N32H7x5 EtherCAT SDK | 1.5.0 | `eschw/n32h7x5ec_esc.c` for the SOES build | Nations / FAE package |
| Python | 3.9+ | flashing / test scripts | python.org |
| pyocd | 0.44.1 | SWD flash and status readback | `pip install pyocd` |
| Nations DFP pack | 1.2.0 | flash algorithm + device description for pyocd | Nations / Keil pack |
| Npcap | current | only for the SOEM self-test | https://npcap.com |

Newer GCC versions usually work, but 7.3.1 is the version used for the
measurements in `docs/evidence/`.

### Expected directory layout

```
third_party/
  Nations.N32H7xx_Library.1.2.0/
  Nations.N32H7x5_EtherCAT.1.5.0/
  packs/
    Nationstech.N32H7xx_DFP.1.2.0.pack
```

The SDKs and the DFP pack are **not redistributed** in this repository.

### Environment variables

Copy `tools/env.example.cmd` to `tools/env.cmd` and edit the paths:

```bat
set GCCBIN=C:\ST\STM32CubeIDE_1.5.1\...\tools\bin
set N32_SDK=C:\path\to\Nations.N32H7x5_EtherCAT.1.5.0
set N32_LIB=C:\path\to\Nations.N32H7xx_Library.1.2.0
set N32_PACK=C:\path\to\Nationstech.N32H7xx_DFP.1.2.0.pack
```

Then in a new shell:

```bat
call tools\env.cmd
```

`build_soes.cmd` uses `%N32_SDK%`; `build_rs485.cmd` / `build_can.cmd` use
`%N32_LIB%` (N32H7xx Library 1.2.0). If you keep both SDKs in `third_party/`,
the defaults work without `env.cmd`.

### Verify

```bat
call tools\env.cmd
arm-none-eabi-gcc --version
py -3 -m pyocd --version
py -3 tools\check_toolchain.py
```

`check_toolchain.py` checks:

- GCC on `PATH` (or `%GCCBIN%`)
- pyocd import
- `%N32_SDK%` (EtherCAT SDK)
- `%N32_LIB%` (N32H7xx Library, examples)
- `%N32_PACK%`
- optional `cl` for the master tools

### Build

```bat
cd firmware\soes_port
build_soes.cmd

cd ..\..\examples\rs485
build_rs485.cmd 3

cd ..\can
build_can.cmd
```

### Flash

```bat
py -3 tools\flash\flash_elf.py firmware\prebuilt\soes_port.elf
py -3 examples\rs485\host\flash_uart.py examples\rs485\uart3.elf
py -3 examples\can\host\flash_can.py examples\can\can.elf
```

The flash scripts read the DFP pack from `%N32_PACK%`, then from
`third_party/packs/`, then from the current directory. No absolute author
paths.

---

## 2. Master test toolchain (Windows)

| Component | Tested version | Purpose |
|---|---|---|
| Visual Studio 2022 (MSVC x64) | 14.39 | build `ecat_master_app.exe` / `slaveinfo` |
| SOEM | vendored in `third_party/soem/SOEM` | EtherCAT master library |
| Npcap SDK | vendored headers/import libs under `oshw/win32/wpcap` | raw Ethernet send/receive |
| Npcap runtime | current | required to run the tools |

Build:

```bat
tools\build_selftest.cmd
```

If MSVC is not in the default location, edit `VCTOOLS` / `SDKINC` / `SDKLIB`
at the top of `tools/build_master_app.bat` and
`tools/build_slaveinfo_full.bat`.

Run:

```bat
selftest.bat
```

---

## 3. Optional IDE

The firmware is plain GCC + startup/linker scripts, so any of these work:

- **VS Code + Cortex-Debug** (recommended; uses the same pyocd/pack)
- **STM32CubeIDE** (only as a GCC source; the project is not a `.cproject`)
- **CLion** with the GCC toolchain
- **J-Link** instead of pyocd for flashing

There is no vendor IDE project file on purpose: the build is two batch files
and a linker script, which is easier to audit and to reproduce.
