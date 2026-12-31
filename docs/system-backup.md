# GROVA sichern und wiederherstellen

Ab Founder .593 öffnest du **System → System sichern und wiederherstellen**.
Über die Suche nach „Umzug“ findest du den Bereich direkt.
Du benötigst Konfigurationsrechte und einen aktuellen Status.

## Eine Datei für den Umzug

1. Speichere oder verwirf offene Änderungen. Benutze den Browser, in dem du
   die gewünschten Vorlagen, Namen und Karten eingerichtet hast.
2. Wähle **System sichern**. GROVA liest den Core und die passenden Daten
   aus diesem Browser. Bewahre die Datei `GROVA-System.json` geschützt auf.
3. Sichere vor dem Einspielen auch den Ziel-Core. Verwende für die zwei
   Dateien unterschiedliche Namen.

Die Datei wird lokal im Browser erzeugt. Sie kann persönliche Namen,
Notizen, Gerätekennungen und Seriennummern enthalten. Prüfe insbesondere
Freitexte vor dem Weitergeben. WLAN- und MQTT-Zugangsdaten, Anmeldungen,
aktuelle Schaltzustände, Laufjournale und Messverläufe sind ausgeschlossen.
Netzwerk und externe MQTT-Eingänge richtest du separat ein.

| Bereich | Was GROVA übernimmt |
| --- | --- |
| Geräte und Lüfter | Belegung, Regeln, Betriebsarten, Zeitpläne und Schutzgrenzen aus der Gerätesicherung |
| Sensoren | Eigene I²C-Profile einschließlich Faktor und Offset, Portvorschläge und persönliche Vorlagen |
| Kalibrierungen | Seriengebundene Anzeigekorrekturen und lokale Lichtreferenzen für Lux und PPFD |
| Klima | Virtuelle Klimasensoren des ursprünglichen Core, Klimaziele und feste Klimaquellen |
| Einstellungen | Zeitzone, RTC-Nutzung, Displaygeometrie und Aufbewahrungsgrenze, soweit lesbar und unterstützt |
| Mein Browser | Sensornamen und Tankwerte, auch für aktuell abgezogene Sensoren, sowie die Kartenanordnung |
| Core-Layout | Gemeinsam gespeicherte Kartenanordnung, sofern vorhanden |

Einzelne Rohwertvergleiche mit einem Referenzgerät bleiben in ihrem
eigenen Übertragungsdialog. Die Systemsicherung enthält die daraus
gespeicherten Korrekturen. Wenn du ausschließlich ein Modul übertragen
möchtest, kannst du weiterhin eine [einzelne Vorlage](sensor-library.md)
oder ein [Sensorprofil](sensor-profiles.md) verwenden.

## In Ruhe prüfen und wiederherstellen

**Sicherung öffnen** zeigt zunächst eine lokale Vorschau. Dabei ändert sich
weder die Konfiguration noch eine Browser-Einstellung. Prüfe Quell- und
Zielkennung. Auf dem Ziel muss dasselbe Hardwareprofil laufen. Bringe den
Core in **Pause** und warte, bis alle Ausgänge aus sind. Wähle bei Bedarf
**Erneut prüfen**.

1. **Sensoren zuerst.** Übernimm bei Bedarf persönliche Vorlagen.
   Gleichnamige abweichende Vorlagen kannst du als nummerierte Kopie
   hinzufügen. Neue I²C-Profile öffnest du mit **Im Sensorassistenten
   prüfen**. Teste jedes Modul am tatsächlichen Anschluss und speichere es
   einzeln. Schließe den Assistenten und wähle **Erneut prüfen**.
2. **Namen, Tank und Kalibrierung.** Prüfe die Anschlusszuordnung. Für
   derzeit fehlende Quellen bleibt der Eintrag sichtbar, bis der Sensor
   wieder bereit ist. Wähle Tankwerte ausdrücklich aus und kontrolliere
   Montagehöhe und Behälterform. Vergleiche die Lichtreferenz bei gleicher
   Lichtquelle. Eine Anzeigekorrektur benötigt die passende Seriennummer
   und einen aktuellen Messwert.
3. **Klima und Einstellungen.** Virtuelle Sensoren bleiben an ihren
   ursprünglichen Core gebunden. Richte sie beim Wechsel auf einen anderen
   Core neu ein. Passe darauf verweisende Regeln und Karten dort im
   jeweiligen Editor an. Kontrolliere die Zeitzone vor jeder Übernahme
   von Zeitplänen. Eine kürzere Aufbewahrungsgrenze kann Daten entfernen.
4. **Geräte und Regeln.** Prüfe die tatsächliche Verkabelung, Spannungen und
   Schutzgrenzen. Der Core prüft die Sicherung vor der Bestätigung.
   Die Übernahme ersetzt die vorhandene Gerätebelegung samt Regeln und
   Zeitplänen. Kontrolliere anschließend die Sensorquellen und alle Regeln.
5. **Dashboard.** Prüfe das Layout dieses Browsers und das gemeinsame
   Layout auf dem Core getrennt. Beide haben eigene Schaltflächen.

Der Core bleibt nach jeder Übernahme in Pause. Gib den Betrieb erst nach
der abschließenden Kontrolle manuell frei.

## Wenn eine Übernahme stoppt

Jeder bestätigte Bereich wird separat gespeichert. Bei einem Abbruch
bleiben abgeschlossene Schritte erhalten. Warte auf die Verbindung zum
richtigen Core und wähle **Erneut prüfen**. Vergleiche den angezeigten
Stand, bevor du weitere Schritte bestätigst. Ein unklarer Schreibvorgang
wird nicht automatisch wiederholt.

Wechseln Boot-Sitzung, Zugriffsrechte oder relevante Einstellungen, muss
die Vorschau neu geprüft werden. Eine unlesbare oder inkompatible Datei,
doppelte JSON-Schlüssel und Dateien über 192 KiB werden abgewiesen.
Das Dateiformat ist `grova.system-backup` in Version 1. Die Einzeldialoge
mit ihren jeweiligen Größen- und Berechtigungsgrenzen bleiben verfügbar.
