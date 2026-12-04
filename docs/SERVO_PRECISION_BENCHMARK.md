# Precision benchmark: 42 mm closed-loop stepper vs industrial servo

Date: 2026-12-04

## 1. Market reference points

### 42 mm integrated closed-loop stepper servo

| Product | Encoder | Torque | Speed | Bus | Notes |
|---|---|---|---|---|---|
| MOONS TXM17X2B-EC | 17-bit single-turn absolute | 0.4 N·m | 24–48 V | EtherCAT | IP65, integrated |
| UIROBOT UIM4247CA | 17-bit single-turn + 32-bit multi-turn | 0.43 N·m | up to 3000 rpm | 24–48 V | CAN, integrated |
| Typical CL42 | 1000 PPR incremental (4000 counts/rev) | 0.4–0.6 N·m | — | 24–48 V | low-cost closed loop |

### Industrial servo

| Product | Encoder | Accuracy | Speed loop | Speed |
|---|---|---|---|---|
| Yaskawa Σ-X | 26-bit absolute, 67M pulses/rev | ±1 arcsec | 3.5 kHz | up to 7000 rpm |
| Yaskawa Σ-7 | 24-bit absolute, 16.7M pulses/rev | ±1 arcsec class | 3.1 kHz | up to 6000 rpm |

Resolution math:

```
17-bit: 131072 counts/rev -> 9.9 arcsec/count
21-bit: 2097152 counts/rev -> 0.62 arcsec/count
24-bit: 16777216 counts/rev -> 0.077 arcsec/count
26-bit: 67108864 counts/rev -> 0.019 arcsec/count
```

**Resolution is not accuracy.** The 42 mm frame is limited by motor cogging,
encoder eccentricity, shaft/bearing runout, coupling stiffness and load
backlash. A 21-bit encoder in a 42 mm motor does not make it a 1 arcsec
machine.

Realistic target for a good 42 mm closed-loop stepper:

- resolution: 17–21 bit
- repeatability: ~0.01 deg (36 arcsec) at the motor shaft, depending on
  mechanics
- following error at low speed: a few arcmin
- not ±1 arcsec; that is industrial servo + precision mechanics territory

---

## 2. What "high precision" actually requires

1. **Encoder quality and mounting**
   - diametric magnet concentric with shaft, 1–3 mm gap
   - calibration table for eccentricity / nonlinearity
   - shielded cable, away from phase wires

2. **Current loop bandwidth**
   - 20 us (50 kHz) is enough for a 42 mm stepper
   - 10 us (100 kHz) mainly reduces ripple/latency; switching loss/EMI rise
   - 2-phase currents must be sampled simultaneously

3. **Position/velocity loop**
   - 2–4 kHz position loop
   - velocity feed-forward, S-curve, anti-resonance filters
   - cogging compensation table if needed

4. **Mechanics**
   - rigid coupling, low backlash
   - encoder on motor shaft = semi-closed; load-side errors (belt, screw,
     coupling) are invisible
   - for true load accuracy, put the encoder on the load

5. **FOC quality**
   - correct electrical angle offset
   - 2-phase Clarke/Park, dead-time compensation
   - field weakening for high speed (optional)

---

## 3. The encoder interface trap

A 42 mm stepper at 3000 rpm = 50 rev/s.

```
17-bit ABI: 131072 * 50 = 6.55 MHz  -> above TMC4671 ABI 5 MHz limit
21-bit ABI: 2097152 * 50 = 104.9 MHz -> impossible over ABI
14-bit ABI: 16384 * 50 = 0.82 MHz   -> fine
```

So:

- **TMC4671 + ABI**: use 14-bit at 3000 rpm, or 17-bit only below ~2300 rpm.
- **21-bit at 3000 rpm**: use SPI/SSI absolute encoder + local MCU FOC, not
  ABI into TMC4671.
- If you want 17–21 bit and high speed, the encoder interface decides the
  architecture, not the bit count.

MT6835 detail: its ABZ output is programmable only up to **16,384 pulses/rev
(14-bit)**, with AB frequency in the low-MHz range. Its 21-bit angle is
available over SPI, not over ABZ. Therefore:

- **TMC4671 + MT6835 ABZ** = 14-bit only -> 0.0219 deg/count, fails a
  0.01 deg repeatability target.
- **MT6835 SPI 21-bit + local MCU** = 0.00017 deg/count, meets the target;
  the MCU must run FOC.

---

## 4. Two technical routes

### Route A: TMC4671 hardware FOC + ABI encoder

```
Main N32 --SPI/CAN--> local MCU --SPI--> TMC4671
                                          |
                                     4 half-bridges
                                          |
                                     2-phase stepper
                                          |
                                     ABI encoder (14–17 bit)
```

- FOC and PWM in hardware, 25–100 kHz (10–40 us)
- 20 us first, 10 us after thermal/EMI test
- 14-bit ABI is safe at 3000 rpm; 17-bit only at lower speed
- Lowest firmware risk, good first product

### Route B: local MCU FOC + SPI absolute encoder

```
Main N32 --SPI/CAN--> local MCU (FOC) --> 4 half-bridges
                         |
                    21-bit SPI/SSI encoder
```

- 21-bit at speed, no ABI bandwidth limit
- 20 us feasible on 200 MHz+ MCU with CORDIC + fast ADC
- 10 us tight; needs careful ADC/PWM/IRQ budget
- More firmware work, but higher ceiling

---

## 5. Recommendation

For the first 42 mm FOC board:

- **TMC4671 + 4 half-bridges + 14/17-bit ABI magnetic encoder + 2 inline
  current shunts**
- 20 us current loop first; 10 us only after thermal/EMI validation
- 24 V / 3.2 A, NEMA17 1.5 A/phase
- target: top-tier 42 mm closed-loop stepper, not industrial 26-bit servo

If the product needs 21-bit at 3000 rpm, plan **Route B** from the start:
local MCU + SPI absolute encoder. Do not put a 21-bit ABI encoder on
TMC4671 and expect it to work at speed.

## 6. Decision: 3000 rpm + 0.01 deg

| Route | 3000 rpm | 0.01 deg | Cost | Verdict |
|---|---|---|---|---|
| TMC4671 + 14-bit ABI | yes | no (0.0219 deg/count) | low | fails resolution |
| TMC4671 + 17-bit ABI | no (6.55 MHz > 5 MHz) | yes | low | fails bandwidth |
| Local MCU + 21-bit SPI | yes | yes (0.00017 deg/count) | medium | **choose** |

For 3000 rpm + 0.01 deg, Route B is the only one that meets both. TMC4671 is
viable only if you relax to ~0.02 deg or cap speed around 2000 rpm.

## 7. What not to claim

- Do not claim ±1 arcsec from a 42 mm stepper with a 17-bit encoder.
- Do not claim 26-bit resolution means 26-bit accuracy.
- Do not claim 10 us FOC before measuring current loop, dead time and
  MOSFET thermal on the real power stage.
- Do not use MT6835 ABZ and call it 21-bit; ABZ is 14-bit max.
