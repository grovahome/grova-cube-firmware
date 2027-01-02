# Virtueller Core

Teste eine Regelreaktion lokal mit der Founder-Steuerung. Der Test ersetzt Sensoren,
Uhr, Speicher und Ausgänge durch Simulationen. Er öffnet keinen Netzwerkdienst
und schreibt nichts auf einen Core. Jeder Start beginnt in Pause.

Für den Einrichtungsdialog gibt es zusätzlich eine
[Offline-Vorschau im Browser](../tests/README.md#dashboard-assembly-and-history-load).
Damit lässt sich der Abstand per Regler ändern. Die folgenden Schritte
testen die Regellogik der Firmware.

## Automatischer Funktionstest

Du brauchst Python 3, einen C++17-Compiler wie `g++` und die ArduinoJson-Bibliothek
aus dem [Founder-Build](../README.md#build). Führe den folgenden Befehl
im Projektordner aus.

```sh
python tests/controller/virtual_core.py --check
```

Dieser Befehl kompiliert den virtuellen Core und prüft das
[Beispiel mit 19 Schritten](../tests/controller/virtual_core_recovery.jsonl).
Du kannst es direkt kopieren und anpassen. Im Beispiel wechselt ein VL53L0X
den Port. Die neue Quelle liefert einen gültigen Wert. Die Lampe bleibt aus,
weil ihre Regel an den ursprünglichen Port gebunden ist. Der Test prüft auch
das Abziehen und die Rückkehr des SHT4x, eine verspätete Messung und Pause.

## Selbst ausprobieren

Starte `python tests/controller/virtual_core.py`. Nach dem Kompilieren kannst
du diese Zeilen nacheinander eingeben.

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

## Sensor abziehen und umstecken

`connections` zeigt die simulierte Belegung. Die sechs Module sind zu Beginn
verbunden. Ein angeschlossenes Modul braucht zunächst einen Messwert.
Nur den VL53L0X kannst du in diesem Aufbau auf einen zweiten Port verschieben.

```jsonl
{"unplug":"VL53L0X@ch0/0x29"}
{"plug":"VL53L0X@ch1/0x29"}
{"sample":{"distance.mm":375}}
```

Der VL53L0X verliert beim Abziehen sofort den letzten Wert. Die anderen
Module behalten ihn mit dem ursprünglichen Alter. Nach spätestens zehn
Sekunden gilt er als veraltet. Eine neue Verbindung startet keine neue
Frist. `connections` und `signals` zeigen deshalb getrennt, ob das Modul
verbunden und ob der letzte Wert noch verwendbar ist. Zum Testen eines
sofortigen Messfehlers kannst du weiterhin `null` senden.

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
| `{"unplug":"SHT4x@ch0/0x44"}` | Trennt das Modul. Neue Messwerte für Temperatur und Feuchte werden abgelehnt, bis du es wieder anschließt. |
| `{"plug":"SHT4x@ch0/0x44"}` | Verbindet das Modul. Die gewünschte Quelle muss im Aufbau vorgesehen und das Modul abgezogen sein. |
| `{"delayed_sample":{"age_ms":900,"values":{"climate.temperature_c":27}}}` | Veröffentlicht einen 900 ms alten Messwert. Zuvor muss die simulierte Zeit mindestens 900 ms vorgerückt sein. |
| `{"advance_ms":500}` | Bewegt die simulierte Zeit um 1 bis 3 600 000 ms pro Schritt, bis zu 30 Tage pro Lauf. Ohne diesen Befehl steht die Zeit still. Ab 10 000 ms gilt eine Messung als veraltet (`STALE`). |
| `{"clock_synced":false}` | Simuliert eine fehlende Uhrzeit. Mit `true` kehrt sie zurück. |
| `{"pause":true}` | Stoppt die Ausgänge. `false` aktiviert die Regeln wieder. |

Pro Zeile ist eine Aktion mit höchstens 1024 Bytes erlaubt. Bei `"ok":false`
erklärt `error` den Grund. Ungültige Messreihen werden vollständig verworfen.
Für `delayed_sample` muss das Alter in ganzen Millisekunden positiv sein.
Der Messzeitpunkt darf weder vor dem letzten Anschließen noch vor dem
Sitzungsbeginn liegen. Verspätete Duplikate und ältere Antworten überschreiben
keine neueren Werte und heben keinen gemeldeten Messfehler auf.

### Eigene Erwartungen prüfen

Speichere pro Zeile eine Aktion und die erwarteten Antwortfelder, zum
Beispiel in `ablauf.jsonl`.

```jsonl
{"action":{"advance_ms":9999},"expect":{"elapsed_ms":9999}}
{"action":{"delayed_sample":{"age_ms":9999,"values":{"climate.temperature_c":27}}},"expect":{"signals":{"climate.temperature_c":{"quality":"OK","age_ms":9999}}}}
{"action":{"advance_ms":1},"expect":{"signals":{"climate.temperature_c":{"quality":"STALE","value":null}}}}
```

```sh
python tests/controller/virtual_core.py --check ablauf.jsonl
```

Ein passender Test endet mit Code 0. Bei einer Abweichung nennt das Werkzeug
die Zeile und das Feld und endet mit Code 1. Die Prüfung vergleicht nur die
angegebenen Felder und erwartet zusätzlich `"ok":true`. Für einen geplanten
Fehler gib etwa `"expect":{"ok":false,"error":"NOT_CONNECTED"}` an. Wenn du
die native Testanwendung bereits selbst erzeugt hast, kannst du sie mit
`--harness ./founder-test` wiederverwenden. Jeder Lauf beginnt in einer
eigenen Sitzung.

Die Simulation prüft das Verhalten ab der Messwertübergabe. I²C-Erkennung,
reale Spannungen und die mechanische Reaktion angeschlossener Geräte
müssen separat geprüft werden.
