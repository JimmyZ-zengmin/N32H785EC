# H1 pin analysis (N32H785EC, datasheet V1.2.0)

Source: EasyEDA Pro live netlist 2026-12-05 (project `00000 / Board1`,
PCB `6层136布局`) + `CN_DS_N32H785EC_Series_Datasheet_V1.2.0.pdf`
+ `firmware/esc_io_port/bsp_esc_port.c` (actual ESC pin usage).

H1 is a 2x39 header. It is **not** a random GPIO breakout: it exposes the
motor-control timer/analog resources of the MCU.

Physical grouping (2026-12-05 live netlist): **H1 1–20 = Axis 1**,
**H1 21–40 = Axis 2**, **H1 41–60 = Axis 3**, **H1 61–78 = common /
analog / power**. The sections below group by function; for pin-order
tables use `docs/OSHWHUB_INTRO.md` or the project HTML.

---

## 1. Timer resources on H1

### ATIM1 — 3-phase advanced timer

| H1 pin | MCU pin | Function |
|---|---|---|
| 41 | PE9 | ATIM1_CH1 |
| 42 | PE8 | ATIM1_CH1N |
| 45 | PE11 | ATIM1_CH2 |
| 46 | PE10 | ATIM1_CH2N |
| 49 | PE13 | ATIM1_CH3 |
| 50 | PE12 | ATIM1_CH3N |
| 52 | PK2 | ATIM1_BKIN1 / ATIM2_BKIN1 |

ATIM1 is a 16-bit advanced timer: complementary outputs, programmable dead
time, break input, center-aligned PWM. This is a **3-phase inverter** set
(3 half-bridges), not a 2-phase stepper set (which needs 4 half-bridges).

### ATIM4 — second 3-phase advanced timer

| H1 pin | MCU pin | Function |
|---|---|---|
| 21 | PJ1 | ATIM4_CH1 / SPI7_SCK |
| 22 | PJ2 | ATIM4_CH1N / SPI7_NSS |
| 25 | PJ3 | ATIM4_CH2 / SPI7_MISO / FDCAN7_TX |
| 26 | PJ4 | ATIM4_CH2N / SPI7_MOSI / FDCAN7_RX |
| 29 | PJ12 | ATIM4_CH3 |
| 30 | PJ13 | ATIM4_CH3N |
| 32 | PJ5 | ATIM4_BKIN2 / GTIMB3_ETR |

**Conflict:** PJ1–PJ4 are either ATIM4 PWM or SPI7. You cannot use both.

### ATIM3 — partial set on H1

| H1 pin | MCU pin | Function |
|---|---|---|
| 75 | PH8 | ATIM3_CH1 / FDCAN2_RX |
| 13 | PH10 | ATIM3_CH2 |
| 14 | PH11 | ATIM3_CH2N |
| 34 | PF7 | ATIM3_CH4 / ADC3_INP3 / COMP2_INP |
| 39* | PF10 | ATIM3_CH3 / ATIM4_CH2 / ADC3_INP6 / COMP4_INP |
| 19* | PI15 | ATIM3_BKIN2 / ADC2/3_INP17 |

`*` via a 100 ohm + 1 nF RC network on H1.

H1 does **not** expose ATIM3_CH1N/CH3N/CH4N; check H2/third header before
assuming a full 3-phase set.

### Other timer pins

- `PK0` (pin 9): ATIM1_CH1N / ATIM2_CH3
- `PK1` (pin 10): ATIM1_CH1 / ATIM2_CH3N
- `PJ9` (pin 2): ATIM1_CH3 / ATIM2_CH1N
- `PJ8` (pin 1): ATIM1_CH3N / ATIM2_CH1
- `PJ7` (pin 6): ATIM2_CH2N / ADC3_INP19 / FDCAN7_RX
- `PI1` (pin 12): ATIM2_BKIN2 / ESC_P1_MII_RXD0
- `PA5` (pin 69): ATIM2_CH1N / GTIMA1_CH1 / ADC1_INP19 / DAC2_OUT

---

## 2. SHRTIM2 — high-resolution PWM

| H1 pin | MCU pin | Function |
|---|---|---|
| 33 | PF0 | SHRTIM2_CHA1 / GTIMA1_CH1 |
| 75* | PF2 | SHRTIM2_CHB1 / GTIMA1_CH3 |
| 71* | PF3 | SHRTIM2_CHB2 / GTIMA1_CH4 / ADC3_INP5 / COMP1_INM |
| 73* | PF5 | SHRTIM2_CHC2 / ADC3_INP4 / COMP1_INP |
| 37* | PA2 | SHRTIM2_EEV / GTIMA1_CH3 / ADC1_INP14 |
| 57* | PC0 | ADC1_INP10 / ESC_P1_MII_RX_DV / ESC_LATCH0 |
| 17* | PC4 | SHRTIM2_EEV / ADC1_INP4 / COMP1_INM |
| 39* | PF10 | SHRTIM2_EEV / ADC3_INP6 / COMP4_INP |

`*` via a 100 ohm + 1 nF RC network.

SHRTIM2 is a 100 ps high-resolution timer aimed at switched-mode power
supplies. It is overkill for a 20–40 kHz stepper chopper, but useful if you
later build a high-frequency power stage.

---

## 3. Analog resources on H1

### ADC inputs

| H1 pin | MCU pin | ADC channel |
|---|---|---|
| 67 | PA4 | ADC1_INP18 / DAC1_OUT |
| 69 | PA5 | ADC1_INP19 / DAC2_OUT |
| 37* | PA2 | ADC1_INP14 |
| 57* | PC0 | ADC1_INP10 |
| 58* | PC1 | ADC1_INP11 |
| 59* | PC2 | ADC1_INP12 |
| 17* | PC4 | ADC1_INP4 |
| 18* | PC5 | ADC1_INP8 / COMP1_OUT |
| 71* | PF3 | ADC3_INP5 |
| 73* | PF5 | ADC3_INP4 |
| 77* | PF2 | SHRTIM2_CHB1 / GTIMA1_CH3 |
| 38* | PA3 | ADC1_INP15 / GTIMA1_CH4 |
| 34 | PF7 | ADC3_INP3 |
| 39* | PF10 | ADC3_INP6 |
| 19* | PI15 | ADC2/3_INP17 |

The MCU has 3 x 12-bit ADC, dual/triple simultaneous mode, injected
conversion, analog watchdog. These pins are suitable for phase current,
bus voltage, temperature.

### Comparator / DAC

- `PF3`: COMP1_INM
- `PF5`: COMP1_INP
- `PF7`: COMP2_INP
- `PC4`: COMP1_INM
- `PE8`: COMP2_OUT
- `PE13`: COMP2_OUT
- `PI15`: COMP1_INP
- `PA4`: DAC1_OUT
- `PA5`: DAC2_OUT

Comparators can feed timer break inputs for hardware overcurrent; DAC can set
the comparator threshold or a current reference.

---

## 4. RC networks on H1

Several pins go through **100 ohm + 1 nF** to GND:

```
PF2, PF5, PF3, PC2, PC0, PF10, PA2, PI15, PC4
```

Cutoff is about `1/(2*pi*100*1nF) = 1.6 MHz`. This is fine for ADC
anti-alias/EMI, but **bad for a gate-drive PWM**: 100 ohm + 1 nF gives a
~220 ns 10–90% edge, which causes switching loss and dead-time distortion.
Use these nets for analog feedback, not for MOSFET gate signals.

---

## 5. ESC conflict check

Actual ESC pins from `bsp_esc_port.c`:

```
P0: PA0 PA1 PB0 PB1 PB7 PB10 PB11 PC3 PF8 PF9 PG13 PG14 PE2
P1: PF4 PF14 PF15 PH12 PH13 PH15 PG2 PG3 PG4 PG5 PG6 PI8
MDC/MDIO: PC7 / PF6
EEPROM: PE5 / PE6
```

H1 does **not** expose those pins (it exposes PH8/PH10/PH11, PI1, PJ*,
not PH12/13/15, PI8, PG*). So H1 is **ESC-safe** with the current pin map.
Do not remap the ESC onto H1 pins without re-checking.

---

## 6. What this means for the stepper power board

### If you use a smart stepper driver (TMC5160/TMC2209)

- Use **SPI7** on PJ1–PJ4 for configuration/status.
- Use free pins for Step/Dir/En and encoder.
- Do **not** use ATIM4 simultaneously (same PJ1–PJ4).
- H1's ADC/COMP/DAC are available for current/voltage monitoring, but the
  smart driver already does local current chopping.

This is the lowest-risk first version: no 4-channel PWM conflict, local
current loop, semi-closed position loop in the N32.

### If you build a discrete 2-phase stepper power stage

A 2-phase stepper needs **4 half-bridges** (8 gate signals):

- Coil A: ATIM1 CH1/CH1N + CH2/CH2N (2 half-bridges)
- Coil B: ATIM4 CH1/CH1N + CH2/CH2N (2 half-bridges)

Both timers must be synchronized (master/slave trigger), and both break
inputs used for overcurrent. This is possible on H1, but it is not a single
4-channel timer; it needs two timers and careful dead-time/sync design.

**Do not** assume ATIM1 alone can drive a 2-phase stepper: it has only 3
complementary channels on H1, and CH4 is not exposed.

### If you build a 3-phase BLDC driver

ATIM1 (PE8–PE13 + PK2) and ATIM4 (PJ1–PJ5/PJ12/PJ13) are each a complete
3-phase inverter set. This is what H1 was clearly laid out for.

---

## 7. Bottom line

- H1 gives you **3-phase advanced PWM, SHRTIM, ADC/COMP/DAC, SPI7, encoder**
  — the “special pins” are real motor-control resources, not GPIO.
- H1 is **ESC-safe** with the current EtherCAT pin map.
- H1 is **3-phase oriented**; for a 2-phase stepper either:
  1. use a smart driver over SPI7 + Step/Dir (recommended), or
  2. split coils across ATIM1 + ATIM4 and synchronize them.
- `PJ1–PJ4` cannot be both ATIM4 and SPI7. Pick one before layout.
- The 100 ohm + 1 nF nets are for analog feedback, not gate drive.
