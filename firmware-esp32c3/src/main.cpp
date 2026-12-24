/*****************************************************
 *  Vaillant-Steuerung – ESP32-C3 SuperMini
 *  -------------------------------------------------
 *  - Therme Ein/Aus und Vorlaufstufe (PWM an GPIO5) über MQTT von Node-RED
 *  - Einstellungen (Soll, Vorlaufstufe, Heizung Ein/Aus) verwaltet der ESP:
 *    Taster am ESP und Node-RED-Dashboard ändern dieselben Werte, beide Seiten
 *    sind immer synchron. Gespeichert im Flash, überstehen Neustarts.
 *  - Sicherer Start: Therme aus, bis Node-RED sich meldet
 *  - Notbetrieb: ohne Lebenszeichen von Node-RED regelt der ESP selbst
 *    nach dem Raumfühler SHT31 (oder heizt durchgehend, wenn der Fühler fehlt)
 *  - WLAN, MQTT und NTP blockieren nie; Display und RTC sind optional
 *  - Zeit mit automatischer Sommer-/Winterzeit, DS3231 als Gangreserve (UTC)
 *  - OTA-Update
 *
 *  MQTT (Basis home/vaillant/esp1/):
 *   Node-RED -> ESP
 *     heaterOn/Off (on/off)       Therme an/aus (Ergebnis der Regelung in Node-RED, retained)
 *     Vorlauftemp (1–9)           Vorlaufstufe (Ergebnis der Regelung in Node-RED, retained)
 *     Reboot (1 | 0)              1 = Node-RED lebt (einziges Lebenszeichen), 0 = Neustart
 *     cmd/setpoint (10–28)        Soll aus dem Dashboard
 *     cmd/vorlauf (1–9)           Vorlaufstufe aus dem Dashboard
 *     cmd/enabled (on/off)        Heizung AN/AUS aus dem Dashboard
 *     cmd/display (auto/on/off)   Display: auto = Abschaltung nach Zeit, on/off fest (23.11.2026)
 *     cmd/brightness_day, cmd/brightness_night (1–100 %)   Display-Helligkeit (retained)
 *     automode (on/off)           Automatikbetrieb in Node-RED: Soll und Vorlauf gesperrt
 *     targetTemp, current-temperature/get, HeizungStatus   nur Anzeige
 *   ESP -> Node-RED
 *     state/setpoint, state/vorlauf, state/enabled   aktuelle Einstellungen (retained)
 *     state/display (auto/on/off, retained), status enthält "display": on/dim/off
 *     status (JSON, retained), online (1/0, Last Will), Watchdog ("Alive"),
 *     fallback/temperature
 *****************************************************/

#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ArduinoOTA.h>
#include <RTClib.h>
#include <EEPROM.h>
#include <time.h>
#include <sys/time.h>
#include <esp_sntp.h>
#include <esp_task_wdt.h>

#include "config.h"
#include "secrets.h"
#include "functions.h"

// ===================== Hardware ====================
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET, I2C_CLOCK, I2C_CLOCK);
RTC_DS3231 rtc;
WiFiClient espClient;
PubSubClient mqtt(espClient);

bool displayOk = false;
bool rtcOk = false;
bool pcfOk = false;
uint8_t displayPage = 8;            // nächste zu sendende Display-Zeile, 8 = fertig
bool otaStarted = false;

// ===================== Einstellungen ===============
struct Settings {
  uint32_t magic;
  float setpoint;     // Solltemperatur (manuell / Dashboard)
  uint8_t stage;      // Vorlaufstufe (manuell / Dashboard)
  uint8_t enabled;    // Heizung AN/AUS
};
const uint32_t SETTINGS_MAGIC = 0x56414931;  // "VAI1"
Settings settings;
bool settingsDirty = false;
unsigned long settingsChanged = 0;

// ===================== Vorgaben von Node-RED =======
bool remoteHeaterOn = false;
int  remoteStage = DEFAULT_STAGE;
bool remoteSeen = false;           // seit dem Start schon ein Lebenszeichen von Node-RED?
unsigned long lastRemote = 0;      // letztes Lebenszeichen von Node-RED (Reboot = 1)
String targetTempString  = "--";
String currentTempString = "--";
String statusString      = "--";
bool autoMode = false;              // Automatikbetrieb in Node-RED aktiv
unsigned long lockNoticeUntil = 0;  // Hinweis "gesperrt" im Display
// Display-Abschaltung (23.11.2026), siehe config.h
enum DisplayCmd { DISP_AUTO, DISP_ON, DISP_OFF };
DisplayCmd displayCmd = DISP_AUTO;       // per MQTT cmd/display: auto | on | off
unsigned long lastActivity = 0;          // letzter Tastendruck (bzw. Start)
bool displayPowered = true;
int  displayContrast = -1;
// Helligkeit in Prozent (23.11.2026), per MQTT cmd/brightness_day|night (retained, nicht im EEPROM)
int  brightnessDay   = (DISPLAY_CONTRAST_DAY * 100 + 254) / 255;
int  brightnessNight = 1;
bool nightContrastActive = false;
bool otaRunning = false;
void applyDisplayPower();

// ===================== Betriebsart =================
enum Mode { MODE_STARTUP, MODE_REMOTE, MODE_FALLBACK };
Mode mode = MODE_STARTUP;
bool fallbackHeat = false;

// ===================== Fühler ======================
float roomTemp = NAN;
float roomHumidity = NAN;
int   sensorErrors = 0;
bool  sensorOk = false;

// ===================== Ausgang =====================
bool heaterOut = false;
int  stageOut = DEFAULT_STAGE;
int  pwmOut = -1;

// ===================== Zeitgeber ===================
unsigned long lastMqttAttempt = 0;
unsigned long lastMeasure = 0;
unsigned long lastDisplay = 0;
unsigned long lastStatus = 0;
unsigned long lastTempPublish = 0;
unsigned long wifiLostSince = 0;
unsigned long lastWifiAttempt = 0;
unsigned long lastButtonPoll = 0;
unsigned long lastBusReset = 0;
unsigned long restartAt = 0;
bool statusDirty = true;
volatile bool ntpSynced = false;
unsigned long lastRtcSync = 0;

// ===================== Tasten ======================
enum ButtonAction { BTN_TEMP_UP, BTN_TEMP_DOWN, BTN_VORLAUF_UP, BTN_VORLAUF_DOWN, BTN_HEATER };

struct Button {
  uint8_t bit;      // Eingang am PCF8574
  ButtonAction action;
  bool stable;      // true = gedrückt
  bool lastRaw;
  unsigned long changed;
};

Button buttons[] = {
  {BIT_TEMP_UP,      BTN_TEMP_UP,      false, false, 0},
  {BIT_TEMP_DOWN,    BTN_TEMP_DOWN,    false, false, 0},
  {BIT_VORLAUF_UP,   BTN_VORLAUF_UP,   false, false, 0},
  {BIT_VORLAUF_DOWN, BTN_VORLAUF_DOWN, false, false, 0},
  {BIT_HEATER,       BTN_HEATER,       false, false, 0},
};
const size_t BUTTON_COUNT = sizeof(buttons) / sizeof(buttons[0]);

// ===================== Hilfsfunktionen =============
void heaterPwm(int value) {
  ledcWrite(PWM_CHANNEL, value);   // 0–255, 255 = dauernd an
}

String topicFor(const char* sub) {
  return String(MQTT_BASE) + sub;
}

void publish(const char* sub, const String& value, bool retain = false) {
  if (mqtt.connected()) mqtt.publish(topicFor(sub).c_str(), value.c_str(), retain);
}

const char* modeName() {
  switch (mode) {
    case MODE_REMOTE:   return "remote";
    case MODE_FALLBACK: return "fallback";
    default:            return "startup";
  }
}

bool timeValid() {
  return time(nullptr) > 1700000000;
}

void markRemote() {
  lastRemote = millis();
  remoteSeen = true;
}

String formatSetpoint(float v) {
  // 21 statt 21.0, 21.5 bleibt 21.5
  if (fabsf(v - roundf(v)) < 0.01f) return String((int)roundf(v));
  return String(v, 1);
}

float clampSetpoint(float v) {
  v = roundf(v / SETPOINT_STEP) * SETPOINT_STEP;
  return constrain(v, SETPOINT_MIN, SETPOINT_MAX);
}

// ===================== Einstellungen speichern =====
void loadSettings() {
  EEPROM.begin(64);
  EEPROM.get(0, settings);
  bool valid = settings.magic == SETTINGS_MAGIC && !isnan(settings.setpoint) &&
               settings.setpoint >= SETPOINT_MIN && settings.setpoint <= SETPOINT_MAX &&
               settings.stage >= STAGE_MIN && settings.stage <= STAGE_MAX && settings.enabled <= 1;
  if (!valid) {
    settings = {SETTINGS_MAGIC, SETPOINT_DEFAULT, DEFAULT_STAGE, 1};
    Serial.println("Keine gespeicherten Einstellungen, verwende Standardwerte");
  }
  Serial.printf("Einstellungen: Soll %.1f, Stufe %d, %s\n", settings.setpoint, settings.stage,
                settings.enabled ? "an" : "aus");
}

void settingsLoop() {
  if (settingsDirty && millis() - settingsChanged > SETTINGS_SAVE_DELAY) {
    settingsDirty = false;
    EEPROM.put(0, settings);
    EEPROM.commit();
    Serial.println("Einstellungen gespeichert");
  }
}

void publishSetting(const char* which) {
  if (!strcmp(which, "setpoint")) publish("state/setpoint", formatSetpoint(settings.setpoint), true);
  if (!strcmp(which, "vorlauf"))  publish("state/vorlauf", String(settings.stage), true);
  if (!strcmp(which, "enabled"))  publish("state/enabled", settings.enabled ? "on" : "off", true);
}

void publishAllSettings() {
  publishSetting("setpoint");
  publishSetting("vorlauf");
  publishSetting("enabled");
}

// Ändert eine Einstellung. Meldet den Wert zurück, wenn er sich geändert hat
// oder begrenzt werden musste (damit das Dashboard den gültigen Wert zeigt).
void setSetpoint(float requested) {
  float v = clampSetpoint(requested);
  bool changed = fabsf(v - settings.setpoint) > 0.01f;
  if (changed) {
    settings.setpoint = v;
    settingsDirty = true;
    settingsChanged = millis();
    statusDirty = true;
  }
  if (changed || fabsf(v - requested) > 0.01f) publishSetting("setpoint");
}

void setStage(int requested) {
  int v = constrain(requested, STAGE_MIN, STAGE_MAX);
  bool changed = v != settings.stage;
  if (changed) {
    settings.stage = v;
    settingsDirty = true;
    settingsChanged = millis();
    statusDirty = true;
  }
  if (changed || v != requested) publishSetting("vorlauf");
}

void setEnabled(bool on) {
  if ((settings.enabled == 1) != on) {
    settings.enabled = on ? 1 : 0;
    settingsDirty = true;
    settingsChanged = millis();
    statusDirty = true;
    publishSetting("enabled");
  }
}

bool parseOnOff(const String& msg, bool& out) {
  if (msg == "on" || msg == "true" || msg == "1" || msg == "ein")  { out = true;  return true; }
  if (msg == "off" || msg == "false" || msg == "0" || msg == "aus") { out = false; return true; }
  return false;
}

// Im Automatikbetrieb sind Soll und Vorlauf gesperrt – außer im Notbetrieb,
// denn dann rechnet Node-RED nichts mehr.
bool manualLocked() {
  return autoMode && mode != MODE_FALLBACK;
}

// ===================== MQTT ========================
void onMqtt(char* topic, byte* payload, unsigned int length) {
  String t(topic);
  String msg;
  msg.reserve(length);
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  if (!t.startsWith(MQTT_BASE)) return;
  String sub = t.substring(strlen(MQTT_BASE));

  // heaterOn/Off und Vorlauftemp sind retained: der Broker liefert sie bei jeder Verbindung
  // erneut, auch wenn Node-RED nicht läuft. Als Lebenszeichen zählt deshalb nur Reboot = 1.
  if (sub == "heaterOn/Off") {
    bool on;
    // 21.11.2026: Status nur bei Änderung sofort senden – sonst löst jede Wiederholung
    // (Node-RED schickt alle paar Sekunden) einen Status aus, bei einer Schleife ~30/s.
    if (parseOnOff(msg, on) && on != remoteHeaterOn) {
      remoteHeaterOn = on;
      statusDirty = true;
    }
  } else if (sub == "Vorlauftemp") {
    int s = msg.toInt();
    if (s >= STAGE_MIN && s <= STAGE_MAX && s != remoteStage) {
      remoteStage = s;
      statusDirty = true;
    }
  } else if (sub == "Reboot") {
    if (msg == "1") {
      markRemote();                           // Node-RED lebt
    } else if (msg == "0" && millis() > BOOT_GRACE) {
      restartAt = millis() + 500;             // Neustart außerhalb des Callbacks
    }
  } else if (sub == "cmd/setpoint") {
    if (msg.length() && !manualLocked()) setSetpoint(msg.toFloat());
  } else if (sub == "cmd/vorlauf") {
    if (msg.length() && !manualLocked()) setStage(msg.toInt());
  } else if (sub == "automode") {
    bool on;
    if (parseOnOff(msg, on) && on != autoMode) {
      autoMode = on;
      statusDirty = true;
      lastDisplay = 0;
      // Zurück im Handbetrieb: eigene Werte wieder ans Dashboard melden
      if (!autoMode) {
        publishSetting("setpoint");
        publishSetting("vorlauf");
      }
    }
  } else if (sub == "cmd/display") {
    if (msg == "auto") displayCmd = DISP_AUTO;
    else if (msg == "on" || msg == "ein") displayCmd = DISP_ON;
    else if (msg == "off" || msg == "aus") displayCmd = DISP_OFF;
    else return;
    if (displayCmd != DISP_OFF) lastActivity = millis();
    applyDisplayPower();
    publish("state/display", msg == "ein" ? "on" : (msg == "aus" ? "off" : msg), true);
  } else if (sub == "cmd/brightness_day" || sub == "cmd/brightness_night") {
    int v = msg.toInt();
    if (v < 1 || v > 100) return;
    bool tag = sub == "cmd/brightness_day";
    (tag ? brightnessDay : brightnessNight) = v;
    displayContrast = -1;   // beim nächsten Durchlauf neu setzen
    lastActivity = millis();  // Änderung sichtbar machen
    applyDisplayPower();
    publish(tag ? "state/brightness_day" : "state/brightness_night", String(v), true);
    statusDirty = true;
  } else if (sub == "cmd/enabled") {
    bool on;
    if (parseOnOff(msg, on)) setEnabled(on);
  } else if (sub == "targetTemp") {
    targetTempString = msg;
  } else if (sub == "current-temperature/get") {
    currentTempString = msg;
  } else if (sub == "HeizungStatus") {
    statusString = msg;
  }
}

void mqttLoop() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (mqtt.connected()) {
    mqtt.loop();
    return;
  }
  if (millis() - lastMqttAttempt < MQTT_RETRY_INTERVAL) return;
  lastMqttAttempt = millis();

  String will = topicFor("online");
#ifdef MQTT_USE_AUTH
  bool ok = mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD, will.c_str(), 1, true, "0");
#else
  bool ok = mqtt.connect(MQTT_CLIENT_ID, will.c_str(), 1, true, "0");
#endif
  if (!ok) {
    Serial.printf("MQTT-Verbindung fehlgeschlagen, rc=%d\n", mqtt.state());
    return;
  }
  Serial.println("MQTT verbunden");
  publish("online", "1", true);
  // Zuerst den eigenen Stand melden, dann abonnieren
  publishAllSettings();
  const char* subs[] = {"heaterOn/Off", "Vorlauftemp", "Reboot", "cmd/setpoint", "cmd/vorlauf",
                        "cmd/enabled", "cmd/display", "cmd/brightness_day", "cmd/brightness_night", "automode", "targetTemp", "current-temperature/get", "HeizungStatus"};
  for (const char* s : subs) mqtt.subscribe(topicFor(s).c_str(), 1);
  // Sofort melden, damit Node-RED mit Reboot = 1 antwortet und nicht erst nach STATUS_INTERVAL
  publish("Watchdog", "Alive");
  lastStatus = millis();
  statusDirty = true;
}

// ===================== WLAN / OTA ==================
void setupOTA() {
  ArduinoOTA.setHostname(WIFI_HOSTNAME);
#ifdef OTA_PASSWORD
  ArduinoOTA.setPassword(OTA_PASSWORD);
#endif
  ArduinoOTA.onStart([]() {
    heaterPwm(0);                // während des Updates Therme aus
    otaRunning = true;
    applyDisplayPower();         // Fortschritt sichtbar, auch nachts
    if (displayOk) {
      display.clearDisplay();
      display.setTextSize(1);
      display.setCursor(0, 0);
      display.println("OTA Update ...");
      display.display();
    }
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    esp_task_wdt_reset();
    static int lastPct = -1;
    int pct = total > 0 ? (int)((uint64_t)progress * 100 / total) : 0;
    if (displayOk && pct / 5 != lastPct / 5) {   // nur alle 5 %, das Display ist am 100-kHz-Bus langsam
      lastPct = pct;
      display.fillRect(0, 20, 128, 10, SSD1306_BLACK);
      display.setCursor(0, 20);
      display.printf("%d%%", pct);
      display.display();
    }
  });
  ArduinoOTA.onError([](ota_error_t) { otaRunning = false; });  // Update abgebrochen: normal weiter
  ArduinoOTA.begin();
  otaStarted = true;
  Serial.println("OTA bereit");
}

void wifiLoop() {
  if (WiFi.status() == WL_CONNECTED) {
    wifiLostSince = 0;
    if (!otaStarted) setupOTA();
    return;
  }
  if (wifiLostSince == 0) wifiLostSince = lastWifiAttempt = millis();
  if (millis() - lastWifiAttempt > WIFI_RETRY_INTERVAL) {
    lastWifiAttempt = millis();
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
  // Nur als letzte Maßnahme neu starten
  if (millis() - wifiLostSince > WIFI_REBOOT_TIMEOUT) {
    Serial.println("WLAN zu lange weg, Neustart");
    if (settingsDirty) { EEPROM.put(0, settings); EEPROM.commit(); }
    ESP.restart();
  }
}

// ===================== Zeit ========================
void setupTime() {
  // Bis NTP antwortet, die Zeit aus der DS3231 übernehmen (dort steht UTC)
  if (rtcOk && !rtc.lostPower()) {
    struct timeval tv = {(time_t)rtc.now().unixtime(), 0};
    settimeofday(&tv, nullptr);
  }
  sntp_set_time_sync_notification_cb([](struct timeval*) { ntpSynced = true; });
  configTzTime(TZ_STRING, NTP_SERVER1, NTP_SERVER2);
}

void timeLoop() {
  // Nach NTP-Synchronisation, höchstens alle 6 h, die RTC nachstellen
  if (ntpSynced && rtcOk && (lastRtcSync == 0 || millis() - lastRtcSync > 6UL * 3600UL * 1000UL)) {
    ntpSynced = false;
    lastRtcSync = millis();
    rtc.adjust(DateTime((uint32_t)time(nullptr)));
    Serial.println("RTC aus NTP gestellt");
  }
}

// ===================== I2C =========================
bool i2cPresent(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void i2cStart() {
  pinMode(SDA_PIN, INPUT_PULLUP);
  pinMode(SCL_PIN, INPUT_PULLUP);
  delay(5);
  if (digitalRead(SDA_PIN) == LOW) {
    Serial.println("I2C-Bus blockiert, setze zurück");
    // Open-Drain: der ESP zieht nie gegen einen Baustein nach HIGH
    pinMode(SCL_PIN, OUTPUT_OPEN_DRAIN);
    for (int i = 0; i < 16; i++) {
      digitalWrite(SCL_PIN, LOW);
      delayMicroseconds(10);
      digitalWrite(SCL_PIN, HIGH);
      delayMicroseconds(10);
    }
  }
  Wire.begin(SDA_PIN, SCL_PIN, I2C_CLOCK);
  Wire.setTimeOut(20);
}

// ===================== Fühler ======================
bool readSht(float& t, float& h) {
  Wire.beginTransmission(SHT_ADDRESS);
  Wire.write(0x24);   // Einzelmessung, hohe Genauigkeit, ohne Clock-Stretching
  Wire.write(0x00);
  if (Wire.endTransmission() != 0) return false;
  delay(16);          // Messdauer höchstens 15,5 ms
  if (Wire.requestFrom((uint8_t)SHT_ADDRESS, (uint8_t)6) != 6) return false;
  uint8_t d[6];
  for (uint8_t& b : d) b = Wire.read();
  return shtDecode(d, t, h);
}

void measureTemperature() {
  float t, h;
  bool ok = readSht(t, h);
  if (ok) t += TEMP_OFFSET;
  ok = ok && t >= TEMP_VALID_MIN && t <= TEMP_VALID_MAX;
  if (!ok) {
    // Einzelne Lesefehler überbrücken, erst danach gilt der Fühler als gestört
    if (sensorErrors < SHT_MAX_ERRORS) sensorErrors++;
    if (sensorErrors >= SHT_MAX_ERRORS) {
      if (sensorOk) statusDirty = true;
      sensorOk = false;
      roomTemp = roomHumidity = NAN;
    }
    return;
  }
  sensorErrors = 0;
  if (!sensorOk) statusDirty = true;
  sensorOk = true;
  roomTemp = isnan(roomTemp) ? t : roomTemp * 0.8f + t * 0.2f;  // leichte Glättung
  roomHumidity = h;
}

// ===================== Display-Abschaltung =========
bool isNight() {
  if (!timeValid()) return false;
  time_t t = time(nullptr);
  struct tm lt;
  localtime_r(&t, &lt);
  return lt.tm_hour >= DISPLAY_NIGHT_START || lt.tm_hour < DISPLAY_NIGHT_END;
}

// Soll das Display gerade leuchten? Notbetrieb und OTA immer, sonst Zeitfenster nach dem letzten Tastendruck.
bool displayWanted() {
  if (otaRunning || mode == MODE_FALLBACK) return true;
  if (displayCmd == DISP_ON) return true;
  if (displayCmd == DISP_OFF) return false;
  unsigned long timeout = isNight() ? DISPLAY_TIMEOUT_NIGHT : DISPLAY_TIMEOUT_DAY;
  return millis() - lastActivity < timeout;
}

void applyDisplayPower() {
  if (!displayOk) return;
  bool on = displayWanted();
  bool nacht = isNight() && !otaRunning && mode != MODE_FALLBACK;
  int pct = nacht ? brightnessNight : brightnessDay;
  int contrast = constrain((pct * 255 + 50) / 100, 0, 255);   // 1 % -> 3 (sehr dunkel), 100 % -> 255
  if (pct <= 1) contrast = 0;
  nightContrastActive = nacht;
  if (on && contrast != displayContrast) {
    display.ssd1306_command(SSD1306_SETCONTRAST);
    display.ssd1306_command((uint8_t)contrast);
    displayContrast = contrast;
  }
  if (on != displayPowered) {
    display.ssd1306_command(on ? SSD1306_DISPLAYON : SSD1306_DISPLAYOFF);
    displayPowered = on;
    lastDisplay = 0;       // beim Einschalten sofort neu zeichnen
    statusDirty = true;
  }
}

void onButton(ButtonAction action) {
  bool warDunkel = displayOk && !displayPowered;
  lastActivity = millis();
  if (warDunkel) {         // erster Druck weckt nur, verstellt nichts
    applyDisplayPower();
    return;
  }
  if (manualLocked() && action != BTN_HEATER) {
    lockNoticeUntil = millis() + 2000;  // "AUTO - gesperrt" kurz anzeigen
    lastDisplay = 0;
    return;
  }
  switch (action) {
    case BTN_TEMP_UP:      setSetpoint(settings.setpoint + SETPOINT_STEP); break;
    case BTN_TEMP_DOWN:    setSetpoint(settings.setpoint - SETPOINT_STEP); break;
    case BTN_VORLAUF_UP:   setStage(settings.stage + 1); break;
    case BTN_VORLAUF_DOWN: setStage(settings.stage - 1); break;
    case BTN_HEATER:       setEnabled(!settings.enabled); break;
  }
  lastDisplay = 0;  // Anzeige sofort aktualisieren
}

// Liest den PCF8574. false bei Busfehler oder unplausiblem Wert.
bool readButtons(uint8_t& pressed) {
  if (Wire.requestFrom((uint8_t)PCF_ADDRESS, (uint8_t)1) != 1) return false;
  uint8_t v = Wire.read();
  if ((v & PCF_UNUSED) != PCF_UNUSED) return false;
  pressed = ~v;
  return true;
}

void initButtons() {
  Wire.beginTransmission(PCF_ADDRESS);
  Wire.write(0xFF);   // alle Anschlüsse als Eingang
  pcfOk = Wire.endTransmission() == 0;
}

void buttonsLoop() {
  unsigned long now = millis();
  if (now - lastButtonPoll < (pcfOk ? BUTTON_POLL_INTERVAL : 500UL)) return;
  lastButtonPoll = now;

  static uint8_t errors = 0;
  uint8_t pressed;
  if (!readButtons(pressed)) {
    if (errors < 10) { errors++; return; }
    if (pcfOk) Serial.println("Taster (PCF8574) antworten nicht");
    pcfOk = false;
    // Ein hängender Bus legt auch Fühler und Display lahm: höchstens alle 10 s neu starten
    if (now - lastBusReset > 10000UL) {
      lastBusReset = now;
      Wire.end();
      i2cStart();
      initButtons();
    }
    return;
  }
  errors = 0;
  pcfOk = true;

  for (size_t i = 0; i < BUTTON_COUNT; i++) {
    Button& b = buttons[i];
    bool raw = pressed & (1 << b.bit);
    if (raw != b.lastRaw) {
      b.lastRaw = raw;
      b.changed = now;
    }
    if (now - b.changed > DEBOUNCE_DELAY && raw != b.stable) {
      b.stable = raw;
      if (raw) onButton(b.action);
    }
  }
}

// ===================== Regelung ====================
// Beim Wechsel in den Notbetrieb Soll und Stufe einmalig auf sinnvolle Startwerte anheben
// (im Automatikbetrieb kann der Soll z. B. auf 15 °C stehen). Danach gelten die Werte
// unverändert und lassen sich mit den Tastern im ganzen Bereich einstellen.
void enterFallback() {
  if (settings.setpoint < FALLBACK_SETPOINT_MIN) setSetpoint(FALLBACK_SETPOINT_MIN);
  if (settings.stage < FALLBACK_STAGE_MIN) setStage(FALLBACK_STAGE_MIN);
  fallbackHeat = false;
}

void controlLoop() {
  unsigned long now = millis();
  Mode newMode;
  if (remoteSeen && now - lastRemote < FALLBACK_TIMEOUT) newMode = MODE_REMOTE;
  else if (!remoteSeen && now < BOOT_GRACE)              newMode = MODE_STARTUP;
  else                                                   newMode = MODE_FALLBACK;

  if (newMode != mode) {
    if (newMode == MODE_FALLBACK) {
      Serial.println("Kein Lebenszeichen von Node-RED -> Notbetrieb");
      enterFallback();
    } else if (mode == MODE_FALLBACK) {
      Serial.println("Node-RED wieder da -> Fernsteuerung");
    }
    mode = newMode;
    statusDirty = true;
  }

  bool heat;
  int stage;
  switch (mode) {
    case MODE_REMOTE:
      heat = remoteHeaterOn;
      stage = remoteStage;
      break;
    case MODE_FALLBACK:
      // Soll und Vorlaufstufe kommen direkt aus den Einstellungen (Taster).
      // Bei "Heizung AUS" bleibt nur der Frostschutz.
      if (FALLBACK_USE_SENSOR && sensorOk) {
        float sp = settings.enabled ? settings.setpoint : FALLBACK_FROST_TEMP;
        if (roomTemp < sp - FALLBACK_HYSTERESIS) fallbackHeat = true;
        else if (roomTemp > sp + FALLBACK_HYSTERESIS) fallbackHeat = false;
        heat = fallbackHeat;
      } else {
        // ohne Fühler weiterheizen, die Heizkörper-Thermostate begrenzen;
        // bei "Heizung AUS" ohne Fühler bleibt die Therme aus
        heat = settings.enabled;
      }
      stage = settings.stage;
      break;
    default:  // MODE_STARTUP: auf Node-RED warten, Therme aus
      heat = false;
      stage = settings.stage;
      break;
  }

  // "Heizung AUS" gilt immer; im Notbetrieb bleibt der Frostschutz (siehe oben)
  if (!settings.enabled && mode != MODE_FALLBACK) heat = false;

  if (heat != heaterOut || stage != stageOut) statusDirty = true;
  heaterOut = heat;
  stageOut = stage;

  int pwm = heaterOut ? VorlaufTemp(stageOut) : 0;
  if (pwm != pwmOut) {
    heaterPwm(pwm);
    pwmOut = pwm;
  }
}

// ===================== Status ======================
void statusLoop() {
  unsigned long now = millis();
  bool due = now - lastStatus >= STATUS_INTERVAL;
  if (!due && !statusDirty) return;
  if (!mqtt.connected()) return;

  if (due) {
    lastStatus = now;
    publish("Watchdog", "Alive");
  }
  statusDirty = false;

  String json = "{";
  json += "\"mode\":\"" + String(modeName()) + "\"";
  json += ",\"automode\":" + String(autoMode ? "true" : "false");
  json += ",\"enabled\":" + String(settings.enabled ? "true" : "false");
  json += ",\"heater\":" + String(heaterOut ? "true" : "false");
  json += ",\"stage\":" + String(stageOut);
  json += ",\"flow_temp\":" + String(VorlaufCelsius(stageOut));
  json += ",\"setpoint\":" + formatSetpoint(settings.setpoint);
  json += ",\"manual_stage\":" + String(settings.stage);
  json += ",\"sensor_ok\":" + String(sensorOk ? "true" : "false");
  json += ",\"room_temp\":" + (sensorOk ? String(roomTemp, 1) : String("null"));
  json += ",\"humidity\":" + (sensorOk ? String(roomHumidity, 0) : String("null"));
  json += ",\"buttons_ok\":" + String(pcfOk ? "true" : "false");
  json += ",\"rssi\":" + String(WiFi.RSSI());
  json += ",\"display\":\"" + String(displayPowered ? (nightContrastActive ? "dim" : "on") : "off") + "\"";
  json += ",\"brightness_day\":" + String(brightnessDay) + ",\"brightness_night\":" + String(brightnessNight);
  json += ",\"uptime\":" + String(now / 1000);
  json += "}";
  publish("status", json, true);
}

void temperaturePublishLoop() {
  if (millis() - lastTempPublish < STATUS_INTERVAL) return;
  lastTempPublish = millis();
  if (sensorOk) publish("fallback/temperature", String(roomTemp, 1));
}

// ===================== Display =====================
// Schickt eine der 8 Zeilen (à 8 Pixel). Ein ganzes Bild dauert bei 100 kHz rund 0,1 s;
// zeilenweise bleiben die Taster dazwischen bedienbar.
void sendDisplayPage() {
  display.ssd1306_command(SSD1306_PAGEADDR);
  display.ssd1306_command(displayPage);
  display.ssd1306_command(displayPage);
  display.ssd1306_command(SSD1306_COLUMNADDR);
  display.ssd1306_command(0);
  display.ssd1306_command(SCREEN_WIDTH - 1);
  const uint8_t* p = display.getBuffer() + displayPage * SCREEN_WIDTH;
  for (int x = 0; x < SCREEN_WIDTH; x += 32) {
    Wire.beginTransmission(OLED_ADDRESS);
    Wire.write(0x40);   // es folgen Bilddaten
    Wire.write(p + x, 32);
    Wire.endTransmission();
  }
  displayPage++;
}

void displayLoop() {
  if (!displayOk) return;
  applyDisplayPower();
  if (!displayPowered) return;
  if (displayPage < 8) { sendDisplayPage(); return; }
  unsigned long now = millis();
  if (lastDisplay != 0 && now - lastDisplay < DISPLAY_UPDATE_INTERVAL) return;
  lastDisplay = now == 0 ? 1 : now;

  String timeStr = "--:--:--", dateStr = "--.--.----";
  if (timeValid()) {
    time_t t = time(nullptr);
    struct tm lt;
    localtime_r(&t, &lt);
    timeStr = twoDigits(lt.tm_hour) + ":" + twoDigits(lt.tm_min) + ":" + twoDigits(lt.tm_sec);
    dateStr = twoDigits(lt.tm_mday) + "." + twoDigits(lt.tm_mon + 1) + "." + String(lt.tm_year + 1900);
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print(timeStr);
  display.setCursor(65, 0);
  display.print(dateStr);

  display.setTextSize(2);
  display.setCursor(0, 15);
  if (mode == MODE_FALLBACK) {
    display.print("NOT ");
    display.print(sensorOk ? String(roomTemp, 1) : String("--"));
  } else {
    display.print("Room:");
    display.setCursor(75, 15);
    display.print(currentTempString);
  }

  display.setTextSize(1);
  display.setCursor(0, 45);
  if (!settings.enabled) display.print(heaterOut ? "Frostschutz" : "Heizung: AUS");
  // Freigegeben: "heizt", wenn die Therme läuft, sonst "bereit" (Raum ist warm genug)
  else display.print(heaterOut ? "AN - heizt" : "AN - bereit");
  display.setCursor(80, 45);
  display.print("Set:");
  // Im Automatikbetrieb das von Node-RED berechnete Ziel zeigen
  display.print(manualLocked() ? targetTempString : formatSetpoint(settings.setpoint));

  display.setCursor(0, 55);
  display.print("Vorlauf:");
  display.print(stageOut);
  display.print(" ");
  display.print(VorlaufCelsius(stageOut));
  display.print("C");
  // Rechts unten: A = Automatik, W = WLAN, M = MQTT
  display.setCursor(104, 55);
  display.print(manualLocked() ? "A" : " ");
  display.print(WiFi.status() == WL_CONNECTED ? "W" : "-");
  display.print(mqtt.connected() ? "M" : "-");

  if ((long)(lockNoticeUntil - millis()) > 0) {
    display.fillRect(0, 14, 128, 28, SSD1306_BLACK);
    display.setTextSize(2);
    display.setCursor(0, 15);
    display.print("AUTO -");
    display.setTextSize(1);
    display.setCursor(0, 33);
    display.print("Taster gesperrt");
  }

  displayPage = 0;   // ab dem nächsten Durchlauf zeilenweise senden
}

// ===================== Setup =======================
void setup() {
  // Zuerst den Ausgang sicher auf "aus"
  ledcSetup(PWM_CHANNEL, PWM_FREQ, 8);
  ledcAttachPin(PIN_HEATER, PWM_CHANNEL);
  heaterPwm(0);
  pwmOut = 0;

  // Hängt das Programm, startet der ESP neu: der Ausgang fällt dabei auf "aus"
  esp_task_wdt_init(WATCHDOG_TIMEOUT_S, true);
  esp_task_wdt_add(nullptr);

  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);   // ohne angeschlossenen PC nicht auf USB warten
  delay(200);
  Serial.println("\nVaillant-ESP startet");

  loadSettings();
  stageOut = settings.stage;

  pinMode(PIN_INT, INPUT);    // Pull-up R2 auf der Platine
  i2cStart();
  initButtons();
  if (!pcfOk) Serial.println("Taster (PCF8574) nicht gefunden, weiter ohne");

  // begin() meldet auch ohne Display Erfolg, deshalb vorher anfragen. Wire läuft schon (periphBegin = false).
  displayOk = i2cPresent(OLED_ADDRESS) && display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS, false, false);
  if (displayOk) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println("Start ...");
    display.display();
  } else {
    Serial.println("Display nicht gefunden, weiter ohne");
  }

  rtcOk = rtc.begin();
  if (!rtcOk) Serial.println("RTC nicht gefunden, weiter ohne");

  setupTime();

  WiFi.persistent(false);
  WiFi.setHostname(WIFI_HOSTNAME);      // muss vor WiFi.mode() stehen
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                 // im Schlafmodus gehen Pakete verloren, OTA bricht dann ab
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
#ifdef WIFI_TX_POWER
  WiFi.setTxPower(WIFI_TX_POWER);       // erst nach begin() wirksam
#endif

  espClient.setTimeout(2);              // beim ESP32 in Sekunden
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  mqtt.setCallback(onMqtt);
  mqtt.setBufferSize(768);
  mqtt.setSocketTimeout(5);

  lastActivity = millis();   // nach dem Start 5 min (nachts 1 min) sichtbar
  measureTemperature();
}

// ===================== Loop ========================
void loop() {
  esp_task_wdt_reset();
  wifiLoop();
  if (otaStarted) ArduinoOTA.handle();
  mqttLoop();
  timeLoop();

  if (millis() - lastMeasure >= TEMP_MEASURE_INTERVAL) {
    lastMeasure = millis();
    measureTemperature();
  }

  buttonsLoop();
  controlLoop();
  settingsLoop();
  statusLoop();
  temperaturePublishLoop();
  displayLoop();

  if (restartAt && (long)(millis() - restartAt) >= 0) {
    Serial.println("Neustart auf Anforderung von Node-RED");
    heaterPwm(0);
    if (settingsDirty) { EEPROM.put(0, settings); EEPROM.commit(); }
    ESP.restart();
  }

  delay(1);   // dem System (WLAN, Watchdog) Rechenzeit geben
}
