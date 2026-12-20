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

## Pin assignment of the running board

Source: schematic `Archiv/Thermostat_with_Relais.sch`, control panel `Thermostat_Bedienteil.sch` and
`firmware/include/config.h`. Rows marked ⚠️ do not match between schematic and firmware; there the running unit
was presumably modified by hand (**to be confirmed**).

### ESP-12E/F (IC2)

| GPIO | Net in schematic | Use in firmware | Notes |
|---|---|---|---|
| GPIO2 | `GPIO2` → JP1 pin 2 | `PIN_HEATER`: PWM output to the boiler | Jumper JP1 2–1 = PWM stage, 2–3 = relay. Must be HIGH at boot |
| GPIO4 | `SDA` | I²C SDA (OLED, DS3231) | to JP6 pin 4 |
| GPIO5 | `SCL` | I²C SCL (OLED, DS3231) | to JP6 pin 3 |
| GPIO16 | `TASTER1` → JP5 pin 1 | `PIN_TASTER3`: room setpoint up | |
| GPIO12 | `TASTER2` → JP5 pin 2 | `PIN_TASTER2`: room setpoint down | |
| GPIO14 | `TASTER3` → JP5 pin 3 | `PIN_TASTER5`: flow stage up | |
| GPIO15 | `TASTER5` → JP5 pin 5 | `PIN_TASTER1`: heating on/off | Pull-down (1 kΩ on the control panel); must be LOW at boot |
| ⚠️ GPIO13 | `TEMP` (DS18B20 data, 4.7 kΩ pull-up R2) | `PIN_TASTER4`: flow stage down | JP5 pin 4 is not connected in the schematic |
| ⚠️ A0 (ADC) | not connected | NTC room sensor (voltage divider) | `ADC_FULLSCALE_V` = 3.2 assumes a NodeMCU-style divider; a bare ESP-12 measures 0–1.0 V |
| GPIO0 | `GPIO0` → R9 470 Ω → JP3 | boot mode | close JP3 while resetting = flash mode |
| RST | `RST` → R10 470 Ω → JP4 | reset | close JP4 = reset |
| GPIO1 / GPIO3 | `RX` / `TX` → JP2 | serial log, 115200 baud | |
| EN | VCC | – | |

Relay K1 (via R1 100 kΩ → Q1) is driven from JP1 pin 3 (`REL`). The firmware has no relay output; it is only
used if JP1 is set to 2–3, and then GPIO2 switches the relay instead of the PWM stage.

### Connectors

**X1 – boiler (5-pole, 5.0 mm)**

| Pin | Net | Boiler terminal |
|---|---|---|
| 1 | `24VDC-` | 9 (ground) |
| 2 | `24VDC+` | 7 (+24 V) |
| 3 | `SIGNAL` | 8 (control voltage) |
| 4 | `IN` | relay contact (potential-free) |
| 5 | `OUT` | relay contact (potential-free) |

**JP5 – buttons to control panel (1×7)**, buttons switch to VCC (active high)

| Pin | Net | GPIO | Button on control panel | Function (firmware) |
|---|---|---|---|---|
| 1 | `TASTER1` | 16 | S1 | setpoint up |
| 2 | `TASTER2` | 12 | S3 | setpoint down |
| 3 | `TASTER3` | 14 | S5 | flow stage up |
| 4 | – | ⚠️ (13 in firmware) | not drawn | flow stage down |
| 5 | `TASTER5` | 15 | S4 | heating on/off |
| 6 | `VCC` | | | 3.3 V |
| 7 | `GND` | | | |

**JP6 – I²C to control panel (1×4):** 1 VCC (3.3 V) · 2 GND · 3 SCL · 4 SDA. The OLED (SSD1306, address 0x3C) sits
on the control panel.

**JP2 – FTDI programming (1×6):** 2 RX (← ESP TXD) · 3 TX (→ ESP RXD) · 4 VCC (3.3 V) · 6 GND · 1, 5 not connected.
Use a 3.3 V adapter.

**JP1 – output select (1×3):** 1 PWM stage · 2 GPIO2 · 3 relay driver.

**JP3 / JP4:** flash / reset jumpers.

### Open points

- ⚠️ How is the 5th button (flow stage down) wired to GPIO13 on the running unit, and is the DS18B20 fitted?
- ⚠️ How is the NTC connected to A0 (series resistor, NTC to GND or to 3.3 V)? Firmware: 100 kΩ NTC (B 3950)
  with 100 kΩ series resistor, `NTC_TO_GND = false`.
- Is a DS3231 RTC connected (e.g. via JP6)? The firmware works without it.
- R8 (10 kΩ) has both ends on VCC in the schematic, probably an intended EN pull-up.
- Values of R4/R5 (PWM filter).
