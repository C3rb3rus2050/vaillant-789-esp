# Vaillant 7-8-9 ESP controller

**WiFi/MQTT control for older Vaillant gas boilers via the analog 7-8-9 terminal.**
Switch the boiler on and off and set the flow temperature from Home Assistant, Node-RED or any MQTT client,
with physical buttons, an OLED display and a safe stand-alone fallback.

🇩🇪 [Deutsche Version](README.de.md)

> 🚧 **Work in progress** – started in 2020, running stable 24/7 on a **Vaillant thermoblock VCW A 182 E** since 2023, still being developed
> (the ESP32-C3 firmware is **preliminary and not yet tested on real hardware**; see the roadmap).

<p>
  <img src="docs/images/vrt-qza-front.jpg" width="49%" alt="The controller inside an original VRT-QZA housing on the wall">
  <img src="docs/images/display.jpg" width="40%" alt="OLED display with time, room temperature, heating state, flow stage and setpoint">
</p>

*Left: test build inside the housing of an old Vaillant VRT-QZA, on the original wall baseplate.
Right: the display with time, heating state, flow stage and setpoint.*

## Why

Newer Vaillant boilers speak eBUS and are well covered by [ebusd](https://github.com/john30/ebusd).
Many older units only have the **7-8-9 terminal** for an external room controller: a 24 V supply plus an analog
control voltage that sets the flow temperature. This project replaces the old controller with an ESP8266.

### Plug & play replacement for the VRT-QZA

The idea: a **drop-in replacement for the Vaillant VRT-QZA / VRT-PZA room thermostat**. Take the old
thermostat off the wall and clip the new unit onto the **original wall baseplate**. No new cables, no screwing
on terminals, no changes in the boiler. Going back to the original thermostat takes seconds.

<img src="docs/images/vrt-qza-baseplate.jpg" width="420" alt="Original VRT-QZA wall baseplate with the 7-8-9 terminals">

*Original VRT-QZA wall baseplate: the three wires from the boiler (terminals 7, 8, 9) stay where they are.*

**Today** there is a test build: an old VRT-QZA with the clock mechanism removed, and NodeMCU, op-amp board,
RTC and control panel wired in free-floating (see [hardware/](hardware/)). It was made to find out how everything
can be integrated, but it clips onto the original baseplate and has been controlling the heating for a long time.
**Goal** is a version anyone can rebuild without hand wiring: one PCB or a clip-on housing that fits the baseplate.

## Features

- **Flow temperature in 9 stages** (≈ 32 °C … 84 °C measured), generated as PWM → filtered → amplified to the
  11.8–16.2 V control voltage of terminal 8
- **Boiler on/off** over MQTT, from the dashboard or by button
- **Buttons and dashboard stay in sync**: setpoint, flow stage and on/off live on the ESP, survive reboots and
  are reported back over MQTT
- **Safe start**: after a reboot the boiler stays off until the controller (Node-RED) checks in (max. 3 min)
- **Fallback mode**: no heartbeat for 15 min → the ESP regulates on its own using a local NTC sensor,
  incl. frost protection at 12 °C
- **Never blocks**: works without WiFi, MQTT, internet, display or RTC
- OLED display with night dimming, DS3231 RTC as time backup, NTP with automatic DST, OTA updates
- JSON status topic with mode, stage, sensor value and RSSI

## ⚠️ Safety and disclaimer

This project interfaces with a **gas-fired appliance**. Use at your own risk; no warranty of any kind (see licenses).

- The boiler's own safety devices (flame monitoring, overheat cut-off, pressure switch) are **not touched**.
  The board only uses the low-voltage 7-8-9 interface that Vaillant provides for external controllers.
- Only work on the boiler with power disconnected. Do not open the gas or flue side.
- Check the terminal assignment in the installation manual of **your** boiler before connecting anything.
- If in doubt, ask a qualified heating engineer. Modifications may affect warranty or insurance.

## Compatibility

| Boiler | Status |
|---|---|
| Vaillant thermoblock VCW A 182 E | ✅ running since 2023 |
| Room thermostat being replaced | VRT-QZA (VRT-PZA probably identical baseplate) |
| other Vaillant units with 7-8-9 terminal | ❓ probably — please [report your boiler](https://github.com/C3rb3rus2050/vaillant-789-esp/issues/new?template=compatibility.yml) |

## How it works

```
Home Assistant / Node-RED ──MQTT──► ESP8266 ──PWM──► smoothing ─► LM324 (×5.3) ──► terminal 8
                                       ▲                                           terminal 7: +24 V
                         buttons, OLED, NTC, DS3231                                terminal 9: GND
```

The control logic (heating curve, room control, schedules) runs in Node-RED or Home Assistant.
The ESP executes `on/off` and `stage 1–9` and takes over on its own if the controller goes silent.

## Repository layout

| Folder | Content |
|---|---|
| [`firmware/`](firmware/) | ESP8266 firmware (PlatformIO, Arduino framework), the version in operation |
| [`firmware-esp32c3/`](firmware-esp32c3/) | ESP32-C3 firmware for the next hardware revision (SHT31 sensor, buttons via PCF8574), **preliminary, untested on hardware** |
| [`hardware/`](hardware/) | Eagle schematics and boards, bill of materials, interface description |
| [`docs/`](docs/) | Measurements of the 7-8-9 interface, OTA guide |
| [`examples/`](examples/) | Node-RED flow and Home Assistant package to get started |

## Quick start

1. Build the hardware, see [hardware/README.md](hardware/README.md).
2. Install [PlatformIO](https://platformio.org/).
3. `cp firmware/include/secrets_example.h firmware/include/secrets.h` and enter WiFi/MQTT credentials.
4. Check the sensor and board settings in `firmware/include/config.h`.
5. Flash: `cd firmware && pio run -e esp8266 -t upload`
6. Your controller must publish `home/vaillant/esp1/Reboot = 1` regularly (heartbeat, at least every 15 min)
   plus `heaterOn/Off` and `Vorlauftemp`, see the MQTT table below. Ready-made starting points for
   Node-RED and Home Assistant: [examples/](examples/).

Details: [firmware/README.md](firmware/README.md).

## MQTT topics

Base topic: `home/vaillant/esp1/` (configurable in `config.h`).

| Direction | Topic | Payload | Meaning |
|---|---|---|---|
| → ESP | `heaterOn/Off` | `on` / `off` | Boiler on/off (result of your control logic, retained) |
| → ESP | `Vorlauftemp` | `1`–`9` | Flow temperature stage (retained) |
| → ESP | `Reboot` | `1` / `0` | `1` = controller alive (heartbeat), `0` = restart ESP |
| → ESP | `cmd/setpoint` | `10`–`28` | Room setpoint (dashboard) |
| → ESP | `cmd/vorlauf` | `1`–`9` | Manual flow stage (dashboard) |
| → ESP | `cmd/enabled` | `on` / `off` | Heating enabled |
| → ESP | `automode` | `on` / `off` | Automatic mode: locks setpoint/stage buttons |
| → ESP | `cmd/display` | `auto` / `on` / `off` | Display power |
| → ESP | `cmd/brightness_day`, `cmd/brightness_night` | `1`–`100` | Display brightness in % |
| → ESP | `targetTemp`, `current-temperature/get`, `HeizungStatus` | text | Display only |
| ESP → | `state/setpoint`, `state/vorlauf`, `state/enabled` | value | Current settings (retained) |
| ESP → | `status` | JSON | Mode, stage, flow temp, sensor, RSSI, uptime (retained). ESP32-C3: `humidity` and `buttons_ok` instead of `adc` |
| ESP → | `online` | `1` / `0` | Online state (last will) |
| ESP → | `Watchdog` | `Alive` | Every 60 s |
| ESP → | `fallback/temperature` | °C | Local sensor reading (NTC, ESP32-C3: SHT31) |

## Measured flow temperatures

| Stage | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| Control voltage (V) | 11.8 | 12.4 | 12.9 | 13.5 | 14.0 | 14.6 | 15.1 | 15.7 | 16.2 |
| Flow temperature (°C, mean) | 32 | 36 | 42 | 47 | 52 | 57 | 67 | 76 | 84 |

Voltages are interpolated between the measured end points; temperatures measured on a VCW A 182 E,
see [docs/](docs/). Your system will differ.

## Roadmap

- [ ] **Clip-on housing for the original VRT-QZA/VRT-PZA baseplate** (plug & play, no rewiring) – 🙋 help wanted
- [ ] Next hardware revision on an **ESP32-C3**: preliminary [firmware](firmware-esp32c3/) written, boards ordered, test on real hardware pending
- [ ] Better built-in room temperature sensor (SHT31, supported by the ESP32-C3 firmware, test pending)
- [ ] New display and operating concept
- [ ] Home Assistant MQTT discovery (boiler appears as `climate` entity automatically)
- [ ] ESPHome configuration as an alternative firmware
- [ ] Gerber files and photos
- [ ] Reports from other boiler models

## Similar projects

- [vaillant-789-thermostat](https://github.com/The-BlackJack/vaillant-789-thermostat) by The-BlackJack: wall thermostat for the 7-8-9 interface with
  ESP32-C3, ESPHome, e-paper display, KiCad boards and a 3D-printed enclosure. Replaces a calorMATIC 332, tested on an
  atmoTEC VCW 194/3-C-HL (documentation in German).

> ⚠️ **The terminals are assigned differently there:** supply (24 V) on terminal 8 and control signal on terminal 7. On the
> thermoblock used here it is the other way round. Measure your boiler first; the two circuits are not interchangeable.

## Contributing

This is a hobby project, developed alongside a full-time job and family. Progress comes in bursts, and answers
to issues can take a while. Support is best effort.

Help is very welcome, especially:
- **3D/housing design** for the clip-on VRT-QZA replacement
- measurements and reports from other boilers
- Home Assistant / ESPHome integration

Issues and pull requests are welcome.
Documentation and code comments are partly German; English contributions are fine.

## License

- Firmware, documentation and examples: [GPL-3.0](LICENSE) – modified versions that are distributed must also be released under GPL-3.0
- Hardware (schematics, boards): [CERN-OHL-S-2.0](hardware/LICENSE) – the hardware counterpart of the GPL: modified boards that are distributed must also be released under CERN-OHL-S

Copyright © 2023-2026 C3rb3rus2050

Vaillant is a trademark of Vaillant GmbH. This project is not affiliated with or endorsed by Vaillant.
