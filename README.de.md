# Vaillant 7-8-9 ESP-Steuerung

**WLAN/MQTT-Steuerung für ältere Vaillant-Gasthermen über die analoge 7-8-9-Schnittstelle.**
Therme ein- und ausschalten und die Vorlauftemperatur einstellen, aus Home Assistant, Node-RED oder jedem
MQTT-Client. Mit Tastern, OLED-Display und einem sicheren Notbetrieb ohne Server.

🇬🇧 [English version](README.md)

> 🚧 **Work in progress** – 2020 begonnen, läuft seit 2023 stabil rund um die Uhr an einer **Vaillant thermoblock VCW A 182 E** und wird
> weiterentwickelt (die Firmware für den ESP32-C3 ist **vorläufig und noch nicht auf echter Hardware getestet**).

<p>
  <img src="docs/images/vrt-qza-front.jpg" width="49%" alt="Die Steuerung im Gehäuse eines originalen VRT-QZA an der Wand">
  <img src="docs/images/display.jpg" width="40%" alt="OLED-Display mit Uhrzeit, Raumtemperatur, Heizstatus, Vorlaufstufe und Soll">
</p>

*Links: Versuchsaufbau im Gehäuse eines alten Vaillant VRT-QZA, auf der originalen Wand-Grundplatte.
Rechts: das Display mit Uhrzeit, Heizstatus, Vorlaufstufe und Soll.*

## Warum

Neuere Vaillant-Thermen sprechen eBUS und sind mit [ebusd](https://github.com/john30/ebusd) gut abgedeckt.
Viele ältere Geräte haben nur die **Klemmen 7-8-9** für einen externen Regler: 24 V Versorgung und eine analoge
Steuerspannung, die die Vorlauftemperatur vorgibt. Dieses Projekt ersetzt den alten Regler durch einen ESP8266.

### Plug & Play statt VRT-QZA

Die Idee: ein **direkter Ersatz für den Vaillant-Raumregler VRT-QZA / VRT-PZA**. Alten Regler von der Wand
abziehen, neues Gerät auf die **originale Wand-Grundplatte** aufclipsen. Keine neuen Kabel, nichts an den Klemmen
schrauben, nichts an der Therme ändern. Der Rückbau auf den Originalregler dauert Sekunden.

<img src="docs/images/vrt-qza-baseplate.jpg" width="420" alt="Originale Grundplatte des VRT-QZA mit den Klemmen 7-8-9">

*Originale Grundplatte des VRT-QZA: die drei Adern von der Therme (Klemmen 7, 8, 9) bleiben, wie sie sind.*

**Heute** gibt es einen Versuchsaufbau: ein alter VRT-QZA, Uhrwerk entfernt, NodeMCU, OPV-Platine, RTC und
Bedienteil frei schwebend eingebaut (siehe [hardware/](hardware/)). Er sollte zeigen, wie sich alles integrieren
lässt, sitzt aber auf der originalen Grundplatte und steuert die Heizung schon lange im echten Betrieb.
**Ziel** ist eine Version, die jeder ohne Verdrahtung nachbauen kann: eine Platine oder ein Aufsteckgehäuse
passend zur Grundplatte.

## Funktionen

- **Vorlauftemperatur in 9 Stufen** (gemessen ≈ 32 °C … 84 °C): PWM → geglättet → verstärkt auf die
  Steuerspannung von 11,8–16,2 V an Klemme 8
- **Therme ein/aus** per MQTT, Dashboard oder Taster
- **Taster und Dashboard synchron**: Soll, Vorlaufstufe und Ein/Aus verwaltet der ESP, sie überstehen Neustarts
  und werden per MQTT zurückgemeldet
- **Sicherer Start**: nach einem Neustart bleibt die Therme aus, bis der Regler (Node-RED) sich meldet (max. 3 min)
- **Notbetrieb**: 15 min ohne Lebenszeichen → der ESP regelt selbst nach einem NTC-Fühler,
  inkl. Frostschutz bei 12 °C
- **Blockiert nie**: läuft ohne WLAN, MQTT, Internet, Display oder RTC weiter
- OLED-Display mit Nachtabsenkung, DS3231 als Gangreserve, NTP mit Sommer-/Winterzeit, OTA-Updates
- Status als JSON mit Betriebsart, Stufe, Fühlerwert und WLAN-Signal

## ⚠️ Sicherheit und Haftung

Das Projekt greift in die Steuerung eines **Gasgeräts** ein. Nutzung auf eigene Gefahr, ohne jede Gewähr
(siehe Lizenzen).

- Die Sicherheitseinrichtungen der Therme (Flammenüberwachung, Überhitzungsschutz, Druckwächter) bleiben
  **unberührt**. Die Platine nutzt nur die Kleinspannungs-Schnittstelle 7-8-9, die Vaillant für externe Regler
  vorsieht.
- Nur im stromlosen Zustand an der Therme arbeiten. Gas- und Abgasseite nicht öffnen.
- Die Klemmenbelegung vor dem Anschließen in der Installationsanleitung **deiner** Therme prüfen.
- Im Zweifel einen Heizungsfachbetrieb fragen. Umbauten können Gewährleistung oder Versicherung berühren.

## Kompatibilität

| Therme | Stand |
|---|---|
| Vaillant thermoblock VCW A 182 E | ✅ läuft seit 2023 |
| Ersetzter Raumregler | VRT-QZA (VRT-PZA vermutlich gleiche Grundplatte) |
| andere Vaillant-Geräte mit 7-8-9-Klemme | ❓ wahrscheinlich – bitte [deine Therme melden](https://github.com/C3rb3rus2050/vaillant-789-esp/issues/new?template=compatibility.yml) |

## Aufbau

```
Home Assistant / Node-RED ──MQTT──► ESP8266 ──PWM──► Glättung ─► LM324 (×5,3) ──► Klemme 8
                                       ▲                                          Klemme 7: +24 V
                         Taster, OLED, NTC, DS3231                                Klemme 9: Masse
```

Die eigentliche Regelung (Heizkurve, Einzelraumregelung, Zeitpläne) läuft in Node-RED oder Home Assistant.
Der ESP setzt `ein/aus` und `Stufe 1–9` um und übernimmt selbst, wenn der Regler schweigt.

## Ordner

| Ordner | Inhalt |
|---|---|
| [`firmware/`](firmware/) | ESP8266-Firmware (PlatformIO, Arduino), die Version im Betrieb |
| [`firmware-esp32c3/`](firmware-esp32c3/) | ESP32-C3-Firmware für die nächste Hardware-Version (Fühler SHT31, Taster über PCF8574), **vorläufig, auf Hardware ungetestet** |
| [`hardware/`](hardware/) | Eagle-Schaltpläne und Platinen, Stückliste, Beschreibung der Schnittstelle |
| [`docs/`](docs/) | Messreihen der 7-8-9-Schnittstelle, OTA-Anleitung |
| [`examples/`](examples/) | Node-RED-Flow und Home-Assistant-Paket für den Einstieg |

## Schnellstart

1. Hardware aufbauen, siehe [hardware/README.md](hardware/README.md).
2. [PlatformIO](https://platformio.org/) installieren.
3. `firmware/include/secrets_example.h` nach `secrets.h` kopieren, WLAN und MQTT eintragen.
4. Fühler- und Board-Einstellungen in `firmware/include/config.h` prüfen.
5. Flashen: `cd firmware && pio run -e esp8266 -t upload`
6. Der Regler muss regelmäßig `home/vaillant/esp1/Reboot = 1` senden (Lebenszeichen, mindestens alle 15 min),
   dazu `heaterOn/Off` und `Vorlauftemp`. Alle Topics: siehe [README.md](README.md#mqtt-topics).
   Fertige Startpunkte für Node-RED und Home Assistant: [examples/](examples/).

Details: [firmware/README.md](firmware/README.md).

## Gemessene Vorlauftemperaturen

| Stufe | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| Steuerspannung (V) | 11,8 | 12,4 | 12,9 | 13,5 | 14,0 | 14,6 | 15,1 | 15,7 | 16,2 |
| Vorlauf (°C, Mittel) | 32 | 36 | 42 | 47 | 52 | 57 | 67 | 76 | 84 |

Spannungen zwischen den gemessenen Endpunkten interpoliert, Temperaturen gemessen an einer VCW A 182 E,
siehe [docs/](docs/). Jede Anlage weicht ab.

## Geplant

- [ ] **Aufsteckgehäuse für die originale Grundplatte VRT-QZA/VRT-PZA** (Plug & Play, ohne Umverdrahtung) – 🙋 Hilfe gesucht
- [ ] Nächste Hardware-Version mit **ESP32-C3**: vorläufige [Firmware](firmware-esp32c3/) geschrieben, Platinen bestellt, Test auf echter Hardware offen
- [ ] Besserer eingebauter Raumtemperatur-Sensor (SHT31, von der ESP32-C3-Firmware unterstützt, Test offen)
- [ ] Neues Display und neues Bedienkonzept
- [ ] Home Assistant MQTT Discovery (Therme erscheint automatisch als `climate`-Entität)
- [ ] ESPHome-Konfiguration als alternative Firmware
- [ ] Gerber-Dateien und Fotos
- [ ] Rückmeldungen zu anderen Thermen

## Ähnliche Projekte

- [vaillant-789-thermostat](https://github.com/The-BlackJack/vaillant-789-thermostat) von The-BlackJack: Wandthermostat für die
  7-8-9-Schnittstelle mit ESP32-C3, ESPHome, E-Paper-Display, KiCad-Platinen und 3D-Druck-Gehäuse. Ersetzt einen
  calorMATIC 332, getestet an einer atmoTEC VCW 194/3-C-HL.

> ⚠️ **Die Klemmen sind dort anders belegt:** Versorgung (24 V) an Klemme 8, Stellsignal an Klemme 7. Beim hier verwendeten
> thermoblock ist es umgekehrt. Vorher an der eigenen Therme messen, die Schaltungen sind nicht austauschbar.

## Mitmachen

Das ist ein Freizeitprojekt neben Vollzeitjob und Familie. Es geht schubweise voran, und Antworten auf Issues
können dauern. Support gibt es nach Möglichkeit, ohne Zusage.

Hilfe ist sehr willkommen, besonders bei:
- **3D-/Gehäusekonstruktion** für den Aufsteck-Ersatz des VRT-QZA
- Messwerten und Erfahrungen mit anderen Thermen
- Anbindung an Home Assistant / ESPHome

Issues und Pull Requests sind willkommen.

## Lizenz

- Firmware, Dokumentation und Beispiele: [GPL-3.0](LICENSE) – Änderungen, die weitergegeben werden, müssen ebenfalls unter GPL-3.0 offengelegt werden
- Hardware (Schaltpläne, Platinen): [CERN-OHL-S-2.0](hardware/LICENSE) – das GPL-Gegenstück für Hardware: weitergegebene, geänderte Platinen müssen ebenfalls unter CERN-OHL-S offengelegt werden

Copyright © 2023-2026 C3rb3rus2050

Vaillant ist eine Marke der Vaillant GmbH. Dieses Projekt steht in keiner Verbindung zu Vaillant.
