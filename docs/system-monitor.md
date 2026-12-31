# Systemmonitor für den GROVA Core

Öffne **System → Systemmonitor**. Alternativ findest du ihn über die
Suche nach „CPU“ oder bei den Speicherwerten in der Übersicht. Leserechte
reichen aus. Die Anzeige benötigt ab Founder .591 keine zusätzliche
Einrichtung.

![GROVA-Systemmonitor mit simulierten Werten im Normalbetrieb](assets/core-ui/systemmonitor.png)

## Messwerte lesen

- **CPU** zeigt die geschätzte Last für Kern 0 und Kern 1 getrennt.
  Der Core erfasst etwa 255-mal pro Sekunde, ob ein anderer Task als der
  Leerlauf-Task aktiv ist. Kurze Arbeiten zwischen Stichproben können
  fehlen. Interrupt-Zeit wird nicht separat gemessen.
- **Chiptemperatur** stammt aus dem ESP32-S3. Für die Raumtemperatur
  brauchst du einen Umgebungssensor. Der interne Sensor wird alle fünf
  Sekunden abgefragt.
- **Interner RAM** zeigt den laufend nutzbaren Heap. Der Prozentwert kann
  vom statischen RAM-Bedarf aus der Build-Ausgabe abweichen. **PSRAM**
  erscheint separat. Die Länge des farbigen Balkens zeigt den belegten
  Anteil an.
- **Firmware** bezieht sich auf den aktiven App-Slot. Auf dem N16R8
  umfasst er üblicherweise 6,25 MiB. Der gesamte Flash umfasst 16 MiB
  und enthält auch den zweiten Slot und Datenbereiche.
- **Reaktionszeiten** zeigen die letzte Steuerschleife und die längste
  Schleife im letzten Messfenster, jeweils ohne die anschließende Pause.
  Der Statusabruf misst den Weg vom Browser bis zur ausgelesenen Antwort
  einschließlich Netzwerkzeit. Ist nur dieser Wert hoch, prüfe zuerst
  die WLAN-Verbindung.

Ein Strich bedeutet, dass ein Messwert fehlt. Die erste CPU-Schätzung
steht nach einem vollständigen Messfenster von etwa drei Sekunden bereit.
Der Browser behält bis zu 30 aufeinanderfolgende Fenster im Arbeitsspeicher.
Ein Neustart, eine unterbrochene Verbindung oder eine Lücke beginnen eine
neue Reihe. Bei einem Wechsel des Core unter derselben Adresse prüfe die
Kennung und lade das Dashboard neu.

## Langzeitverlauf, Bericht und Firmwarevergleich ab .592

Öffne **24-Stunden-Verlauf und Firmwarevergleich** unten im Monitor.
Wähle die letzte Stunde oder die letzten 24 Stunden aus. Jede Kurve hat
eine eigene Skala. Unter der Kurve stehen der kleinste und der größte
Wert, daneben zeigt Ø den Mittelwert. Die Auswahl ändert nur die Ansicht.

Während das Dashboard sichtbar ist, übernimmt der Browser ungefähr alle
fünf Minuten einen aktuellen Messpunkt aus dem regulären Statusabruf.
Er enthält die Last beider Kerne, Chiptemperatur, freien RAM und PSRAM,
die Dauer des Statusabrufs und die Firmwaregröße. Das sind Stichproben.
Kurze Spitzen können dazwischen liegen. Fehlende Werte und längere
Unterbrechungen erscheinen als Lücken.

Der Browser hält pro Core bis zu 288 Punkte des laufenden Starts. Die
Zeitachse folgt der Laufzeit des Core. Beim Neustart beginnt der Verlauf
neu. Bei einem Firmwarewechsel mit Neustart vergleicht GROVA die letzten
zusammenhängenden Stichproben vor dem Wechsel mit den neuen Werten, bis zu
zwölf je Stand. Der Vergleich setzt eine erste Aufzeichnung ab .592 voraus.
Vergleiche die Werte bei ähnlicher Last. Eine Änderung kann zum Beispiel
auch durch zusätzliche Sensoren oder einen laufenden Download entstehen.

Die Daten bleiben im Website-Speicher dieses Browsers. Bei deaktiviertem
oder vollem Speicher und in der Offline-Demo bleiben sie im Tab. Beim
Löschen der Website-Daten oder beim Wechsel von Browser oder Adresse geht
der Zugriff auf die Vergleichsdaten verloren.

**Bericht laden · JSON** speichert aktuelle Werte, Warnkürzel, den gesamten
vorhandenen Verlauf und gegebenenfalls die früheren Vergleichswerte als
Datei. `up` ist die Laufzeit des Core in Sekunden. Freier Speicher und
Firmwaregröße sind in Byte angegeben. Gerätekennung, Startkennung, Namen
und Netzwerkdaten bleiben aus der Datei heraus. Der Bericht ergänzt die
bestehende Systemdiagnose. Er sendet keine Daten an Dritte.

## Wann erscheint ein Hinweis?

| Beobachtung | Hinweisschwelle | Zeitpunkt |
| --- | --- | --- |
| Interner Heap | unter 128 KiB frei | sofort |
| PSRAM | unter 512 KiB frei | sofort |
| Firmware | mindestens 90 % des laufenden Slots belegt | sofort |
| Sinkender freier RAM | mindestens 16 KiB weniger | 7 zusammenhängende Messpunkte über mindestens 30 Minuten |
| Sinkender freier PSRAM | mindestens 128 KiB weniger | 7 zusammenhängende Messpunkte über mindestens 30 Minuten |
| CPU | derselbe Kern bei mindestens 90 % | 3 Messfenster in Folge |
| Chiptemperatur | mindestens 75 °C | 3 Messfenster in Folge |
| Längste Schleife | mindestens 750 ms | 3 Messfenster in Folge |
| Statusabruf | mindestens 1.000 ms | 3 erfolgreiche Abrufe in Folge |

Die Trendprüfung verlangt einen Rückgang in mindestens fünf von sechs
Schritten und in beiden Hälften des Zeitraums. Eine einzelne große
Speicherbelegung reicht dafür nicht. Die Meldung allein belegt kein
Speicherleck. Bei hoher Last zeigt GROVA gegebenenfalls weitere
Beobachtungen wie schwachen WLAN-Empfang, einen Dashboard-Transfer oder
den laufenden Verbindungsaufbau zum MQTT-Broker.

Die Schwellen sind Orientierungshilfen für die Fehlersuche. Die Hinweise
erscheinen im geöffneten Dashboard und verschwinden, sobald sich der Wert
erholt oder aktuelle Daten fehlen. Sie ändern weder den Betriebszustand noch
die Ausgänge. Die bisherigen Fehleranzeigen und die seit dem Start gespeicherten
Extremwerte in der Diagnose bleiben eigenständig.

## Offline ausprobieren

Wähle in der mit `tools/preview_web.py` erzeugten Demo **Hohe Last
simulieren** und dann **Systemmonitor öffnen**. Du siehst sofort den
RAM-Hinweis. Nach zwei weiteren Messfenstern kommen hohe CPU-Last und
Chiptemperatur hinzu. Entferne den Haken für den Normalbetrieb. Die
Vorschau unterstützt auch die Direktaufrufe `#systemmonitor` und
`#systemwarnung`. Alle Gerätedaten in der Vorschau sind simuliert.

![Simulierte Warnungen für internen RAM, CPU und Chiptemperatur](assets/core-ui/systemwarnung.png)
