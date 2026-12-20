# Messreihe Stufentabelle 02.11.2026

Aufbau: Handbetrieb, Raum-Soll 28 °C, alle Heizkörper-Thermostate auf 28 °C, Ventile offen, Fenster zu.
Stufen 1–2 je 20 min, 3–7 je 40 min, 8–9 je 30 min (Lauf 06:56–11:57).
Messung mit Funk-Temperaturfühlern (433 MHz) an Vorlauf und Rücklauf; sie melden nur bei Änderung.

Alle Werte in °C.

| Stufe | alte Schätztabelle | Vorlauf Mittel | Spitze vor Abschalten (Median) | Tal vor Neustart | Rücklauf Mittel | Starts/h |
|---|---|---|---|---|---|---|
| 1 | 10 | 32 | 41 | 30 | 25 | 9 |
| 2 | 20 | 36 | 45 | 33 | 33 | 9 |
| 3 | 30 | 42 | 51 | 37 | 37 | 10 |
| 4 | 40 | 47 | 57 | 42 | 41 | 10 |
| 5 | 50 | 52 | 62 | 46 | 45 | 9 |
| 6 | 60 | 57 | 68 | 49 | 49 | 8 |
| 7 | 70 | 67 | 83 | 54 | 54 | 9 |
| 8 | 75 | 76 | 92 | 61 | 60 | 6 |
| 9 | 82 | 84 | 91 | 81 | 70 | 12 |

- Stufen 1–6 liegen nur ≈ 5 K auseinander; Stufe 1 bringt schon ≈ 32 °C (kurzer Lauf vom kalten Start, eher zu niedrig).
- Ab Stufe 7 schießt der Vorlauf bis an die Höchstgrenze der Therme (Fühler 90–95 °C). Handtest Stufe 9:
  Fühler 93 °C, Thermometer der Therme ≈ 89 °C.
- Die Therme taktet auf allen Stufen 6–12-mal pro Stunde, trotz offener Ventile: die Wärmeabnahme ist zu gering.
- Die Mittelwerte stehen in der Firmware als `VORLAUF_C` (nur Anzeige und Statusmeldung).

Die Werte gelten für eine Therme in einem Haus. Andere Geräte und Anlagen werden abweichen.
