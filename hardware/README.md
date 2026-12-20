# Hardware

Eagle 9.6 files (`.sch` / `.brd`). They can be opened in Eagle or imported into KiCad
(*File → Import → Non-KiCad Project → Eagle*).

## What is actually running

The unit in operation is a **NodeMCU v2 (ESP-12E) wired to the op-amp output stage** of
`Archiv/Thermostat_with_Relais.sch`. That PCB worked, but was modified long ago; only the boiler control via the
op-amp has stayed the same since the beginning. In detail:

| Part | Running unit |
|---|---|
| Controller | NodeMCU v2 (ESP-12E), powered from the boiler's 24 V via step-down |
| Boiler control | PWM → RC filter → LM324 (×5.3) → terminal 8, **unchanged** from `Thermostat_with_Relais.sch` |
| Room sensor | NTC on A0 (NodeMCU voltage divider, 0–3.2 V) |
| RTC | DS3231 module, added with flying wires on the I²C bus |
| Display | 128×64 SSD1306 OLED (I²C) |
| Buttons | 5 push buttons, active high |
| Relay | on the PCB, **never used** |

## Files

| File | Content | Status |
|---|---|---|
| `Archiv/Thermostat_with_Relais.sch` / `.brd` | ESP-12E/F board with the op-amp output stage that is still in use, DS18B20, unused relay | Routed, worked; superseded by the NodeMCU build |
| `Thermostat_Bedienteil.sch` / `.brd` | Control panel: 128×64 OLED (I²C), 4 push buttons with RC debounce | Routed |
| `Thermostat.sch` / `.brd` | New design: optocoupler in the output stage, DS3231 on board, reset/flash buttons | Draft, **not routed** |
| `Archiv/Thermostat_old_Design.*` | Earlier draft | Not routed |

> **Work in progress.** The next hardware revision is planned with an ESP32, a better built-in temperature
> sensor, a new display and operating concept, and as a clip-on replacement for the VRT-QZA.
>
> **TODO:** photo of the running unit, values of R4/R5.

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

Signal chain (unchanged since the beginning, `Archiv/Thermostat_with_Relais.sch`):

1. The ESP outputs PWM on GPIO2 (1 kHz, 8 bit).
2. R4/R5 and C4 (10 µF) smooth the PWM into a DC voltage.
3. IC1 (LM324, powered from the boiler's 24 V) amplifies it as a non-inverting amplifier,
   gain 1 + R6/R7 = 1 + 20 k/4.7 k ≈ 5.3, so 3.3 V → ≈ 17 V maximum, and drives terminal 8.
4. "Boiler off" = PWM 0 → 0 V on terminal 8.

Everything is powered by the boiler's 24 V (MP1584 step-down module → 5 V). No mains voltage is involved.

The new draft `Thermostat.sch` puts an optocoupler (LTV816) between the ESP and the filter and adds D1 at the
output and D2 in the op-amp supply.

## Output stage parts (from `Archiv/Thermostat_with_Relais.sch`)

| Ref | Part | Value / type |
|---|---|---|
| IC1 | Quad op-amp | LM324D (SO-14) |
| R4, R5 | Resistors 0805 | PWM filter – **value TODO** |
| C4 | Capacitor 0805 | 10 µF |
| R6 | Resistor 0805 | 20 kΩ (feedback) |
| R7 | Resistor 0805 | 4.7 kΩ (to GND) |
| C2 | Capacitor 0805 | 100 nF (op-amp supply) |
| DCDC1 | Step-down module | MP1584 module, set to 5 V |
| – | Terminal block | to boiler terminals 7, 8, 9 |

## Pin assignment of the running unit (NodeMCU)

Source: `firmware/include/config.h`, which runs unchanged on the unit.

| NodeMCU pin | GPIO | Function | Notes |
|---|---|---|---|
| D4 | GPIO2 | PWM to the op-amp stage (`PIN_HEATER`) | must be HIGH at boot; on-board LED on the same pin |
| D2 | GPIO4 | I²C SDA (OLED, DS3231) | |
| D1 | GPIO5 | I²C SCL (OLED, DS3231) | |
| D8 | GPIO15 | button heating on/off | must be LOW at boot (pull-down) |
| D6 | GPIO12 | button room setpoint down | |
| D0 | GPIO16 | button room setpoint up | no internal pull-up/-down on GPIO16 |
| D7 | GPIO13 | button flow stage down | |
| D5 | GPIO14 | button flow stage up | |
| A0 | ADC | NTC room sensor | NodeMCU divider, full scale 3.2 V |
| VIN | – | 5 V from the step-down module | |
| GND | – | common ground with boiler terminal 9 | |

Buttons switch to 3.3 V (active high) and need a pull-down each; the control panel `Thermostat_Bedienteil.sch`
uses 1 kΩ to GND plus 10 kΩ / 10 nF RC debounce per button.

NTC wiring as configured in the firmware: 3.3 V – NTC 100 kΩ (B 3950) – A0 – 100 kΩ – GND
(`NTC_TO_GND = false`), calibrated with `TEMP_OFFSET`.

I²C addresses: OLED 0x3C, DS3231 0x68.

### Open points

- Values of R4/R5 (PWM filter).
- Photo of the running unit.
