# Board resource inventory and 20-pin header budget

Date: 2026-12-04
Board: N32H785EC EtherCAT IO, 100 x 100 mm, 6-layer (2026-12-04 Gerber)

Purpose: give one-page resource data for evaluating a motor-driver daughter
board. Values marked **datasheet** are from N32H785EC datasheet V1.2.0;
values marked **measured** are from this project's evidence files.

> Note: the current `.epro2` is a PCB document. H1/H2 nets are confirmed from
> the schematic netlist; the three 20-pin motor headers are a separate
> connector group, and their exact net names must be checked against the
> schematic page before layout. The 20-pin tables below are **reference
> allocations**, not extracted pin-for-pin from the PCB file.

---

## 1. MCU resources (N32H785XKB7EC)

| Resource | Value | Notes |
|---|---|---|
| Core | Cortex-M7 + Cortex-M4 | M7 up to 600 MHz (datasheet); current firmware runs lower |
| Flash | 4096 KB | XKB7EC variant |
| TCM | 1024 KB | tightly coupled |
| System SRAM | 480 KB | plus backup 4 KB |
| Math | CORDIC + FMAC | useful for FOC/trig |
| Advanced timers | ATIM1–ATIM4 | complementary PWM, dead time, break |
| General timers | GTIMA1–7, GTIMB1–3 | PWM/input capture/encoder |
| Basic timers | BTIM1–4 | time base |
| High-res timer | SHRTIM1/2 | 100 ps class, power conversion |
| Low-power timers | LPTIM1–5 | low-power pulse/count |
| ADC | ADC1/2/3, 12-bit | dual/triple mode, injected, analog watchdog |
| DAC | DAC1/DAC2, 12-bit | PA4/PA5 |
| Comparator | COMP1–4 | window mode, timer break |
| CAN | FDCAN | 2 channels used on board |
| USB | USB HS | connector present; firmware support separate |
| ETH | on-chip ESC, not MCU ETH MAC | MCU ETH MAC not connected to PHY |

---

## 2. Board-level resources

| Block | Resource | Evidence/notes |
|---|---|---|
| EtherCAT | on-chip ESC, 2 x MII | SOES to OP, 1 kHz, WKC 0 |
| PHY | YT8512H x2 | U5/J1 addr 2, U6/J2 addr 3; J1 data verified, J2 link 100 Mbps |
| EEPROM | AT24C32, 4 KB | SII image; 32 B pages |
| RS485 | 2 channels | USART3 + USART1; tested to 18.73 Mbaud board-internal |
| CAN | 2 channels | FDCAN2 + FDCAN7; classic/FD tested |
| USB | USB2 | connector/protection present; not a verified firmware feature |
| Debug | H3 2x5 SWD + USART1 | PA13/PA14 SWD, PA9/PA10 USART1 |
| LEDs | LED1 red PE15, LED2 green PB2 | active low |
| Keys | SW3 BOOT0, SW4 NRST | SW5/SW6 CAN termination |
| Headers | H1/H2 2x39, H3 2x5 | H1/H2 bring motor-control resources |
| Motor headers | 3 x 20-pin (design) | exact net map to be confirmed on schematic |
| Power | 5 V input -> 3.3 V (TMI3411), VCORE SMPS | motor 24 V is external |
| Board | 100 x 100 mm, 6-layer | new Gerber 2026-12-04 |

Measured performance (J1, 1 kHz, 30 s):

```
cycles 30000, WKC errors 0, state != OP 0, late 0
jitter avg 0.2 us, p99 6 us, max 210 us
```

---

## 3. What one 20-pin header can physically carry

2.54 mm 2x10 header, 20 pins. Pin current is **2–3 A per pin**; motor phase
current must NOT go through this header.

Maximum useful mix:

| Function | Pins | Comment |
|---|---|---|
| 4 x gate-drive signals (2 half-bridges) | 4 | one full H-bridge needs 4 gate signals; 2-phase stepper needs 8 for 4 half-bridges |
| 2 x phase current (analog) | 2 | needs analog ground and filtering |
| 6 x encoder A/B/Z differential | 6 | A+/A-/B+/B-/Z+/Z- |
| 2 x fault/enable | 2 | nFAULT, EN |
| 2 x logic supply | 2 | 5 V / 3.3 V |
| 4 x GND | 4 | every high-speed pair needs a return |
| **Total** | **20** | no space for brake, temperature, 24 V, isolation |

This is why a full direct-FOC interface is at the limit of 20 pins.

---

## 4. Reference allocation A: direct FOC power stage

Use when the **main N32 runs FOC**; the daughter board is only gate drive +
MOSFETs + shunts + encoder receiver.

| Pin | Signal | Source/notes |
|---|---|---|
| 1 | PWM_AH | ATIM1_CH1 / PE9 |
| 2 | PWM_AL | ATIM1_CH1N / PE8 |
| 3 | PWM_BH | ATIM1_CH2 / PE11 |
| 4 | PWM_BL | ATIM1_CH2N / PE10 |
| 5 | PWM_CH | ATIM4_CH1 / PJ1 |
| 6 | PWM_CL | ATIM4_CH1N / PJ2 |
| 7 | PWM_DH | ATIM4_CH2 / PJ3 |
| 8 | PWM_DL | ATIM4_CH2N / PJ4 |
| 9 | ISENSE_A | ADC1_INP14 / PA2 (RC filtered) |
| 10 | ISENSE_B | ADC1_INP10 / PC0 (RC filtered) |
| 11 | ENC_A+ | differential receiver |
| 12 | ENC_A- | |
| 13 | ENC_B+ | |
| 14 | ENC_B- | |
| 15 | ENC_Z+ | |
| 16 | ENC_Z- | |
| 17 | nFAULT | driver fault, active low |
| 18 | EN | gate driver enable |
| 19 | 5V | logic |
| 20 | GND | plus 3 more GND? see note |

Problem: 8 PWM + 2 current + 6 encoder + 2 fault/enable + 5V + GND = 20,
but only **one GND**. This is not acceptable for 8 PWM edges. Therefore:

- use **2x20 (40-pin)** for a direct 2-phase FOC power stage, or
- use a **smart driver** interface (allocation B), or
- put PWM/current on a separate power connector and keep the 20-pin for
  encoder/control.

**Conclusion: one 20-pin cannot do 8 PWM + 2 current + 6 encoder + ground
returns cleanly.** It is 2–4 pins short.

---

## 5. Reference allocation B: smart driver (recommended for first board)

Use when the daughter board has its own MCU / TMC4671; the 20-pin is a
**smart-axis interface**, not a power stage.

| Pin | Signal | Notes |
|---|---|---|
| 1 | 24V | motor bus, 2 pins recommended |
| 2 | 24V | |
| 3 | GND | |
| 4 | GND | |
| 5 | SPI_SCK | 1–10 MHz |
| 6 | SPI_MOSI | |
| 7 | SPI_MISO | |
| 8 | SPI_CS | |
| 9 | STEP | fallback pulse input |
| 10 | DIR | |
| 11 | EN | |
| 12 | nFAULT | open-drain/3.3 V |
| 13 | ENC_A+ | if main also wants position |
| 14 | ENC_A- | |
| 15 | ENC_B+ | |
| 16 | ENC_B- | |
| 17 | ENC_Z+ | |
| 18 | ENC_Z- | |
| 19 | 5V | logic |
| 20 | GND | |

This carries **no motor phase current**; the daughter board has its own
4 half-bridges and local current loop. It fits 20 pins.

---

## 6. Reference allocation C: 3-phase BLDC

A 3-phase BLDC needs 3 half-bridges = 6 PWM, 3 currents, 6 encoder,
fault/enable, power/ground. This is **more than 20 pins** if fully differential
and filtered. Use 2x20 or a smart driver interface.

---

## 7. H1/H2 special resources and conflicts

| Resource | Pins | Constraint |
|---|---|---|
| ATIM1 3-phase | PE9/PE8, PE11/PE10, PE13/PE12, PK2 BKIN | full 3-phase set |
| ATIM4 3-phase | PJ1/PJ2, PJ3/PJ4, PJ12/PJ13, PJ5 BKIN | PJ1–PJ4 also SPI7 |
| ATIM3 partial | PH8, PH10/PH11, PF10, PF7, PI15 BKIN | CH1N/CH3N not on H1 |
| SHRTIM2 | PF0, PF2, PF3, PF5, PA2, PC4, PF10 | high-res PWM |
| ADC | PA2/PA4/PA5/PC0/PC2/PC4/PF3/PF5/PF7/PF10/PI15 | some via 100 Ω + 1 nF |
| COMP/DAC | PF3/PF5/PF7/PC4/PE8/PE13/PI15, PA4/PA5 | overcurrent/angle |
| SPI7 | PJ1–PJ4 | conflicts ATIM4 |
| SPI6 | PF2/PF3/PF5 | MISO PF4 not on H1 |
| Encoder | PJ5, PK4/PK5 | check timer encoder mode |
| ESC pins | PA0/PA1/PB0/1/7/10/11/PC3/PF8/9/PG13/14/PE2, PF4/14/15/PH12/13/15/PG2–6/PI8 | H1 avoids these |

---

## 8. Evaluation checklist

For each 20-pin header, fill:

```
Header: H__ / J__
Role: direct power stage / smart driver / 3-phase / IO
Motor: 2-phase stepper / 3-phase BLDC
PWM pins: ____ (need 4 or 6)
Current sense: ____ (need 2 or 3)
Encoder: A/B/Z, single-ended/differential
Fault/enable: ____
Logic supply: 5V / 3.3V
Power: 24V on header? (recommended no)
Ground returns: ____ (one per high-speed pair)
Max cable length: ____
Isolation: yes/no
```

Pass criteria:

- 8 PWM (2-phase FOC) or 6 PWM (3-phase) each have a ground return.
- Current-sense traces have their own analog ground, not shared with PWM.
- Encoder A/B/Z are differential if cable >100 mm.
- Motor phase current does not pass through the 2.54 mm header.
- 24 V and logic are separated; no hot-plug of motor power.

---

## 9. Can one 20-pin header do a non-smart (main-MCU FOC) axis?

This is the key question. It depends on **how many gate-drive inputs** the
power stage needs.

### Case 1: single-PWM half-bridge gate drivers (internal dead time)

Four half-bridges, each gate driver takes **one PWM** and generates the
high/low pair with internal dead time:

| Function | Pins |
|---|---|
| 4 x PWM (A/B phases, 4 half-bridges) | 4 |
| 2 x phase current | 2 |
| 6 x encoder A/B/Z differential | 6 |
| 1 x nFAULT (wire-OR) | 1 |
| 1 x EN | 1 |
| 5 V | 1 |
| 3.3 V | 1 |
| GND | 4 |
| **Total** | **20** |

**Verdict: exactly enough, zero margin.** No brake, no temperature, no 24 V,
no isolation, no spare. This only works if:

- gate drivers really have single-PWM input + internal dead time;
- nFAULT is wire-OR;
- 24 V motor power is a separate connector;
- encoder is differential and cable is short;
- current sense outputs are 0–3.3 V.

### Case 2: gate drivers with separate high/low inputs

Four half-bridges need 8 gate inputs:

```
8 gate + 2 current + 6 encoder + 2 fault/EN + 2 supply + 4 GND = 24
```

**Verdict: does not fit 20 pins.** You need 24–26 pins or a smart driver.

### Case 3: single-ended encoder

```
8 gate + 2 current + 3 encoder (A/B/Z) + 2 fault/EN + 2 supply + 3 GND = 20
```

Fits, but single-ended encoder over a 20-pin cable is noise-prone. Not
recommended for FOC.

### Case 4: 3-phase BLDC, non-smart

```
6 PWM (single-PWM gate drivers) + 3 current + 6 encoder
+ 2 fault/EN + 2 supply + 3 GND = 22
```

**Verdict: does not fit 20 pins** with differential encoder and 3 currents.

### Additional pins if you need them

| Feature | Extra pins |
|---|---|
| 24 V on header | +2 (plus +2 GND) |
| Brake output | +1 |
| Temperature | +1 analog |
| Second fault per driver | +1 |
| Isolation | not a pin count issue, but adds power/ground domains |

### Practical verdict

- **2-phase stepper, non-smart, 4 single-PWM gate drivers, differential
  encoder:** 20 pins is **theoretical minimum, no margin**.
- **Same but 8 gate inputs:** not enough.
- **3-phase BLDC:** not enough.
- **For a product you intend to ship:** use **2x20 (40-pin)** or put a local
  MCU on the driver board and make the 20-pin a smart-axis interface.

---

## 10. Bottom line

- **One 20-pin header is enough for a smart driver interface** (SPI/CAN,
  encoder, enable/fault, power).
- **One 20-pin is NOT enough for a direct 2-phase FOC power stage** with
  8 PWM + 2 current + 6 encoder + proper grounds. Use 2x20 or a local MCU.
- H1/H2 provide the special resources, but `PJ1–PJ4` cannot be both ATIM4 and
  SPI7; pick one.
- The 100 Ω + 1 nF nets are for analog feedback, not gate-drive PWM.

---

## 11. Recommended selection

### Primary: 20-pin smart-axis interface + local MCU FOC

```
Main N32 (EtherCAT) --20-pin SPI/CAN--> local MCU (FOC)
                                              |
                                         4 half-bridges
                                              |
                                     2-phase stepper + MT6835
```

- local MCU: STM32G474 for 20 us; STM32H723/H725 for 10 us
- encoder: MT6835 SPI 21-bit (ABZ max 14-bit)
- 20-pin carries: 5 V/3.3 V, GND, SPI, CAN/Step-Dir fallback, EN, nFAULT,
  SYNC, ID; power 24 V through a separate 2-pin connector
- main N32 only runs EtherCAT + motion, not 3 x 50 kHz FOC

This is the only configuration that scales to 3 axes and meets
3000 rpm + 0.01 deg without putting 8 PWM + analog + encoder on a 2.54 mm
header.

### Secondary: 2x20 (40-pin) non-smart, one axis only

Use only for a single-axis bench prototype where the main N32 runs FOC:

- 8 gate signals, 2 current, 6 encoder, nFAULT/EN, 5 V/3.3 V, 6 GND
- 24 V still separate
- no scaling to 3 axes at 20 us; the main N32 cannot run 3 x 50 kHz FOC plus
  EtherCAT comfortably

### Do not use

- One 20-pin for a non-smart 2-phase FOC power stage with 8 gate inputs.
- One 20-pin for 3-phase BLDC with 3 currents + differential encoder.
- 2.54 mm header for motor phase current.
