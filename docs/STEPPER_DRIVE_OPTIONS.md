# Stepper drive options: pulse vs FOC

Date: 2026-12-04
Board: N32H785EC EtherCAT IO, H1 motor header, 24 V / 3.2 A supply

---

## 1. Three different things

| Term | Encoder role | Commutation | What it really is |
|---|---|---|---|
| **Pulse / Step-Dir** | none or position check | open-loop sequence | classic stepper driver |
| **Semi-closed** | position feedback, correction | still open-loop | pulse + encoder, detect/correct step loss |
| **FOC** | electrical angle feedback | closed-loop current vector | servo-like stepper |

So "pulse vs FOC" is not just a connector/protocol choice. It decides whether
the encoder is **outside** or **inside** the commutation loop.

---

## 2. Comparison

| Metric | Pulse / Step-Dir | FOC |
|---|---|---|
| Low-speed torque | excellent, simple | good, needs current margin |
| High-speed torque | drops with speed | better, field weakening possible |
| Step loss | possible; encoder corrects after the fact | inherently closed; alarm on overload |
| Noise / vibration | resonance, microstep ripple | smoother |
| Efficiency / heat | lower | higher |
| Positioning | microstep + encoder correction | tighter dynamic tracking |
| Current loop | driver IC chopper | 20–40 kHz FOC current loop |
| CPU load | low | high (Clarke/Park/PI, 2 currents) |
| Sensor | optional | **required**, absolute preferred |
| Cost | low | higher (shunts, op-amps, encoder, CPU) |
| Tuning | decay/microstep | angle offset, current PI, observer |
| Failure mode | step loss | runaway if angle/offset wrong |

For a **semi-closed stepper**, pulse + encoder is the correct scope. FOC is a
different product class (closed-loop stepper servo).

---

## 3. Magnetic encoder choice

| Part | Resolution | Interface | Notes |
|---|---|---|---|
| AS5047P | 14-bit | SPI / ABI / PWM | common, cheap, 14-bit may be marginal for FOC |
| AS5048A | 14-bit | SPI / PWM | similar |
| TLE5012B | 15-bit | SPI / ABI | good |
| MT6835 | 21-bit | SPI / ABI | better for FOC, more expensive |

For a 1.8° hybrid stepper there are **50 electrical cycles per mechanical
revolution**. A 14-bit encoder gives:

```
16384 / 50 = 327 counts per electrical revolution
360 / 327 = 1.1 electrical degrees per count
```

That is usable for low-speed FOC but not great. 17–21 bit is better if you
want smooth FOC. For pulse + semi-closed position correction, 14-bit is
plenty (4000–16000 counts/rev vs 3200 microsteps at 1/16).

Mounting: diametric magnet on the shaft end, 1–3 mm air gap, concentric,
away from phase wires; calibrate the mechanical-to-electrical offset.

---

## 4. H1 resource conflict (important)

H1 has:

```
PJ1–PJ4 = ATIM4 CH1/CH1N/CH2/CH2N  OR  SPI7 SCK/NSS/MISO/MOSI
```

So you cannot use **SPI7 for the encoder** and **ATIM4 for 4-channel PWM** at
the same time.

Options:

1. **Pulse + smart driver (TMC5160/TMC2209)**
   - SPI7 config/status
   - Step/Dir/En
   - encoder ABI into timer (PJ5 / PK4 / PK5)
   - no ATIM4 PWM needed
   - lowest risk

2. **FOC on the N32**
   - ATIM1 + ATIM4 split for 4 half-bridges
   - encoder **ABI**, not SPI7 (SPI7 is taken by ATIM4)
   - 2 current shunts + ADC
   - possible for one axis; 3 axes + EtherCAT on one N32 is heavy

3. **FOC with a local MCU on the driver board**
   - H1 only carries SPI/CAN, encoder, power, fault
   - local MCU runs 20–40 kHz FOC
   - cleanest for multi-axis, but not "no controller on driver board"

---

## 5. Recommendation

### If the product is "low-cost semi-closed stepper driver"

Use **pulse + smart driver + magnetic encoder**:

- TMC5160 (24 V, 3 A class) or TMC2209 (1.5 A class)
- SPI7 for config/status
- AS5047P / MT6835 ABI or SPI (SPI only if ATIM4 unused)
- N32 does Step/Dir and position correction at full-step boundaries
- 24 V / 3.2 A: one NEMA17 1.5 A/phase, or three axes at 0.8–1 A

This matches "无主控直驱、半闭环" exactly.

### If the product is "quiet, high-speed, servo-like"

Use **FOC**, but put the current loop on a local MCU/controller on the driver
board. Do not run three FOC axes plus EtherCAT on the N32 through a 20-pin
header.

### First prototype

Build the **FOC-capable power stage** (4 half-bridges, 2 shunts, encoder,
gate drivers) but bring it up with **pulse + encoder** first. Once the
mechanics/encoder are proven, enable FOC firmware. This avoids a board respin
and keeps the first milestone achievable.

Minimum first-board parameters:

| Item | Value |
|---|---|
| Motor | NEMA17 1.8°, 1.5 A/phase, 0.4–0.6 N·m |
| Bus | 24 V, 3.2 A total |
| Driver | TMC5160 (or 4 half-bridges + gate driver) |
| Encoder | AS5047P (14-bit) for semi-closed; MT6835 if FOC |
| PWM | 20–40 kHz (FOC) or driver-internal chopper (pulse) |
| Current sense | 2 × low-side shunt + op-amp, or TMC5160 internal |
| Position loop | 1–2 kHz, correct at full-step boundary |
| Fault | overcurrent comparator -> timer break |

---

## 6. Bottom line

- **半闭环** → pulse + encoder; simpler, cheaper, enough for step-loss
  detection/correction.
- **FOC** → encoder in the current loop; smoother/higher speed, but needs
  absolute angle, 2 current sensors, fast current loop, and more tuning.
- H1's **PJ1–PJ4 conflict** means: SPI7 encoder and ATIM4 PWM cannot coexist.
  Choose ABI encoder + ATIM4, or SPI7 + smart driver, or local MCU.
- Do not claim FOC until the encoder angle offset and current loop are
  calibrated and tested; a wrong offset can runaway.
