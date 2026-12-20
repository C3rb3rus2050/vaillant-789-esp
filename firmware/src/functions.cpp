#include "functions.h"
#include "config.h"
#include <math.h>

// Vorlauf-Mittelwerte laut Messreihe 02.11.2026 (docs/messreihe-stufentabelle-2026-11-02.md).
// Herkunft der Endpunkte 739/1023: alte Messreihe 7-8-9-Schnittstelle (docs/messreihe-789-schnittstelle-alt.md).
// Gemessene Werte im 10-Bit-Bereich (0–1023), Ausgabe im 8-Bit-Bereich (analogWriteRange 255)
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

float ntcTemperature(int adc) {
    if (adc <= 2 || adc >= 1021) return NAN;  // Fühler offen oder Kurzschluss

    float v = (adc / 1023.0f) * ADC_FULLSCALE_V;
    if (v <= 0.0f || v >= SUPPLY_V) return NAN;

    float r = NTC_TO_GND ? NTC_SERIES_R * v / (SUPPLY_V - v)
                         : NTC_SERIES_R * (SUPPLY_V - v) / v;
    if (r <= 0.0f) return NAN;

    // Beta-Gleichung
    float invT = 1.0f / 298.15f + logf(r / NTC_R25) / NTC_BETA;
    return (1.0f / invT) - 273.15f + TEMP_OFFSET;
}

String twoDigits(int val) {
    if (val < 10) return "0" + String(val);
    return String(val);
}
