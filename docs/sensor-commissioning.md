# Klima, Licht und Abstand einrichten

## Probelauf ohne Hardware

Öffne die Offline-Demo und wähle unter **Ansicht** das **Starter-Set · Klima, Licht und Abstand**.
Für einen Erststart ohne gespeicherte Namen, Karten oder Tankwerte verwende ein
eigenes Browserprofil. Die Demo simuliert die Sensoren und lässt alle Ausgänge aus.

1. Prüfe auf der Übersicht die drei erkannten Sensoren. Wähle **Alle einrichten**.
   Über **Individuell anpassen** kannst du stattdessen einzelne Messwerte auswählen.
   Temperatur (23,5 °C), Luftfeuchtigkeit (60 %), Licht (640 lx) und Abstand (500 mm)
   sollen jeweils einmal erscheinen.
2. Öffne **Sensoren → Dashboard zusammenstellen**. Prüfe die Auswahl für
   **Raumklima**, **Beleuchtung**, **Wassertank** und **Alle Messwerte**.
   Unter **Erweiterte Sensorfunktionen** findest du Referenzprüfung und Redundanz.
3. Wähle **Tankbeispiel öffnen**. Bestätige für den Probelauf 800 mm leer,
   200 mm voll, 20 Liter und 25 % Warnschwelle. Bei 500 mm sind es etwa
   10 Liter. Bei einer falschen Eingabe markiert der Dialog die betreffenden
   Felder und nennt die Korrektur. Schiebe den Regler auf 650 mm und prüfe die Warnung bei 5 Litern.
4. Aktiviere **Messausfall des VL53L0X simulieren**. Die Füllstandsschätzung
   verschwindet. Klima und Licht bleiben verfügbar. Entferne das Häkchen und
   prüfe, ob der Füllstand wieder erscheint.

### Eigenen Sensor ausprobieren

Wähle **Sensoren → Eigenen Sensor hinzufügen**. In der Offline-Demo
öffnet der Zusatz `#eigener-sensor` am Ende der Adresse direkt den
Assistenten. Probiere diese drei Wege aus.

1. Wähle **I²C-Anschlüsse prüfen → I²C-Port 4 → Messung testen**.
   Der simulierte BH1750 zeigt 640 lx. Gib „Beleuchtung oben“ ein,
   setze **Zum Dashboard hinzufügen** und wähle **Sensor speichern**.
2. Wähle **Nächsten Sensor einrichten → I²C-Port 5**. Die Adresse 0x48
   passt zum TMP102 und zum LM75B. Wähle in der Demo **TMP102** und
   teste die Temperatur von 23,5 °C. Unter **I²C-Port 7** findest du
   das vorbereitete Registerprofil des LM75B mit 22,5 °C.
   [Weitere Profile](sensor-profiles.md)
3. Gib im Startfenster `VL53L0X` ein. Im Starter-Set bietet GROVA den
   automatisch erkannten Abstandssensor an Port 6 zur Einrichtung an.

### Gezielte Auswahl ausprobieren

1. Öffne **Sensoren → Dashboard zusammenstellen** und suche nach
   `SHT41 Port 3`. Im Starter-Set siehst du Temperatur und Luftfeuchtigkeit
   samt aktuellem Messwert. Auch Anzeigenamen, Messgrößen und Adressen wie
   `0x29` lassen sich kombinieren.
2. Die Suche allein verändert keine Häkchen. Sind ausgewählte Werte
   ausgeblendet, zeigt **Alle anzeigen** wieder die ganze Liste.
   **Nur Treffer auswählen** setzt die Häkchen ausschließlich bei den
   gefundenen Werten und öffnet die vollständige Auswahl zur Kontrolle.
3. Wähle **Auswahl übernehmen**. Wenn sich das Dashboard geändert hat,
   kannst du direkt in der Bestätigung **Anheften rückgängig** wählen.
   Dabei bleiben Namen und Tankkalibrierungen erhalten. Mit dem Schließen
   der Bestätigung endet diese Möglichkeit.

Speichert ein zweiter Tab eine neue Ansicht, verwirft der Karteneditor den
veralteten Versuch und zeigt die neuere Ansicht. Prüfe sie vor dem erneuten
Bearbeiten. Bei einer offenen Sensorauswahl weist ein Hinweis auf das
erforderliche Neuladen hin.

**Demo selbst erzeugen** · Im Projektverzeichnis mit den
[Testvoraussetzungen](../tests/README.md#dashboard-assembly-and-history-load)
die folgenden Befehle ausführen. Danach `.cache/starter.html` im Browser öffnen.

```sh
mkdir -p .cache
python tests/controller/run_tests.py --blank-output .cache/blank.json
python tools/preview_web.py --blank-status .cache/blank.json --sensor-demo --starter-kit --output .cache/starter.html
```

## Prüfblatt für ein reales Board

Eine Kopie pro Aufbau ausfüllen. Die Zahlen aus der Demo sind keine Sollwerte
für die Werkbank. Die physische Prüfung steht aus.

- Datum, Prüfer, Board-ID, Firmware und Boot-ID __________________________________
- Messgeräte, Messunsicherheit und zulässige Abweichungen vor dem Test ____________
- Prüfaufbau, Montagehöhe, Oberfläche und Umgebungslicht ________________________

Lasten getrennt halten. Nur am **stromlosen** Core stecken. Nach dem Einschalten
gespeicherte Pause und sieben ausgeschaltete Ausgänge prüfen. Bei unklarer Pause
oder unerwarteter Aktivität abbrechen. Anzeigenamen, Anschluss und Modell
unter **Sensoren → I²C-Anschlüsse** vergleichen. Referenz und Messwert gleichzeitig
notieren. Pro Zeile bestanden, fehlgeschlagen oder offen vermerken.

| Anschluss und Quelle | Prüfung | Referenz | Anzeige | Ergebnis |
| --- | --- | --- | --- | --- |
| 3 · `SHT4x@ch3/0x44` | Temperatur in °C | ____ | ____ | ____ |
| 3 · `SHT4x@ch3/0x44` | Luftfeuchtigkeit in % | ____ | ____ | ____ |
| 1 · `VEML7700@ch1/0x10` | Lux bei zwei Lichtstärken | ____ / ____ | ____ / ____ | ____ |
| 6 · `VL53L0X@ch6/0x29` | Abstand in mm bei leer, halbvoll und voll | ____ / ____ / ____ | ____ / ____ / ____ | ____ |

Bei konstantem Tankquerschnitt das reale Nutzvolumen zwischen leer und voll
eintragen. Für einen **liegenden Zylinder** diese Tankform auswählen und den
gesamten Innendurchmesser kalibrieren. Die Literangabe bei anderen Formen
leer lassen. [Tankauswertung und Tagesbericht](daily-report.md) mit einem
bekannten Entnahmevolumen prüfen. Die Anzeige ersetzt keinen Überlauf-
oder Trockenlaufschutz.

**Messausfall ohne Umstecken** · In derselben gespeicherten Pause das optische
Ziel aus dem Sichtfeld bewegen und zurückstellen. Nur bei tatsächlich erfasstem
Messausfall die drei vollständigen Antworten von `GET /api/v1/status` vor, während
und nach der Störung als `before.json`, `loss.json` und `after.json` sichern.
Aufsteigende Laufzeitsekunden im selben Start verwenden. Den neuen Messwert nach
Ablauf der Ausfallsekunde abwarten. Mit der aufgezeichneten Board-ID in `BOARD`
die [lokalen Dateien prüfen](board-bringup.md#offline-comparison-of-a-sensor-interruption).

```sh
python tools/check_sensor_recovery.py before.json loss.json after.json --board-id "$BOARD" --source VL53L0X@ch6/0x29 --signal distance.mm
```

- Klima und Licht während des Ausfalls, Zeitpunkt der Rückkehr ___________________
- Dateipfade, Ergebnis des Vergleichs, offene Abweichungen ______________________
