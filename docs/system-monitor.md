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

**Ab .593 zeichnet der Core selbst auf.** Auch bei geschlossenem Browser
und ohne WLAN übernimmt er etwa alle fünf Minuten die Last beider Kerne,
die Chiptemperatur und den freien internen RAM und PSRAM. Er hält bis zu
288 Stichproben aus den letzten 24 Stunden in einem Ringpuffer. Die
Aufzeichnung und der letzte Vorfall brauchen zusammen weniger als 5 KiB
PSRAM. Es gibt keine zusätzlichen Flash-Schreibvorgänge. Bei einem Neustart
beginnt der Verlauf neu. Sichere den Bericht vor einem Update.

Wenn du den Monitor öffnest, holt das Dashboard die Werte vom Core. Der
Browser ergänzt die Firmwaregröße und für zeitnah abgerufene Messpunkte
die Dauer des Statusabrufs. Ohne Browser gibt es keine Messung der
Netzwerkzeit. Kurze Spitzen können zwischen den Stichproben liegen.
Fehlende Werte und längere Unterbrechungen erscheinen als Lücken.

Falls der Core beim Start keinen Platz im PSRAM findet, bleibt die
Aufzeichnung wie in .592 auf das sichtbare Dashboard beschränkt. Ist der
Abruf vorübergehend gestört, siehst du die Browserkopie und kannst mit
**Erneut laden** einen weiteren Versuch starten.

Die Zeitachse folgt der Laufzeit des Core. Bei einem Firmwarewechsel mit
Neustart vergleicht GROVA die letzten
zusammenhängenden Stichproben vor dem Wechsel mit den neuen Werten, bis zu
zwölf je Stand. Der Vergleich setzt eine erste Aufzeichnung ab .592 voraus.
Vergleiche die Werte bei ähnlicher Last. Eine Änderung kann zum Beispiel
auch durch zusätzliche Sensoren oder einen laufenden Download entstehen.

Die Browserkopie bleibt im Website-Speicher dieses Browsers. Bei deaktiviertem
oder vollem Speicher und in der Offline-Demo bleiben sie im Tab. Beim
Löschen der Website-Daten oder beim Wechsel von Browser oder Adresse geht
der Zugriff auf die Vergleichsdaten verloren.

**Bericht laden · JSON** speichert aktuelle Werte, Warnkürzel, den gesamten
vorhandenen Verlauf und gegebenenfalls die früheren Vergleichswerte als
Datei. `up` ist die Laufzeit des Core in Sekunden. Freier Speicher und
Firmwaregröße sind in Byte angegeben. Gerätekennung, Startkennung, Namen
und Netzwerkdaten bleiben aus der Datei heraus. Der Bericht ergänzt die
bestehende Systemdiagnose. Er sendet keine Daten an Dritte.

### Gespeicherter Vorfall ab .593

Bei knappen oder sinkenden Speicherreserven, anhaltend hoher CPU-Last,
hoher Chiptemperatur oder langen Steuerschleifen sichert der Core
automatisch einen Diagnosebericht im PSRAM. Er enthält den auslösenden
Messpunkt, die Warnungen, die längste Schleife des Messfensters und bis
zu sieben vorherige Stichproben. Auch nach einer Erholung bleibt der
Vorfall zum Nachlesen verfügbar. Eine neu hinzukommende Warnung ersetzt
den Bericht. Beim Neustart wird er gelöscht.

Öffne im Systemmonitor **24-Stunden-Verlauf und Firmwarevergleich**.
Der Hinweis **Vorfall gespeichert** und die Laufzeit zeigen den letzten
Vorfall an. **Bericht laden · JSON** enthält ihn unter `incident`. Der
Download startet erst auf Wunsch. Der Core verschickt keine Berichte.
Die im Browser gemessene Netzwerklatenz und die Größe des Firmware-Slots
lösen keine Aufzeichnung eines Vorfalls auf dem Core aus.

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

Der Core prüft den Speicherstand einmal pro gültigem Messfenster. Der
Browser zeigt den aktuellen Wert bei jedem Statusabruf an. Die
Trendprüfung verlangt einen Rückgang in mindestens fünf von sechs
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

## Abruf über die lokale API

`GET /api/v1/history/system` verwendet dieselben Leserechte und denselben
begrenzten Übertragungskanal wie die Messverläufe. Im Einrichtungsnetz
ist die Route gesperrt. Bei belegt gehaltenem Kanal folgt 503 mit
`HISTORY_BUSY` und `Retry-After: 1`. Ist keine vollständige Antwort
möglich, folgt 503 mit `HISTORY_MEMORY`. Die Antwort hat maximal 16 KiB.

Version 1 liefert `cube_id`, `boot_session_id`, `revision`, `rows` und
`incident`. Eine Zeile enthält nacheinander die Laufzeit in Sekunden,
Kern 0 und 1 in Prozent, Chiptemperatur in Zehntelgrad Celsius, freien
internen RAM und freien PSRAM in Byte. Fehlende Sensorwerte sind `null`.
Ein Vorfall enthält `sample`, `before`, `peak_us` und `flags`.
Die Bits 0 bis 7 stehen für RAM, PSRAM, Kern 0, Kern 1, Chiptemperatur,
Schleifenspitze, RAM-Rückgang und PSRAM-Rückgang.

Im lokalen Status stehen unter `system_monitor` die Version des
Datenstands `log_revision` (ohne Puffer `null`), die Zeit des letzten
Messpunkts `log_up`, die aktiven Warnungen `log_warnings` und gegebenenfalls
die Vorfallszeit `incident_up`. Kennungen und Revision müssen vor der
Anzeige übereinstimmen. Der JSON-Download im Dashboard rechnet die
Temperatur in Grad Celsius um und entfernt die Kennungen.

## Offline ausprobieren

Wähle in der mit `tools/preview_web.py` erzeugten Demo **Hohe Last
simulieren** und dann **Systemmonitor öffnen**. Du siehst sofort den
RAM-Hinweis. Nach zwei weiteren Messfenstern kommen hohe CPU-Last und
Chiptemperatur hinzu. Entferne den Haken für den Normalbetrieb. Die
Vorschau unterstützt auch die Direktaufrufe `#systemmonitor` und
`#systemwarnung`. Alle Gerätedaten in der Vorschau sind simuliert.

![Simulierte Warnungen für internen RAM, CPU und Chiptemperatur](assets/core-ui/systemwarnung.png)
