# Virtueller Core

Teste eine Regelreaktion lokal mit der Founder-Steuerung. Der Test ersetzt Sensoren,
Uhr, Speicher und Ausgänge durch Simulationen. Er öffnet keinen Netzwerkdienst
und schreibt nichts auf einen Core. Jeder Start beginnt in Pause.

Für den Einrichtungsdialog gibt es zusätzlich eine
[Offline-Vorschau im Browser](../tests/README.md#dashboard-assembly-and-history-load).
Damit lässt sich der Abstand per Regler ändern. Die folgenden Schritte
testen die Regellogik der Firmware.

## Erster Versuch

Du brauchst Python 3, einen C++17-Compiler wie `g++` und die ArduinoJson-Bibliothek
aus dem [Founder-Build](../README.md#build). Starte im Projektordner
`python tests/controller/virtual_core.py`. Nach dem Kompilieren kannst du diese
Zeilen nacheinander eingeben.

```jsonl
{"sample":{"climate.temperature_c":27,"climate.humidity_pct":65,"distance.mm":375}}
{"pause":false}
{"sample":{"distance.mm":null}}
{"sample":{"distance.mm":325}}
{"advance_ms":10000}
{"pause":true}
```

Jede Zeile liefert ein JSON-Objekt. Unter `outputs` stehen die angeforderten
Prozentwerte. Ausgang `0_10V_OUT_1` simuliert einen Lüfter mit Temperaturregelung,
`0_10V_OUT_2` eine Lampe mit Abstandsregelung. Nach dem Aufheben der Pause
stehen beide auf 75 %. Fällt der VL53L0X aus, sinkt nur der zweite Ausgang
auf 0 %. Mit dem neuen Messwert steigt er auf 25 %. Nach zehn Sekunden ohne
neue Messung greifen die Ersatzwerte von 20 % und 0 %. Pause setzt beide auf 0 %.

## Eigene Testläufe

Speichere die Zeilen zum Beispiel als `versuch.jsonl`. In einer Shell mit
Eingabeumleitung startet `python tests/controller/virtual_core.py < versuch.jsonl`
den Versuch. Für wiederholte Läufe kannst du die Testanwendung mit
`python tests/controller/run_tests.py --save-app-harness ./founder-test`
einmalig speichern und anschließend mit `./founder-test --virtual-core`
starten. Ein Dateiende beendet den Lauf.

| Eingabe | Wirkung |
| --- | --- |
| `{"status":true}` | Zeigt alle Messgrößen mit Einheit, Quelle, Alter und Qualität sowie die Ausgänge. |
| `{"sample":{"distance.mm":350}}` | Aktualisiert einen oder mehrere Werte in den Einheiten aus `signals`. Für den VL53L0X gelten ganze Millimeter von 30 bis 2000. |
| `{"sample":{"distance.mm":null}}` | Entfernt den Wert sofort (`MISSING`). Eine neue Messung stellt ihn wieder her. |
| `{"advance_ms":500}` | Bewegt die simulierte Zeit um 1 bis 3 600 000 ms pro Schritt, bis zu 30 Tage pro Lauf. Ohne diesen Befehl steht die Zeit still. Ab 10 000 ms gilt eine Messung als veraltet (`STALE`). |
| `{"clock_synced":false}` | Simuliert eine fehlende Uhrzeit. Mit `true` kehrt sie zurück. |
| `{"pause":true}` | Stoppt die Ausgänge. `false` aktiviert die Regeln wieder. |

Pro Zeile ist eine Aktion mit höchstens 1024 Bytes erlaubt. Bei `"ok":false`
erklärt `error` den Grund. Ungültige Messreihen werden vollständig verworfen.
Der Aufbau ist fest vorgegeben. Die Simulation prüft das Verhalten ab der
Messwertübergabe. I²C-Erkennung, reale Spannungen und die mechanische Reaktion
angeschlossener Geräte müssen separat geprüft werden.
