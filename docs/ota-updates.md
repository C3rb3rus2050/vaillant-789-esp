# Firmware per WLAN (OTA) aktualisieren

## Ablauf

1. Der PC schickt eine Einladung per UDP an den ESP (Port 8266, beim ESP32-C3 Port 3232).
2. **Der ESP baut danach selbst eine TCP-Verbindung zum PC auf** und holt die Firmware dort ab.

Schritt 2 blockiert die Windows-Firewall, solange keine Regel existiert. Typischer Fehler:
`No response from device` oder `Waiting for device...` bis zum Abbruch. Deshalb ist in
`firmware/platformio.ini` ein fester Port gesetzt: `--host_port=40000`.

## Einmalig einrichten

1. In `firmware/platformio.ini` unter `[env:esp8266_ota]` die IP-Adresse deines ESP bei `upload_port` eintragen.
2. **Firewall-Regel** (Windows, PowerShell als Administrator; IP anpassen):
   ```powershell
   New-NetFirewallRule -DisplayName "PlatformIO OTA" -Direction Inbound -Protocol TCP -LocalPort 40000 `
     -RemoteAddress 192.168.1.50 -Action Allow
   ```
3. **OTA-Passwort als Umgebungsvariable**, damit es nicht im Repo landet. Der Wert ist `OTA_PASSWORD` aus
   `firmware/include/secrets.h`:
   ```powershell
   setx VAILLANT_OTA_PASS "…"
   ```
   Unter Linux/macOS: `export VAILLANT_OTA_PASS=…`. Danach Editor bzw. Terminal neu starten.

## Hochladen

| Weg | Befehl (im Ordner `firmware/`) |
|---|---|
| USB | `pio run -e esp8266 -t upload` |
| WLAN (OTA) | `pio run -e esp8266_ota -t upload` |

Für den ESP32-C3 im Ordner `firmware-esp32c3/`: `pio run -e esp32c3 -t upload` bzw.
`pio run -e esp32c3_ota -t upload --upload-port <IP deines ESP>`. Firewall-Regel und Passwort-Variable gelten für beide.

Hinweise:
- Während des Updates schaltet der ESP die Therme aus (`ArduinoOTA.onStart`) und startet danach neu.
  Nach dem Start wartet er bis zu 3 Minuten auf Node-RED (sicherer Start). Updates deshalb am besten tagsüber,
  nicht mitten in einer Kälteperiode.
- Klappt OTA nicht: ESP erreichbar (`ping`)? Firewall-Regel aktiv? Passwort-Variable gesetzt? Notfalls per USB.
