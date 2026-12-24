#ifndef CONFIG_H
#define CONFIG_H

// ===================== Display =====================
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
#define OLED_ADDRESS  0x3C
#define DISPLAY_UPDATE_INTERVAL 1000UL   // ms
// Display schaltet sich ab (auch gegen Einbrennen). Tag 06–22 Uhr: aus nach 5 min
// ohne Tastendruck; Nacht: aus, ein Tastendruck schaltet 1 min gedimmt ein. Ohne gültige Uhrzeit gilt Tag.
// Der erste Tastendruck bei dunklem Display weckt nur und verstellt nichts. Notbetrieb/OTA: Display bleibt an.
#define DISPLAY_TIMEOUT_DAY   (5UL * 60UL * 1000UL)
#define DISPLAY_TIMEOUT_NIGHT (60UL * 1000UL)
#define DISPLAY_NIGHT_START   22    // Stunde (lokal), ab der Nacht gilt
#define DISPLAY_NIGHT_END     6     // Stunde (lokal), ab der Tag gilt
#define DISPLAY_CONTRAST_DAY   0xCF // SSD1306-Standard bei interner Spannungsversorgung
#define DISPLAY_CONTRAST_NIGHT 0x01

// ===================== Pins ========================
// ESP32-C3 SuperMini auf der Thermostat-Platine
#define PIN_HEATER   5    // PWM -> R5/C4 -> LM321 -> Klemme S. R14 hält den Ausgang beim Booten auf "aus".
#define SDA_PIN      6    // I2C für RTC, Display, Taster und Raumfühler
#define SCL_PIN      7
#define PIN_INT      10   // INT des PCF8574, nur Eingang: die Taster werden zyklisch gelesen
#define PWM_FREQ     1000 // Hz, wie analogWrite beim ESP8266
#define PWM_CHANNEL  0
#define I2C_CLOCK    100000UL  // der PCF8574 verträgt höchstens 100 kHz

// ===================== Taster am PCF8574 ===========
// Taster schalten nach GND (gedrückt = 0). Bitnummer = P0…P4 des PCF8574.
// Lage von vorne gesehen: S1 links oben, S5 links unten, S2 unten Mitte, S4 rechts oben, S3 rechts unten.
#define PCF_ADDRESS  0x20
#define PCF_UNUSED   0xE0 // P5…P7 sind frei und müssen 1 sein, sonst ist der Lesewert ungültig
#define BIT_TEMP_UP      0 // S1, links oben:   Temperatur hoch
#define BIT_TEMP_DOWN    2 // S5, links unten:  Temperatur runter
#define BIT_VORLAUF_UP   4 // S4, rechts oben:  Vorlauf hoch
#define BIT_VORLAUF_DOWN 1 // S3, rechts unten: Vorlauf runter
#define BIT_HEATER       3 // S2, unten Mitte:  Heizung Ein/Aus
#define BUTTON_POLL_INTERVAL 10UL // ms
#define DEBOUNCE_DELAY 50UL       // ms

// ===================== MQTT ========================
#define MQTT_BASE      "home/vaillant/esp1/"
#define MQTT_CLIENT_ID "ESP1_Vaillant"
#define MQTT_RETRY_INTERVAL 5000UL       // ms zwischen Verbindungsversuchen

// ===================== Zeit ========================
// Mitteleuropa mit automatischer Sommer-/Winterzeit. Die DS3231 speichert UTC.
#define TZ_STRING   "CET-1CEST,M3.5.0,M10.5.0/3"
#define NTP_SERVER1 "pool.ntp.org"
#define NTP_SERVER2 "time.nist.gov"

// ===================== Raumfühler SHT31 ============
#define SHT_ADDRESS     0x44       // 0x45, wenn ADR am Modul auf VCC liegt
#define TEMP_OFFSET     0.0f       // nach dem Flashen mit einem Thermometer abgleichen
#define TEMP_MEASURE_INTERVAL 3000UL
#define SHT_MAX_ERRORS  3          // so viele Lesefehler hintereinander, dann gilt der Fühler als gestört
#define TEMP_VALID_MIN  0.0f       // außerhalb dieses Bereichs gilt der Fühler als gestört
#define TEMP_VALID_MAX  40.0f

// ===================== Einstellungen (Taster/Node-RED) =====
// Soll, Vorlaufstufe und Ein/Aus verwaltet der ESP. Taster und Node-RED-Dashboard
// ändern dieselben Werte; sie werden im Flash gespeichert und über MQTT gemeldet.
#define SETPOINT_DEFAULT    20.0f
#define SETPOINT_MIN        10.0f
#define SETPOINT_MAX        28.0f
#define SETPOINT_STEP       0.5f
#define STAGE_MIN           1
#define STAGE_MAX           9
#define SETTINGS_SAVE_DELAY 10000UL   // ms nach der letzten Änderung in den Flash schreiben

// ===================== Start und Notbetrieb ========
#define DEFAULT_STAGE       4                    // Vorlaufstufe ohne gespeicherte Einstellung (gemessen ≈ 47 °C, Messreihe 02.11.2026)
#define BOOT_GRACE          (3UL * 60UL * 1000UL)  // so lange nach dem Start auf Node-RED warten
#define FALLBACK_TIMEOUT    (15UL * 60UL * 1000UL) // ohne Lebenszeichen -> Notbetrieb
#define FALLBACK_USE_SENSOR true                 // false: Notbetrieb ohne Fühler, durchgehend heizen
// Beim Wechsel in den Notbetrieb werden Soll und Stufe einmalig mindestens hierauf gesetzt,
// danach sind sie mit den Tastern frei einstellbar.
#define FALLBACK_SETPOINT_MIN 18.0f
#define FALLBACK_HYSTERESIS 0.5f
// Bei "Heizung AUS" heizt der Notbetrieb nur noch unter dieser Raumtemperatur (Frostschutz).
// "Heizung AUS" kann auch vom Zeitplan stammen, deshalb nicht ganz abschalten.
#define FALLBACK_FROST_TEMP 12.0f
#define FALLBACK_STAGE_MIN  4                    // gemessen ≈ 47 °C (Messreihe 02.11.2026)
#define WIFI_REBOOT_TIMEOUT (30UL * 60UL * 1000UL) // ohne WLAN so lange warten, dann Neustart
#define WIFI_RETRY_INTERVAL 30000UL              // ohne WLAN so oft neu verbinden
// Manche SuperMini-Nachbauten verbinden sich mit voller Sendeleistung nicht. Dann einkommentieren:
// #define WIFI_TX_POWER    WIFI_POWER_8_5dBm
#define WATCHDOG_TIMEOUT_S  30                   // hängt das Programm so lange, startet der ESP neu (Therme aus)
#define STATUS_INTERVAL     60000UL              // Status und "Alive" an MQTT

#endif // CONFIG_H
