# Examples

Starting points for connecting the ESP to a controller. The ESP itself only switches the boiler and sets the flow
stage. **Your controller decides when to heat.**

> These examples are written against the firmware's MQTT topics but are **not tested on the author's
> installation**, which runs its own, much larger Node-RED setup. Feedback and fixes are welcome.

## What every controller must do

| Topic (base `home/vaillant/esp1/`) | Payload | Retained | Why |
|---|---|---|---|
| `Reboot` | `1` | **no** | Heartbeat, at least every 15 min (examples: every 60 s). Without it the ESP switches to fallback mode. **Never send `0`**, it restarts the ESP |
| `heaterOn/Off` | `on` / `off` | yes | Boiler on/off |
| `Vorlauftemp` | `1`–`9` | yes | Flow temperature stage |

After a restart the ESP keeps the boiler off until the first heartbeat arrives (max. 3 min).
All topics: [../README.md](../README.md#mqtt-topics).

## Node-RED

[`node-red/vaillant-esp-minimal.json`](node-red/vaillant-esp-minimal.json): import via menu ☰ → Import, then set
the broker address in the node "MQTT broker" and deploy. The flow contains:

1. Heartbeat `Reboot = 1` every 60 s
2. Test buttons for boiler on/off and flow stage 3 / 5
3. A very simple heating curve (outdoor temperature → stage 1–9) as a starting point
4. Debug output of `status`, `online` and the button settings

Only core nodes are used, no extra palettes needed.

## Home Assistant

[`home-assistant/vaillant_789.yaml`](home-assistant/vaillant_789.yaml) is a
[package](https://www.home-assistant.io/docs/configuration/packages/) with MQTT entities. Copy it to
`<config>/packages/` and enable packages in `configuration.yaml`:

```yaml
homeassistant:
  packages: !include_dir_named packages
```

You get a device "Vaillant" with:

| Entity | Type | Function |
|---|---|---|
| Therme | switch | boiler on/off (`heaterOn/Off`) |
| Heizung freigegeben | switch | main switch, same as the button on the unit |
| Vorlaufstufe | select | flow stage 1–9 |
| Raum-Soll | number | setpoint stored on the ESP (display, fallback mode) |
| Raumtemperatur, Vorlauf (Stufe), Betriebsart | sensor | from the status JSON |
| WLAN-Signal, Online | diagnostic | |

The package also contains the **required heartbeat automation**.

[`home-assistant/room_control_example.yaml`](home-assistant/room_control_example.yaml) is optional: a simple
on/off room thermostat (setpoint ± 0.3 °C) using the ESP's own sensor. Check the entity IDs before using it.

Node-RED and Home Assistant should not both control the boiler at the same time.
