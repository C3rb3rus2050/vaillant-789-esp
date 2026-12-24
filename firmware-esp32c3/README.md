# Firmware (ESP32-C3 SuperMini) – vorläufig

> 🚧 **Vorläufige Version, noch nicht auf echter Hardware getestet.** Sie kann sich noch ändern. Der Code lässt sich bauen, und die Logik wurde am PC mit
> nachgebildeten Bausteinen geprüft. Im Dauerbetrieb läuft bisher nur die [ESP8266-Version](../firmware/).

Firmware für die nächste Hardware-Version (Thermostat- und Bedienteil-Platine, bestellt, Dateien noch nicht
im Repo). Die Regelung, der Notbetrieb, die
MQTT-Themen und das Display verhalten sich wie beim ESP8266. Der Code für
den ESP8266 liegt in [`../firmware`](../firmware/), dort ist auch das Verhalten genauer beschrieben.

## Pinbelegung

| Funktion | ESP32-C3 |
|---|---|
| Heizungssignal (PWM, 1 kHz) | GPIO5 |
| I2C SDA / SCL | GPIO6 / GPIO7 |
| INT der Taster (nicht benutzt) | GPIO10 |

| Baustein am I2C-Bus | Adresse |
|---|---|
| Taster (PCF8574T) | 0x20 |
| Display | 0x3C |
| Raumfühler SHT31 | 0x44 |
| Uhr DS3231 | 0x68 |

Zwischen GPIO5 und Klemme 8 (`S`): R5 47 kΩ, C4 10 µF, dann LM321 mit Verstärkung 1 + 20k/4,7k. R14 (10 kΩ nach
Masse) hält den Ausgang beim Booten auf "aus". Der I2C-Bus läuft mit 100 kHz (Grenze des PCF8574) und hat
4,7 kΩ nach 3,3 V. Die Taster schalten P0…P4 des PCF8574 nach Masse.

Taster von vorne gesehen:

| Lage | Taster | Funktion |
|---|---|---|
| links oben | S1 (P0) | Temperatur hoch |
| links unten | S5 (P2) | Temperatur runter |
| unten Mitte | S2 (P3) | Heizung Ein/Aus |
| rechts oben | S4 (P4) | Vorlauf hoch |
| rechts unten | S3 (P1) | Vorlauf runter |

Andere Verteilung: in `include/config.h` die Zahlen bei `BIT_TEMP_UP` bis `BIT_HEATER` tauschen.

## Was anders ist als beim ESP8266

- Raumfühler ist der SHT31 statt des NTC. `TEMP_OFFSET` steht deshalb auf 0.
- Im Status-Topic sind `humidity` und `buttons_ok` neu, `adc` ist entfallen.
- Fehlt ein Baustein oder hängt der I2C-Bus, läuft die Regelung weiter.
- Hängt das Programm länger als 30 s, startet der ESP neu. Der Ausgang geht dabei auf "aus".

## Aufspielen per USB

1. `include/secrets_example.h` nach `include/secrets.h` kopieren und WLAN, MQTT und OTA-Passwort
   eintragen.
2. Den Ordner `firmware-esp32c3` in VS Code mit PlatformIO öffnen.
3. ESP per USB-C anstecken und "Upload" bei `esp32c3` drücken, oder
   `pio run -e esp32c3 -t upload`.
4. Wird er nicht gefunden: BOOT halten, RESET kurz drücken, BOOT loslassen, noch einmal hochladen.

Ohne Platine läuft der ESP auch: Er meldet dann, dass Taster, Display und Uhr fehlen.

Verbindet er sich nicht mit dem WLAN, obwohl die Daten stimmen: in `include/config.h`
`WIFI_TX_POWER` einkommentieren.

## Aufspielen per WLAN

`pio run -e esp32c3_ota -t upload --upload-port <IP des neuen ESP>`

Wer vom ESP8266 umsteigt: Der neue ESP bekommt vom Router eine andere IP-Adresse. Einmalige Einrichtung am
PC: [../docs/ota-updates.md](../docs/ota-updates.md). Das Passwort kommt aus der Umgebungsvariable `VAILLANT_OTA_PASS`.

## Inbetriebnahme

**ESP8266 und ESP32-C3 nie gleichzeitig laufen lassen.** Beide melden sich mit demselben Namen
beim MQTT-Broker an und werfen sich gegenseitig hinaus.

1. Step-Down vor dem Einlöten auf 5,0 V einstellen.
2. Ohne Therme testen: 24 V aus einem Netzteil an + und -. S (Klemme 8) noch nicht anschließen.
3. Display, alle fünf Taster, Uhrzeit und Raumtemperatur prüfen.
4. Spannung zwischen S und - messen und mit der Tabelle vergleichen. Die Stufe lässt sich im
   Notbetrieb mit den Tastern wählen (ohne Node-RED 3 Minuten nach dem Start; Heizung an und Soll
   über der Raumtemperatur).
5. Erst wenn die Werte passen, die Therme anschließen.

Gerechnete Spannung an S bei 3,3 V Versorgung (LM321, Verstärkung 1 + 20k/4,7k = 5,26):

| Stufe | aus | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|---|
| PWM | 0 | 184 | 193 | 202 | 211 | 220 | 229 | 238 | 247 | 255 |
| Volt | 0 | 12,5 | 13,1 | 13,7 | 14,4 | 15,0 | 15,6 | 16,2 | 16,8 | 17,3 |

Am alten ESP8266-Aufbau wurden 11,8 V (Stufe 1) bis 16,2 V (Stufe 9) gemessen, also rund 6 % weniger
als hier gerechnet. Liegt die neue Platine wirklich höher, heizt die Therme bei gleicher Stufe heißer.
Die Vorlauftemperaturen in `src/functions.cpp` stammen vom alten Aufbau. Deshalb nach dem Umbau einige
Stufen an der Therme nachprüfen. Den Raumfühler mit einem Thermometer vergleichen
und die Abweichung als `TEMP_OFFSET` eintragen.
