# 2-phase stepper FOC driver architecture

Date: 2026-12-04
Target: single-axis, 24 V / 3.2 A, magnetic encoder, 10–20 us control period

---

## 1. How many bridges

A standard 1.8 deg hybrid stepper is **2-phase**:

```
Phase A: full H-bridge = 2 half-bridges = 4 MOSFETs
Phase B: full H-bridge = 2 half-bridges = 4 MOSFETs
Total  : 4 half-bridges, 8 MOSFETs
```

A 3-phase BLDC inverter has only 3 half-bridges. It cannot independently
control two stepper phases. Do not use a 3-phase driver IC as "one bridge per
phase" for a 2-phase stepper.

Gate drive options:

- 4 independent half-bridge gate drivers, or
- 2 x 3-phase gate drivers with one half-bridge unused each (wasteful), or
- discrete gate drivers + 8 MOSFETs.

---

## 2. Control frequency

| Period | Frequency | Verdict |
|---|---|---|
| 20 us | 50 kHz | recommended first target |
| 10 us | 100 kHz | possible, but PWM/EMI/thermal/CPU cost |

Important: the stepper electrical time constant is roughly `L/R`:

```
L = 2 mH, R = 1 ohm -> tau = 2 ms -> 80 Hz corner
L = 0.5 mH, R = 0.5 ohm -> tau = 1 ms -> 160 Hz corner
```

50 kHz sampling is already far above the current-loop bandwidth. 100 kHz
mainly reduces ripple and latency; it does not make the current change faster.
At 24 V / 1.5 A, 100 kHz also increases MOSFET switching loss and EMI.

So: **20 us is the sensible first target; 10 us only if the power stage and
controller are designed for it.**

---

## 3. Architecture A: TMC4671 hardware FOC (recommended first)

TMC4671 is a hardware FOC servo controller that explicitly supports
**2-phase stepper (FOC2)**, PWM 25–100 kHz, integrated ADCs / delta-sigma
frontend, ABN/ABZ encoder input up to 5 MHz, SPI control.

```
Main N32 (EtherCAT) --SPI/CAN--> local MCU (optional) --SPI--> TMC4671
                                                   |
                                            gate driver x4
                                                   |
                                            4 half-bridges
                                                   |
                                           2-phase stepper
                                                   |
                                            ABI magnetic encoder
```

Why:

- FOC current loop is in hardware; 10–20 us is not a firmware problem.
- Encoder ABI and 2 current channels are handled by TMC4671.
- Main N32 only sends target position/velocity/torque and reads status.
- H1 no longer needs to carry 8 PWM signals; it becomes a smart-axis
  interface (SPI/CAN, enable, fault, 24 V, GND).

Caveats:

- TMC4671 SPI is up to 1 MHz; fine for 1 kHz target updates.
- It needs an external power stage and current sensing; not a power IC.
- Encoder must be ABI/analog, not SPI absolute (TMC4671 encoder engine).
- For 4 half-bridges, use 4 gate drivers or two 3-phase drivers with one
  half-bridge unused per chip.

This is the lowest-risk way to hit 10–20 us on the first board.

---

## 4. Architecture B: local MCU FOC

```
Main N32 --SPI/CAN--> local MCU (FOC) --> 4 half-bridge gate drivers
                              |                  |
                        2 current ADCs      2-phase stepper
                              |
                         ABI/SPI encoder
```

MCU requirements:

- 200 MHz+ with CORDIC/FMAC or equivalent
- 2 simultaneous ADC channels, 4–5 Msps, synchronized to PWM
- HRTIM / advanced PWM with dead time and break
- ABI timer or fast SPI for encoder

20 us (50 kHz) is realistic on STM32G4 / C2000 / N32H785-class devices.
10 us (100 kHz) is possible but needs careful ADC/PWM/IRQ budget; measure
CPU load before promising it.

Do not run 3 axes of this plus EtherCAT on the main N32. Put the FOC loop on
the driver board.

---

## 5. Current sensing

For 2-phase FOC you need **two phase currents**, not three.

Options:

1. **Inline shunt + bidirectional amplifier** (recommended)
   - 1–2 mΩ shunt in each phase
   - INA240 / similar, PWM rejection
   - always valid, no low-side on-time window

2. **Low-side shunt**
   - cheaper, but only valid when the low-side FET is on
   - needs minimum on-time / phase-shifted PWM
   - harder at 100 kHz

Also sense bus voltage and temperature. Route comparator overcurrent to the
gate driver / timer break.

---

## 6. Magnetic encoder

- 1.8 deg stepper = 50 electrical cycles/rev.
- 14-bit: 327 counts per electrical rev -> 1.1 deg electrical/count.
- 17-bit: 0.14 deg; 21-bit: 0.009 deg.
- For 20 us FOC, 14-bit is usable; 17–21-bit gives smoother torque.
- Use **ABI** for TMC4671; SPI absolute for a local MCU FOC (but watch latency).
- Mount diametric magnet on shaft end, 1–3 mm gap, calibrate angle offset.

---

## 7. Recommended first board

If the target is **3000 rpm + 0.01 deg repeatability**:

| Item | Choice |
|---|---|
| Motor | NEMA17 1.8°, 1.5 A/phase, 0.4–0.6 N·m |
| Bus | 24 V (48 V for high-speed torque later) |
| Topology | 4 half-bridges, 8 MOSFETs |
| FOC | **local MCU** (200 MHz+, CORDIC, 2 synchronous ADCs) |
| Encoder | **MT6835 SPI 21-bit** (ABZ max 14-bit) |
| Current | 2 inline shunts + INA240 |
| Interface | SPI/CAN to main N32; enable/fault; 24 V/GND |
| Control | 20 us first; 10 us only after ADC/PWM/thermal validation |

TMC4671 is not enough for this target: its ABI input is 5 MHz, and MT6835 ABZ
is 14-bit max. 14-bit gives 0.0219 deg/count, coarser than 0.01 deg.

If the target is relaxed to ~0.02 deg or <=2000 rpm, then TMC4671 + 14/17-bit
ABI is the cheaper, lower-risk first board.

---

## 8. What not to do

- Do not use a 3-phase BLDC inverter as a 2-phase stepper driver.
- Do not route 8 PWM gate signals through a 20-pin 2.54 mm header.
- Do not run 3 axes of 100 kHz FOC on the main N32 alongside EtherCAT.
- Do not use SPI7 for an encoder and ATIM4 for PWM at the same time on H1.
- Do not claim 10 us until the current loop, dead time, and thermal are
  measured on the real power stage.
