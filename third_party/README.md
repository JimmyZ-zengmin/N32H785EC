# Third-party components

## Vendored

- `soes/` — SOES EtherCAT slave stack, GPLv2 with linking exception.
  Upstream: https://github.com/rt-labs/SOES
  Only the core stack is vendored; the board HAL is in `firmware/soes_port/`.

## Not vendored

- **Nations N32H7x5_EtherCAT 1.5.0 SDK** — vendor SDK, not redistributed here.
  Download it from Nations (or the FAE package) and either:
  - extract to `third_party/Nations.N32H7x5_EtherCAT.1.5.0/`, or
  - set `N32_SDK` to its path before building.

  Needed parts: CMSIS device headers, `n32h7xx_std_periph_driver` sources
  (GPIO/RCC/PWR/misc), and `eschw/n32h7x5ec_esc.c`.

- **SOEM** — used only by the Windows self-test tool, GPLv3 + commercial
  dual license. Source and patches are in `tools/`; the prebuilt exe is a
  convenience. Upstream: https://github.com/OpenEtherCATsociety/SOEM

## Licensing note

The firmware links SOES; the combined work is GPLv2. If you need a
closed-source product, buy a commercial SOES license from rt-labs.

The self-test tool links SOEM (GPLv3). If you redistribute the binary,
provide the corresponding source (it is in `tools/`) or buy a commercial
SOEM license.
