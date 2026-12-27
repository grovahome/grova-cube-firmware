# Messwerte und Zyklen lokal auswerten

Die Auswertung liest ein SQLite-Archiv und bei Bedarf abgeschlossene
Zyklusjournale. Sie arbeitet ohne Netzwerk und ändert weder die
Originaldateien noch Einstellungen eines Controllers.

## Berichte ausprobieren

Mit Python 3 lassen sich zwei vollständige Beispiele aus simulierten
Messungen erzeugen. Das Zielverzeichnis muss existieren. Die Berichte
belegen keine Hardwaretests.

```sh
mkdir bericht-beispiele
python tests/controller/history_report_examples.py bericht-beispiele
```

`daily.html` zeigt Temperatur und Luftfeuchte an 24 Tagen, einschließlich
eines Tages ohne Aufzeichnung. `cycles.html` vergleicht zwei abgeschlossene
Zyklen. Unter **Ansicht** lassen sich deren einzelne Phasen auswählen.
Auf eine Markierung klicken oder mit der Tabulatortaste dorthin wechseln
und die Eingabetaste drücken. Der Punkt zeigt den Mittelwert, der Balken
den Bereich zwischen Minimum und Maximum. Ein Kreuz bedeutet, dass es
keinen Zahlenwert gibt. Die Pfeile blättern durch längere Zeiträume.

Über **Drucken** oder Strg+P erhältst du eine Tabelle für die gewählte
Messreihe und Ansicht. Sie umfasst alle Zeiträume oder Phasen, auch die
auf dem Bildschirm gerade ausgeblendeten Seiten. Bei mehreren Druckseiten
wiederholt sich die Kopfzeile mit Quelle und Einheit. Nach dem Druck bleibt
die Auswahl im Browser erhalten.

## Tages- und Wochenberichte

Mit `python tools/archive_history.py inspect board.sqlite` die exakten
Quellen und Signale ermitteln. Die Übersicht markiert auch
[Unterbrechungen](history-backup.md#inspect-a-local-archive).
Für Messberichte sind aufgezeichnete Board-Kennungen nötig, also
Archivformat 3 oder 4. Die Kennung im Beispiel durch die eigene ersetzen.

```sh
python tools/history_report.py periods board.sqlite --cube-id grova-core-001122334455 \
  --series SHT4x@ch2/0x44 climate.temperature_c \
  --series SHT4x@ch2/0x44 climate.humidity_pct --interval day --html tage.html
```

- Für Wochen `--interval week` wählen. Tage beginnen um Mitternacht UTC,
  Wochen montags um Mitternacht UTC. Die Zuordnung folgt dem
  Erfassungszeitpunkt im Archiv. Das Sensoralter verschiebt die Zuordnung
  nicht.
- `--from-epoch` schließt die Startsekunde ein, `--until-epoch` die
  Endsekunde aus. Die aktuelle Aufbewahrungsfrist und die Hostzeit
  begrenzen die Auswahl. Randtage und Randwochen können unvollständig sein.
- Ohne Ausgabedatei erscheint JSON auf der Standardausgabe. Jede Messreihe hat
  einen Eintrag je Zeitraum zwischen ihrem ersten und letzten gespeicherten
  Punkt. Explizite Grenzen nehmen auch leere Randzeiträume auf.
- Jeder Zahlenwert hat dasselbe Gewicht. Das arithmetische Mittel
  ist bei ungleichmäßiger Aufzeichnung keine zeitgewichtete Aussage.
  `count` zählt Werte einschließlich Null, `missing` gespeicherte
  Fehlwerte. Ein Zeitraum ohne Zeilen hat beide Zähler auf null.
  Ohne Zahlenwerte bleiben Minimum, Maximum und Mittelwert `null`.
  Bei einem Wechsel von Einheit oder Typ in derselben Reihe bricht der
  Bericht ab.

### Minuten mit Messwerten

Die Spalte **Minuten mit Wert** zeigt, wie sich die Messungen über die
Zeit verteilen. Zum Beispiel bedeutet `3 / 1.440`, dass nur drei Minuten
eines Tages mindestens einen Zahlenwert enthalten. Zehn Messungen in
derselben Minute zählen dafür einmal. Ein Messwert von null zählt mit.
Ein gespeicherter Fehlwert allein zählt nicht.

Im JSON steht `measured_minutes` für die belegten UTC-Minuten und
`window_minutes` für alle vom Zeitraum berührten UTC-Minuten. Auch eine
angebrochene Minute zählt. Bei Tagen und Wochen begrenzt das effektive
Abfragefenster den Zeitraum. Bei Zyklen und Phasen gilt die gesamte
aufgezeichnete Dauer einschließlich Pausen und bereits abgelaufener
Archivzeit. Bei einem Phasenwechsel mitten in einer Minute kann diese zu
beiden Phasen gehören. Der Zyklus zählt sie nur einmal. Die Angabe
ersetzt keine Prüfung des Solltakts eines Sensors.

## Abgeschlossene Zyklen vergleichen

Für Dauer, Öffnungen, Bewässerungen und Notizen reichen die Journale.
Der erste Eintrag ist die Referenz. Alle Differenzen sind der jeweilige
Wert abzüglich der Referenz. Die Reihenfolge entspricht der Eingabe.

```sh
python tools/cycle_journal.py compare erster.sqlite zweiter.sqlite
```

Für die Klimaauswertung ein oder mehrere abgeschlossene Journale mit
einer bei `start --cube-id` hinterlegten Board-Kennung auswählen. Die
Quellen müssen für alle betrachteten Zyklen im gewählten Archiv dieselben
Namen haben. Jeder Zyklus berücksichtigt nur Messungen mit seiner eigenen
Board-Kennung. Andere Boards und Daten unbekannter Herkunft bleiben außen vor.

```sh
python tools/history_report.py cycles board.sqlite erster.sqlite zweiter.sqlite \
  --temperature-source SHT4x@ch2/0x44 --humidity-source SHT4x@ch2/0x44 \
  --html vergleich.html
```

Die Auswertung zählt jede dokumentierte Bewässerung einmal. Aus der Zahl
der Ereignisse lässt sich keine Wassermenge bestimmen. Bei einem
Phasenwechsel zählen Ereignisse und Messwerte in der Wechselsekunde zur
neuen Phase. Die Endsekunde des Zyklus zählt zur letzten Phase.
Pausen zählen zur Gesamtdauer und zur Klimaauswertung. Die Aktivzeit
der Phase schließt sie aus. Journale ohne Phasenplan haben nur eine
Gesamtauswertung.

Fehlende Temperatur- oder Feuchtedaten ergeben keinen Vergleichswert.
Wenn die Aufbewahrungsfrist einen Zyklus schneidet, zeigt der Bericht
die noch gespeicherten Werte und lässt die Differenz der Klimamittel
offen. Auch innerhalb der Frist können Messungen fehlen. Deshalb die
Anzahl der Messwerte und die Unterbrechungen vor dem Vergleich prüfen.

## Datenschutz

Mit `--json ergebnis.json` oder `--html ergebnis.html` lassen sich beide
Berichtsarten direkt in einer neuen lokalen Datei speichern. Einen freien
Dateinamen wählen. Erst nach dem Schreiben erscheint die fertige Datei
unter diesem Namen. Vorhandene Dateien bleiben erhalten. Bei einem
abrupten Prozessabbruch kann ein privates Verzeichnis mit dem Präfix
`.grova-pending-` im Zielordner zurückbleiben. Ein neuer Versuch mit dem
ursprünglich gewählten Namen ist möglich, wenn dieser noch frei ist.

Jeder HTML-Bericht ist eine eigenständige lokale Datei. Sie enthält die Daten aller
auswählbaren Ansichten, auch wenn gerade nur eine davon geöffnet ist.
Zeitangaben, Quellen und Phasennamen können einen Aufbau erkennen lassen.
Notiztexte, Dateiverweise, Titel und die separaten Board- und Boot-Kennungen
werden nicht übernommen. Für die eingeschränkte Zusammenfassung eines
einzelnen Journals die [Freigabeprüfung](cycle-pilot.md) verwenden.
