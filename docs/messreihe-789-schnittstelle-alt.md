# Erste Messreihe 7-8-9-Schnittstelle (handschriftlich)

Quelle: handschriftliche Notiz aus der Entwicklungszeit. Aus dieser Tabelle stammen die Endpunkte der
Stufenwerte in der Firmware.

## Stufentabelle

| Stufe | Wert (0–1023) | Spannung Kl. 7/8 | Vorlauf-Soll lt. Notiz | Firmware `VORLAUF_ADC` | Vorlauf gemessen 02.11.2026 |
|---|---|---|---|---|---|
| 1 | 739 | 11,8 V | 20 °C | 739 | 32 °C |
| 2 | 789 | 12,6 V | 30 °C | 775 | 36 °C |
| 3 | 824 | 13,1 V | 40 °C | 810 | 42 °C |
| 4 | 861 | 13,7 V | 50 °C | 846 | 47 °C |
| 5 | 904 | 14,3 V | 60 °C | 881 | 52 °C |
| 6 | 941 | 14,9 V | 70 °C | 917 | 57 °C |
| 7 | 957 | 15,1 V | – | 952 | 67 °C |
| 8 | 990 | 15,6 V | – | 988 | 76 °C |
| 9 | 1023 | 16,2 V | – | 1023 | 84 °C |

Zweite Spalte der Notiz (Vorlauf-Soll → Wert / Spannung): 10 °C 11,8 V · 50 °C 13,7 V · 60 °C 900 / 14,3 V ·
70 °C 960 / 15,2 V · 80 °C 1005 / 15,9 V · 90 °C 1023 / 16,2 V.

Außerdem skizziert: Drehregler 1–9 = 10–90 °C und eine Außentemperatur-Skala −20 … +20 °C (Heizkurve).

## Einordnung

- Die Firmware-Tabelle ist eine **gleichmäßige Abstufung** zwischen den Endpunkten der Notiz
  (739 … 1023, Schritt ≈ 35,5). Die Zwischenwerte der Notiz liegen 12–24 höher (Stufen 2–6).
- Die Temperaturen der Notiz sind Soll-Werte. Tatsächlich liefert die Therme andere Vorlauftemperaturen, siehe
  [Messreihe 02.11.2026](messreihe-stufentabelle-2026-11-02.md). Für Heizkurven gelten die gemessenen Werte.
- Ob die Werte der Notiz statt der gleichmäßigen Abstufung besser passen (feinere Stufen 1–6), ist noch offen.
  Messungen von anderen Geräten sind willkommen.
