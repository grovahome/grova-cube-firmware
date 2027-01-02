# Founder · Werkbank und Langzeittests

**TEST-004 und PERF-003 · 24. Dezember 2026.** Die folgenden Befehle
lesen lokale Dateien. Sie kontaktieren kein Board und starten keinen
Dauerlauf. Für die [noch offenen Messungen](board-bringup.md#open-physical-checks)
liegen aus diesem Arbeitsschritt keine neuen Hardwareergebnisse vor.

## Ausgänge beim Reset

Für .572 prüfen [sechs simulierte Neustarts](software-validation.md#founder-572-pause-recovery-and-bench-checks)
den Fall, dass eine frühere Freigabe nach einem Speicherfehler noch
lesbar ist. Bei `pause_save_failed: true` die Lasten getrennt halten
und die [Speicherdiagnose](founder-settings.md#release-and-recovery)
abschließen. Der folgende Messablauf setzt eine bestätigte Pause voraus.
Ein Versuch mit absichtlich gestörter Speicherung gehört in einen
separaten Prüfaufbau mit unabhängigem Stopp.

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

## Gemeinsame Prüfung der Werkbankdaten

Der [lokale Abgleich](../tools/check_founder_bench.py) wertet neun Versuche
für **ein Board und eine Ausgangsfirmware** aus. Er liest Originaldateien.
Bereits erstellte Ergebnisberichte gehen nicht in die Bewertung ein.

### Leeres Archiv anlegen

Für einen neuen Prüfstand `BOARD` und `REV` aus der unabhängig geprüften
Board-ID und der beobachteten Chiprevision übernehmen. Die Revision wird
als Hauptversion mal 100 plus Unterversion angegeben. Für `ARCHIV` einen
neuen privaten Ordner außerhalb des Repositories wählen. Der übergeordnete
Ordner muss bereits existieren. `BIN` bezeichnet die ausgewählte lokale
`firmware.bin` aus dem regulären Entwicklungsprofil `grova_founder_s3`.

```sh
python tools/prepare_founder_bench.py init "$ARCHIV" \
  --application "$BIN" --board-id "$BOARD" --chip-revision "$REV"
```

Die [Vorbereitung](../tools/prepare_founder_bench.py) prüft Aufbau,
Prüfsumme, eingebettete Entwicklungsversion und Chipkompatibilität der
Anwendung. Sie lehnt das private HTTPS-Profil, Images mit eingebettetem
OTA-Herausgeberschlüssel und vorhandene Zielordner ab. Nur die geprüften
Anwendungsbytes werden aus dem Build übernommen. Das Ergebnis `DRAFT`
enthält einen editierbaren `plan.json` und neun leere Protokollvorlagen
unter `worksheets/` mit einer kurzen Anleitung.

1. In `plan.json` die `null`-Felder für den Aufbau, die Quellen und
   die vorab vereinbarten Grenzwerte ausfüllen. Die Formate sind unten
   je Versuch beschrieben.
2. Den Plan mit dem folgenden Befehl prüfen. Für eine Teilprüfung etwa
   `--stage power --stage manual` anfügen. `checked_stages` nennt den
   geprüften Umfang. Jeden Versuch höchstens einmal auswählen. Ohne
   Auswahl müssen alle neun Abschnitte vorliegen.

```sh
python tools/prepare_founder_bench.py preflight "$ARCHIV" \
  --board-id "$BOARD" --chip-revision "$REV"
```

Bei `PLAN_VALID` den endgültigen Plan und den ausgegebenen
`plan_sha256` getrennt sichern. Die Prüfung liest nur den Plan und die
Firmware. Ein Fehler führt zu Exit 2. Die fachliche Eignung der
Grenzwerte ist am Prüfstand zu beurteilen.

Die [Planregeln](../tools/bench_plan.py) gelten bei der Auswertung für
jeden eingereichten Versuch. Abschnitte ohne Versuchsordner dürfen noch
unfertig sein. Zusätzliche Felder im Versuchsabschnitt, etwa ein Tippfehler
neben dem richtigen Feldnamen, führen zu einem Fehler.

Für Lüfter muss sich trotz des absoluten Messfehlers sowohl AUS als auch
EIN nachweisen lassen. Bei 0,1 Prozentpunkten Fehler muss die AUS-Schwelle
mindestens 0,1 Prozent und die EIN-Schwelle höchstens 99,9 Prozent betragen.

Erst für einen tatsächlichen Versuch die zugehörige Datei, etwa
`worksheets/power.json`, nach `power/record.json` kopieren. Die
Prüfsumme des endgültigen Plans und die Beobachtungen dort eintragen.
Jede nachträgliche Änderung des Plans, auch an Leerzeichen, ändert die
Prüfsumme für sämtliche Versuche. Bei einem neuen Plan ein eigenes
Archiv anlegen. Ein ausgefüllter Plan allein ergibt beim Abgleich
`INCOMPLETE` mit neun fehlenden Versuchen.

### Fehlende Angaben und Originaldateien anzeigen

Schon direkt nach `init` lässt sich für alle neun Versuche eine
[Bestandsaufnahme](../tools/bench_checklist.py) erstellen.

```sh
python tools/check_founder_bench.py "$ARCHIV" --board-id "$BOARD" --checklist
```

Die Prüfung liest Plan und Firmware und kontrolliert die Board-ID. Sie
ändert keine Dateien. Für die Versuchsordner prüft sie Dateityp und
Größe. Messwerte und Protokollinhalte wertet erst der nächste Schritt aus.

| Feld | Was noch zu erledigen ist |
| --- | --- |
| `missing_plan_fields` | Fehlende Angaben ergänzen. Ein Paar oder eine Dreierliste erscheint gemeinsam unter dem Feldnamen, etwa `power.limits_v.H2_1`. |
| `plan_errors` | Den jeweils ersten Fehler pro Abschnitt prüfen. Das betrifft auch vollständig ausgefüllte, aber widersprüchliche Grenzwerte. |
| `missing_files` | Die genannten Originale aus dem jeweiligen Versuch beilegen. Die Vorlagen unter `worksheets/` zählen nicht. |
| `invalid_paths` | Leere Dateien, Verknüpfungen und falsche Datei- oder Ordnertypen prüfen. |

Nach Wahl einer SHT4x- oder SCD41-Quelle kommen die beiden zugehörigen
Deskriptordateien hinzu. Bei offenen Punkten erscheint `INCOMPLETE`
mit Exit 2. `FILES_PRESENT` mit Exit 0 bedeutet, dass die Planabschnitte
formal gültig und die erwarteten Dateien vorhanden sind. Auch dann kann
die inhaltliche Prüfung scheitern. Die Checkliste vergibt kein
`evidence_verdict`. Die Hardwareabnahme bleibt `OPEN`.

### Beobachtungen auswerten

```sh
python tools/check_founder_bench.py "$ARCHIV" --board-id "$BOARD"
```

In `$ARCHIV` liegen die geprüfte Anwendung `firmware.bin`, der vorab
festgelegte `plan.json` und je Versuch ein Unterordner. Die Board-ID
unabhängig vom Archiv wählen. Der Plan benennt den bestückten Aufbau
in `fixture`, die Chiprevision als Ganzzahl und den SHA-256 der gesamten
Anwendungsdatei. Das Werkzeug prüft die Binärdatei und gleicht Version,
ELF, laufendes Image, Chip und Board mit den Controllerdaten ab.
Je Versuch gehören Datum, Messgerät und Planbezug in `record.json`.
SHA-256-Werte als 64 kleine Hexzeichen über die unveränderten Dateibytes
eintragen. Den vereinbarten Plan samt Prüfsumme getrennt aufbewahren.

Für den Abgleich mit dem vor dem Versuch gesicherten Stand den damaligen
Wert von `plan_sha256` als `PLAN_SHA256` einsetzen.

```sh
python tools/check_founder_bench.py "$ARCHIV" --board-id "$BOARD" \
  --expect-plan-sha256 "$PLAN_SHA256"
```

Diese Option funktioniert auch mit `--checklist`. Sie erkennt einen
neu gespeicherten Plan selbst dann, wenn
alle Protokolle schon auf die neue Prüfsumme verweisen. Bei Abweichung
endet die Prüfung vor dem Lesen der Messungen mit Exit 2. Ohne die Option
bleibt der Abgleich zwischen Plan und jedem einzelnen Protokoll aktiv.

| Ergebnis | Exit | Bedeutung |
| --- | ---: | --- |
| `READY_FOR_REVIEW` | 0 | Alle neun Auswertungen sind vollständig und widerspruchsfrei. |
| `FAIL` | 1 | Mindestens ein Messbefund verfehlt die Vorgabe eindeutig, auch bei fehlenden weiteren Versuchen. |
| `INCOMPLETE` | 2 | Mindestens ein Versuchsordner fehlt. Die vorliegenden Versuche stehen unter `stages`. |
| `INCONCLUSIVE` | 2 | Alle Ordner liegen vor. Mindestens eine Messung oder Zuordnung bleibt unklar. |
| Keine JSON-Ausgabe | 2 | Ein angelegter Versuch ist unvollständig, Daten sind ungültig oder Identitäten passen nicht zusammen. |

`physical_acceptance` bleibt **OPEN**. Die Person am Prüfstand muss
die Herkunft der Daten, den tatsächlichen Aufbau, Grenzwerte,
Zeitzuordnung und das Senderprotokoll prüfen. Prüfsummen allein belegen
weder die Herkunft noch den Zeitpunkt einer Festlegung. Unabhängiger
Pumpenschutz, manuelle Betriebsfreigabe und Hardwareabnahme bleiben
separate Nachweise.

### Mehrere Fehler im selben Archiv finden

Für die Fehlersuche nach dem Versuch können alle neun Abschnitte in
einem Durchgang ausgewertet werden.

```sh
python tools/check_founder_bench.py "$ARCHIV" --board-id "$BOARD" \
  --diagnose --expect-plan-sha256 "$PLAN_SHA256"
```

Die Diagnose prüft zuerst die gemeinsamen Angaben zu Plan, Aufbau,
Anwendung und Board. Bei einer Abweichung bricht sie vor der Auswertung
ab. Ist ein einzelnes Protokoll ungültig, erhalten die anderen trotzdem
ein Ergebnis. Unter `unresolved` stehen die betroffenen Versuche.

| Feld unter `stages` | Bedeutung |
| --- | --- |
| `verdict: MISSING` | Der Versuchsordner fehlt. Mit `--checklist` die erwarteten Dateien ermitteln. |
| `verdict: INVALID` | `error` nennt den ersten Fehler dieses Abschnitts. Die Originalbelege prüfen. |
| `verdict: CONFLICT` | Zwei Versuche beanspruchen dieselbe Messung oder sind zeitlich unvereinbar. Beide bleiben offen, auch bei `individual_verdict: PASS`. |
| `review` | Je nach Versuch erscheinen die betroffenen Messpunkte, Grenzwerte, Ausgänge oder der Grund für eine unsichere Zuordnung. |

Die Diagnose liefert Exit 2 bei offenen Punkten oder ungültigen
Grunddaten. Exit 0 bedeutet, dass es keine solchen Hinweise gibt.
Sie vergibt kein Gesamturteil. Für das vollständige Ergebnis die
reguläre Auswertung ohne `--diagnose` verwenden. Die Hardwareabnahme
bleibt in beiden Fällen offen.

### Offene Abnahmen pro Board

Die [Planungsübersicht](../tools/board_acceptance.py) liest die aktuelle
[Funktionsmatrix](MASTER_ROADMAP.md#feature-matrix) und das Verzeichnis
der [offenen Abnahmen](founder-acceptance.md). Für jedes Board die
unabhängig bestätigte ID und das Archiv angeben. Ein einzelnes `-`
steht für ein Board ohne eingereichtes Archiv.

```sh
python tools/board_acceptance.py --board "$BOARD1" "$ARCHIV1" --board "$BOARD2" -
```

In `boards` stehen die zugeordneten offenen IDs, die Befunde zu den neun
Versuchen und die noch ungeklärten Abschnitte (`bench.unresolved`).
Ein eingereichtes Archiv ordnet TEST-004 dem betreffenden Board zu.
PERF-003 gehört gemäß Messplan zu Board 2. Die Übersicht zeigt dort
die erforderlichen Stufen, ohne Langzeitaufzeichnungen auszuwerten.
Diese Zuordnungen gelten nur, solange der jeweilige Punkt offen ist.

Für weitere Zuordnungen optional `--assignments aufteilung.json`
ergänzen. Das folgende Beispiel verwendet fiktive IDs. Die Schreibweise
muss genau den zuvor angegebenen Board-IDs entsprechen.

```json
{
  "grova-core-001122AABBCC": ["SENS-001", "SENS-002"],
  "grova-core-112233AABBCC": ["SENS-002"]
}
```

Eine Abnahme kann mehrere Boards benötigen. Sie zählt in `open_count`
einmal. Die Zuständigkeit für alle unter `unassigned` aufgeführten IDs
ist noch zu klären. `items` nennt pro ID Priorität, Aufbau,
Abhängigkeiten, nächsten Schritt und benötigten Nachweis.

Ein fremdes oder unlesbares Archiv wird als `INVALID` ohne Ergebnisse
für dieses Board geführt. Die übrigen Boards bleiben sichtbar. Exit 2
meldet solche Archive oder ungültige Eingaben. Exit 0 bestätigt allein
die Erstellung der Übersicht. Bei `ISSUES` die Diagnose des betreffenden
Archivs aufrufen. Auch nach neun bestandenen Einzelprüfungen bleibt die
Abnahme bei `REVIEW_NEEDED` offen. Die Übersicht ändert weder die
Aufteilung noch den Freigabestand.

### USB-Versorgung und manuelle Wiederherstellung

Die [Hinweise zu H2, U10 und GPIO46](board-bringup.md#1-power-and-boot)
beschreiben die offenen Probleme. **Nie alle drei Kontakte von H2
verbinden.** Der Versuch `power` deckt ausschließlich USB an H2 1–2
bei getrennter externer Versorgung ab. Die Stellung 2–3 gehört zur
externen Versorgung. Das Werkzeug setzt keine bestimmte Nacharbeit
an R24 oder R58 voraus.

Dieses Beispiel für `plan.json` enthält nur die ersten beiden Versuche.
Alle Zahlen sind synthetisch. Die tatsächlich zulässigen Spannungsbereiche
und Unsicherheiten vor Ort unabhängig festlegen. Jede Spannungsgrenze
enthält Minimum und Maximum in Volt als Dezimalzeichenfolgen.

```json
{
  "cube_id": "grova-core-001122AABBCC",
  "chip_revision": 1,
  "fixture": "<Platinenstand und bestückter Aufbau>",
  "application_sha256": "<firmware.bin>",
  "power": {"limits_v": {
    "H2_1": ["4.8", "5.2"], "H2_2": ["4.8", "5.2"], "H2_3": ["-0.1", "0.1"],
    "U10_VIN": ["4.8", "5.2"], "U10_EN": ["2", "5.2"], "3V3": ["3.2", "3.4"]
  }},
  "manual": {"limits_v": {"GPIO0": ["-0.1", "0.4"], "GPIO46": ["-0.1", "0.4"]}}
}
```

Beispiel für `power/record.json`. Die ersten vier Felder werden für
**jeden** Versuch benötigt. In `measured_v` steht je Messpunkt zuerst
der Wert, dann der absolute Fehler in Volt. Die Auswertung vergleicht
die vollständigen Fehlerintervalle mit den vorgegebenen Grenzen.

```json
{
  "cube_id": "grova-core-001122AABBCC",
  "plan_sha256": "<plan.json>",
  "date": "2026-12-24",
  "instrument": "<Messgerät und Messbereich>",
  "h2": "1-2",
  "external_power_connected": false,
  "u10_enable_circuit": "<tatsächliche Beschaltung von R24 und U10 EN>",
  "measured_v": {
    "H2_1": ["5", "0.01"], "H2_2": ["5", "0.01"], "H2_3": ["0", "0.01"],
    "U10_VIN": ["5", "0.01"], "U10_EN": ["5", "0.01"], "3V3": ["3.3", "0.01"]
  }
}
```

Für `manual/record.json` die vier gemeinsamen Felder um die folgenden
Angaben ergänzen. Das gemeinsame Messfenster beider Pins muss die
Resetfreigabe einschließlich ihrer Zeitunsicherheit umfassen. Für die
Spannungen den gesamten beobachteten Bereich einschließlich Messfehler
abdecken. Alle Zeitfenster verwenden Millisekunden derselben Messuhr.

```json
{
  "entry": "manual_boot_reset",
  "automatic_reset": false,
  "rtc_int_r58_circuit": "<tatsächlich bestückte Schaltung>",
  "reset_release_ms": ["0", "1"],
  "simultaneous_measurement_ms": ["-1", "2"],
  "measured_v": {"GPIO0": ["0", "0.01"], "GPIO46": ["0.1", "0.01"]},
  "rom_sha256": "<rom.log>"
}
```

`manual/rom.log` enthält die unveränderte Textausgabe eines ESP32-S3-ROM-Starts.
Erkannt werden ein einzelner Boot mit `DOWNLOAD(USB/UART0)` und anschließend
`waiting for download`. Unbekannte Formate und mehrere Starts bleiben
unklar. Die Zuordnung zum manuellen BOOT/RESET-Vorgang muss unabhängig
beobachtet werden. Automatischer USB-Serial/JTAG-Einstieg zählt hier nicht.

### Weitere Versuche im selben Archiv

Vor der ersten Messung je vorgesehenem Ordner das gleichnamige Objekt
im Plan ergänzen. In jedem Ordner liegt ein eigenes `record.json` mit
den vier gemeinsamen Feldern und den versuchsspezifischen Angaben.
Das [vollständige synthetische Beispiel](../tests/controller/founder_bench_test.py)
erzeugt alle neun Versuche in einem temporären Verzeichnis.

| Ordner | Weitere Dateien | Vorgaben im Plan |
| --- | --- | --- |
| `reset` | `before.json`, `after.json`, `outputs.csv` | `channels`, `max_gap_ms`, `time_uncertainty_ms`, `min_pulse_ms` wie im [Messprotokoll](#messprotokoll) |
| `rtc` | `before.json`, `after.json` | `min_duration_ms`, `max_error_ms` |
| `sensor`, `bus` | jeweils `before.json`, `lost.json`, `after.json` und ggf. Deskriptoren | `source`, `signal`, `max_loss_to_sample_ms`, `max_reconnect_to_sample_ms` |
| `FAN1`, `FAN2` | jeweils `before.json`, `running.json`, `fault.json`, `trace.csv` | `levels_pct` als Dreierliste, `max_cutoff_ms`, `max_gap_ms`, `time_uncertainty_ms`, `min_off_ms` |
| `ota` | `backup.zip`, `before.json`, `failed.json`, `recovered.json`, `candidate.bin`, `sender.log`, `outputs.csv` | dieselben vier Felder wie für Reset, dazu ursprünglicher `slot` |

- Für Reset das vollständige [Messprotokoll](#messprotokoll) verwenden.
  Für beide Lüfter je ein [Lüfterprotokoll](board-bringup.md#fan-stall-evidence)
  mit `load` und `intervention` ergänzen. Die beiden Läufe müssen zeitlich
  getrennt sein. Messwerte und Zeiten für CSV-Auswertungen sind
  Dezimalzeichenfolgen.
- Für Uhr, Sensor und Bus enthält das Objekt `status_sha256` je Statusdatei
  einen Eintrag unter dem Dateinamen ohne `.json`. Zeiten in diesen drei
  Versuchen sind ganze Millisekunden. Für die [RTC-Prüfung](board-bringup.md#offline-rtc-comparison)
  die Referenzuhr in `reference_clock`, das Aufnahmeintervall in
  `reference_ms`, den Fehler in `uncertainty_ms` und die getrennt gemessene
  stromlose Dauer in `power_off_ms` mit `power_off_uncertainty_ms` angeben.
  Die Mindestdauer gilt auch für den stromlosen Abschnitt.
- Für [Sensor und Bus](board-bringup.md#offline-comparison-of-a-sensor-interruption)
  `sensor_id` und `intervention` protokollieren. `reconnect_uptime_ms` ist
  ein Paar aus frühestem und spätestem Zeitpunkt der Wiederverbindung auf
  der ungekürzten Laufzeitachse des Controllers, nach der Verlustsekunde
  und vor der neuen Messung. Die beiden Fristen laufen ab Verlustaufnahme
  bzw. Wiederverbindung. SHT4x und SCD41 benötigen `before-descriptors.json`
  und `after-descriptors.json` mit Prüfsummen in `descriptor_sha256` unter
  `before` und `after`. Für den Busversuch einen eigenen Verlust mit neuem
  Transportfehler oder ausgefallenem Multiplexer und anschließendem neuen
  Scan im ursprünglichen Multiplexerzustand belegen. Im selben Boot muss
  zwischen beiden Ausfällen wieder ein gültiger Messwert vorliegen.
  Fällt die zweite Verlustaufnahme in dieselbe Sekunde wie die Erholung,
  kann die Reihenfolge unklar bleiben. Dann lautet das Ergebnis für den
  späteren Versuch `INCONCLUSIVE`. Überlappende Ausfälle zählen nicht
  als getrennte Versuche.
- Für [unterbrochene Updates](board-bringup.md#compare-saved-files-before-a-recovery-boot)
  die drei OTA-Belege unverändert ablegen. `receipt_sha256` enthält
  `before`, `failed` und `recovered`. Die Felder `candidate_sha256`,
  `sender_sha256` und `trace_sha256` gehören zu lokalem Kandidaten,
  Senderprotokoll und eigener Siebenkanalmessung. Auf deren Zeitachse
  die vier getrennten Fenster `before_ms`, `interrupt_ms`, `failed_ms`
  und `recovered_ms` wie beim Reset angeben. Der Abgleich prüft Teilübertragung,
  Rückkehr zum ursprünglichen Image, gespeicherte Pause und die im Backup
  enthaltene Konfiguration. Die Dateigröße allein identifiziert die
  gesendeten Bytes nicht. Die Ursache des Neustarts bleibt offen.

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

Für .573 ergab die Vorprüfung **115/117** mit SEC-004 und TEST-004
als offenen Entwicklungspunkten. Alle drei Läufe der
[Action-Phase](MASTER_ROADMAP.md#action-after-development) bleiben offen.
Der [separat akzeptierte 24-Stunden-Lauf](MASTER_ROADMAP.md#board-2-workload-qualification)
mit zwei Status-Timeouts wird keinem der drei Zeiträume angerechnet.

### Zeit und Speicherplatz vorab planen

Schon bei gesperrten Läufen lässt sich der Aufwand für Board 2 abschätzen.

```sh
python tools/check_long_workloads.py --prepare
python tools/check_long_workloads.py --prepare --storage "$ZIEL" --bytes-per-interval 16384
```

In `preparation` stehen die erwarteten Kennungen, die beiden
Sensorquellen, die zehn Routen und die je Lauf zu sichernden Dateien.
Die Liste `required_recording_fields` benennt die vor jedem Lauf neu zu
prüfenden Angaben. Eine Runde dauert bei 27 Sekunden Takt nominell
270 Sekunden. Bis zur Grenze von 300 Sekunden bleiben 30 Sekunden
Spielraum. Die Statusabstände werden zusätzlich separat geprüft.

| Stufe | Frühester Beginn ab Start bei direkter Folge | Geplante Statusabfragen | Geplante zusätzliche Routenabfragen |
| --- | ---: | ---: | ---: |
| 72h | 0 Tage | 9.601 | 9.600 |
| 7d | 3 Tage | 22.401 | 22.400 |
| 30d | 10 Tage | 96.001 | 96.000 |

Die drei Läufe benötigen zusammen **40 Tage reine Messzeit**. Jeder
enthält eine letzte Statusabfrage am Ende der Messdauer. Pausen,
Prüfungen zwischen den Läufen und mögliche Wiederholungen separat
einplanen. Die Reihenfolge ist ein Rechenbeispiel. Die Angaben sind
Planwerte und ersetzen keine Messungen.

`--bytes-per-interval` schätzt den Platzbedarf pro Statusabfrage
einschließlich der rotierenden Zusatzanfrage. Den Beispielwert 16.384
durch einen Wert aus vergleichbaren Messdaten ersetzen. Die Schätzung
setzt den vollen Betrag auch für die letzte Abfrage an. Zusätzlich
Platz für Kopf- und Schlusszeilen, Berichte, Sicherungskopien und
Schwankungen vorsehen.

`--storage` prüft den aktuell freien Platz im vorhandenen Zielordner und
meldet belegte Pfade mit den vorgeschlagenen Namen `72h`, `7d` und `30d`.
Mit beiden Optionen erscheint ein Hinweis, wenn die Gesamtschätzung
den freien Platz übersteigt. Das Werkzeug öffnet keine Aufzeichnungen,
reserviert keinen Platz und legt keine Dateien an.

Bei blockierter Entwicklung oder Hinweisen unter `preparation.issues`
endet die Planung mit Exit 2. `workload_result` bleibt auch bei Exit 0
auf `NOT_EVALUATED`. Die Planung erteilt keine Startfreigabe. Die
Auswertung mit `--run` und `--action-since` erfolgt getrennt.

### Identität während eines Laufs

Ab .569 vergleichen Aufzeichnung und Auswertung jede Probe mit den
fünf Merkmalen der ersten Probe. Dazu gehören `cube_id`, `equipment_revision`,
`firmware_elf_sha256`, `boot_session_id` und `running_slot`. Ein Wechsel
oder das Auftauchen oder Verschwinden eines Werts unterbricht die
Kontinuität. Im Bericht nennt `identity_continuity` den ersten Grund und
alle betroffenen Felder. Bei älteren Aufnahmen mit durchgehend fehlenden
Feldern zeigt `limited_evidence` die Einschränkung an. Explizite Vorgaben
für den Aufbau gelten zusätzlich.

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

Ein leeres Testarchiv mit dem Standard-Build .573 und einer simulierten
Board-ID ergab 50 offene Planfelder und 36 fehlende Originaldateien.
Alle zwölf vorhandenen Dateien blieben bytegleich. Im vollständigen
[synthetischen Archiv](../tests/controller/founder_bench_test.py) mit
zwei SHT4x-Versuchen stimmte die Liste mit allen 40 Originaldateien
überein. Ein unlesbares, aber nicht leeres Backup ergab weiterhin
`FILES_PRESENT` und scheiterte bei der inhaltlichen Auswertung.

Die [neun Reset-Tests](../tests/controller/reset_trace_test.py) prüfen
synthetische Aufnahmen. Beispielhaft ergaben 41 Messpunkte mit 100 ms
Abstand und 1 ms Zeitfehler einen ungünstigsten Abstand von 102 ms.
Ein Mindestimpuls von 103 ms erfüllte die Abtastbedingung, bei 102 ms
blieb sie offen. Ein neuer Ausgangsstart unter einer Millisekunde
führte trotz unauffälliger Messpunkte zu `FAIL`.

Die [Tests zur Langzeitprüfung](../tests/controller/long_workloads_test.py)
decken die Matrix, Zeit- und Platzplanung, das Auslassen gesperrter
Prüfungen, die Zeitfenster und die Ergebnisbildung ab. Die Prüfung langer positiver Testfälle
verwendet simulierte Auditor-Antworten. Der echte Auditor lehnte einen
umbenannten 24-Stunden-Plan und eine gekürzte Aufzeichnung ab.
