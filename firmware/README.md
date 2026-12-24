# Firmware (ESP8266)

Version des laufenden Geräts. Für die nächste Hardware (vorläufig, ungetestet): [../firmware-esp32c3](../firmware-esp32c3/).

PlatformIO-Projekt, Arduino-Framework. Board in `platformio.ini`: `nodemcuv2` (ESP-12E).

## Verhalten

- **Taster und Dashboard synchron:** Soll (10–28 °C, 0,5er-Schritte), Vorlaufstufe (1–9) und Heizung AN/AUS
  verwaltet der ESP. Ein Tastendruck ändert den Wert sofort im Dashboard und umgekehrt. Die Werte stehen im Flash.
- **Automatikbetrieb sperrt die Bedienung:** Ist `automode` an, sind die vier Temp-/Vorlauf-Taster gesperrt
  (Display: „AUTO – Taster gesperrt“). Heizung AN/AUS bleibt bedienbar. Im Notbetrieb gilt keine Sperre.
- **Sicherer Start:** Nach einem Neustart bleibt die Therme aus, bis der Regler sich meldet (höchstens 3 Minuten).
  Als Lebenszeichen zählt nur `Reboot = 1`; die retained Werte `heaterOn/Off` und `Vorlauftemp` übernimmt der ESP,
  sie halten ihn aber nicht in der Fernsteuerung.
- **Notbetrieb:** 15 Minuten ohne Lebenszeichen → der ESP regelt selbst nach dem Thermistor an A0. Beim Wechsel
  hebt er Soll und Stufe einmalig auf mindestens 18 °C bzw. Stufe 4 an. Ist der Fühler gestört, heizt er
  durchgehend (die Heizkörper-Thermostate begrenzen). „Heizung AUS“ gilt auch im Notbetrieb, außer unter
  `FALLBACK_FROST_TEMP` (12 °C). Ohne Fühler gibt es bei „Heizung AUS“ keinen Frostschutz.
- **Nichts blockiert:** Ohne WLAN, MQTT, Internet, Display oder RTC läuft der ESP weiter.
- **Zeit:** NTP mit Sommer-/Winterzeit, DS3231 als Gangreserve (optional).
- **Status:** `home/vaillant/esp1/status` (JSON) mit Betriebsart, Stufe, Fühlerwert und ADC-Rohwert.

## Vor dem Flashen anpassen

1. `include/secrets_example.h` nach `include/secrets.h` kopieren und WLAN-/MQTT-Daten eintragen.
   Braucht der Broker eine Anmeldung, `#define MQTT_USE_AUTH` einkommentieren.
2. In `include/config.h` Pins und Thermistor prüfen:
   - `NTC_SERIES_R` = Festwiderstand im Spannungsteiler
   - `NTC_TO_GND` = `true`, wenn der NTC zwischen A0 und GND liegt
   - `ADC_FULLSCALE_V` = 3.2 bei Wemos D1 mini / NodeMCU, 1.0 bei nacktem ESP-12
   - `NTC_BETA` laut Datenblatt (oft 3950)
3. In `platformio.ini` das Board eintragen.

Nach dem Flashen `room_temp` im Status-Topic mit einem Thermometer vergleichen und die Abweichung als
`TEMP_OFFSET` eintragen. `adc` zeigt den Rohwert, falls etwas nicht stimmt.

Die Pinbelegung in `config.h` entspricht dem laufenden Aufbau (NodeMCU v2 mit OPV-Endstufe, DS3231 an I²C),
siehe [../hardware/README.md](../hardware/README.md#pin-assignment-of-the-running-unit-nodemcu).

## Flashen

USB: `pio run -e esp8266 -t upload`. WLAN (OTA): `pio run -e esp8266_ota -t upload`, vorher
[../docs/ota-updates.md](../docs/ota-updates.md) lesen.

## Anbindung an den Regler

Die Regelung (Heizkurve, Zeitpläne, Einzelraumregelung) läuft außerhalb, z. B. in Node-RED oder Home Assistant.
Mindestens nötig:

- `Reboot = 1` regelmäßig senden (Lebenszeichen, öfter als alle 15 Minuten)
- `heaterOn/Off` (`on`/`off`) und `Vorlauftemp` (`1`–`9`) mit **retain** senden, damit der ESP nach einem
  Neustart sofort den aktuellen Zustand bekommt

Alle Topics: [../README.md](../README.md#mqtt-topics).
