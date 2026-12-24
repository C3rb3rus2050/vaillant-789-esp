#include "functions.h"
#include "config.h"

// Vorlauf-Mittelwerte laut Messreihe 02.11.2026 (docs/messreihe-stufentabelle-2026-11-02.md).
// Herkunft der Endpunkte 739/1023: alte Messreihe 7-8-9-Schnittstelle (docs/messreihe-789-schnittstelle-alt.md).
// Gemessene Werte im 10-Bit-Bereich (0–1023), Ausgabe im 8-Bit-Bereich (PWM mit 8 Bit)
static const int VORLAUF_ADC[9] = {
    739,   // 1: Vorlauf gemessen ≈ 32 °C
    775,   // 2: Vorlauf gemessen ≈ 36 °C
    810,   // 3: Vorlauf gemessen ≈ 42 °C
    846,   // 4: Vorlauf gemessen ≈ 47 °C
    881,   // 5: Vorlauf gemessen ≈ 52 °C
    917,   // 6: Vorlauf gemessen ≈ 57 °C
    952,   // 7: Vorlauf gemessen ≈ 67 °C
    988,   // 8: Vorlauf gemessen ≈ 76 °C
    1023,  // 9: Vorlauf gemessen ≈ 84 °C
};
// Gemeldeter Vorlauf (Mittel laut Messreihe 02.11.2026); bis 14.11.2026 stand hier noch die alte Schätztabelle 10…82.
static const int VORLAUF_C[9] = {32, 36, 42, 47, 52, 57, 67, 76, 84};

int VorlaufTemp(int stage) {
    if (stage < 1 || stage > 9) stage = 1;
    return VORLAUF_ADC[stage - 1] / 4;
}

int VorlaufCelsius(int stage) {
    if (stage < 1 || stage > 9) return 0;
    return VORLAUF_C[stage - 1];
}

// Prüfsumme laut SHT3x-Datenblatt: Polynom 0x31, Startwert 0xFF
static uint8_t shtCrc(const uint8_t* d) {
    uint8_t crc = 0xFF;
    for (int i = 0; i < 2; i++) {
        crc ^= d[i];
        for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : crc << 1;
    }
    return crc;
}

bool shtDecode(const uint8_t* d, float& temperature, float& humidity) {
    if (shtCrc(d) != d[2] || shtCrc(d + 3) != d[5]) return false;
    uint16_t rawT = ((uint16_t)d[0] << 8) | d[1];
    uint16_t rawH = ((uint16_t)d[3] << 8) | d[4];
    temperature = -45.0f + 175.0f * rawT / 65535.0f;
    humidity = 100.0f * rawH / 65535.0f;
    return true;
}

String twoDigits(int val) {
    if (val < 10) return "0" + String(val);
    return String(val);
}
