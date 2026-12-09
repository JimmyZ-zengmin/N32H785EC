# ESI / SII

| File | Purpose |
|---|---|
| `N32H785EC_EtherCAT_IO.xml` | ESI (ETG.2000), imported by TwinCAT / CODESYS |
| `N32H785EC_EtherCAT_IO_SII.bin` | SII (ETG.2010), 2 KiB EEPROM image |

Current identity (development placeholder):

```
Vendor ID    : 0x00000000
Product Code : 0x4E333248
Revision     : 0x00000001
Name         : N32H785EC EtherCAT
```

**Three places carry the identity, and they must all agree:**

| Where | Changed by |
|---|---|
| ESI (`*.xml`) | `tools/make_identity.py` |
| SII (`*_SII.bin`, then flash to EEPROM) | `tools/make_identity.py` |
| Object dictionary `0x1018` | **firmware `firmware/soes_port/objectlist.c`, array `SDO1018[]`** |

`make_identity.py` only touches the first two. Until 2026-12-09 the object
dictionary still carried the SSC demo defaults (`0x1337` / `0x12783456`), which
went unnoticed because TwinCAT matches slaves on the SII and never reads
`0x1018`.

After any identity change, run:

```bash
python tools/ecat_mgmt/p11_identity_check.py
```

It reads all three sources and exits non-zero if any field disagrees.

## Why Vendor ID 0

`0x00000000` is a placeholder, not an assigned ETG Vendor ID. It is fine for
development and for this open-source board, but before selling the product:

1. Join the EtherCAT Technology Group (membership is free).
2. Request your Vendor ID (free for members).
3. Regenerate ESI + SII with your ID.

## Regenerate identity

```bash
python tools/make_identity.py \
  --esi esi/N32H785EC_EtherCAT_IO.xml \
  --sii esi/N32H785EC_EtherCAT_IO_SII.bin \
  --vendor 0x00000E17 --product 0x4E333248 --rev 1 \
  --outdir build/identity
```

The script patches:

- SII words 8..13 (vendor / product / revision)
- SII checksum word 7
- ESI `<Id>`, `ProductCode`, `RevisionNo`

It does **not** change the product name strings; edit the XML `<Name>` and the
SII strings if needed.

## Validate

1. Flash the new SII with `eepromtool` (or your production programmer).
2. Power-cycle the board.
3. Run `selftest.bat`; it prints Man/ID.
4. Import the new ESI into the master; the identity must match.

## Checksum

The SII checksum is CRC-8 (poly `0x07`, init `0xFF`) over bytes 0..13
(words 0..6). `make_identity.py` recomputes it; do not edit the binary by hand
without updating it.
