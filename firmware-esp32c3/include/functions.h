#ifndef FUNCTIONS_H
#define FUNCTIONS_H

#include <Arduino.h>

// PWM-Wert (0–255) für die Vorlaufstufe 1–9 (gemessene Werte der Therme)
int VorlaufTemp(int stage);

// Ungefähre Vorlauftemperatur der Stufe in °C (nur zur Anzeige)
int VorlaufCelsius(int stage);

// Wertet die 6 Antwort-Bytes des SHT3x aus. false bei falscher Prüfsumme.
bool shtDecode(const uint8_t* d, float& temperature, float& humidity);

// Zahl zweistellig mit führender Null
String twoDigits(int val);

#endif // FUNCTIONS_H
