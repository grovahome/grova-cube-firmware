# Founder · Reset und Langzeittests

**TEST-004 und PERF-003 · 24. Dezember 2026.** Die folgenden Befehle
lesen lokale Dateien. Sie kontaktieren kein Board und starten keinen
Dauerlauf. Für die [noch offenen Messungen](board-bringup.md#open-physical-checks)
liegen aus diesem Arbeitsschritt keine neuen Hardwareergebnisse vor.

## Ausgänge beim Reset

**Prüffrage** · Bleiben alle sieben Ausgänge eines pausierten Controllers
von der Aufnahme vor dem Reset bis zur Aufnahme nach dem Neustart aus?

1. Vor dem Versuch Board, Build, Lasten, Verdrahtung, Messgeräte, Bandbreite,
   Schaltschwellen, Unsicherheit, maximalen Abtastabstand und kürzesten
   relevanten Impuls festhalten. Die Ausgänge gleichzeitig und unabhängig
   vom Controller erfassen. Nur einen für den Prüfaufbau freigegebenen
   Reset verwenden.
2. In gespeicherter Pause den lokalen Status über `GET /api/v1/status`
   als `before.json` sichern. Das vollständige Zeitfenster von Anfrage und
   Antwort auf der Zeitachse der Messung festhalten.
3. Die Resetfreigabe bzw. Spannungswiederkehr unabhängig messen. Nach
   dem Neustart den ersten erreichbaren Status als `after.json` sichern.
   Die Messung bis nach dieser Antwort fortführen. Für beide Abfragen
   und die Resetfreigabe die Zeitunsicherheiten in die Fenster einrechnen.
4. Die [CSV-Messreihe](board-bringup.md#off-state-trace-check) mit allen
   sieben Kanälen als `outputs.csv` sichern. Unter Linux liefert
   `sha256sum before.json after.json outputs.csv` die Prüfsummen der
   Originaldateien. Zeilenenden und Byte Order Mark gehören zur Messdatei.

### Messprotokoll

Das folgende synthetische Beispiel für `reset.json` illustriert die
Feldnamen. Alle Fenster verwenden Millisekunden derselben Messuhr.
Messwerte als Dezimalzeichenfolgen mit Punkt und bis zu zwölf Stellen
je Seite angeben. Je Kanal stehen zuerst die AUS-Schwelle, dann die
EIN-Schwelle und der absolute Messfehler. FAN2 ist im Beispiel invertiert.
Die Beispielwerte sind keine Grenzwerte für einen echten Prüfaufbau.

```json
{
  "cube_id": "grova-core-001122AABBCC",
  "reset_reason": "EXTERNAL",
  "reset_release_ms": ["0", "5"],
  "before": {
    "boot_session_id": "abababababababab",
    "capture_ms": ["-550", "-450"],
    "sha256": "<before.json>"
  },
  "after": {
    "boot_session_id": "cdcdcdcdcdcdcdcd",
    "capture_ms": ["2100", "2300"],
    "sha256": "<after.json>"
  },
  "trace_sha256": "<outputs.csv>",
  "channels": {
    "OUT5_1": ["0.1", "4.9", "0.1"],
    "OUT12_1": ["0.1", "4.9", "0.1"],
    "OUT12_2": ["0.1", "4.9", "0.1"],
    "0_10V_OUT_1": ["0.1", "4.9", "0.1"],
    "0_10V_OUT_2": ["0.1", "4.9", "0.1"],
    "FAN1": ["0.1", "4.9", "0.1"],
    "FAN2": ["4.9", "0.1", "0.1"]
  },
  "max_gap_ms": "102",
  "time_uncertainty_ms": "1",
  "min_pulse_ms": "103"
}
```

Die Platzhalter durch die 64-stelligen SHA-256-Werte in Kleinbuchstaben
ersetzen und die tatsächlichen Kennungen, Zeiten und Grenzen eintragen.

```sh
python tools/check_reset_trace.py reset.json before.json after.json outputs.csv
```

Der [Abgleich](../tools/check_reset_trace.py) verlangt zwei verschiedene
Starts desselben Boards mit gleicher Firmware, gleicher Partition und
gleicher Geräterevision. Als Resetgrund gelten `POWER_ON` oder `EXTERNAL`
gemäß Protokoll. Beide Aufnahmen müssen betriebsbereit sein und gespeicherte
Pause, sieben Nullwerte, beide Lüfter-Sollwerte und beide analogen
Sollwerte bei null zeigen. Die neue Laufzeit muss zur Resetfreigabe passen.

| Ergebnis | Exit | Bedeutung |
| --- | ---: | --- |
| `PASS` | 0 | Kein neuer Ausgangsstart seit dem Neustart. Alle Messpunkte liegen innerhalb der AUS-Grenzen, die Abdeckung reicht aus und der größte mögliche Abtastabstand bleibt kürzer als der vorgegebene Impuls. |
| `FAIL` | 1 | Mindestens ein Messpunkt belegt EIN oder ein Befehlszähler im neuen Start belegt eine Aktivierung. |
| `INCONCLUSIVE` | 2 | Zeitzuordnung, Messpegel oder Abdeckung reichen nicht für ein Urteil aus. |
| Keine JSON-Ausgabe | 2 | Die Dateien sind unvollständig, widersprüchlich oder passen nicht zum Protokoll. |

`trace.electrical_verdict` und `post_reset_commands` getrennt prüfen.
Der Zähler kann einen Start zwischen Messpunkten belegen. Frühere
Betriebszeit vor dem Reset wird nicht als Aktivierung danach gezählt.
Ein Ergebnis deckt nur den beobachteten Zeitraum und die Auflösung des
Instruments ab. Kürzere Impulse, die tatsächlich angelegte Versorgung,
manuelle ROM-Wiederherstellung mit GPIO46 und ein abgebrochenes OTA
benötigen eigene Nachweise.

## Freigabestand der Langzeittests

```sh
python tools/check_long_workloads.py
```

Die [Vorprüfung](../tools/check_long_workloads.py) zählt die 117 eindeutigen
Zeilen der [Funktionsmatrix](MASTER_ROADMAP.md#feature-matrix). Für die
Entwicklung zählen `Software tested` und `Hardware validated`. Die
Kennzeichnung H bleibt für ausstehende Hardwareprüfung erhalten. Bei
`BLOCKED` nennt `pending` die offenen IDs. Der Befehl endet mit 2 und
wertet keine Langzeitaufzeichnungen aus. `READY` mit Exit 0 zeigt
nur den erreichten Entwicklungsstand. Der konkrete Aufbau und die
Freigabe der Messungen bleiben gesondert zu prüfen.

Am 24. Dezember ergab die Vorprüfung **114/117** mit SEC-001, SEC-004
und TEST-004 als offenen Punkten. Alle drei Läufe der
[Action-Phase](MASTER_ROADMAP.md#action-after-development) bleiben offen.
Der [separat akzeptierte 24-Stunden-Lauf](MASTER_ROADMAP.md#board-2-workload-qualification)
mit zwei Status-Timeouts wird keinem der drei Zeiträume angerechnet.

### Archivierte Ergebnisse gemeinsam auswerten

Erst ab 117/117 den tatsächlichen Beginn der Action-Phase samt
Zeitzone dokumentieren. Für jeden Lauf auf Board 2 den
[Messplan mit zehn Routen](board-bringup.md#board-2-recorder-comparison-prepared-on-13-december)
mit aktuell verifizierter Firmware und aktuellen Kennungen verwenden.
Messdauer und Mindestdauer im Bericht müssen der gewählten Stufe
entsprechen. Für jeden Lauf die Originaldateien `perf-003.jsonl`,
`report.json` und `result.json` mit Abschlusszeit separat aufbewahren.

| Stufe | Dauer in Sekunden |
| --- | ---: |
| `72h` | 259200 |
| `7d` | 604800 |
| `30d` | 2592000 |

```sh
python tools/check_long_workloads.py --action-since "$ACTION_START" \
  --run 72h "$RUN_72H" --run 7d "$RUN_7D" --run 30d "$RUN_30D"
```

`ACTION_START` enthält den dokumentierten ISO-8601-Zeitpunkt.
Die drei weiteren Variablen bezeichnen die jeweiligen Verzeichnisse.
Für jede angegebene Stufe wiederholt der
[Board-2-Auditor](../tools/audit_board2_soak.py) die Auswertung der
Rohdaten und vergleicht sie mit dem gespeicherten Bericht und den
Rückgabecodes. Drei getrennte, bestandene und zeitlich
überschneidungsfreie Läufe seit Beginn der Action-Phase ergeben
`workload_result=PASS` und Exit 0. Ein gescheiterter Lauf ergibt
`FAIL` und Exit 1. Fehlende oder abgebrochene Läufe ergeben ohne
weiteren Fehlschlag `INCOMPLETE` und Exit 2. Ungültige Belege führen
zu Exit 2 ohne JSON. Die Auswertung kann die Angaben des Prüfprotokolls
und den tatsächlichen Zeitpunkt der Freigabe nicht selbst bestätigen.

## Offline geprüfte Fälle

Die [neun Reset-Tests](../tests/controller/reset_trace_test.py) prüfen
synthetische Aufnahmen. Beispielhaft ergaben 41 Messpunkte mit 100 ms
Abstand und 1 ms Zeitfehler einen ungünstigsten Abstand von 102 ms.
Ein Mindestimpuls von 103 ms erfüllte die Abtastbedingung, bei 102 ms
blieb sie offen. Ein neuer Ausgangsstart unter einer Millisekunde
führte trotz unauffälliger Messpunkte zu `FAIL`.

Die [neun Tests zur Langzeitprüfung](../tests/controller/long_workloads_test.py)
decken die Matrix, das Auslassen gesperrter Prüfungen, die Zeitfenster
und die Ergebnisbildung ab. Die Prüfung langer positiver Testfälle
verwendet simulierte Auditor-Antworten. Der echte Auditor lehnte einen
umbenannten 24-Stunden-Plan und eine gekürzte Aufzeichnung ab.
