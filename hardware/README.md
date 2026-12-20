# Hardware

Eagle 9.6 files (`.sch` / `.brd`). They can be opened in Eagle or imported into KiCad
(*File → Import → Non-KiCad Project → Eagle*).

| File | Content | Status |
|---|---|---|
| `Archiv/Thermostat_with_Relais.sch` / `.brd` | **Running board** (in use since 2023): ESP-12E/F, 24 V → 5 V → 3.3 V supply, PWM → RC filter → LM324, DS18B20, 5 V relay with potential-free contact | Routed, in operation |
| `Thermostat_Bedienteil.sch` / `.brd` | Control panel: 128×64 OLED (I²C), push buttons with RC debounce | Routed |
| `Thermostat.sch` / `.brd` | New design: optocoupler in the output stage, DS3231 RTC, on-board reset/flash buttons | Draft, **not routed** |
| `Archiv/Thermostat_old_Design.*` | Earlier draft without relay | Not routed |

> **Work in progress.** The next hardware revision is planned with an ESP32, a better built-in temperature
> sensor and a new display and operating concept.
>
> **TODO before release:** Gerber files and a photo of the running board, values of R4/R5.

## Target: clip-on replacement for the VRT-QZA (next revision)

The next revision should clip onto the **original VRT-QZA / VRT-PZA wall baseplate** instead of the old
thermostat, with no rewiring.

![VRT-QZA baseplate](../docs/images/vrt-qza-baseplate.webp)

The baseplate has three screw terminals for the wires from the boiler. Next to each screw is a spring contact,
which the original thermostat plugs into. The plate is labelled "low voltage only".

Requirements for the new board and housing:

| Topic | Requirement |
|---|---|
| Contacts | Three pins at exactly the positions of the baseplate's spring contacts (7 / 8 / 9) |
| Mounting | Housing hooks into the baseplate's top latches and snaps in like the original; no screws |
| Outline | Same footprint as the VRT-QZA, so the wall stays covered |
| Supply | Only the 24 V from terminal 7; ESP32 Wi-Fi peaks (~0.5 A at 3.3 V) need a buck converter plus buffer capacitors |
| Room sensor | Thermally separated from the buck converter, regulator and ESP32 (bottom of the housing, own air slots, slots in the PCB); e.g. SHT4x instead of NTC |
| Display / controls | New concept, to be defined |

> **TODO:** measure the baseplate with calipers: pin positions and diameter of the spring contacts,
> latch geometry, outer dimensions, and which contact is terminal 7, 8 and 9. Check that the VRT-PZA baseplate
> is identical.

## How the 7-8-9 interface is driven

Older Vaillant boilers (e.g. VCW … E series) have a three-pole terminal for an external controller:

| Terminal | Function | Board net |
|---|---|---|
| 7 | +24 V DC from the boiler | `24VDC+` |
| 8 | Control voltage from the controller to the boiler (sets the flow temperature) | `SIGNAL` |
| 9 | Ground | `24VDC-` |

The higher the voltage on terminal 8, the higher the flow temperature. Measured on the original boiler:
about 11.8 V (stage 1) to 16.2 V (stage 9); below that the burner stays off
(see [../docs/messreihe-789-schnittstelle-alt.md](../docs/messreihe-789-schnittstelle-alt.md)).
**Check the terminal assignment of your own boiler in its installation manual before connecting anything.**

Signal chain on the running board (`Archiv/Thermostat_with_Relais.sch`):

1. The ESP outputs PWM on GPIO2 (1 kHz, 8 bit). Jumper JP1 routes GPIO2 either to the PWM stage or to the relay.
2. R4/R5 and C4 (10 µF) smooth the PWM into a DC voltage.
3. IC1 (LM324, powered from the boiler's 24 V) amplifies it as a non-inverting amplifier,
   gain 1 + R6/R7 = 1 + 20 k/4.7 k ≈ 5.3, so 3.3 V → ≈ 17 V maximum, and drives terminal 8.
4. Optional: relay K1 (driven by Q1) provides a potential-free contact on X1 (IN/OUT),
   e.g. for a room-thermostat input. The current firmware does not use it.

The new draft `Thermostat.sch` puts an optocoupler (LTV816) between the ESP and the filter and adds D1 at the
output and D2 in the op-amp supply.

The whole board is powered by the boiler's 24 V (MP1584 step-down module → 5 V, LD1117 → 3.3 V).
No mains voltage is involved.

## Bill of materials (running board, `Archiv/Thermostat_with_Relais.sch`)

| Ref | Part | Value / type |
|---|---|---|
| IC2 | WiFi module | ESP-12E or ESP-12F |
| IC1 | Quad op-amp | LM324D (SO-14) |
| U1 | LDO regulator | LD1117S33 (SOT-223) |
| DCDC1 | Step-down module | MP1584 module (set to 5 V) |
| U2 | Temperature sensor | DS18B20 (TO-92) |
| K1 | Relay | 5 V, NA5WK |
| Q1 | NPN transistor | MMBTA42 |
| D1 | Diode (relay flyback) | MicroMELF |
| R1 | Resistor 0805 | 100 kΩ |
| R2, R7 | Resistors 0805 | 4.7 kΩ |
| R4, R5 | Resistors 0805 | RC filter – **value TODO** |
| R6 | Resistor 0805 | 20 kΩ |
| R8 | Resistor 0805 | 10 kΩ |
| R9, R10 | Resistors 0805 | 470 Ω |
| C1, C2 | Capacitors 0805 | 100 nF |
| C3, C4 | Capacitors 0805 | 10 µF |
| X1 | Terminal block 5-pole, 5.0 mm (PTS 1,5/5) | 24 V−, 24 V+, SIGNAL, relay IN, relay OUT |
| JP1 | Pin header 1×3 | PWM / GPIO2 / relay select |
| JP2 | Pin header 1×6 | FTDI programming |
| JP3, JP4 | Pin headers 1×2 | Flash, Reset |
| JP5 | Pin header 1×7 | to control panel (buttons) |
| JP6 | Pin header 1×4 | I²C to control panel |

Control panel (`Thermostat_Bedienteil.sch`): 128×64 SSD1306 OLED (I²C), 4 push buttons,
per button 1 kΩ + 10 kΩ + 10 nF (RC debounce).

## Known differences between hardware files and firmware

The firmware in `../firmware` runs on the installation, but its pin assignment does not fully match the
schematics:

| Function | Firmware (`config.h`) | Schematics |
|---|---|---|
| Button "flow down" (TASTER4) | GPIO13 | not drawn; GPIO13 is the DS18B20 |
| Room temperature | NTC on A0 | DS18B20 on GPIO13 |
| ADC scale | 3.2 V (NodeMCU divider) | bare ESP-12 has 1.0 V |
| RTC | DS3231 (optional) | only in the new draft `Thermostat.sch` |

The control panel has 4 buttons drawn, the firmware uses 5.

> **TODO before release:** document how the running unit is actually wired (modifications on the board),
> or align `config.h` with the schematic.
