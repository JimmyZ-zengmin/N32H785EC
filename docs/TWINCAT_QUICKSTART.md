# TwinCAT 3 Quick Start

> **Goal**: blank PC → cyclic EtherCAT data in ~10 minutes.
> Every step has a **"You should see"** check. If it doesn't match, stop and
> jump to [Troubleshooting](#troubleshooting) instead of guessing.

**Verified with**: TwinCAT 3.1.4024.79, Windows 10/11, Realtek PCIe GbE,
board firmware `0x4A495435` ("JIT5", V0.2+).

---

## Before you start

| Item | Requirement |
|---|---|
| TwinCAT | 3.1 build **≥ 4024** (TcXaeShell). Install in "TwinCAT XAE" mode. |
| Board | Factory firmware V0.2 or later (`st[31] == 0x4A495435`) |
| Cable | One straight Ethernet cable (J1 → PC) |
| NIC | Any NIC TwinCAT lists under *Show Realtime Ethernet Compatible Devices*. **Realtek works** (tested). Intel is not required. |

---

## Step 1 — Connect and power

```
J1 ──► PC Ethernet port
J2 ──► leave open   (single slave; firmware closes P1 loop internally)
Power via USB / 24 V terminal
```

**You should see**: LED1 on, LED2 off.

> **Daisy chain?** Remove the line `REG32(ESC_MEM + 0x0100u) = 0x0007CC01u;`
> in `main_soes.c` and rebuild. With it, J2 is dead by design.

---

## Step 2 — Install the ESI

Copy the device description into TwinCAT's ESI folder:

```
esi\N32H785EC_EtherCAT_IO.xml
        ↓
C:\TwinCAT\3.1\Config\Io\EtherCAT\
```

Then **restart TwinCAT XAE** (the ESI cache is read at startup — a running
XAE will not see the new file).

> **Upgrading from an older release?** Delete or replace the existing
> `N32H785EC_EtherCAT_IO.xml` first — TwinCAT caches the description at
> startup and will silently keep using the old one.
> Check: file size should be **2552 bytes** (v0.2+).
>
> Verified: an unchanged old ESI (2480 bytes) coexisted with the new one
> (2552 bytes) on the same machine and the master kept loading the old
> description until it was overwritten. **Silent mismatch is the number
> one cause of "it worked yesterday" reports.**

**You should see**: after restart, `TwinCAT → EtherCAT Devices → Update
Device Descriptions` lists `N32H785EC EtherCAT IO`.

---

## Step 3 — Scan and reach OP

1. Create a new TwinCAT project (**TwinCAT XAE Project** template).
2. In Solution Explorer, right-click **TwinCAT → Devices** → **Scan**.
3. Pick your NIC → **OK** → accept the found box (`Box 1 (N32H785EC EtherCAT IO)`).
4. Click **Yes** when asked to activate free-run.
5. Press **F5** / click **Activate Configuration** → *Restart TwinCAT in Run Mode*.

**You should see**:

```
AL Status : OP   (green)
Box state : OP
```

If it stays **PREOP** or shows a red triangle, see Troubleshooting.

---

## Step 4 — Add a PLC task (1 ms)

1. Right-click **PLC** → **Add New Item** → *Standard PLC Project*.
2. Open `PLC → Untitled1 → MAIN` and paste:

```pascal
PROGRAM MAIN
VAR
    LED    AT %Q* : BOOL;      // mapped to 0x7000:1
    Encoder AT %I* : UDINT;    // mapped to 0x6000:2
    counter : UDINT;
END_VAR

counter := counter + 1;
LED := (counter AND 16#100) <> 0;   // blink ~ every 256 ms at 1 ms cycle
```

3. **Build** the PLC project (Ctrl+Shift+B).
4. Under **PLC → Untitled1 Instance → Inputs/Outputs**, link:
   - `Encoder` ← `Box 1 (…) → Inputs → Encoder`
   - `LED` → `Box 1 (…) → Outputs → LED`
5. **Activate Configuration** again → *Restart in Run Mode*.
6. Log in (**F11** / *Login*) → **Start** (F5).

**You should see**: LED2 on the board blinking ~2 Hz; `Encoder` increasing
by 1 per cycle in the online watch window.

---

## Step 5 — Confirm it is really cyclic

Open the online watch window and add a counter variable; it must increase by
**1000 per second** at a 1 ms task.

If you want the board's own view of the link (frame rate, error counters),
read the status block over SWD:

```
base 0x24010000
st[1]  = AL_STATUS   (0x0008 = OP)
st[3]  = IFCV        (must stay 0)
st[15] = heartbeat   (+1 per ecat_slv call → 20000 at 50 µs loop)
st[16] = frames/s    (≈ 1 / task period)
st[31] = firmware tag
```

---

## Going faster: 250 µs

The board is verified at 1 ms / 500 µs / **250 µs**. Two settings must change
together:

| Setting | Where | Value |
|---|---|---|
| **Time base** | SYSTEM → Real-Time (double-click) | 50 µs (for 250 µs cycle) |
| **Task cycle** | Task → *Cycle Time* | 250 µs |
| **EtherCAT task** | same dialog / task properties | 250 µs |

> **Time base must divide the cycle.** 250 µs needs a 50 µs base; with the
> default 1 ms base the master refuses to start (`AdsError 1817`, box stuck
> in PREOP). See `docs/EVIDENCE_TWINCAT.md` for the full matrix.

**Measured at 250 µs**: 3976 frames/s (theory 4000), IFCV/LOST_LINK = 0,
PLC task rate 4001.4 Hz with 0.01 % variation over 60 s.

> **Do not go to 100 µs.** At a 100 µs master cycle the slave cannot keep up
> (8 frames/s at 1:1 frequency locking, PREOP at 2:1). 250 µs is the floor.

---

## Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| Scan finds nothing | ESI not installed, or XAE not restarted | Repeat Step 2, **restart XAE** |
| Box appears but stays **PREOP** | Master cycle < Time base | Raise Time base (Step: 250 µs → 50 µs base) |
| `AdsError 1817 / 0x719` on activate | Same as above | Same |
| **SAFEOP**, no data | PDO not linked | Re-check Step 4.4 links |
| `0x1B` sync-manager watchdog | Slave loop too slow for the master | Use 1 ms, or rebuild firmware with a faster loop |
| Only **J1** works, J2 dead | Single-slave loopback is active | Expected — remove the `DLCTRL` line for daisy chain |
| Data updates once per ms regardless of task | Slave firmware is the 1 ms build | Flash `firmware/prebuilt/soes_port.elf` (V0.2) |
| NIC not selectable | Not a real-time capable NIC | Install the vendor's **generic** driver (not the OEM-customised one) |

---

## What "verified" means here

| Item | Status |
|---|---|
| TwinCAT 3 → OP, cyclic PDO | **verified** |
| 1 ms / 500 µs / 250 µs cycles | **verified** (frame rate matches theory) |
| LED / Encoder mapping | **verified** |
| Watchdog → SAFEOP + safe output | **verified** |
| DC (distributed clocks) | **not enabled** — ESI only declares `DcOff` |
| µs-level jitter on this PC | **measured**, see `docs/EVIDENCE_TWINCAT.md` |
