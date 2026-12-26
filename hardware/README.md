# Hardware

Eagle 9.6 files (`.sch` / `.brd`). They can be opened in Eagle or imported into KiCad
(*File → Import → Non-KiCad Project → Eagle*).

## What is actually running

The unit in operation is a **NodeMCU v2 (ESP-12E) wired to the op-amp output stage** of
`Thermostat_with_Relais.sch`. That PCB worked, but was modified long ago; only the boiler control via the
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
| `Thermostat_with_Relais.sch` / `.brd` · [PDF](Thermostat_with_Relais.pdf) | ESP-12E/F board with the op-amp output stage that is still in use, DS18B20, unused relay | Routed, worked; superseded by the NodeMCU build |
| `Thermostat_Bedienteil.sch` / `.brd` · [PDF](Thermostat_Bedienteil.pdf) | Control panel: 128×64 OLED (I²C), 4 push buttons with RC debounce | Routed, in use |

The PDFs show the schematics for anyone without Eagle or KiCad.

> **Work in progress.** The next hardware revision uses an ESP32-C3 SuperMini and an SHT31 temperature sensor. The
> boards are ordered but not tested. [Preview with renderings and schematics (PDF)](ESP32-C3_boards_preview.pdf);
> please do not order or build from it, the design files will follow after the test. Preliminary firmware and pin
> assignment: [../firmware-esp32c3/](../firmware-esp32c3/).
>
## Photos of the running unit

This is a **test build**: an old VRT-QZA with the clock mechanism removed, everything wired in free-floating, to find
out how the electronics can be integrated. The original thermostat PCB with its contacts stays in the housing, so
the unit clips onto the original wall baseplate like the old thermostat. Despite being a test build, it has been
actively controlling the heating for a long time.

| | |
|---|---|
| ![Inside overview](../docs/images/inside-overview.jpg) | ![NodeMCU and DS3231](../docs/images/inside-nodemcu-ds3231.jpg) |
| Inside: NodeMCU, op-amp board and DS3231 on the left, control panel with OLED in the dial window | NodeMCU and DS3231 (flying wires), NTC lead at the bottom |
| ![Op-amp board](../docs/images/inside-opamp-board.jpg) | ![Wiring](../docs/images/inside-wiring.jpg) |
| Hand-etched op-amp board (LM324) | Wiring between NodeMCU and the board in the housing |
| ![Original PCB](../docs/images/vrt-qza-original-pcb.jpg) | ![Display](../docs/images/display.jpg) |
| Original VRT-QZA PCB with the contacts to the baseplate | Control panel in operation |

## Target: clip-on replacement for the VRT-QZA (next revision)

The test build already sits in an old VRT-QZA housing (see photos above), but it is wired free-floating.
The next revision should be reproducible: a PCB (or own clip-on housing) for the **original VRT-QZA / VRT-PZA wall
baseplate**, with no rewiring.

![VRT-QZA baseplate](../docs/images/vrt-qza-baseplate.jpg)

The baseplate has three screw terminals for the wires from the boiler. Next to each screw is a spring contact,
which the thermostat plugs into. The label reads "Nur Kleinspannung / low voltage", **15–24 V, I ≤ 10 mA**,
and shows the terminal assignment for VC/VCW boilers (7, 8, 9).

> **Note on the 10 mA rating:** the label rates the original thermostat at ≤ 10 mA. The ESP and display draw more
> from terminal 7. This has run without problems on a VCW A 182 E for three years, but on other boilers check that
> the 24 V supply stays stable (measure the current and voltage under Wi-Fi load).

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

Older Vaillant boilers (e.g. thermoblock VC/VCW … E series) have a three-pole terminal for an external controller:

| Terminal | Function | Board net |
|---|---|---|
| 7 | +24 V DC from the boiler | `24VDC+` |
| 8 | Control voltage from the controller to the boiler (sets the flow temperature) | `SIGNAL` |
| 9 | Ground | `24VDC-` |

The higher the voltage on terminal 8, the higher the flow temperature. Measured on the original boiler:
about 11.8 V (stage 1) to 16.2 V (stage 9); below that the burner stays off
(see [../docs/messreihe-789-schnittstelle-alt.md](../docs/messreihe-789-schnittstelle-alt.md)).
**Check the terminal assignment of your own boiler in its installation manual before connecting anything.**

Signal chain (unchanged since the beginning, `Thermostat_with_Relais.sch`):

1. The ESP outputs PWM on GPIO2 (1 kHz, 8 bit).
2. The PWM goes through a **wire bridge** straight to C4 (10 µF) and the op-amp input. R4/R5 in the schematic were
   two parallel positions for trying out series resistor values during development; in the final build they are
   replaced by a wire bridge.
3. IC1 (LM324, powered from the boiler's 24 V) amplifies it as a non-inverting amplifier,
   gain 1 + R6/R7 = 1 + 20 k/4.7 k ≈ 5.3, so 3.3 V → ≈ 17 V maximum, and drives terminal 8.
4. "Boiler off" = PWM 0 → 0 V on terminal 8.

Everything is powered by the boiler's 24 V (MP1584 step-down module → 5 V). No mains voltage is involved.

## Output stage parts (from `Thermostat_with_Relais.sch`)

| Ref | Part | Value / type |
|---|---|---|
| IC1 | Quad op-amp | LM324D (SO-14) |
| R4/R5 | – | **wire bridge** (positions were only for trying out values) |
| C4 | Capacitor 0805 | 10 µF |
| R6 | Resistor 0805 | 20 kΩ (feedback) |
| R7 | Resistor 0805 | 4.7 kΩ (to GND) |
| C2 | Capacitor 0805 | 100 nF (op-amp supply) |
| DCDC1 | Step-down module | MP1584 module, set to 5 V |
| – | Terminal block | to boiler terminals 7, 8, 9 |

## Pin assignment of the running unit (NodeMCU)

![Wiring of the running test build](../docs/images/wiring.svg)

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

- Exact measurements of the baseplate contacts and latches for a reproducible version.
