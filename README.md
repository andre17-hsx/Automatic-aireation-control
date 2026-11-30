# Automated Control for Diesel-Driven Paddlewheel Aerators — INGELTRON S.A.

An embedded controller that starts, supervises and stops a diesel-driven
mechanical aerator on its own, with local (manual) and remote (LoRaWAN)
operation. The repository covers the whole device: firmware, the control PCB
in KiCad, a 3D-printed enclosure and the technical report.

![Control PCB 2.0, top side](<AIREADOR MECANICO 2.0/ruteo_manual/vistas/cara_superior.png>)

---

## 1. Initial problem

Mechanical aerators driven by diesel engines are traditionally operated by
hand. An operator has to be at the engine to crank it, watch it run and shut
it down. That has three costs:

- **Safety** – people work next to a running engine, and failures are noticed
  late, when someone happens to walk by.
- **Logistics** – aerators are spread across many hard-to-reach points, so every
  start or stop means a trip.
- **No diagnostics** – when an engine does not start, nobody knows whether it
  was the battery, the starter or the fuel until someone goes and looks.

## 2. Project goal

Automate the full operating cycle of the aerator (**start → supervise →
stop**) with a low-power embedded controller that:

1. Runs the start and stop sequences on its own, including retries.
2. Monitors the critical variables: battery voltage and engine RPM.
3. Can be operated **locally** (buttons on the box) or **remotely** over
   long-range LoRaWAN radio.
4. Always lets the person standing next to the machine take over.
5. Recovers to a correct, safe state after power cuts or unexpected resets,
   because the equipment runs unattended.

---

## 3. Engineering process

### 3.1 Requirements → architecture

| Need | Design decision |
|---|---|
| Long range, low power, many scattered nodes | **LoRaWAN AU915**, class C, on a ChirpStack network server |
| One compact board with radio and local display | **Heltec WiFi LoRa 32 V3** (ESP32-S3 + SX1262 + OLED) |
| Stop a diesel engine | Drive the **throttle to minimum** with a geared DC motor; a limit switch is the physical home reference |
| Know whether the engine is really running | **Hall-effect RPM sensor** + **battery voltage divider** |
| Never let a remote order surprise a technician | Physical **MANUAL/REMOTE selector**; remote commands are ignored in MANUAL |
| Immediate human override | **Emergency stop** with absolute priority + a physical STOP button that always wins over remote orders |

### 3.2 Hardware

| Block | Function |
|---|---|
| Excitation relay (EXC) | Enables the engine's excitation circuit during the start and while running |
| Start relay (START) | Drives the starter motor (crank) during the ignition window |
| Throttle actuator (DC gear motor, H-bridge IN1/IN2) | Moves the throttle to minimum or to the learned start position |
| Limit switch | Minimum-throttle reference (homing) on every sequence |
| Hall RPM sensor | Measures the pulse period to compute engine RPM |
| Battery divider | Estimates the starting-system voltage |
| OLED | Local status, voltage, RPM and control mode |

### 3.3 Firmware architecture

[`aireador_v2.4.0/aireador_v2.4.0.ino`](aireador_v2.4.0/aireador_v2.4.0.ino)
(the folder name is historical; the code is at **v2.6.0**).

- **Two non-blocking finite-state machines**, one for starting and one for
  stopping. They run on every pass of the main loop without `delay()`, so the
  controller always responds to STOP and emergency inputs.
- **Start sequence:**
  1. Home the throttle to the limit switch.
  2. Move it to the learned start position.
  3. Turn on excitation and crank.
  4. Confirm the engine is running using voltage and RPM.
  5. Retry up to a configured number of attempts, then release the starter.
- **Stop sequence:** bring the throttle to minimum, then wait for physical
  confirmation (limit switch) and electrical confirmation (voltage/RPM drop)
  before declaring the engine stopped.
- **Persistence:** the full process state (phase, elapsed time, learned
  throttle position, attempts) is saved redundantly in RTC memory and in
  flash (NVS). After a reset the controller rebuilds where it was and checks
  the *live* sensors before acting.
- **Anti-brownout guard:** more than three resets within 10 s discards the saved
  state and forces a safe idle state, so a flaky supply cannot cause repeated
  crank attempts.
- **Telemetry:** periodic uplinks plus an immediate uplink on any relevant
  change. Each uplink reports:
  - engine state (off / running / starting / start-fail / unexpected stop /
    emergency);
  - battery voltage and RPM;
  - throttle setting;
  - control mode.
- **Remote commands (downlink):**
  - `0x01` start
  - `0x02` stop
  - `0x03` / `0x04` throttle jog up and down
  - `0x05` set the start position in absolute terms

  Commands are length- and range-checked, executed only in REMOTE mode, and
  never during an emergency.

### 3.4 Key design decision: learning the start position in the field

The throttle actuator is a DC motor **without position feedback**, and the
right start position differs between engines of different age and wear.
Instead of typing in a fixed time per unit, the operator *jogs* the throttle
with the engine running until it sounds right. Each short pulse moves the
throttle and adjusts the stored reference by the same amount, using the same
mechanism from the buttons or remotely. The learned value is persistent and
is reused on every following start.

### 3.5 Firmware evolution

| Version | Main change |
|---|---|
| v2.4.0 | Integration with the aerator management app: LoRaWAN on, AU915 region, extended uplink with flags and control mode |
| v2.4.1 | Separate codes for *start failed* and *engine stopped unexpectedly*, so faults can be diagnosed remotely |
| v2.5.0 | Automatic RPM control removed; start-position time becomes configurable and persistent |
| v2.6.0 | Typed-in start time replaced by field learning (jog), the same locally and remotely |

### 3.6 Control PCB

The schematic and board were designed in **KiCad 10**.

- **[`AIREADOR MECANICO 1.1/`](<AIREADOR MECANICO 1.1>)** – the board used for
  the prototype, with drill files and a STEP 3D model.
- **[`AIREADOR MECANICO 2.0/`](<AIREADOR MECANICO 2.0>)** – a re-route of the
  same circuit and outline, with every track **placed by script instead of an
  autorouter** ([`ruteo_manual/`](<AIREADOR MECANICO 2.0/ruteo_manual>)):
  - Tracks are octilinear only, at 0°, 45° and 90°. Corners are chamfered, so
    there are no 90° bends and no acute angles.
  - Track widths follow the project's netclasses: 2.0 mm for 12 V, 0.8 mm for
    5 V, 1.0 mm for GND and 0.4 mm for signals.
  - Both sides have GND pours, joined by a grid of stitching vias.
  - [`check_ruteo.py`](<AIREADOR MECANICO 2.0/ruteo_manual/check_ruteo.py>)
    checks the geometry: angles, overlaps, crossings and minimum widths.
    [`construir.sh`](<AIREADOR MECANICO 2.0/ruteo_manual/construir.sh>)
    regenerates the board and runs that checker plus KiCad's DRC with
    schematic parity.
  - Result: 0 geometry problems, 0 clearance errors, 0 unconnected nets and
    0 schematic-parity issues.
  - Revision 2.0 has **not been fabricated yet**.

### 3.7 Enclosure

The enclosure is parametric OpenSCAD. All mounting dimensions (Heltec
position, PCB holes, antenna exit) are taken from the KiCad project and
documented in the `.scad` comments. There are two front-wall variants:

- **Slot** ([`Carcasa_AIREADOR_v1.scad`](Carcasa_AIREADOR_v1.scad)) – easy to
  wire, but not sealed.
- **Cable glands** ([`Carcasa_AIREADOR_v1_PRENSAESTOPAS.scad`](Carcasa_AIREADOR_v1_PRENSAESTOPAS.scad))
  – three individually sealed cable entries, for outdoor installation.

![Enclosure preview](Carcasa_preview.png)

---

## 4. Field testing

Firmware **v2.6.0** was tested on the aerator with these results:

| Scenario | Result |
|---|---|
| Full start and stop cycle under normal operation | ✅ Correct |
| Unexpected ESP32 reset while running | ✅ Restored the last known state without manual action |
| Total power cut while running | ✅ Restored the last known state on power-up, without STOP having been pressed first |
| Stop sequence, deceleration line (IN2) | ✅ Solved with limit-switch position feedback (see below) |

**Finding solved: deceleration relay (IN2).**
- **What happened:** in the "waiting for engine off" phase, IN2 was held high
  continuously until the minimum-throttle limit switch confirmed.
- **Why it was a problem:** unlike the previous phase, this one had no backup
  timeout, so IN2 stayed on if the confirmation never arrived. The firmware
  only knew where the throttle was through the limit switch and the elapsed
  time.
- **Solution:** the stop sequence now uses the minimum-position limit switch
  as real position feedback (`processStop()` → `STOP_WAIT_ENGINE_OFF`):
  - IN2 is driven only while `isAtMinPosition()` is false;
  - as soon as the switch confirms minimum, the actuator is released
    (`setAcel(LOW, LOW)`);
  - only then is the engine-off check run, using voltage and RPM, with a
    15 s backup timeout.

  This fix is part of the firmware in this repository.

---

## 5. Lessons learned

- **Trust physical readings over internal state.** Decisions such as "is the
  engine really running?" or "did the throttle really reach minimum?" use
  live voltage, RPM and the limit switch, not only what the firmware believes.
  This is what made the recovery after power cuts reliable.
- **Use position feedback instead of estimating it.** The IN2 issue came from
  a phase that kept the actuator driven without checking where the throttle
  actually was. Releasing IN2 on the limit-switch confirmation solved it.
  Every waiting state still deserves a timeout, so that a missing or noisy
  sensor never leaves an actuator energized.
- **Remote control must not be weaker than the buttons.** Early remote
  commands demanded stricter states than the physical buttons. After a failed
  start the node could only be recovered on site. The commands now mirror the
  button logic exactly.
- **Match the radio configuration to the network.** The firmware was first
  set to US915, while the network (ChirpStack + gateway) runs AU915. Region
  and channel mask must match the gateway's sub-band.
- **Size the buffers the radio stack writes into.** The session-key arrays
  were declared with 1 byte. The LoRaMac stack writes 16-byte derived keys
  there, which crashed the ESP32 (`Guru Meditation Error: StoreProhibited`)
  until the arrays were sized correctly.
- **Learn the setting in the field rather than computing it.** Without
  position feedback, jog-to-learn gave a reliable start position on engines
  that differ from each other, and the operator needs no configuration.
- **Keep secrets out of the source.** The LoRaWAN keys live in an untracked
  header; only a zeroed template is in the repository.
- **Check the layout with a script, not by eye.** For the PCB 2.0, scripted
  routing plus an automatic geometry checker and DRC gave a board that can
  be regenerated and checked again.

## 6. Next steps

1. **Continuous position feedback:** add a precision multi-turn
   potentiometer on the gearbox output shaft. The limit switch only confirms
   the minimum; a potentiometer would give the position across the whole
   travel. It needs filtering and a deadband against diesel vibration.
2. **Stepper actuator evaluation:**
   - it would give a known position from step counting;
   - check that its torque overcomes the throttle return spring;
   - choose between a self-locking gearbox and direct drive, which needs a
     continuous holding current.
3. Fabricate and test PCB revision 2.0.

---

## Repository layout

| Path | Content |
|---|---|
| `aireador_v2.4.0/` | Firmware (Heltec WiFi LoRa 32 V3) + `lorawan_credentials.h.example` |
| `AIREADOR MECANICO 1.1/` | KiCad project of the prototype PCB (schematic, board, drill, STEP) |
| `AIREADOR MECANICO 2.0/` | KiCad project of the script-routed PCB + `ruteo_manual/` scripts |
| `Carcasa_*.scad`, `*.stl` | Enclosure sources and printable STL (base: slot / gland variants, shared lid) |
| `PCB_aireador.step` | 3D model of the board |
| `Informe_Proyecto_Aireador_v2.6.0.docx` | Full technical report (Spanish) |

## Build

**Firmware**

1. Install the Arduino IDE (or PlatformIO), the Heltec ESP32 board package and
   the Heltec `LoRaWan_APP` library.
2. Copy `aireador_v2.4.0/lorawan_credentials.h.example` to
   `lorawan_credentials.h`, and fill in your device's DevEUI, AppEUI and
   AppKey from your LoRaWAN server. That file is git-ignored.
3. Check that `userChannelsMask` matches your gateway's sub-band.
4. Flash the board over USB-C.

**Enclosure** (OpenSCAD 2021.01)

```bash
openscad -o base.stl -D 'PART="base"' Carcasa_AIREADOR_v1.scad
openscad -o lid.stl  -D 'PART="lid"'  Carcasa_AIREADOR_v1.scad
```

**PCB 2.0 routing** (KiCad 10, uses its bundled Python)

```bash
bash "AIREADOR MECANICO 2.0/ruteo_manual/construir.sh"
```

## Notes

Developed for INGELTRON S.A. and published as a technical portfolio. Code
comments and the report are in Spanish. Real LoRaWAN credentials are not part
of this repository.
