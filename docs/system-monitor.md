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

## Wann erscheint ein Hinweis?

| Beobachtung | Hinweisschwelle | Zeitpunkt |
| --- | --- | --- |
| Interner Heap | unter 128 KiB frei | sofort |
| PSRAM | unter 512 KiB frei | sofort |
| Firmware | mindestens 90 % des laufenden Slots belegt | sofort |
| CPU | derselbe Kern bei mindestens 90 % | 3 Messfenster in Folge |
| Chiptemperatur | mindestens 75 °C | 3 Messfenster in Folge |
| Längste Schleife | mindestens 750 ms | 3 Messfenster in Folge |
| Statusabruf | mindestens 1.000 ms | 3 erfolgreiche Abrufe in Folge |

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
