# Pilotprüfung für einen Zyklusbericht

**HUB-006 · Ziel** Eine Person prüft an einem eigenen Zyklus, ob Dauer
und Ereigniszahlen stimmen und ob sie genau diese Angaben teilen würde.
Die Prüfung läuft lokal. Sie benötigt weder ein Board noch einen Upload.

## Eigene Angaben abgleichen

Im Firmware-Verzeichnis den Pfad zum eigenen Journal einsetzen.
Die Ausgabe des ersten Befehls enthält private Angaben. Sie bleibt lokal.

```powershell
$journal = 'C:\Pfad\zum\Zyklus.sqlite'
python tools/cycle_journal.py summary $journal
```

1. Start, Ende und die Einträge mit den eigenen Aufzeichnungen vergleichen.
   Öffnungen, Bewässerungen und Notizen getrennt zählen.
2. Bei einem abgeschlossenen Zyklus die Sekunden zwischen Start und Ende
   prüfen. Pausen zählen zur Gesamtdauer. Bei einem offenen Zyklus muss
   die Dauer im Bericht als `null` erscheinen.
3. Einen freien Dateinamen wählen. Die folgenden Befehle erzeugen den
   Vorschlag und prüfen die gespeicherte Datei.

```powershell
$datei = 'Zyklusbericht.json'
python tools/cycle_journal.py summary $journal --share | Out-File -FilePath $datei -Encoding ascii -NoClobber
python tools/cycle_journal.py review-share $journal $datei
```

## Journal sichern und wiederherstellen

Für den [Vergleich abgeschlossener Zyklen](history-reports.md#abgeschlossene-zyklen-vergleichen)
genügen zwei Journale. Ein zusätzliches Messarchiv ermöglicht die Auswertung
von Temperatur und Luftfeuchte je Phase.

Für beide Schritte einen neuen Dateinamen wählen. Die Sicherung enthält
alle bestätigten Änderungen einschließlich Notizen, Ereignis-IDs und
privater Dateiverweise. Die verknüpften Dateien selbst separat sichern.

```powershell
python tools/cycle_journal.py backup $journal Sicherung.sqlite
python tools/cycle_journal.py restore Sicherung.sqlite Wiederhergestellt.sqlite
python tools/cycle_journal.py summary Wiederhergestellt.sqlite
```

Beide Befehle prüfen die SQLite-Kopie, die Beobachtungen und den Verlauf
der Phasenuhr. Erst dann erscheint die neue, eigenständige Datenbank.
Ein offener Zyklus lässt sich dort fortsetzen. Ein abgeschlossener
Zyklus bleibt geschlossen. Die vollständige Sicherung ist privat.

## Eine geplante Phase prüfen

Bei einem Journal mit Phasenplan zeigt dieser Befehl den aktuellen
Stand. Die Angaben bleiben im privaten Journal.

```powershell
python tools/cycle_journal.py phase-status $journal --epoch ([DateTimeOffset]::UtcNow.ToUnixTimeSeconds())
```

`remaining_active_s` zählt die noch nötigen aktiven Sekunden. Eine
Pause hält diese Zeit an. `next_name` benennt die folgende Phase.
`earliest_next_epoch_s` nennt den frühesten Wechsel ab dem abgefragten
Zeitpunkt, falls die Phase weiterläuft. In einer Pause, nach Abschluss
oder ohne Folgephase steht dort `null`.

Bei `can_advance: true` kann die Person mit der angezeigten `revision`
einen Wechsel anfordern. Die Abfrage selbst ändert keine Phase. Der
anonyme Bericht über `summary --share` enthält keine Phasenangaben.

Statusabfrage, private Zusammenfassung, Phasenwechsel und Abschluss
prüfen den Verlauf ab der ersten Phase. Fehlt ein Wechsel oder passt
die gespeicherte Aktivzeit nicht zu den Pausen, bricht der Befehl ohne
Änderung ab. Das gilt auch bei Wiederholung einer früheren Anfrage.
In diesem Fall das Original aufbewahren und eine frühere Sicherung unter
einem neuen Namen wiederherstellen. Der Bericht mit `--share` prüft
Zeitgrenzen und Ereigniszahlen unabhängig vom privaten Phasenverlauf.

## Über den Vorschlag entscheiden

Bei Erfolg zeigt die Prüfung den SHA-256 der Datei und die erwartete
Zusammenfassung. Die Datei selbst enthält nur Schema, Zustand, Dauer
und die drei Zähler. Titel, Board-ID, Zeitpunkte, Phasen, Notiztexte,
Ereignis-IDs und Dateipfade bleiben im privaten Journal.

Stimmen die Werte mit der eigenen Zählung überein? Würden diese
Angaben allein schon etwas verraten, das privat bleiben soll?
Auch ein technisch korrekter Bericht kann aus diesem Grund abgelehnt werden.

Die Prüfung akzeptiert die unveränderte Ausgabe mit oder ohne abschließenden
Zeilenumbruch. Bei einer Abweichung die Datei zurückhalten, das Journal
prüfen und bei Bedarf unter neuem Dateinamen erneut exportieren. Nach
Änderungen am Journal oder an der Datei die Prüfung wiederholen.
Gleiche Summen können zu verschiedenen Zyklen gehören. Die Auswahl des
richtigen Journals bleibt Teil der Prüfung. Kein Befehl versendet Daten.

## Lokales Prüfprotokoll

| Prüfschritt | Ergebnis zum Eintragen |
| --- | --- |
| Datum und getesteter Softwarestand | |
| Eigener Zyklus offen oder abgeschlossen | |
| Dauer und alle drei Zähler stimmen | ja / nein |
| Dateiprüfung erfolgreich | ja / nein |
| Inhalt für die Person verständlich | ja / nein |
| Entscheidung der Person | würde teilen / bleibt privat / unentschieden |
| Abweichung oder Verbesserungsvorschlag ohne private Inhalte | |

Ein ausgefülltes Protokoll belegt den Pilotversuch. Ein automatisierter
Testlauf und ein leeres Protokoll lassen die Pilotabnahme offen.
