# GROVA master development roadmap

## Übergabe für den nächsten Chat

### Founder .596 · 2. Januar 2027 · EEPROM-Lesen und Soil-Kalibrierung

**115/117 entwickelt · 42/117 final validiert.** Beide Prüfboards haben
.596 per OTA angenommen und bleiben in Pause. Board 1 meldet für Soil an
Port 1 und Climate an Port 2 lesbare, leere ID-Seiten und leere Header
beider Kalibrierslots. Alle vier Soil-Zonen messen weiter. Auf Board 2
wurde kein passendes Modul-EEPROM gemeldet.

Die [Kalibrierung](soil-calibration.md) ist direkt von beiden Soil-Karten
aus erreichbar. Der Core liest das [EEPROM](module-eeprom.md) automatisch.
Ein eigenes Profil bleibt lokal im Browser. Ohne Modul-ID muss es nach
Neuladen oder erkanntem Wechsel neu gewählt werden. Noch offen sind
die physische Prüfung jeder Zone, reale Trocken- und Nassreferenzen sowie
der Test eines provisionierten Sensors. Kein Schreibzugriff freigegeben.
[Prüfergebnisse](software-validation.md#founder-596-module-memory)

### Founder .595 · 2. Januar 2027 · Sensoren und Sensorwechsel

**115/117 entwickelt · 42/117 final validiert.** Beide Prüfboards haben
.595 per OTA angenommen und sind weiter in Pause. Jede Sensorkarte
gruppiert Anschluss, Status und Messwerte. Vom Erkennungshinweis führt
ein direkter Weg zur [Bestätigung des Wechsels](sensor-replacement.md).
Die Hauptmesswerte der Übersicht gelten nur für den jeweiligen Browser.

Board 1 erkannte den FDC1004 an Port 1. Bei 60 von 60 Abfragen zeigten
alle vier Zonen aktuelle pF-Werte. SHT4x und SCD41 lieferten parallel
gültige Messungen. Als Nächstes die physische Reihenfolge der Zonen durch
gezielte Einzeltests prüfen und den Wiederanlauf nach Sensorverlust testen.
Die ID-Seite des M24C32-DFMN6TP bleibt für Identität und Format reserviert,
der Hauptspeicher für Kalibrierungen. Das Auslesen und Validieren dieser
Daten sowie die Kalibrierung pro Substrat stehen auf diesem Zweig noch aus.
Keine Bewässerung aus diesen Rohwerten. [Prüfstand](software-validation.md#founder-595-sensors)

### Founder .594 · 1. Januar 2027 · Wartung vor dem Hardwaretest

**115/117 entwickelt · 42/117 final validiert.** Die [Softwareprüfungen](software-validation.md#founder-594-maintenance)
decken veraltete Freigaben, Regelbezeichner, I²C-Portwahl, konstante
0–10-V-Sollwerte und den Datenabgleich im Systemmonitor ab. Keine Änderung
am Speicherformat. Letzter dokumentierter Hardwarestand ist .562.
Am Prüfstand die Abschaltung bei Sensorverlust, die Versorgung des
0–10-V-Geräts und den Wiederanlauf nach einem Busfehler nachmessen.

### Founder .593 · 31. Dezember 2026 · Einrichtung und Wiederherstellung

**115/117 entwickelt · 42/117 final validiert.** Die [Sensordatenbank](sensor-library.md)
und der Assistent verwenden einen gemeinsamen Katalog. Ein Scan zeigt pro
Anschluss und Adresse einen Treffer. Beim [Wechsel](sensor-replacement.md)
erklärt GROVA, weshalb eine Messquelle ausscheidet.

Die [Systemsicherung](system-backup.md) bündelt Einstellungen von Core
und Browser. Die [Bedienhinweise](configuration-review.md) erklären die
einfache Ansicht, Konfliktprüfung, Rücknahme einer Gerätekonfiguration
und den Selbsttest beim Start nach einem Update. Der [Systemmonitor](system-monitor.md)
hält Verlauf und letzten Vorfall im PSRAM.

[Softwaretests](software-validation.md#founder-593-configuration-and-monitoring)
ergänzen die Prüfung am Gerät. Letzter dokumentierter Boardtest bleibt .562.
SEC-004 und TEST-004 benötigen weiterhin den Prüfstand. Dort insbesondere
den Wechsel zwischen zwei Cores, reale Ausgänge nach dem Update und die
Speicherreserve während der Verlaufsübertragung prüfen.

### Founder .592 · 31. Dezember 2026 · Sensorwechsel und Speicherbedarf

**115/117 entwickelt · 42/117 final validiert.** Das Dashboard liegt einmal
komprimiert im Flash. Der App-Slot ist zu 28,2 % belegt. Der
[Sensorwechsel](sensor-replacement.md) prüft Messwerte und zeigt betroffene
Regeln. Persönliche [Sensorvorlagen](sensor-library.md) lassen sich gemeinsam
sichern. Der [Systemmonitor](system-monitor.md) zeichnet im sichtbaren
Browser bis zu 24 Stunden auf und vergleicht Firmwarestände.
[Automatische Prüfungen](software-validation.md#founder-592-dashboard-and-sensors)
überwachen Speicherbedarf, Statusabrufe unter Last und Profilkompatibilität.

Zuletzt am Board geprüft wurde .562. SEC-004 und TEST-004 bleiben offen.
Am Prüfstand zusätzlich zwei parallele Seitenabrufe ohne gzip, die
PSRAM-Reserve, die Abschaltverzögerung und einen Sensorwechsel in Pause prüfen.

### Founder .591 · 31. Dezember 2026 · Systemmonitor

**115/117 entwickelt · 42/117 final validiert.** Der [Systemmonitor](system-monitor.md)
zeigt die geschätzte Last beider Kerne, Chiptemperatur, internen Heap,
PSRAM, Firmwarebelegung und Reaktionszeiten. Die Hinweise im Browser
verändern keine Ausgänge. [Softwareprüfungen](software-validation.md#founder-591-system-monitor)
decken Messausfälle, Warnschwellen und Verbindungswechsel ab.
Am Prüfstand bleiben CPU-Vergleich, Chiptemperatur, Stackreserve und
Abschaltverzögerung unter Last offen. Der letzte dokumentierte Boardtest
bleibt .562. SEC-004 und TEST-004 benötigen weiterhin den Prüfstand.

### Founder .590 · 31. Dezember 2026 · Sechs lokale Funktionen

**115/117 entwickelt · 42/117 final validiert.** Die Erweiterungen ändern
den Abnahmestand nicht. SEC-004 und TEST-004 benötigen den Prüfstand.

1. [Sensorbibliothek](sensor-library.md) mit Anschlussdaten, persönlichen
   Vorlagen, Scanvorschlägen und Offline-Austausch per QR-Code oder Datei.
2. [Zielassistent](goal-setup.md) mit deutscher und englischer Eingabe,
   eindeutiger Quellenauswahl, Karten, Warnungen und überprüfbarem Entwurf.
3. [Digitaler Zwilling](goal-setup.md#digitaler-zwilling) für Beispiel,
   eigene Belegung und Zielentwurf. Tagesablauf und Störungen bleiben lokal.
4. [Tankanalyse](daily-report.md#wasserstand-in-litern-einrichten) für den
   VL53L0X mit Tankform, Entnahme, Restzeit und Auffälligkeiten.
5. [Tagesbericht](daily-report.md) für erfasste Zeiten, Nachtfeuchte,
   Energie und Klima. Erfassung bei sichtbarem Dashboard im Browser.
6. [Bausteine](rule-blocks.md) für bedingte Aktionen und Ersatzverhalten
   auf geeigneten Ausgängen. Geräteschema 10 bei gespeicherten Bausteinen.

[Softwareprüfungen](software-validation.md#founder-590-local-setup-and-automation)
umfassen Entwürfe, simulierte Ausfälle und Persistenz. Im Labor noch
Kamerascans, Tankreferenzen, Pumpensperren, Ausgangsverhalten und echte
Neustarts mit der neuen Konfiguration überprüfen.

### Founder .589 · 31. Dezember 2026 · Profilsicherung und Einrichtung

**115/117 entwickelt · 42/117 final validiert.** Letzter dokumentierter
Boardtest .562. SEC-004 und TEST-004 benötigen weiter den Prüfstand.

- [Meine Sensoren](sensor-profiles.md#alle-sensorprofile-sichern-und-wieder-einrichten)
  sichert bis zu vier Profile in einer Datei. Nach einem Scan oder einer
  Wiederherstellung geht es direkt mit dem nächsten Anschluss weiter.
  Test und Bestätigung sind für jeden Sensor erforderlich.
- Eigene Sensoren prüfen ihre Adresse auch bei einem Timeout eines
  eingebauten Geräts beim Start. Faktor und Korrektur behalten die
  Genauigkeit des gespeicherten Wertes.
- Layoutfilter, Änderungen bei vollem Browserspeicher sowie der Wechsel
  von Messreihe und Zeitzone sind durch [Softwaretests](software-validation.md#founder-589-sensor-profile-backups)
  abgedeckt. Am Core noch Start mit Busfehler, Referenzmessungen und
  Wiederherstellung mit echter Verkabelung prüfen.

### Founder .588 · 30. Dezember 2026 · Sensorbetrieb und Verlauf

**115/117 entwickelt · 42/117 final validiert.** Letzter dokumentierter
Boardtest .562. SEC-004 und TEST-004 benötigen weiter den Prüfstand.

- Der [Sensorassistent](sensor-profiles.md) behält die gefundene Adresse
  und den Port bei einem Modellwechsel. Aktive Profile sind durchsuchbar.
  Unabhängige Messungen bleiben bei Profiländerungen erhalten.
- Bei unlesbaren Profilen bleibt die Freigabe gesperrt. Die Warnung führt
  zur Verwaltung. Ab .588 auf beiden Seiten prüft der Updatevergleich
  auch die gespeicherten Profile.
- Der Verlauf aktualisiert Zielbereiche und Lichtreferenzen zwischen
  Tabs und schützt offene Eingaben. [Softwaretests](software-validation.md#founder-588-sensor-and-history-reliability)
  decken diese Fälle ab. Am Core bleiben Busfehler, Messgenauigkeit,
  Wiederanlauf und Profilübernahme beim Update zu prüfen.

### Founder .587 · 30. Dezember 2026 · Sensorprofile direkt auf dem Core

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardtest bleibt .562. SEC-004 und TEST-004 benötigen den Prüfstand.

- [Sensoren → Eigenen Sensor hinzufügen](sensor-profiles.md) prüft
  die acht I²C-Ports und speichert bis zu vier zusätzliche Profile nach
  erfolgreicher Messung. Der Assistent bietet drei Vorlagen und einen
  Registereditor. Vier [Beispieldateien](../profiles/sensors/) liegen bei.
- Die Offline-Demo simuliert BH1750, TMP102, MCP9808 und LM75B. Die
  [Softwaretests](software-validation.md#founder-587-runtime-sensor-profiles)
  decken auch Adresskonflikte, Neustart und Speicherfehler ab.
- Am Board noch Portzuordnung, Messwerte gegen eine Referenz, Ausfall und
  Wiederanlauf sowie Zeiteinfluss des Scans auf den übrigen Bus prüfen.

### Founder .586 · 30. Dezember 2026 · Eigene Sensoren im Dashboard

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardtest bleibt .562. SEC-004 und TEST-004 benötigen den Prüfstand.

- Unter **Sensoren → Eigenen Sensor hinzufügen** führt ein bekannter
  Chip zur Einrichtung des angeschlossenen Geräts. Für einen neuen Chip
  mit einer Messgröße und fester Messdauer erstellt der
  [Assistent](sensor-driver-kit.md) einen Treiberentwurf.
- Das Beispiel funktioniert in der Offline-Demo. Der Download bleibt
  lokal. Das Chipprotokoll und der Test am Modul stehen für jeden neuen
  Treiber separat an.
- [Softwareprüfung](software-validation.md#founder-586-custom-sensor-wizard)

### Founder .585 · 30. Dezember 2026 · Messwerte finden und anheften

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardtest bleibt .562. SEC-004 und TEST-004 benötigen den Prüfstand.

- Im [Sensorassistenten](sensor-commissioning.md) lassen sich aktuelle
  Messwerte gezielt suchen. Die Bestätigung bietet an, das Anheften
  rückgängig zu machen. Eine zwischenzeitlich in einem anderen Tab
  gespeicherte Ansicht bleibt erhalten.
- Die Tankkalibrierung kennzeichnet unzulässige Eingaben am Feld.
- Für einen neuen I²C-Chip mit einem Messwert prüft
  [`python tools/new_sensor.py --wizard`](sensor-driver-kit.md) die
  Treiberangaben schrittweise. Das Protokoll bleibt chipspezifisch.
- [Softwareprüfung](software-validation.md#founder-585-reading-selection-and-local-layouts)

### Founder .584 · 30. Dezember 2026 · Mehrere Sensoren gemeinsam einrichten

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardtest bleibt .562. Für SEC-004 und TEST-004 steht die Hardwareprüfung aus.

- Der Erststart bietet eine gemeinsame Auswahl an. „Alle einrichten“
  übernimmt die gezeigten Messwerte mit einem Klick. Unter „Dashboard
  zusammenstellen“ stehen Raumklima, Beleuchtung und Wassertank zur Wahl.
  Geräteeinstellungen und Regeln bleiben unverändert.
- Die Sensorkarten erläutern, was bei einem fehlenden, gesperrten oder
  fehlerhaften Sensor zu prüfen ist. Redundanz und Referenzmessung sind
  unter „Erweiterte Sensorfunktionen“ zusammengefasst.
- Der Browser erstellt die Kartenauswahl erst beim Öffnen des Editors.
  Die Tests prüfen auch die gemeinsame Übernahme von 144 Messwerten und
  das erneute Laden der Ansicht. [Softwareprüfung](software-validation.md#founder-584-multi-sensor-setup)
- Die [Dreier-Demo und das Prüfblatt](sensor-commissioning.md) verbinden
  den Probelauf ohne Hardware mit den späteren Prüfungen am Board.

### Founder .583 · 29. Dezember 2026 · Sensoren auswählen und Einstellungen mitnehmen

**115/117 entwickelt · 42/117 final validiert.** Letzter dokumentierter
Boardtest .562. SEC-004 und TEST-004 benötigen weiter Hardware.

- Suche nach Name und Anschluss, etwa `SHT41 Anschluss 3`. Ein angehefteter
  Messwert und die automatische Anzeige teilen sich eine Karte, solange
  beide dieselbe Quelle und Messgröße zeigen.
- Für den Browserwechsel lassen sich die Abstandseinstellungen getrennt
  von den Sensornamen sichern. Prüfe Behälter und Montage vor der Übernahme.
  [Auswahl und Zuordnung](i2c-discovery.md#founder-esp32-s3)
- In der [Offline-Demo](../tests/README.md#dashboard-assembly-and-history-load)
  lässt sich ein Tankbeispiel öffnen und ein Ausfall des VL53L0X simulieren.
  Der SHT4x liefert weiter Temperatur und Luftfeuchte.
- Der [Treiberbaukasten](sensor-driver-kit.md) zeigt mit `--list` die
  vorhandenen Messgrößen, Einheiten, Grenzen und Treiber.
  [Softwareprüfung](software-validation.md#founder-583-sensor-settings-and-overview)

### Founder .582 · 29. Dezember 2026 · Sensoren finden und Füllstände überwachen

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardtest ist .562. Die Hardwareprüfungen SEC-004 und TEST-004 bleiben offen.

- Die [Treibersuche](i2c-discovery.md#founder-esp32-s3) verknüpft die
  unterstützten Modelle mit erkannten Sensoren. Modell, Anschluss und
  Adresse müssen übereinstimmen. Ein Klick öffnet die passende Karte.
- Die Übersicht und die Anschlussliste berücksichtigen abgelaufene
  Messwerte zwischen zwei Statusantworten. Adressen wie `0x08` bleiben
  in der gesamten Einrichtung zweistellig.
- Beim VL53L0X lassen sich eine untere Füllstandswarnung und bei konstantem
  Tankquerschnitt das Nutzvolumen in Litern ergänzen. Die Anzeige bleibt
  lokal. Die [Offline-Demo](../tests/README.md#dashboard-assembly-and-history-load)
  simuliert auf Wunsch zusätzlich einen SHT4x.
- Der [Treiberbaukasten](sensor-driver-kit.md) prüft mit `--check` vor der
  Patch-Erstellung den Namen, die Adresse, die Messgröße und die Messzeit.
  [Prüfumfang und Grenzen](software-validation.md#founder-582-live-sensor-selection).

### Founder .581 · 29. Dezember 2026 · Sensoren ergänzen und Ausfälle prüfen

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardtest bleibt auf .562. SEC-004 und TEST-004 bleiben offen.

- Der [Sensorassistent](i2c-discovery.md#set-up-a-reading) empfiehlt die
  nächste passende Aktion. Die aktuellen Werte eines Kombisensors lassen
  sich gemeinsam anzeigen. Beim VL53L0X führt der Assistent zur Füllhöhe.
- Der [Treiberbaukasten](sensor-driver-kit.md) erzeugt für einfache
  I²C-Module mit eigener Adresse ein Gerüst mit drei Chipfunktionen.
  Die Firmware prüft jede gespeicherte Sensorzuordnung am Katalog.
- Die Einstellungssuche berücksichtigt Rolle und Sprache. Die Übersicht
  aktualisiert Messwerte, ohne bei jedem Abruf die Karten zu ersetzen.
- Der [virtuelle Core](virtual-core.md) prüft Ausfall, Portwechsel,
  verspätete Werte und Wiederanlauf in einem wiederholbaren Szenario.
- Der S3-Build belegt 2.912 Byte weniger statisches RAM. Die CI prüft
  Firmwareprofile, Offline-Werkzeuge und die Anwendung parallel.
  [Messwerte und offene Boardprüfungen](software-validation.md#founder-581-sensor-setup-and-capacity).

### Founder .580 · 28. Dezember 2026 · Regelung, Sensoren und Prüfläufe

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardtest bleibt auf .562.

- **Regelung** · PWM und 0–10 V überwachen Messausfälle auch während der
  Pause. Ein größeres Nachholfenster startet keine zurückliegenden Pumpenimpulse.
  Neue Regeln müssen ihr Quorum mit zeitlich belegten Quellen erreichen können.
- **Einrichtung** · Der Assistent behält Zeitfenster und Entwürfe. Vor dem
  Ergänzen gespeicherter Regeln zeigt er die Folgen für den Betrieb bei
  Messausfall. Nach der Pause zählt erst eine neu angeforderte Statusantwort.
  Die Geräteansicht nutzt die Schalttermine des Core.
- **Sensoren** · BME280 und BMP280 starten in einzelnen Schritten. Nur
  vollständig gelesene Daten werden umgerechnet. SHT4x verwendet den
  Startzeitpunkt der Messung. Die unsichtbare Sensorliste erzeugt keine
  neuen Karten. Ein Testprofil demonstriert einen zusätzlichen Treiber.
- **Prüfung** · Die CI prüft beide mbedTLS-Generationen. Browserprüfungen
  warten auf den jeweiligen Dialogzustand. Die Langzeitauswertung prüft
  Messnachweise auch beim erneuten Einlesen. Offene Boardmessungen stehen
  in der [Softwarevalidierung](software-validation.md#founder-580-control-and-sensor-regressions).

### Founder .579 · 28. Dezember 2026 · Sensorassistent und Messgrößen

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardtest bleibt auf .562.

- **SENS-001 bis SENS-003 und UI-004** · Unter **Sensoren → Einrichten**
  eine Messgröße auswählen, den Verlauf prüfen, Anzeige und Namen anpassen
  oder eine Regel vorbereiten. Der Assistent öffnet einen Entwurf. Die
  bestehende Prüfung und das Speichern in Pause bleiben erforderlich.
  Beim Austausch eines gebundenen Sensors zeigt die Freigabe die betroffenen
  Zuordnungen an. Bei zwei passenden Quellen lässt sich die Ersatzquelle
  prüfen und anschließend in einer Regel auswählen.
- **VL53L0X** · Unter **Abstand und Füllstand** je einen Abstand für den
  leeren und den vollen Behälter festlegen. Füllhöhe und Warnschwelle
  gelten im jeweiligen Browser. Die Anzeige ersetzt keine Schutzschaltung.
- **MQTT-005 und MESH-002** · Sieben physische Messgrößen haben eine
  [gemeinsame Definition](architecture.md#adding-a-founder-sensor).
  Vorschau und Python-Gateway rechnen alternative Einheiten um.
- **Softwareprüfung** · Der [virtuelle Core](virtual-core.md) simuliert
  Sensorausfall und Rückkehr. Die Migrationstests prüfen auch bestehende
  Bindungen und unterbrochene Wiederherstellungen.
- **Hardware offen** · Portbelegung, reale Messflächen und Umgebungslicht,
  Wechsel gleicher Module, Störungen und Ersatzquelle am Core prüfen.
  Sensoren bis zur Freigabe stromlos umstecken.

[Softwareprüfungen für .579](software-validation.md#founder-579-sensor-setup-and-measurements)

### Founder .578 · 28. Dezember 2026 · Sensoren finden und prüfen

**115/117 entwickelt · 42/117 final validiert.** Die letzte dokumentierte
Messung am Board bleibt auf .562.

- **SENS-001 bis SENS-003** · Unter **Sensoren → Welche I²C-Sensoren passen?**
  nach Chip, Messgröße oder Adresse suchen. Die Liste stammt aus dem
  Treiberkatalog der laufenden Firmware. **I²C-Anschlüsse** zeigt alle
  acht Ports und führt zur jeweiligen Sensorkarte.
- **UI-004** · Über **Sensornamen übertragen** lassen sich die lokalen
  Namen für denselben Core sichern, prüfen und in einem zweiten Browser
  übernehmen. Vorhandene Namen müssen einzeln zum Ersetzen ausgewählt werden.
- **MQTT-005 und MESH-002** · Die Sensorkarte nennt mögliche Ursachen
  für fehlende Werte und zeigt abhängige Regeln. **Topic und Beispiel**
  hilft beim Abgleich mit dem Gateway.
- **Hardware offen** · Portnummern am Gehäuse, Erkennung zweier baugleicher
  Module, VL53L0X-Messungen und die Wiederverbindung mit dem Gateway am
  echten Core prüfen. Bis zur Freigabe nur stromlos umstecken.

[Softwareprüfungen für .578](software-validation.md#founder-578-sensor-discovery-and-diagnostics)

### Founder .577 · 28. Dezember 2026 · Sensoren benennen und einrichten

**115/117 entwickelt · 42/117 final validiert.** Letzte dokumentierte
Messung am Board auf .562.

- **SENS-001 bis SENS-003 und UI-004** · Unter **Sensoren** lassen sich
  Anzeigenamen für diesen Browser vergeben. Beim VL53L0X zeigt der Core
  an, ob der Abstand außerhalb des Messbereichs liegt oder eine verlässliche
  Messung fehlt. Der Core misst automatisch erneut.
- **MESH-002** · **Sensor per MQTT hinzufügen → Sensordatei öffnen**
  übernimmt Kennung und Messgröße vom Gateway zur Prüfung. Die manuelle
  Eingabe bleibt verfügbar. Die vier Eingänge unterstützen jetzt auch
  Abstand und UV-Index. Die Kopplungsregeln bleiben unverändert.
- **Hardware offen** · Messbereich, Ausrichtung und Wiederanlauf an
  echten VL53L0X-Modulen sowie den Datenfluss vom Gateway am Board prüfen.

[Softwareprüfungen für .577](software-validation.md#founder-577-sensor-setup)

### Founder .576 · 27. Dezember 2026 · Abstand und externe Sensoren

**115/117 entwickelt · 42/117 final validiert.** Die letzte dokumentierte
Messung am Board bleibt auf .562.

- **SENS-001 bis SENS-003** · Der VL53L0X liefert den Abstand in Millimetern
  für Übersicht, Regeln und Verlauf. Gleiche Sensoren an verschiedenen
  I²C-Ports behalten unabhängige Messwerte. Für weitere Chips mit einem
  Messwert gibt es eine [gemeinsame Treiberschnittstelle](architecture.md#adding-a-founder-sensor).
- **UI-004 und MESH-002** · Für ein Fremdmodul mit unterstütztem Chip
  zuerst Spannung und Pinbelegung prüfen. Bei ausgeschaltetem Core
  anschließen und starten. Für Messwerte vom eigenen Gateway unter
  **Sensoren → Sensor per MQTT hinzufügen** eine Kennung und Messgröße
  wählen. Die Oberfläche zeigt das passende Topic und ein JSON-Beispiel.
- **Hardware offen** · Am Core die Identifikation, die Messung bekannter
  Abstände, das Verhalten ohne Ziel und zwei VL53L0X an getrennten Ports
  prüfen. Bis zur elektrischen Freigabe nur stromlos umstecken.

[Softwareprüfungen für .576](software-validation.md#founder-576-distance-and-external-sensors)

### Founder .575 · 27. Dezember 2026 · Automatische Sensorerkennung

**115/117 entwickelt · 42/117 final validiert.** Die letzte dokumentierte
Messung am Board bleibt auf .562.

- **SENS-001 bis SENS-003** · Der [Sensorkatalog](architecture.md#adding-a-founder-sensor)
  bündelt die unterstützten Modelle, Messgrößen und Prioritäten.
  Quellkennungen und gespeicherte Seriennummern behalten ihre Zuordnung.
- **UI-004** · Die Übersicht meldet erkannte und fehlende Sensoren.
  Bei mehreren Quellen für dieselbe Messgröße zeigt die Karte den
  ausgewählten Anschluss. Ein Tipp auf den Hinweis öffnet die Sensorkarte.
  [Unterstützte Sensoren](i2c-discovery.md#founder-esp32-s3)
- **Hardware offen** · Erkennung und Wiederkehr an der echten Platine
  mit gleichartigen Sensoren und einem Austausch prüfen. Bis zur
  elektrischen Freigabe Sensoren nur bei ausgeschaltetem Core umstecken.

[Softwareprüfungen für .575](software-validation.md#founder-575-automatic-sensor-discovery)

### Lokale Auswertung und Tests · 27. Dezember 2026

- Die [Messberichte](history-reports.md#minuten-mit-messwerten) zeigen,
  wie viele Minuten mindestens einen Messwert enthalten. Die Druckansicht
  umfasst alle Seiten der gewählten Reihe. HTML und JSON erscheinen erst
  nach vollständigem Schreiben unter dem gewählten Dateinamen.
- Das [Zyklusjournal](cycle-pilot.md#eine-geplante-phase-prüfen) prüft
  Revisionen und Aktivzeiten vor der Anzeige und vor Phasenänderungen.
- Die [Offline-Tests](../tests/README.md#offline-checks-and-local-test-commands)
  lassen sich mit `--list` auflisten und mit `--suite` einzeln ausführen.
- Im vollständigen Python-Lauf bestanden alle 865 Tests. Der native
  Archivtest hat 119 Messwerte und eine Lücke nach einem Neustart
  wieder eingelesen. Die ESP32-Firmware bleibt auf .574. Die offenen
  Abnahmen bleiben bestehen.

### Founder .574 · 27. Dezember 2026 · Berichte und Softwareprüfungen

**115/117 entwickelt · 42/117 final validiert.** Die letzte dokumentierte
Messung am Board bleibt auf .562. Diese Runde war rein lokal.

- **Historie** · Die Archivübersicht erkennt längere Messpausen.
  [Tages-, Wochen- und Zyklusberichte](history-reports.md) zeigen
  Mittelwerte und Spannweiten sowie dokumentierte Bewässerungen je Phase.
  Journale lassen sich [sichern und wiederherstellen](cycle-pilot.md#journal-sichern-und-wiederherstellen).
- **Dashboard** · Auf kurzen Bildschirmen bleiben Messwerte und die
  nächste Aktion sichtbar. Die [Browserprüfungen](browser-checks.md)
  decken drei Browser-Engines und die deutschen und englischen Texte ab.
- **Wartung** · Die nativen Verlaufstests sind auf drei Gruppen verteilt.
  Die CI prüft die simulierte Aufzeichnung mit 120 Einträgen bis zur
  Sicherung und zu allen drei Exportformaten.
- **Abnahme** · Die [Boardübersicht](founder-bench-qualification.md#offene-abnahmen-pro-board)
  zeigt offene Aufgaben und fehlende Prüfungen. Die
  [Langzeitplanung](founder-bench-qualification.md#zeit-und-speicherplatz-vorab-planen)
  schätzt Aufwand und Speicherplatz. Die tatsächlichen Läufe bleiben
  bis zur Klärung von SEC-004 und TEST-004 gesperrt.

[Softwareprüfungen für .574](software-validation.md#founder-574-local-reports-and-dashboard-checks)

### Archiv und Zyklusjournal · 26. Dezember 2026

- Die [Archivübersicht](history-backup.md#inspect-a-local-archive) zeigt
  Messreihen, gespeicherte Lücken und verfügbaren Platz bis zur Größenbegrenzung.
- Die [Temperaturreferenz](history-backup.md#temperature-reference-for-the-same-utc-half-hour)
  überspringt Messungen mit ungültigem Zeitstempel oder fehlerhafter Laufzeit.
- Der [Phasenstatus](cycle-pilot.md#eine-geplante-phase-prüfen) zeigt die
  verbleibende Aktivzeit und den frühesten Wechsel. Der Wechsel bleibt manuell.
- Der [Archivexport](history-backup.md#export-a-time-window) unterstützt CSV.
  Mit `--controller-alias` lassen sich in CSV, JSON Lines und Influx der
  Controllername ersetzen und die Board- und Boot-Kennungen ausblenden.
  Quellen und Zeitstempel bleiben sichtbar.

Die Änderungen betreffen nur die lokalen Werkzeuge. Firmware .573,
Boardstand .562 und Freigabestand bleiben unverändert. SEC-004 und
TEST-004 sind weiterhin offen.

### TEST-004 · 25. Dezember 2026 · Werkbank vor und nach dem Versuch

Die [Checkliste](founder-bench-qualification.md#fehlende-angaben-und-originaldateien-anzeigen)
zeigt fehlende Planangaben und Originaldateien für alle neun Versuche.
Vorbereitung und Auswertung verwenden dieselben Planregeln. Mit
`--expect-plan-sha256` lässt sich die separat aufbewahrte Prüfsumme
auch dann vergleichen, wenn Plan und Arbeitsblätter gemeinsam geändert
wurden. Es liegen keine neuen Hardwaremessungen vor. Firmware .573,
Boardstand .562 und Freigabestand bleiben unverändert.

### Founder .573 · 25. Dezember 2026 · Stoppbefehle und Pausendiagnose

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardstand bleibt .562.

- **Stoppbefehle** · Bei ungültiger Geräte-ID bleibt der Betriebszustand
  unverändert. Die korrigierte Anfrage darf dieselbe Befehls-ID verwenden.
  Kann die Steuerung die Pause beim Stopp nicht bestätigen, meldet sie
  den Speicherfehler auch nach einem erfolgreichen zweiten Versuch.
- **Dashboard** · Sechs Hinweise auf Deutsch und Englisch unterscheiden
  unter anderem eine gespeicherte Neustartsperre von einem unbestätigten
  Schreibvorgang. Bei vollständigem Schreibausfall ist die Pause über
  einen Neustart hinweg weiterhin nicht garantiert.
- **Wartung** · Gerätekonfiguration und Journale sind vom laufenden
  Betrieb getrennt. Die CI prüft die Einstellungen gegen .572, führt
  ausgewählte C++-Tests mit ASan und UBSan aus und kann Browserprüfungen
  einzeln oder parallel starten.
- **Offen** · SEC-004 benötigt Produktionsschlüssel und einen praktischen
  Wiederherstellungsversuch. TEST-004 erfordert den realen Aufbau.
  Die Langzeitläufe bleiben gesperrt.

[Softwareprüfungen für .573](software-validation.md#founder-573-stop-commands-and-pause-diagnostics)

### Founder .572 · 25. Dezember 2026 · Pause nach Speicherfehlern

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardstand bleibt .562.

- **Neustart** · Kann die Steuerung nach einem Stopp oder einer
  abgewiesenen Freigabe keinen der beiden Pauseneinträge bestätigen,
  versucht sie eine zusätzliche Sperre zu speichern. In sechs simulierten
  Neustartfällen blieb der geplante Lichtausgang bei 0 Prozent. Bei
  vollständigem Schreibausfall ist die Pause nur bis zum Neustart sicher.
- **Reparatur** · Nach einer Lüfterreparatur verwirft der Controller
  ältere, noch unvollständige Freigabeanfragen. Bei lesbaren Einträgen
  kann eine Gerätereparatur die fehlgeschlagene Pause erneut speichern.
  Die Pläne lassen sich erst anschließend separat starten.
- **Dauertests** · Aufzeichnung und Offline-Auswertung sind getrennt.
  Widersprüchliche HTTP-Höchstwerte reichen für eine Freigabe des
  Messprotokolls nicht mehr aus.
- **Offen** · Für SEC-004 fehlen Produktionsschlüssel und der praktische
  Wiederherstellungsversuch. TEST-004 erfordert Prüfungen am realen Aufbau.
  Die Langzeitläufe bleiben gesperrt.

[Softwareprüfungen für .572](software-validation.md#founder-572-pause-recovery-and-bench-checks)

### Founder .571 · 25. Dezember 2026 · Große Antworten und Messprotokolle

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Stand auf den Boards bleibt .562.

- **Große Antworten** · Das eingebundene Arduino-Framework verkürzte die
  gespeicherte Textlänge beim Vergrößern von Puffern ab 65.536 Byte.
  Der Founder-Build korrigiert eine geprüfte Kopie der Quelldatei.
  Der Test läuft mit der tatsächlichen Arduino-Implementierung.
- **Gesamtstopp** · Der Verlaufsversand gibt die Steuerung bei einem vollen
  Socket zurück. Der Gesamtstopp wurde im selben simulierten Lastfall
  nach 200 statt 450 ms bearbeitet. Die JSON-Erstellung lief weiterhin
  200 ms. Auf dem Board bleiben Reaktionszeit, Pulsdauer und freier
  Speicher unter gleichzeitiger Last zu messen.
- **Bedienung** · Das Dashboard ruft Verläufe nacheinander ab. Es wiederholt
  einen wegen Belegung abgewiesenen Abruf einmal, wenn die Auswahl noch
  aktuell ist. Statusabfragen und Steuerbefehle laufen unabhängig davon.
- **Prüfprotokolle** · Aufzeichnung und Auswertung prüfen ungültige
  Kennungen und Zahlen nach denselben Regeln. Die Messwerte der
  PID-Vorschau und der optionale Abruf der Sensorbeschreibungen sind
  erfasst. Ein Test vergleicht die Namen mit der Firmware.
- **Weiter offen** · SEC-004 erfordert die Freigabe der Produktionsschlüssel
  und den Wiederherstellungsversuch. Für TEST-004 fehlen die physischen
  Nachweise. Die Langzeitläufe bleiben gesperrt.

[Softwareprüfungen für .571](software-validation.md#founder-571-history-delivery-and-bench-records)

### Founder .570 · 25. Dezember 2026 · Dashboard, Befehle und Verlauf

**115/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Stand auf den Boards bleibt .562.

- **Dashboard** · Die 35 Quelldateien werden beim Build in der Reihenfolge
  von [index.json](../src/controller/dashboard/index.json) zusammengesetzt.
  HTML und gzip stimmen bytegenau mit .569 überein.
- **Steuerung** · Der Core prüft Befehle vor der Ausführung. Ein gemeinsamer
  Decoder liest Pause und alle fünf bisherigen Freigabeformate aus dem NVS.
  Die gespeicherten Daten benötigen keine Umstellung.
- **Verlauf** · Bei 64 Reihen mit je 120 typischen Werten sank die größte
  Speicheranforderung für den Antworttext von 110.208 auf 87.168 Byte.
  In der Simulation wartete ein Gesamtstopp während einer blockierten
  HTTP-Antwort 450 ms. Die beiden getesteten Pumpenimpulse endeten jeweils
  fristgerecht. Die Verzögerung ist auf dem Board unter Last zu messen.
- **Buildprofile** · Der Build weist widersprüchliche Einstellungen ab.
  Vor dem Kopieren erkennt die Paketierung den privaten Geräteschlüssel
  im bekannten PEM-Format. Die [Voraussetzungen für die Produktion](founder-production.md)
  bleiben offen.
- **Weiter offen** · SEC-004 benötigt freigegebene Produktionsschlüssel
  und eine erprobte Wiederherstellung. TEST-004 benötigt Messungen am
  Prüfstand. Die Langzeitläufe sind weiterhin gesperrt.

[Softwareprüfungen für .570](software-validation.md#founder-570-dashboard-and-command-processing)

### Founder .569 · 25. Dezember 2026 · Abschaltung und Wiederanlauf

**115/117 entwickelt · 42/117 final validiert.** Die Softwareprüfung
ergänzt die Nachweise. Der letzte dokumentierte Stand auf den Boards
bleibt .562.

- **Core** · Bei Pause und Gesamtstopp gehen beide Lüfter vor dem ersten
  Journaleintrag aus. Kann der Core die Reservierung eines manuellen
  Ereignisses nicht verifizieren, sperrt er den Betrieb und speichert
  Pause. Ein isolierter Budgetfehler bleibt auf betroffene Pumpen begrenzt.
  Der LTR390 prüft Modus und Datenübertragung vor jeder UV-Messung.
- **Bedienung** · Eine neue Revision allein bestätigt keine Änderung.
  Das Dashboard vergleicht den gespeicherten Inhalt mit dem Entwurf und
  prüft Pause, Board und Startkennung. Bei einem Wechsel verwirft es den
  alten Lüfterwert. Nach mehr als fünf Sekunden fordert die Zeitübernahme
  eine erneute Bestätigung an.
- **HTTPS** · Das gekoppelte Testprofil wiederholt den Verbindungsabschluss
  bei einem blockierten Socket innerhalb der ursprünglichen fünf Sekunden.
- **Prüfwerkzeuge** · Fehlgeschlagene Paketwechsel lösen eine Rücknahme
  aus. Aufzeichnung und Auswertung prüfen dieselben fünf Identitätsfelder.
  Sensor- und Busversuch brauchen getrennte Ausfälle.
- **Weiter offen** · SEC-004 benötigt die Freigabe und Erprobung der
  Produktionsschlüssel. Für TEST-004 fehlen die Messungen am Prüfstand.
  Die [Langzeitläufe](#action-after-development) bleiben gesperrt.

[Softwareprüfungen für .569](software-validation.md#founder-569-control-and-recovery)

### Founder .568 · 24. Dezember 2026 · Werkbankvorbereitung und Diagnose

**115/117 entwickelt · 42/117 final validiert.** Die
[75 offenen Abnahmen](founder-acceptance.md) erfordern praktische Nachweise.
Letzter dokumentierter Stand auf den Boards ist .562.

- **SEC-001** · Das gekoppelte Testprofil legt den TLS-Zustand erst beim
  ersten Datenbyte an. Die [Speichermessung](founder-https.md#measure-two-concurrent-sessions)
  hat am lokalen Testserver zwei gleichzeitige Verbindungen und die
  Wiederverwendung des freien Platzes bestätigt. Spitzenverbrauch und
  Reaktionszeiten am Core sowie der Telefontest stehen aus.
- **OTA-001** · Der [Offline-Abgleich](founder-rollback.md) unterscheidet
  Rückkehr, fehlgeschlagene Anforderung und fehlende Rückfallmöglichkeit.
  Eine Rückkehr allein belegt die Identität des zuvor abgelehnten Images
  nicht. Die Versuche am abgesicherten Prüfaufbau stehen aus.
- **TEST-004** · Das [Vorbereitungswerkzeug](founder-bench-qualification.md#leeres-archiv-anlegen)
  erzeugt neun leere Messblätter für ein Board und prüft den Versuchsplan.
  Es fehlen die echten Aufzeichnungen und für **SEC-004** die Freigabe und
  Erprobung der Produktionsschlüssel. Die [Langzeitläufe](#action-after-development)
  bleiben bis 117 von 117 gesperrt.

[Softwareprüfungen für .568](software-validation.md#founder-568-bench-preparation-and-diagnostics)

### Founder .567 · 24. Dezember 2026 · Softwareprüfung

**115/117 entwickelt · 42/117 final validiert.** Die
[75 offenen Abnahmen](founder-acceptance.md) bleiben bestehen.
Der letzte dokumentierte Stand auf den Boards ist .562.

- **SEC-001** · Für das [gekoppelte Testprofil](founder-https.md)
  sind HTTPS mit Zertifikat je Core, USB-Kopplung, Rollenprüfung,
  Widerruf und Wiederherstellung in Software geprüft. Das reguläre
  Entwicklungsprofil behält den beschlossenen LAN-Zugang. Auf Core
  und Telefon fehlen die praktische Abnahme sowie Messungen von
  Speicherbedarf und Reaktionszeiten bei parallelen Verbindungen.
- **SEC-004** · Der [Offline-Ablauf](founder-signing.md#qualify-one-release-offline)
  prüft drei Signaturen und die Freigabe des Herausgebers. Ein
  [USB-Abgleich](founder-signing.md#compare-a-signed-boot-offline)
  ordnet das laufende Image den gemeldeten Schutzeinstellungen zu.
  Produktionsschlüssel, Gerätefreigabe und Wiederherstellung auf dem
  vorgesehenen Prüfgerät bleiben offen.
- **TEST-004** · Die [gemeinsame Auswertung](founder-bench-qualification.md#gemeinsame-prüfung-der-werkbankdaten)
  prüft neun Versuche je Board und Ausgangsfirmware. Echte Messungen
  und Beobachtungen fehlen. Die [Langzeitläufe](#action-after-development)
  bleiben bis 117 von 117 gesperrt.

### Founder .566 · 24. Dezember 2026 · Lokale Qualifikation

**114/117 entwickelt · 42/117 final validiert.** Die
[75 offenen Abnahmen](founder-acceptance.md) sind zehn Prüfaufbauten
zugeordnet. Jede Zeile benennt den Versuch und die erforderlichen Belege.
Der letzte dokumentierte Boardstand bleibt .562.

- **SEC-001** · Das [separate Testprofil](founder-access.md#paired-lab-profile)
  unterstützt lokale Kopplung, drei Rollen, Widerruf und Wiederherstellung.
  HTTP Basic überträgt wiederverwendbare Zugangsdaten unverschlüsselt.
  Das Profil gehört ausschließlich in ein isoliertes Testnetz. Der
  reguläre Founder-Zugang bleibt unverändert. Geräteprüfung und ein
  geschützter HTTP-Transport für den Einsatz im Feld stehen aus.
- **SEC-004** · Der [Herausgeberwechsel](founder-signing.md) wurde mit
  zwei temporären Schlüsseln und simuliertem Flash erprobt. Verwaltung
  der Produktionsschlüssel und Wiederherstellung auf dem vorgesehenen
  Prüfgerät bleiben offen.
- **TEST-004 und PERF-003** · Die [Prüfung der Reset-Messung](founder-bench-qualification.md)
  verbindet zwei Startvorgänge mit einer unabhängigen Messreihe aller
  sieben Ausgänge. Die realen Messungen fehlen. Die drei
  [Langzeitläufe](#action-after-development) beginnen erst bei
  117 von 117 entwickelten Punkten.

### Lüfterprüfung · 24. Dezember 2026 · Offline

**114/117 entwickelt · 42/117 final validiert.** Die Firmware bleibt auf
.565, der letzte dokumentierte Boardstand auf .562.

- **DIAG-002** · Drei lokale Statusaufnahmen belegen, ob im pausierten
  Ausgangstest genau ein Lüfter anlief und anschließend einen
  Drehzahlfehler meldete. Die Zähler der anderen Ausgänge müssen
  unverändert bleiben.
- **CORE-003** · Die [PWM-Auswertung](board-bringup.md#fan-stall-evidence)
  grenzt die Zeit vom unabhängig erfassten Tachosignalverlust bis zur
  elektrischen Abschaltung ein.
- **TEST-004** · Der [Abgleich](software-validation.md#fan-stall-evidence-checks)
  prüft Dateiinhalte, Startvorgang, Zeitfenster und Einschaltdauer.
  Die Messung unter Last an FAN1 und FAN2 steht aus.

### Founder .565 · 24. Dezember 2026 · Offline

**114/117 entwickelt · 42/117 final validiert.** Der letzte dokumentierte
Boardstand bleibt .562.

- **CORE-003 und DIAG-002** · Die [Lüftertests](software-validation.md#founder-565-clock-and-fan-checks)
  simulieren einen vollständigen Umlauf des Millisekundenzählers. Bei
  durchgehender Anforderung beginnt die Anlaufzeit nur einmal. Während
  der Pause zeigt jeder Lüfter einen aktiven Test oder Drehzahlfehler an.
- **NET-003 und TEST-004** · Der lokale Status hält fest, ob die RV-3032
  beim Start die Systemzeit gesetzt hat. Der [Offline-Vergleich](board-bringup.md#offline-rtc-comparison)
  berücksichtigt die Messunsicherheit und die Zeit bis zum zweiten Abruf.
  Batterieumschaltung, Zeitabweichung bei getrennter Versorgung und
  Lüfterstillstand unter Last bleiben an der Werkbank zu prüfen.

### P0 · 23. Dezember 2026 · Offline-Prüfungen

**114/117 entwickelt · 42/117 final validiert.** Die
[159 Tests in vier Testreihen](software-validation.md#founder-p0-offline-checks)
liefen ohne Board. Die Firmware bleibt auf .564, der dokumentierte
Boardstand auf .562.

- **TEST-004** · Die [Sensorprüfung](board-bringup.md#offline-comparison-of-a-sensor-interruption)
  unterscheidet eingehaltene, überschrittene und zeitlich unklare Grenzen.
  Für die Werkbank fehlen die dokumentierte Unterbrechung und Messwerte.
- **OTA-001** · Der [gemeinsame Vergleich](board-bringup.md#check-an-interrupted-transfer-and-recovery-together)
  prüft Ausgangszustand, abgebrochene Übertragung und Neustart anhand
  derselben Sicherung. Der reale Abbruch und der getrennte Rollback-Test
  bleiben offen.
- **SEC-001** · Die CI gleicht die [geplanten Rechte für 39 Befehle](founder-access.md#future-command-permissions)
  mit dem Code ab. Kopplung, aktive Rollenprüfung und lokale
  Wiederherstellung bleiben für spätere Geräte vorgesehen.

### Founder .564 · 23. Dezember 2026 · Offline

**114/117 entwickelt · 42/117 final validiert.** Bei überlappenden
[OLED-Warnungen](software-validation.md#founder-564-overlapping-oled-warnings)
gilt die Minutengrenze für jeden Fehler einzeln. OLED-004 bleibt
**Software tested · H**. Der letzte dokumentierte Boardstand ist .562.

### Founder .563 · 19. Dezember 2026 · Offline

**114/117 entwickelt · 42/117 final validiert.** Die [Hosttests für OLED-003
und OLED-004](software-validation.md#founder-563-oled) belegen das zeitlich
begrenzte Aufwecken bei Warnungen und die Prüfung von Bestätigungen am Drehknopf. Beide Zeilen behalten
**Software tested · H**. Offen bleiben das Aufwachen und die Rückkehr am
realen Panel sowie kritische Bedienfolgen an sicheren Testlasten. Der
zuletzt dokumentierte Boardstand bleibt .562.

### Founder .562 · 19. Dezember 2026

**114/117 entwickelt · 42/117 final validiert.** Der [Abnahmebericht mit
Bildvergleich](founder-562.md) dokumentiert Browser- und Boardprüfungen getrennt.
Nach dem [OTA auf Board 1](founder-562.md#nachtrag-zum-ota-auf-board-1) laufen
beide Boards mit .562 in Pause. [Kai bestätigte](founder-562.md#manuelle-abnahme-durch-kai)
den Weg von der Übersicht zum Verlauf am iPhone sowie Menübedienung und
Lesbarkeit am OLED. Board, Build und Datum dieser Bedienchecks sind nicht
separat dokumentiert.

**PROF-003** ist für den Import ohne Ansteuerung am Controller bestätigt.
Die unabhängige elektrische Prüfung unter HUB-004 und der Import auf
einer zweiten Belegung unter PROF-002 bleiben offen. Ein normales OTA
belegt weder Übertragungsabbruch noch Rollback. Keine Änderung am
[Action-Gate](#action-after-development).

### Bestätigte Architekturentscheidungen vom 18. Dezember 2026

Alle [13 Beschlüsse](founder-decisions.md) sind bestätigt. Die
[Funktionsmatrix](#feature-matrix) verlinkt jeden Beschluss bei der
betroffenen ID. Das Kennzeichen **A** entfällt bei diesen 13 Punkten.
Mit den Hosttests für [OTA-001](software-validation.md#founder-542-ota-return),
[SENS-003](software-validation.md#founder-543-sensor-replacement) sowie
[AI-003](software-validation.md#temperature-preview-during-ordinary-fan-operation)
und [LED-001](software-validation.md#founder-556-led-pwm)
waren vor dieser Abnahme **114 von 117 Punkten entwickelt** und **41 abschliessend validiert**.
Die Abnahme von PROF-003 ergänzt einen final validierten Punkt.

### Offene Nachweise für die vier Founder-P0-Punkte

- **TEST-004** braucht die [offenen Werkbankprüfungen](board-bringup.md#open-physical-checks)
  zu Platine, Uhr, Ausfällen von Sensoren und Bus, Lüfterblockade und Neustart.
- **OTA-001** braucht einen realen Übertragungsabbruch und die Rückkehr
  zur geprüften Vorgängerversion mit lesbarer Konfiguration, gesperrten
  Ausgängen in Pause und anschliessender manueller Betriebsfreigabe.
- **SEC-001** braucht für spätere Geräte den Nachweis der individuellen
  Kopplung, der drei Rollen und der lokalen Wiederherstellung ohne Netz.
- **SEC-004** braucht den Nachweis der Produktionssignierung, des
  Schlüsselwechsels, der Sperrung und der Wiederherstellung auf
  dafür vorgesehenen Qualifikationsgeräten.

### CORE-003 und TEST-004 · Founder-Funktionstest je Ausgang

**Schaltet der Ausgang die angeschlossene passende Testlast wie vorgesehen ein und wieder aus?**

Bei regelbaren Ausgängen reicht eine sichtbare oder einfach messbare Reaktion
auf eine Sollwertänderung und die Rückkehr auf Aus. Im [Prüfblatt](board-bringup.md#founder-funktionstest-je-ausgang)
pro Port nur `bestanden`, `fehlgeschlagen` oder `offen` festhalten, mit kurzer
Beobachtung und, soweit bekannt, Board und Build.

**Alle sieben Ausgänge haben den Funktionstest bestanden.**

- `OUT12_1`, `OUT12_2`, `FAN1` und `FAN2` · Beide Leuchten und beide
  Lüfter reagierten auf Board 1 mit Founder .252 und gingen wieder aus.
- `OUT5_1` (5 V) · Kai hat das Ein- und Ausschalten der Pumpe bestätigt.
  Kein Wiederholungstest. Die Bestätigung gilt nur für diesen Ausgang
  und belegt weder eine genaue Abschaltzeit noch Schutzfunktionen.
- `0_10V_OUT_1` und `0_10V_OUT_2` · Die Reaktion auf geänderte Sollwerte
  wurde gemessen. Kai hat die Rückkehr auf Aus für beide Ports bestätigt.

Die [Detailprotokolle](board-bringup.md#board-1-worksheet-for-core-003-and-analog-outputs)
bleiben optional. Für den Funktionstest sind kein Oszilloskop, keine
vollständige Messreihe, keine exakte Messung von Pulsdauer oder Wasserstopp
und kein gleichzeitiger HTTP- und MQTT-Verkehr nötig.
Die Schutzprüfungen, der OTA-Rollback und die
[Langzeitläufe](#action-after-development) behalten ihre eigenen Kriterien.

### Software handover on 19 December 2026

**Founder .556 · LED-001.** Kai permits development before Founder completion.
[Decision 12](founder-decisions.md#12-led-001) keeps release conditional on
the fitted hardware and load. [Host and browser tests](software-validation.md#founder-556-led-pwm)
covered manual brightness and cancellation. Both 12 V ports remain
disabled for PWM. No board was updated.

**TEST-004.** The [offline trace check](software-validation.md#minimum-pulse-width-for-sampled-off-traces)
can flag a pulse that could fit between two observations. Physical
fault and recovery checks remain open.

**Founder .555 · UI-004.** [Named sensor cards](software-validation.md#founder-555-climate-inputs-on-sensor-cards)
show the configured sources alongside the signal list, including stale
values and missing references.

**Founder .554 · CFG-001.** The [native storage test](software-validation.md#founder-554-named-air-storage)
rejects a version 8 record that lost every named air reference. The
controller stays paused. Physical interruption testing remains open.

**Founder .553 · MQTT-005, UI-004, CFG-002.** [Assignment review](software-validation.md#founder-553-mqtt-input-dependencies)
lists affected rules and climate sources before an MQTT replacement.
The browser and offline plan explain the timing limit on climate calculations.

**CFG-002 · Backup review.** The [offline plan](software-validation.md#archived-rule-quantities)
checks that replacement definitions supply each archived rule quantity
before it prepares a file for review.

**Founder .552 · CFG-002, UI-011.** [Restore previews](software-validation.md#founder-552-missing-virtual-inputs)
identify an absent sensor or a missing quantity on an installed sensor.
Both cases keep the draft blocked for review.

**Founder .551 · UI-004.** The [sensor page test](software-validation.md#founder-551-indirect-sensor-rules)
traces each rule to the affected physical readings, including a missing
leaf probe. Physical hot-plug testing remains open.

**Founder .550 · CFG-002.** The [backup test](software-validation.md#founder-550-compact-backup-downloads)
reopened a previously rejected eight-sensor file and its new compact
download. The controller request and storage limits remain unchanged.

**Founder .549 · VS-003.** [Mixed dependency tests](software-validation.md#founder-549-named-air-for-leaf-vpd)
cover dew point and vapor pressure, cycles, three levels, skew, burst
updates, expiry and recovery. These cover the software criteria of
[decision 6](founder-decisions.md#6-vs-003) for the supported inputs.
The software test flag is cleared. Physical latency remains open.
The totals stay at 113 developed and 41 validated.

**Founder .548 · VS-003, VS-008.** [Named vapor pressure](software-validation.md#founder-548-vapor-pressure-inputs)
feeds both sides of drying potential in the same refresh. The host
verified reciprocal comparisons, missing inputs and recovery.

**Founder .547 · PROF-002, VS-008.** [Portable profile previews](software-validation.md#founder-547-named-climate-roles)
accept all 14 named quantities. The host checked 28 exact source and
signal pairs through expiry and recovery. Applied imports on two physical
layouts remain open.

**Founder .546 · VS-003, VS-007.** The [dew point margin test](software-validation.md#founder-546-dew-point-timing)
now checks the full three-input window. [History recipes](software-validation.md#founder-546-climate-recipes)
accept all named climate units. Further virtual input types and hardware
timing remain open. The milestone counts stay at 113 developed and 41 validated.

**VS-008.** [Home Assistant discovery](software-validation.md#named-climate-discovery-on-founder-545)
now accepts all 14 named climate quantities. The host test covers expiry
and recovery for 28 source and quantity pairs. Live validation remains open.

### Software handover on 18 December 2026

**Founder .545 · TEST-003.** A [delayed status reply](software-validation.md#founder-545-late-status-after-a-lost-command-reply)
reproduced the diagnostics failure from PR run 1226. A fresh read now
has to succeed before the dashboard restores connectivity. The original
command is never sent again automatically. Milestone counts stay unchanged.

**AI-003.** [Preview isolation](software-validation.md#temperature-preview-during-ordinary-fan-operation)
and the existing feedback, limit and fallback tests cover the simulation
scope approved in [decision 13](founder-decisions.md#13-ai-003).
The development count advances to 113. Predictive actuation stays disabled.
No improvement in settling or real load stability has been demonstrated.

**Founder .544 · VS-003.** The [browser and import tests](software-validation.md#founder-544-dew-point-dependencies)
enforce three named levels for dew point dependencies. Direct physical
comparisons stay independent. General virtual inputs and hardware timing
remain open. No milestone count changed.

**VS-008.** [End-to-end VPD checks](software-validation.md#named-vpd-discovery-on-founder-543)
matched a named fan rule, chart history and MQTT value across loss and
recovery. The browser retained the configured source and the Home
Assistant template used the controller value. This closes the extra
software test flag for VS-008. The hardware flag and totals stay unchanged.

**Founder .543 · SENS-003.** [Detected replacements](software-validation.md#founder-543-sensor-replacement)
at SHT4x and SCD4x positions require confirmation in Pause before a
fresh sample can feed existing rules. Short descriptors, CRC errors and
conflicting identities passed on the host. This brings development to
112. Physical replacement remains open. Module EEPROM is optional under
[decision 5](founder-decisions.md#5-sens-003).

**Founder .542 · OTA-001.** Both slot directions passed the
[return tests](software-validation.md#founder-542-ota-return) after
a rejected first boot. The previous application started in Pause with
unchanged settings and needed manual release. The sender and receiver
must both support the handoff. The development count advances from
110 to 111. Physical interruption and rollback remain open.

**API-004.** [Gateway outage checks](software-validation.md#gateway-recovery-after-retry)
covered a truncated status, controller and receiver outages and a late
acknowledgement. A successful retry restores the usual one-minute
interval for the next batch. Installed LAN outage testing remains open.

**HIST-001, HIST-004, PERF-001 and TEST-004.** [Board 1 on .522](board-bringup.md#board-1-history-and-memory-on-founder-522)
passed the earlier memory and latency limits in Pause with 15 live
series. SENS-001 measurement ages matched across two overlapping windows
with 968 unique sensor points. The archive now rejects [conflicting
capture times across imports](software-validation.md#history-clock-conflicts-across-separate-imports)
on the same boot. Full S3 load, sustained fragmentation and physical
loss remain open.

**TEST-004 and SENS-001.** The [offline recovery check](software-validation.md#sensor-identity-during-offline-recovery)
rejects impossible sensor and quantity combinations and conflicting units.
All six native recovery sequences passed. The optional serial comparison
matched [two healthy status and descriptor pairs](board-bringup.md#offline-comparison-of-a-sensor-interruption)
on .522. Physical loss remains open.

**UI-007, UI-012 and TEST-003.** The [full mobile history fixture](software-validation.md#mobile-history-at-full-capacity)
preserved the selected gap and focus during five refreshes. Phone
acceptance remains open. The [HIST-001 and PERF-001 review](software-validation.md#founder-541-history-and-memory-review)
keeps .541 host measurements separate from the representative .251
Board 1 run.

**SEC-001 · Access review.** The [access matrix](founder-access.md)
covers all 34 registered HTTP requests. The [host and loopback checks](software-validation.md#founder-541-access-and-network-checks)
passed. The [approved roles](founder-access.md#approved-local-roles)
remain inactive. Reachable LAN clients retain control on development devices.

**HUB-006 · Pilot preparation.** The [local review](cycle-pilot.md)
compares the proposed file with the current aggregate export and
shows its digest. [CLI tests](software-validation.md#local-cycle-file-review)
passed. A pilot participant still needs to review a real cycle.

**OTA-001 and SEC-004 · Offline transfer size.** Both [handoff and rejected
boot comparisons](software-validation.md#signature-space-in-ota-boot-evidence)
now include the signed receiver's trailer when checking the candidate
against slot capacity. This does not establish physical rollback.

**Founder .541 · SENS-001 and TEST-004.** The [sensor rollover test](software-validation.md#founder-541-expired-sensor-samples)
kept expired values out of rules and climate readings until new samples
arrived. The offline comparison rejected time moving backwards during
loss. Physical sensor and bus recovery remain open. The counts stay at
110 and 41 of 117.

**Founder .540 · OTA-001 and SEC-004.** A [signed host fixture](software-validation.md#founder-540-staged-entry-point)
with a valid digest and entry point zero passed the .539 callback.
Both .540 receivers now check the S3 header and loaded entry point
before restoring the header. This closes the callback case only.

**Founder .539 · OTA-001.** The [updater regression](software-validation.md#founder-539-ota-buffer-cleanup)
reproduced 256 bytes retained after 16 aborted transfers and verified
zero retained bytes after the fix. A retry restored its own header
on simulated flash. Physical interruption and rollback remain open.
Development stays at 110 of 117 and final validation at 41 of 117.

**Founder .538 · SEC-004 and OTA-001.** The [optional signed receiver](software-validation.md#founder-538-signed-ota-qualification)
checked a compiled S3 image against a temporary public key. The offline
tools account for the detached signature during an interrupted transfer.
The default development build remains available. Production key provisioning
and physical qualification are open. The counts remain 110 and 41 of 117.

**Founder .537 · AI-003.** [Simulated thermal feedback](software-validation.md#founder-537-temperature-feedback-and-delayed-limits)
verified fallback on prediction error and sensor loss. The preview now
preserves demand during a pending limit delay. The model showed no
settling advantage. Live predictive control remains disabled.

**OTA-001 · Cross-version recovery.** The [.522 reader](software-validation.md#founder-522-settings-after-a-rejected-536-boot)
recovered all three synthetic configurations after .536 failed boot
confirmation. The schema 3 journal survived and the original reader
remained paused. Physical slot selection remains open.

**OTA-001 · Offline recovery.** The [failed boot comparison](software-validation.md#rejected-application-in-recovery-evidence)
matched a separate rejected candidate to the other slot in synthetic
data. A return to the original application alone cannot prove rollback.

**Founder .536 · OTA-001.** [Recovery slot protection](software-validation.md#founder-536-recovery-slot-protection)
blocked another transfer in all 17 simulated failed boots. Station
connectivity remained available in the Wi-Fi fixture. Physical interruption
and rollback still require independent observations.

**Founder .535 · OTA-001.** The [connection failure test](software-validation.md#founder-535-ota-connection-failure)
confirmed that the final ArduinoOTA callback preserves the original
error and zero-byte progress. A subsequent partial transfer reported
its own failure. Development remains at 110 of 117 and final validation
at 41 of 117. Physical interruption, recovery and rollback remain open.

**Founder .534.** Development advanced from 108 to 110 of 117. CORE-003
reached its software milestone at .510 and UI-011 at .534.
Fifteen further items reached their hardware milestone with
prior bench records and data from Board 1 on .336, .521 and .522 and Board 2
on .327. Both reported Pause during the checks on 18 December.
Only Board 1 received normal OTA updates to [.521](board-bringup.md#board-1-ota-to-founder-521)
and [.522](board-bringup.md#live-ota-progress-and-acceptance-on-founder-522).

| Work | Verified scope and remaining checks |
| --- | --- |
| UI-011 | [Browser language coverage](software-validation.md#founder-534-browser-language-coverage) passed in German and English, including missing keys, command feedback and 1,559 caption pairs. Physical OLED glyphs and spacing remain open. |
| AUTO-011, AUTO-012, UI-011 | [Simulation and diagnostics](software-validation.md#founder-533-rule-simulation-and-diagnostics) reject inconsistent history points. Rule decisions and comparisons change language without another preview. Physical correlation remains open. |
| CORE-003, AUTO-002, UI-011 | [Rule and condition drafts](software-validation.md#founder-532-rule-and-condition-drafts) preserve all 86,341 legal cooldown values and nested verdicts in German and English. |
| CFG-001, UI-011 | The [device editor](software-validation.md#founder-531-device-assignment-review) requires the same boot and revision and checks Pause again before saving. Physical power-loss testing remains open. |
| AUTO-005, CORE-003, UI-011 | The [schedule editor](software-validation.md#founder-530-schedule-drafts) preserves all 61 catch-up values and rejects fractional milliseconds. RTC qualification remains open. |
| PROF-002, UI-011 | The [portable profile review](software-validation.md#founder-529-portable-profile-review) accepted two compiled host layouts and blocked 22 malformed replies. Applied imports on two physical layouts remain open. |
| PROF-005, UI-011 | The [phase timer](software-validation.md#founder-528-phase-timer) rejects inconsistent status before offering a transition. Multi-day activity on the bench is still open. |
| CFG-002, MQTT-005, UI-011 | [Settings and MQTT](software-validation.md#founder-527-settings-and-mqtt) keep files, drafts and warnings during a language change. Invalid input lists block backup and restore. Real broker outages remain open. |
| VS-002, UI-011 | The [named climate editor](software-validation.md#founder-526-named-climate-editor) keeps draft values across language changes and blocks stale changes until the editor is reopened. |
| SENS-004, UI-011 | [Reference checks](software-validation.md#founder-525-sensor-references) retain the saved pair on invalid input and cover display offsets in both languages. Reference instruments and CO₂ qualification remain open. |
| SENS-006, UI-011 | [Source selection](software-validation.md#founder-524-source-selection) accepted 16 responses from .522 and rejected 80 altered copies. The two languages share the same observed changes. Physical disconnection remains open. |
| CFG-002, CFG-003, UI-011 | [Backup review](software-validation.md#founder-523-backup-review) retains the selected file and any failed storage check across language switches. No real reset or import was performed. |
| OTA-001 | [Progress validation](software-validation.md#founder-522-ota-monitor) rejects repeated keys, conflicting completion records and inconsistent byte counts. [Live delivery](board-bringup.md#live-ota-progress-and-acceptance-on-founder-522) passed on Board 1 with all eleven settings scopes matched after startup. |
| UI-005 | [Switch and fan feedback](board-bringup.md#switch-and-fan-feedback-replay) matched 16 commands on .252. The .521 browser repeated all 57 observations in German and English. |
| UI-011, INS-008 | [Retention and meters](software-validation.md#founder-521-retention-and-meters) preserve unsaved inputs across language changes and reject inconsistent estimates and alerts. Physical meter comparisons remain open. |
| UI-011, INS-003 | [History tools](software-validation.md#founder-520-history-tools) preserve drafts and results in German and English. All ten recorded scores passed, all ten reordered responses were rejected. |
| VS-002 | The [two named input pairs](board-bringup.md#named-climate-pairs-and-physical-vpd-series) passed on 29 November. Independent recalculation on 18 December matched 480 physical VPD readings. |
| AUTO-004 | [Two-board comparison](board-bringup.md#cross-port-condition-preview-on-two-boards) confirmed skew, offsets, historical expiry and unit rejection without applying a draft. |
| INS-009, INS-004 | [Review on both installations](board-bringup.md#sensor-reference-review-on-two-installations) confirmed two current suggestions in 22 summaries. [Browser checks](software-validation.md#founder-516-sensor-review) cover contradictory evidence and rounding. Confirmed sensor faults remain open. |
| UI-011 | [OTA progress](software-validation.md#ota-monitor-languages-on-founder-509), [diagnostics and hostname](software-validation.md#founder-512-diagnostics-in-german-and-english), [shared language](software-validation.md#founder-513-common-language-selection), [overview and layout](software-validation.md#founder-515-overview-and-layout) and [device controls](software-validation.md#founder-518-device-controls) passed local browser tests. [Primary views](software-validation.md#founder-519-primary-views) now include sensor status, the port diagram and system settings. Nested editors are covered by the later browser checks above. OLED inspection remains open. |
| CORE-003 | [Five software checks](software-validation.md#pump-software-acceptance-on-founder-510) include pump cooldown across clock changes. Kai confirmed basic pump switching. Independent protection and [cutoff timing](software-validation.md#digital-usage-in-pulse-timing-evidence) remain unverified. |
| TEST-004 | All seven [Founder outputs](board-bringup.md#founder-funktionstest-je-ausgang) passed. The [bench matrix](board-bringup.md#test-004-bench-matrix-on-18-december-2026) separates [simulated recovery](software-validation.md#paused-sensor-recovery-comparison) from physical sensor and bus faults. |
| OTA-001, SEC-004 | [Offline S3 checks](software-validation.md#s3-load-destinations-and-flash-pages), [slot selection](software-validation.md#founder-511-application-slots), [reinstall contents](software-validation.md#founder-514-reinstall-comparison) and [staged segments](software-validation.md#founder-517-staged-load-layout) passed software checks. Recovery, interruption and production signing remain open. |
| CORE-001, HIST-002, VS-004, INS-002 | [Service and history comparison](board-bringup.md#founder-services-and-history-on-18-december-2026) and [calendar reports](board-bringup.md#calendar-boundaries-on-16-and-17-december) on both boards. Keep older HTTP stalls and the separate Action runs on record. |
| UI-002, UI-003, UI-013 | [Local .512 dashboard and Board 1](board-bringup.md#dashboard-load-on-board-1-on-18-december). The [parallel reads on .521](board-bringup.md#board-1-live-dashboard-on-founder-521) met loop, latency and memory limits using the S3 page sender. |
| PROF-001, SENS-005 | [Role matching](board-bringup.md#physical-role-candidates-on-18-december) and [sensor timing](board-bringup.md#median-delay-on-two-paused-s3-boards) on both boards. |
| TEST-002 | [Board 1 operation history](board-bringup.md#board-1-operation-events-and-output-history) confirmed a recorded release and return to Pause. Electrical acceptance remains separate. |
| AI-001 | [Weekly reference](board-bringup.md#measured-weekly-temperature-references) reproduced on both boards. The preceding day had lower mean absolute error in all four series. Advice and automatic use remain open. |

### Software handover on 17 December 2026

**Founder .508** passed the S3 build, embedded image inspection and
local layout checks at 320, 390, 820 and 1440 pixels. The live history
fixture caused the timeout in PR build #1110. The correction in
`53185e7` passed [PR build #1112](https://github.com/grovahome/grova-cube-firmware/actions/runs/50034330965).

- [x] **PERF-003 · Board 2 · 24 h complete.** On 17 December the owner
  accepted the [15–16 December retry](board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026)
  as successful for Founder .327 in Pause. Two status timeouts caused
  54 s gaps against a 45 s limit (auditor **FAIL**). All ten workload
  routes met their limits. No repeat of this paused run is planned.
  This acceptance covers only the tested build and setup.
- **PERF-003 and TEST-004.** Schedule the 72-hour, 7-day and 30-day runs
  only in [Action](#action-after-development), after development reaches
  **100%**. All three are open and tracked separately from development.

**Before bench testing**

- CORE-003 and TEST-004. The [acceptance review](software-validation.md#core-003-and-test-004-acceptance-review)
  maps the start, timer and budget tests. The [single-pulse analyzer](software-validation.md#uncertain-level-within-a-pump-pulse)
  leaves ambiguous levels inconclusive. These timing records are optional
  for the [Founder output check](board-bringup.md#founder-funktionstest-je-ausgang).
- OTA-001 and SEC-004. Preserve any schema 3 pump journal and use a
  compatible recovery application. The [interruption check](software-validation.md#one-partial-transfer-before-recovery)
  compares both receipts, the original ZIP and both local binaries.
  The [bench worksheet](board-bringup.md#compare-saved-files-before-a-recovery-boot)
  still needs the sender log, observed output levels and recovery on the
  original slot. Production signing and physical qualification of the
  [signed build](architecture.md#signed-founder-qualification-profile) remain open.

| Scope | New evidence and remaining work |
| --- | --- |
| CORE-003, INS-008 | [Total runtime](software-validation.md#commanded-time-and-start-totals) requires a start. [Load attribution](software-validation.md#exclusive-ownership-of-fixed-rate-digital-loads) and [saved progress](software-validation.md#saved-usage-windows-on-founder-507) must agree with the assignment and counters. |
| UI-011, CORE-005, DIAG-001 | [Output safety and release review](software-validation.md#output-status-and-review-languages-on-founder-504), [scheduled actions](software-validation.md#next-scheduled-action-on-founder-506) and [timer diagnostics](software-validation.md#timer-diagnostics-on-founder-508) support German and English. [Usage and expirations](software-validation.md#digital-timer-and-usage-agreement-on-founder-505) are checked together. |
| OTA-001, SEC-004 | Check the [build target](software-validation.md#founder-build-target-in-ota-receipts), [previous digest](software-validation.md#previous-application-digest-on-upgrade), [manifest](software-validation.md#finite-package-metadata), [checksum padding](software-validation.md#founder-checksum-alignment-bytes) and [saved progress](software-validation.md#saved-progress-before-ota-export) before release. |
| OTA-001, TEST-004 | Archived interruptions must agree on [same-boot failures](software-validation.md#ota-failures-within-one-boot), [candidate size](software-validation.md#partial-transfer-size-in-archived-receipts) and [reader tags](software-validation.md#versioned-reader-claims-in-partial-transfer-evidence). |
| PERF-001, PERF-003, DIAG-001 | Check [memory minima](software-validation.md#memory-minima-in-ota-diagnostics), [time between pauses](software-validation.md#digital-runtime-between-paused-windows) and [overlapping counter readings](software-validation.md#shared-counters-during-overlapping-paused-windows). On-target margins remain unmeasured. |
| HIST-004, INS-006, HUB-006, AI-003 | Check [measured-age imports](software-validation.md#shared-capture-order-in-measured-age-pulls), [journal timing](software-validation.md#journal-matches-across-a-complete-measurement-window) and [forecast statistics](software-validation.md#forecast-statistics-from-the-same-capture-window) before interpreting saved readings. |
| CORE-003, CORE-006, CFG-001 | Explicit [command IDs](software-validation.md#explicit-command-identity-on-output-requests) and [demand types](software-validation.md#output-demand-types-before-reservation-on-founder-501) are checked before reservation. [Restore planning](software-validation.md#restore-planning-across-two-paused-reads) compares pump records and activity across paused reads. |
| OTA-001, OTA-002, SEC-004 | Local files must have valid [load ranges and entry points](software-validation.md#offline-s3-load-ranges-and-entry-points) and [flash mapping](software-validation.md#founder-s3-flash-mapping-offsets). Saved evidence checks [release order](software-validation.md#release-order-in-saved-boot-evidence). A channel change still requires the physical USB choice. |
| OTA-001, DIAG-001, TEST-004 | Verify [transfer and confirmation reports](software-validation.md#ota-progress-and-confirmation-in-the-local-panel), [connection failures](software-validation.md#connection-failures-before-ota-writes), [new-boot activity](software-validation.md#postflight-counters-since-restart) and [the seven-channel CSV digest](software-validation.md#file-identity-for-the-ota-off-state-trace). Physical interruption and rollback still need independent observations. |
| PERF-003, TEST-004 | Workload comparisons check [observed equipment digests](software-validation.md#observed-configuration-identity-in-workload-runs), [digital start totals](software-validation.md#digital-start-bounds-for-paused-comparisons) and [declared encodings](software-validation.md#transport-evidence-in-completed-comparisons). |
| HIST-004, UI-008, SEC-003 | The browser checks [aggregate periods](software-validation.md#aggregate-history-evidence-on-founder-495), [live series and download scope](software-validation.md#live-history-integrity-on-founder-500) and [summary replies](software-validation.md#live-history-response-checks-on-founder-503). [The layout regression](software-validation.md#layout-fixture-regression-in-pr-build-1110) was reproduced and corrected locally. |
| UI-011, INS-001 | The shared language choice covers [chart and overlays](software-validation.md#chart-and-overlay-languages-on-founder-496) and [live statistics, outliers and light readings](software-validation.md#live-analysis-languages-on-founder-502). |
| CORE-003, CFG-001 | A pump keeps its [minute and cooldown across port or slot changes](software-validation.md#pump-slot-changes-on-founder-481). The controller blocks [contradictory run records](software-validation.md#scheduled-journal-state-checks-on-founder-488). A displaced port can require journal schema 3. Preserve that journal and use a compatible recovery application. |
| CORE-003, CORE-006, MQTT-002 | The command path checks [mixed demands](software-validation.md#single-output-demand-validation-on-founder-486), [assignment revisions](software-validation.md#manual-device-revision-checks-on-founder-491) and [explicit deadlines](software-validation.md#explicit-command-deadlines-on-founder-494) before a start. [Timer diagnostics](software-validation.md#timer-counter-consistency-on-founder-492) reject conflicting counts. Independent protective inputs still need separate qualification. |
| OTA-001, SEC-004 | Compare [pump records](software-validation.md#pump-evidence-in-paused-updates-on-founder-484) and inspect the [boot panel](software-validation.md#pump-record-diagnostics-on-founder-487). Verify the schema 3 reader [before activation](software-validation.md#pump-journal-reader-capability-on-founder-485), [before export](software-validation.md#required-pump-evidence-before-release-export) and [on a changed boot](software-validation.md#journal-reader-in-paired-boot-evidence). Production key custody and on-device publisher verification remain open. |
| OTA-001, DIAG-001 | The verifier compares [boot confirmation](software-validation.md#ota-confirmation-within-one-boot), [runtime diagnostics](software-validation.md#runtime-diagnostics-in-saved-update-comparisons), [saved progress](software-validation.md#archived-diagnostics-and-paused-transfer-progress) and [candidate silicon compatibility](software-validation.md#candidate-silicon-range-after-an-interrupted-update). Match [paused counters](software-validation.md#idle-counters-in-paused-ota-captures) in [both captures](software-validation.md#required-idle-counters-for-archived-transfers). Sender and electrical traces, physical interruption, recovery and rollback still need supervised evidence. |
| PERF-003, TEST-004 | Compare [source and image identity](software-validation.md#identity-guards-in-matching-workload-windows), [uptime and memory minima](software-validation.md#uptime-order-in-saved-workload-comparisons), [status encoding](software-validation.md#recorded-status-encoding-in-workload-windows) and [output counter continuity](software-validation.md#idle-counters-in-paused-workload-comparisons). |
| UI-011, UI-013 | Browser language choices cover [boot diagnostics](software-validation.md#boot-and-update-languages-on-founder-482), [period history](software-validation.md#history-by-period-on-founder-489) and [events and warnings](software-validation.md#warning-language-on-founder-493). Other web views and physical display checks remain open. |
| INS-008, INS-009, TEST-005 | Reviews check [image identity](software-validation.md#digital-usage-windows-and-running-image-identity), [cumulative usage](software-validation.md#digital-usage-totals-over-multiple-windows) and [meter precision for each interval](software-validation.md#cumulative-meter-precision-in-variable-load-reviews). Physical calibration remains separate. |
| AI-002, AI-003, INS-007 | Read-only evaluation covers [forecast rollback](software-validation.md#temperature-comparison-rollback-on-founder-483), [target timing](software-validation.md#forecast-target-timing-on-founder-490), [fit replay](software-validation.md#independent-temperature-fit-replay), [shared measurements](software-validation.md#shared-observations-across-forecast-windows) and [review records](software-validation.md#temperature-review-receipt-consistency). No predictive output control was enabled. |

### Status summary on 19 December 2026

**Development progress is 114 of 117 items (97.4%).** Each feature counts
once when its software has been tested or its hardware validated. The
tested PERF-003 recorder and auditor count toward development. The three
physical long runs count only toward [Action](#action-after-development).
All 117 items have at least a partial implementation. SEC-001, SEC-004
and TEST-004 remain partial.

| Matrix status | Items | Share |
| --- | ---: | ---: |
| Hardware validated | 22 | 18.8% |
| Software tested | 92 | 78.6% |
| Partially implemented | 3 | 2.6% |
| Not started | 0 | 0.0% |

**42 of 117 items (35.9%) have reached their final listed validation milestone.**
These are the twenty-two hardware-validated items and twenty software-tested items with
no separate bench check. The other 72 software-tested items carry the **H**
flag for outstanding hardware validation.

Of the 28 P0 items, three are hardware validated, 22 are software tested and
3 are partially implemented. Board 2 has separate uptime and 24-hour
workload acceptances. The [13 December run](board-bringup.md#board-2-sensor-stop-and-retry-on-founder-327)
stopped at 80,406 s with zero valid sensors (BLOCKED). The owner accepted
the [completed retry](board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026)
with two status timeouts.

The seven output checks leave the milestone counts unchanged. CORE-003
still needs independent protection evidence and TEST-004 has
[open physical checks](board-bringup.md#open-physical-checks).

### Action after development

**PERF-003 and TEST-004 · 0 of 3 long runs completed.** Start these runs
only in “Action” after development reaches **100% (117 of 117 items)**.
Keep each run open until its own results are recorded. Recheck status
timeouts and route coverage under operating conditions.

- [ ] 72-hour run
- [ ] 7-day run
- [ ] 30-day run

The accepted [24-hour run in Pause](#board-2-workload-qualification)
stands separately. Record the build, setup, measured duration, memory
minima, faults, restarts and audit verdict for each Action run.

### UI-009 on Founder .480

[PR run 1076](https://github.com/grovahome/grova-cube-firmware/actions/runs/49779846346)
failed the shared banner check on .479. Re-selecting a tab now returns
to the safety summaries. The [local regression](software-validation.md#founder-480-navigation)
passed with both font settings. [PR run 1078](https://github.com/grovahome/grova-cube-firmware/actions/runs/49782123035)
passed on `821e7cf`.

### Founder .479 handoff on 16 December

The [local regression](software-validation.md#founder-479-local-regression)
covers the candidate image and simulated controller responses. Twelve
additional matrix rows reached software testing. Hardware acceptance
is unchanged. PR CI passed on `4542a72` and failed on `460216c` as described above.

### PERF-001, CORE-003 and CFG-002 first budget

[Founder .479](software-validation.md#founder-479-first-pump-budget)
accounts for both extra blobs when the first pump budget is created.
Measure the actual free entries before and after a first budget and
check that a later assignment preserves the port allowance.
Record the [loop stack low-water mark](software-validation.md#founder-479-loop-stack)
with both fan rules present at boot and during a paused restore.

### NET-001, UI-011 and SEC-003 setup

The [local setup checks](software-validation.md#founder-477-and-478-setup)
cover both languages and distinguish a new credential trial from an
earlier success on the same network. Confirm this on a phone and
router. Other web editors and OLED glyphs still need separate review.

### PERF-003 and TEST-004 comparable observations

The [offline comparator](software-validation.md#offline-comparison-identity)
checks the build identity for a shared boot. Its window results remain
diagnostic. Grade a completed recording with its own terminal audit.

### CORE-003 and NET-003 pump timing

[Founder .476](software-validation.md#founder-476-pump-occurrence-checks)
rechecks a reserved minute or schedule occurrence before a pump start.
For separate timing analysis, compare the output trace with the recorded
attempt and budget while moving the clock across the applicable boundary.

### OTA-001, OTA-002 and SEC-004 reinstalls

[Founder .475](software-validation.md#founder-475-reinstall-identity)
requires the same label and a matching staged digest for a reinstall.
The offline comparison also checks the file and ELF. Keep the
original binary for the [Board 1 check](board-bringup.md#board-1-ota-handoff-from-founder-451).

### OTA-001 and CFG-002 configuration coverage

[Handoff checks](software-validation.md#handoff-backup-coverage)
now name the matched and omitted backup scopes. Require all eleven
on compatible builds. Manual retention, physical interruption and
recovery remain open.

### CFG-002 restore files

The [single-step check](software-validation.md#restore-file-verification)
rejects same-length corruption before publication. Manual review and
the physical power-loss test still apply.

### DIAG-004, SEC-003 and OTA-001 local startup checks

[Founder .474](software-validation.md#founder-474-startup-information)
shows the slot, SDK and application states, separate image and ELF
digests, NVS use at startup and unsaved progress. Check the two
receipts and physical outputs separately at the
[Board 1 appointment](board-bringup.md#board-1-ota-handoff-from-founder-451).

### TEST-004 and SEC-004 measurement identity

[Both measurement analyzers](software-validation.md#measurement-context-and-running-image)
can pin the standalone application to the saved local observations.
Keep the resulting identity separate from the measured electrical result.

### TEST-004, CORE-003 and OTA-001 off-state evidence

The [offline trace check](board-bringup.md#off-state-trace-check)
grades individual inhibited outputs or all seven synchronized channels.
[Synthetic checks](software-validation.md#off-state-trace-checks)
passed. Record actual edges and independent timing markers on Board 1.

### CORE-003 and SENS-001 on Founder .473

[Sensor-triggered starts](software-validation.md#founder-473-pump-inputs-after-storage)
recheck the input decision after storage. Separate timing analysis covers
edges under storage delay and source loss. Independent physical protection
and critical load qualification remain open.

### CORE-003, NET-003 and MQTT-002 on Founder .472

[Clock checks after reservation](software-validation.md#founder-472-clock-checks-after-reservation)
prevent late timed starts without reopening consumed events or charges.
On a supervised fixture, optional timing measurements can relate output
edges to reservation completion, UTC rollover and the command deadline.

### PERF-001, CFG-001 and CFG-002 on Founder .470 and .471

[NVS checks](software-validation.md#founder-471-settings-capacity)
exposed a limit of the simulated response test. The largest equipment
and dashboard records require at least 644 entries together, beyond
the 630-entry partition. Check live space before each restore and
[measure the actual combined limit](board-bringup.md#board-1-settings-capacity-on-founder-471).
The default partition and stored formats are unchanged.

### OTA-001 and SEC-004 offline handoff

[Release and restart checks](software-validation.md#signed-release-and-local-progress-handoff)
now cover a signed catalog, saved progress, disarmed restart and OLED
language when requested. The [Board 1 procedure](board-bringup.md)
separates unsigned development checks and recovery. Publisher custody,
on-device enforcement and physical acceptance stay open.

### AI-003 on Founder .469

[Temperature comparison](software-validation.md#founder-469-forecast-comparison)
is available only in replay. Automatic use stays open pending independent
evidence of model quality, load safety and stable closed-loop behavior.

### PROF-006 on Founder .468

[Zone ownership](software-validation.md#founder-468-zone-ownership)
passed software checks under the exclusive assignment policy. Verify
the physical topology, individual demand and loss of one source before
qualifying a multi-zone installation.

### UI-011 on Founder .467

The [OLED language and browser guide](software-validation.md#founder-467-oled-languages)
passed local checks. [Browser testing](software-validation.md#founder-534-browser-language-coverage)
followed on .534. Physical text checks remain open.

### OTA-001 and CFG-002 on Founder .466

The [local record check](software-validation.md#founder-466-local-record-comparison)
compares three saved records outside the backup ZIP if the capture
supports them. Require matching evidence when starting from .466.
The Board 1 update and recovery checks remain open.

### AUTO-007 on Founder .465

The [PID policy](software-validation.md#founder-465-pid-replay) passed
local tests with measured-history replay and synthetic inputs. No PID
output binding is available. Qualify each load before enabling one.

### VS-006 on Founder .464

[Fixed-rate estimates](software-validation.md#founder-464-fixed-rate-estimates)
passed local tests for commanded intervals and warning thresholds.
Physical calibration and any use in actuation policy remain open.

### PROF-005 on Founder .463

The [phase clock](software-validation.md#founder-463-profile-phase-clock)
passed simulated restart and storage faults. Phase changes require
operator review in Pause. Multi-day operation remains unmeasured.

### SEC-004 and HIST-004 on Founder .462

The [checkpoint partition checks](software-validation.md#founder-462-checkpoint-partition)
passed on host fixtures. First-flash and OTA artifacts matched the
local application. Publication and PR CI remain pending.

### HIST-004 on Founder .461

[Manual checkpoints](software-validation.md#founder-461-manual-history-checkpoint)
passed a fresh-process read and SQLite retry. Only a local USB request in
saved Pause can use this storage. SPIFFS and memory peaks still need bench
measurements.

### OTA-001 and SEC-004 on Founder .460

[Running image checks](software-validation.md#founder-460-running-image-verification)
now distinguish applications with matching version and ELF but different
payloads. The [Board 1 handoff](board-bringup.md#board-1-ota-handoff-from-founder-451)
separates acceptance from return to the previous image.

### CFG-002 on Founder .459

The [single-step restore](software-validation.md#founder-459-single-step-restore)
passed local checks for the eleven supported scopes. It keeps Pause and
requires a new review for each change. Physical restore remains open.

### SENS-004 on Founder .458

[Serial-bound display offsets](software-validation.md#founder-458-serial-bound-display-offsets)
passed local storage, driver and browser checks for temperature and humidity.
CO₂ stays comparison-only. Physical accuracy remains unqualified.

### HIST-004, HIST-005 and CFG-002 on Founder .457

The [saved aggregate limit](software-validation.md#founder-457-history-retention)
survived a simulated reboot. Samples still reset at boot. Version 9 backups
can compare the limit independently of memory allocation. Peak PSRAM and
physical interruption remain unmeasured.

### AUTO-006 and AUTO-010 on Founder .456

[Local manual actions](software-validation.md#founder-456-local-action-groups)
passed the simulated mixed-device and failure checks. The API uses explicit
membership per request and leaves ownership of saved rules unchanged.
Bench timing and physical cutoff remain open.

### OTA-001 on Founder .455

The [14 native boot cases](software-validation.md#founder-455-slot-confirmation-readback)
passed after requiring explicit slot readback following SDK confirmation.
A failed confirmation alone cannot establish the next bootloader choice.

### UI-003 on Founder .453

The [eight overview controls](software-validation.md#founder-453-overview-widgets)
passed local preview and browser checks. Physical load testing remains open.

### OTA-002 on Founder .452

The [channel matrix](software-validation.md#founder-452-channel-selection)
passed locally on both host formats and in the firmware policy.
[USB selection](architecture.md#founder-ota-channel-selection) is temporary.
The [PR CI for `4542a72`](https://github.com/grovahome/grova-cube-firmware/actions/runs/49732634500)
passed before this work. Board 1 activation and recovery remain open.

### HIST-004 on 16 December

[SQLite import and replay](software-validation.md#integer-measurements-in-the-history-archive)
now preserve exact integer measurements or roll back the import.
The later .461 checkpoint adds explicit local storage. On-target measurements remain open.

### CORE-003 and TEST-004 on 16 December

The [offline pump trace check](software-validation.md#timer-lag-for-one-board-1-pulse)
can compare a single port timer expiry with the agreed lag limit.
The analysis covers timing, traffic overlap and water stop separately
from basic pump switching.

### SEC-004 and OTA-002 on 16 December

[Release selection](software-validation.md#installed-receipt-parsing-before-release-selection)
now applies the same JSON and size checks to installed receipts as the
offline backup and postflight tools. Production signing and device-side
enforcement remain open.

### OTA-001 on 16 December

The [Board 1 handoff](board-bringup.md#board-1-ota-handoff-from-founder-451)
separates stream delivery from proof of a new boot, the selected image,
preserved configuration and continued Pause. [Local receipt tests](software-validation.md#board-1-ota-receipt-checks)
now reject conflicting equipment health. Physical acceptance remains open.
The [PR build for `47bfc05`](https://github.com/grovahome/grova-cube-firmware/actions/runs/49674412075)
passed before these changes.

### PlatformIO CI on 16 December

All 13 browser suites passed locally with synchronized status reads.
The delayed history response test also passed four consecutive runs.
[CI coverage](../CONTRIBUTING.md#platformio-checks-on-github) explains
where to find the full test result when a push shares a PR build.
The firmware and hardware milestones are unchanged.

### Founder .451 handoff on 15 December

The [OTA observer](software-validation.md#ota-progress-on-founder-451)
must already be installed and connected before an update. Only the
host fixtures exercised it. The [local recovery checks](software-validation.md#local-recovery-files-before-ota-export)
and [restore plan](history-backup.md#review-a-restore-in-pause) can be used
independently. Both leave control and installation to the operator.
The [Board 2 retry](board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026)
was still running at this checkpoint.
The latest firmware work was tested offline. No physical milestones changed.

### Founder .450 handoff on 15 December

NET-002 reached software testing for DHCP, optional local
[IPv4 configuration](wifi-setup.md#optional-fixed-ipv4-address-on-founder-450)
and [operator-assisted name recovery](software-validation.md#founder-450-address-wizard-and-name-conflicts).
Use numeric IPs and verify both board IDs when a name is ambiguous.
On the bench verify actual leases, mDNS cache expiry, two controllers,
recovery after an unreachable address, and a power cut during saving.
No network or firmware settings on either controller were changed.

### Founder .448 handoff on 15 December

CFG-003 reached software testing for [selective reset](founder-settings.md#resetting-one-scope).
All [24 reset orders and 96 write failures](software-validation.md#independent-resets-on-founder-447)
kept unrelated settings and Pause after simulated cold starts.
The [dashboard](software-validation.md#reset-selection-on-founder-448) requests one
scope per confirmation. Fan and pump repairs remain fault-specific.
A full erase is outside this workflow. Bench reset and WLAN provisioning
still require physical evidence. NET-002 adds an optional
[station address check](software-validation.md#ota-hostname-and-station-address)
for a local OTA receipt. No bench update was performed.

### Founder .446 handoff on 15 December

SEC-002 reached software testing for [local browser isolation](software-validation.md#founder-441-browser-and-request-isolation).
The [LAN access decision](architecture.md#founder-local-access-decision)
still permits full local access. AUTO-009 reached software testing for
[per-output arbitration](software-validation.md#per-output-demand-arbitration-on-founder-443).
Shared outputs remain separate. OTA now requires [durable Pause](software-validation.md#ota-start-on-founder-440)
and checks [application identity](software-validation.md#staged-application-identity-on-founder-442)
before activation. A publisher signature and interrupted-update
recovery remain separate gates.

The [equipment reset](software-validation.md#scoped-equipment-reset-on-founder-444)
retains pump reservations. [Dashboard destination checks](software-validation.md#dashboard-target-on-founder-445)
and [DHCP changes](software-validation.md#station-lease-changes-on-founder-446)
have host coverage. Check real leases, discovery and service conflicts
on the LAN. Neither board received these development builds.

### Founder .438 handoff on 15 December

CFG-001 reached the software milestone. The [storage inventory](founder-settings.md)
covers migration and recovery, including [journal presence](software-validation.md#pump-journal-presence-on-founder-436)
and [daily budgets](software-validation.md#daily-budget-history-on-founder-437).
Five previously reproduced second-boot pump starts were prevented in
the [63-pair test](software-validation.md#coordinated-restart-recovery-on-founder-438).
Do not infer physical pulse behavior or durable recovery from host runs.
The Board 2 recording was still open at this checkpoint.

### Founder .433 handoff on 15 December

PERF-001 reached the [software milestone](software-validation.md#founder-433-memory-pressure).
The hardware gate still requires S3 stack and heap measurements under
the full workload. The [OTA hostname](software-validation.md#founder-432-ota-hostname-readback)
now reports uncertain saves. The current [access decision](architecture.md#founder-local-access-decision)
keeps full operational LAN access without individual pairing. The new
[Wi-Fi receiver tests](software-validation.md#commissioning-through-the-founder-http-receiver)
are host-only. No Board 2 retry acceptance has been inferred.

### Founder .431 handoff on 15 December

PERF-002 reached the software milestone. The [HTTP input tests](software-validation.md#bounded-founder-http-input)
and [receive diagnostics](software-validation.md#founder-429-http-receive-diagnostics)
cover two readers. An [earlier HTTP start](software-validation.md#overlapping-http-commands-on-founder-430)
can no longer cross a global stop. [Supervised port tests](software-validation.md#founder-431-overload-tests)
now check deadlines during main-loop HTTP and MQTT retries. Verify
electrical cutoff, cooperative jitter, I²C recovery and station and AP
commissioning on the S3 separately. Neither board received these builds.

### Founder .427 handoff on 15 December

Since `60ab645`, seven more rows meet the software milestone.
MQTT-003 and UI-013 cover timed cutoffs under network contention.
AUTO-012 covers rule timing and blocked demand. VS-004 covers all live
history windows, INS-006 repeated clock times, HUB-006 private cycle
summaries and PROF-001 the combined portable descriptor. Each retains a
separate hardware or pilot check. DIAG-001 reached hardware validation
on [Board 1 running .336](board-bringup.md#board-1-same-boot-diagnostics-on-founder-336).
No .427 image was installed.

The [offline checkpoint](software-validation.md#founder-427-offline-checkpoint)
includes the first-flash package, Beta selection, browser results and
the Windows exclusion. The [15 December retry](board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026)
has its own start digest and final audit, separate from the earlier inventory stop.

### Offline handoff on Founder .425

**Software, 15 December 2026.** Starting from `73739b3`, the
[restart matrix](software-validation.md#complete-two-revision-restart-matrix)
covers two equipment revisions, three operation records and both Rest
values. Two matching releases resumed. The other ten cases kept the
simulated pins low until explicit release. Later fixtures cover
[missed lookups of both records](software-validation.md#two-missed-release-lookups-on-founder-422),
[unconfirmed final release](software-validation.md#unconfirmed-final-release-on-founder-423),
[twelve interrupted restores](software-validation.md#unconfirmed-backup-writes-on-founder-424)
and [clock settings](software-validation.md#unconfirmed-clock-settings-on-founder-425).
The [lost acknowledgement browser test](software-validation.md#equipment-save-poll-order)
controls the status poll and checks that the editor sends only one POST.

The [blocked boot matrix](software-validation.md#blocked-boot-recovery-on-founder-425)
now passes all 60 two-boot cases. The 20 open-Rest Run cases from
`46d005d` are included. The other 40 cover closed Rest with Run and
both Rest values with Pause. All five first-boot faults left both
simulated outputs low through the due slot on recovery.

**Hardware still open.** A simulated HIGH counter cannot measure physical
pulse width. Flash durability, interruption timing and loaded outputs need
separate bench acceptance. If both Pause writes fail, a previous release
can survive. A permanently lost journal may be indistinguishable from
first use. Coordinated recovery across all stores remains open under
CFG-001. EEPROM stays deferred.

### Offline handoff on Founder .405

**Software, 15 December 2026.** The [equipment restart matrix](software-validation.md#equipment-change-and-release-write-boundaries)
uses fresh processes and counts simulated HIGH writes. Subsequent cases cover
[hidden releases](software-validation.md#unreadable-release-during-equipment-repair-on-founder-391),
[RTC repair](software-validation.md#rtc-repair-on-founder-396),
[Wi-Fi setup](software-validation.md#pause-during-provisioning-on-founder-397),
[sensor reconstruction](software-validation.md#named-sensor-reconstruction-on-founder-401)
and [manual time](software-validation.md#manual-time-during-restart-on-founder-403).
The .405 controller suite, all 13 browser suites and local Founder S3 build
and package checks passed. See [operator controls](software-validation.md#cancel-pending-resume-on-founder-405).

**Hardware still open.** Neither output timing during power interruption
nor persistence on physical flash is established by these tests. EEPROM
remains deferred. CFG-001 still needs coordinated recovery across stores.

### Offline handoff on Founder .389

All three PlatformIO builds, both host runners and 13 browser suites
passed offline. The final Windows Python run passed 449 tests and skipped
six. The [verification record](software-validation.md#founder-389-offline-checkpoint)
lists the artifacts and exclusions. No new physical acceptance is claimed.
Before reverting to pre-.380 firmware, review the
[shared layout storage change](history-backup.md#shared-dashboard-layout).

For PERF-003, the 10 December archive has one short status response and
three attempts without a recorded HTTP status. The logged attempts stayed
within the cadence limits. The gaps between successful responses exceeded
them. Keep the 13 December start digest separate and require matching
completed files before judging that run.

### Offline handoff on Founder .336

UI-001 (`c834f6c`) and API-001 (`c0f7ca7`) reached final acceptance using archived Board 1 evidence. MQTT-004 retains its existing two-controller Home Assistant result. The local commits below add software evidence. Physical acceptance and the separate Board 2 qualification retain their existing status.

| Roadmap scope | Local implementation and test commits |
| --- | --- |
| DIAG-001 | `6c66199`, `38e4142` |
| CORE-003, CFG-003 | `3f3ca25`, `5ffb4c0` |
| CFG-001 | `88b3c48`, `0b5155f`, `148f32c` |
| CFG-002, CORE-006 | `c04a325`, `631dd89`, `b72165c`, `670f195`, `5e6f5c1`, `bfc97a7` |
| HIST-004, HIST-005 | `6ff54e5`, `ed71d5e`, `6e0e95b`, `5bddb06` |
| SENS-001, PROF-001 | `ad038b6` |
| PERF-001 | `723642e` and the combined .336 acceptance below |
| OTA-001 | `914d02b`, `fcfd580`, `e2cb9a4`, `540f315` |
| OTA-002, SEC-004 | `3606dbb`, `86a8117`, `840d5b3`, `7c8f90a`, `47f7c1c`, `b8c2f6b` |

The .336 Founder host suite, 25 lifecycle scenarios, 17 Wi-Fi scenarios, 13 Chromium suites including compressed transport, dashboard JavaScript syntax, 19 profile tests and all three PlatformIO build variants passed. The combined Python regression run passed 120 tests. Of 56 separately run package tests, 55 passed and the Windows symlink case skipped. Downgrading after saving v2 climate settings can restore default targets or automatic sensor pairing on older firmware. Review both before releasing schedules.

### Board 2 workload qualification

**24-hour stage closed on 17 December 2026.** The owner accepted the
[15–16 December .327 retry](board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026)
after 86,400.06 s with both sensors valid in all 3,199 samples and no
restarts. Two status timeouts caused the auditor to return FAIL.
All history and snapshot reads succeeded. The earlier runs below
retain their original results.

Board 2 completed the dashboard .310 PERF-003 run in 86,400.09 s.
The three-artifact selected-series audit confirmed FAIL (exit 1). In the same
24-hour comparison window .310 completed 2,861 of 2,880 status reads versus
2,834 on .279. The full .310 log includes one additional successful endpoint
poll. Its longest status gap was 60 s (limit 45 s). All ten routes exceeded
300 s, led by live history at 689.97 s. Loop-stack reserve fell to 540 bytes
(floor 1,024). Boot, both sensors and Pause were stable in all valid samples.

Board 2 accepted .327 and passed its 35-minute pretest on 9 December.
The independent audit confirmed 79/79 status polls and 78/78 route reads,
zero truncated responses and a 2,588-byte minimum loop-stack reserve.
The largest route gap was 270.03 s. The 24-hour qualification on the same verified image and boot started
on 9 December at 09:40:37 UTC (run `board2-perf003-20261209-327`). It uses
ten routes at 27 s and alternating status encodings. **24-hour workload FAIL.**
The three final files agreed (selected-series auditor exit 1). In 86,400.06 s,
3,199 status reads succeeded and two failed, including one incomplete response.
The server report and raw replay agreed on 1,599 of 1,601 successful
identity reads and 1,600 of 1,600 successful deflate reads. The incomplete
response occurred on an identity read. Ten auditor tests passed, including
the check for incomplete per-encoding counts.
History had 1,918 successes and two failures. All 1,278 snapshots succeeded.
The largest status gaps were 54.00 s on the recorder timeline and 54.01 s
by wall clock (limit 45 s). Weekly history and selected sensor history each
reached 540.00 s (limit 300 s). Minimum loop-stack reserve passed at 2,588
bytes (floor 1,024). This paused run covered neither actuation nor longer stages.
The run does not isolate individual .327 changes.
The short status body matched the retained body-write deadline byte count in
a shared response window. Neither failed history read advanced its route's
response or send-failure counter between the adjacent status samples.
[10 December evidence](board-bringup.md#founder-327-24-hour-workload-on-10-december-2026)

### Current checkpoint and recent changes

- **CFG-001, Founder .425.** [Unconfirmed clock settings](software-validation.md#unconfirmed-clock-settings-on-founder-425) invalidates readiness after a failed acknowledgement of an applied timezone or RTC change. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .424.** [Unconfirmed backup writes](software-validation.md#unconfirmed-backup-writes-on-founder-424) blocks release of a stale in-memory assignment after an uncertain restore. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .423.** [Unconfirmed final release](software-validation.md#unconfirmed-final-release-on-founder-423) checks the saved Rest byte after a failed release write and revokes Run if Pause cannot be confirmed. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .422.** [Two missed release lookups](software-validation.md#two-missed-release-lookups-on-founder-422) keeps both gates closed to automatic restart after a missed lookup of each record. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .421.** [Shared layout and OLED lookup consistency](software-validation.md#shared-layout-and-oled-lookup-consistency-on-founder-421) protects a saved dashboard from stale revision-zero writes. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .420.** [Unavailable configuration exports](software-validation.md#unavailable-configuration-exports-on-founder-420) rejects empty exports from an inconsistent lookup and flags optional climate defaults. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .419.** [MQTT settings after missed lookups](software-validation.md#mqtt-settings-after-missed-lookups-on-founder-419) prevents false confirmation of empty input bindings. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .418.** [Stored clock and network selections](software-validation.md#stored-clock-and-network-selections-on-founder-418) blocks stale fallback after a failed settings lookup. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .417.** [Factory initialization after inconsistent lookups](software-validation.md#factory-initialization-after-inconsistent-lookups-on-founder-417) preserves saved fan policies and Wi-Fi setup keys. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CORE-003 / CFG-001, Founder .416.** [Reactivating a pump budget](software-validation.md#reactivating-a-pump-budget-on-founder-416) preserves existing reservations through a missed lookup while limits are disabled. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CORE-003 / CFG-001, Founder .415.** [Pump journal presence checks](software-validation.md#pump-journal-presence-checks-on-founder-415) prevents a single missed lookup from clearing replay protection. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .414.** [Missing half of a release](software-validation.md#missing-half-of-a-release-on-founder-414) blocks configuration reconstruction behind an incomplete release. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .413.** [Fan policy repair during pending release](software-validation.md#fan-policy-repair-during-pending-release-on-founder-413) writes both Pause records even when the first one fails. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001.** [Six interrupted backup restores](software-validation.md#interrupted-equipment-and-sensor-restores) held a sensor-driven fan off through a fresh process until explicit release. Physical acceptance remains open.

- **CFG-001, Founder .412.** [Named sensor edits during Pause repair](software-validation.md#named-sensor-edits-during-pause-repair-on-founder-412) keeps drafts while blocking writes when Pause needs repair. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001 / CORE-003.** [Three fresh-process remaps](software-validation.md#remapped-pump-restart-and-daily-limit) preserve a spent daily limit across logical slot changes. Hardware confirmation is open.

- **CFG-001 / OTA-001.** [Receipt size checks](software-validation.md#bounded-configuration-receipts) now apply the release selector’s 16 KiB limit to offline capture and postflight files. Board acceptance remains open.

- **CFG-001 / OTA-001.** [Storage evidence](software-validation.md#consistent-storage-evidence-for-ota) now rejects contradictory mandatory checks in healthy status samples and update receipts. Offline tests only. Hardware acceptance remains open.

- **CFG-001, Founder .411.** [Pause after baseline readback failure](software-validation.md#pause-after-baseline-readback-failure-on-founder-411) revokes the schedule release in the same control pass as an equipment storage stop. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CORE-003 / CFG-001, Founder .410.** [Sensor cooldown chronology](software-validation.md#sensor-cooldown-chronology-on-founder-410) rejects journals with a recorded time earlier than command start. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CORE-003 / CFG-001, Founder .409.** [Timed plan baseline](software-validation.md#timed-plan-baseline-on-founder-409) blocks catch-up before plan creation when the stored date is invalid. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .408.** [Mandatory Pause with unreadable Rest](software-validation.md#mandatory-pause-with-unreadable-rest-on-founder-408) survives a second boot after a transient Rest fault. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001 / PERF-002.** [Lost save acknowledgement](software-validation.md#lost-equipment-acknowledgement-at-a-due-slot) during an active simulated pump slot left the committed revision paused. Controller tests passed. No physical timing measurement.

- **CFG-001.** [Archive and preview identity](software-validation.md#configuration-preview-target-identity) reject a zero archive fingerprint and inconsistent target snapshots. All 60 host tests passed. No physical restore was attempted.

- **CORE-003 / CFG-001, Founder .407.** [Pump journal slot consistency](software-validation.md#pump-journal-slot-consistency-on-founder-407) blocks replay when an empty slot still carries command data. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **OTA-001 / CFG-001.** [Storage evidence](software-validation.md#pause-storage-evidence-from-earlier-firmware) rejects an explicit failed Pause or application check in a saved status or receipt. 140 offline tests passed, one Windows symlink test skipped. No hardware update.

- **CFG-001, Founder .406.** The [12-case restart matrix](software-validation.md#complete-two-revision-restart-matrix) resumed only the two matching releases with Rest open. Ten cases held both simulated pins off until explicit release. Hardware interruption remains open.

- **CFG-001, Founder .406.** [Pause retry for damaged Rest storage](software-validation.md#pause-retry-for-damaged-rest-storage-on-founder-406) now covers either invalid release record. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001 / TEST-003, Founder .405.** [Pending release controls](software-validation.md#cancel-pending-resume-on-founder-405) allow operators to save Pause before maintenance. No hardware result.

- **CFG-001, Founder .404.** [Maintenance during automatic resume](software-validation.md#maintenance-during-automatic-resume-on-founder-404) blocks climate reset and OTA renaming until Pause is confirmed. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .403.** [Manual time during restart](software-validation.md#manual-time-during-restart-on-founder-403) keeps pending schedules paused. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .402.** [MQTT input restore](software-validation.md#mqtt-input-restore-on-founder-402) requires Pause without a pending schedule. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CFG-001, Founder .401.** [Named sensor reconstruction](software-validation.md#named-sensor-reconstruction-on-founder-401) cannot revive a hidden release. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **OTA-001 / TEST-004.** [ELF identity checks](software-validation.md#unavailable-elf-identity-in-saved-evidence) reject a zero fingerprint. All 75 affected host tests passed. No OTA transfer or hardware measurement was performed.

- **CORE-003 / CFG-001, Founder .400.** [Partial pump reservations](software-validation.md#partial-pump-reservations-on-founder-400) no longer refill a daily allowance. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **CORE-003 / CFG-001, Founder .399.** [Sensor cooldown](software-validation.md#sensor-cooldown-on-founder-399) survives a delayed clock after restart. Controller tests and offline S3 packaging passed. Hardware acceptance remains open.

- **TEST-001.** [Host runner cleanup](software-validation.md#windows-host-directory-cleanup) now retries transient Windows file locks in both native suites. Three cleanup tests and both host runners passed.

- **CFG-001, Founder .398.** [Repair commands](software-validation.md#repair-commands-with-unreadable-gates-on-founder-398) require readable release records. Both fault cases, the controller suite and offline S3 package passed. Physical interruption tests remain open.

- **CFG-001, Founder .397.** [Pause during provisioning](software-validation.md#pause-during-provisioning-on-founder-397) cancels a pending start. The restart fixture, controller suite and offline S3 package passed. Radio and output checks remain open.

- **CFG-001, Founder .396.** [RTC repair](software-validation.md#rtc-repair-on-founder-396) no longer releases a pending plan. Both restart paths, controller tests and offline S3 packaging passed. Hardware power-loss checks remain open.

- **TEST-004.** [Analog endpoint checks](software-validation.md#analog-worksheet-pause-consistency) reject conflicting release flags in either snapshot. All five offline worksheet tests passed. Physical measurements remain open.

- **CFG-001, Founder .395.** [Setup persistence](software-validation.md#wi-fi-setup-storage-on-founder-395) preserves a temporarily unreadable key and verifies the selected network or direct mode. Host tests and offline S3 packaging passed. Physical AP handover and power interruption remain open.

- **CFG-001, Founder .394.** [Fan policy readback](software-validation.md#fan-policy-readback-on-founder-394) now blocks a false repair success. The targeted fixture, controller suite and offline S3 package passed. Hardware interruption tests remain open.

- **OTA-001, offline release selection.** [Installed receipts](software-validation.md#pause-evidence-during-release-selection) with conflicting Pause fields now stop selection from a manifest or ZIP. The combined offline run passed 134 tests with one Windows symlink skip. No device was contacted.

- **SEC-002, offline HTTP dispatch.** [Eight operational POST routes](software-validation.md#json-dispatch-on-all-operational-post-routes) passed JSON media type and body framing checks. Climate score and history recipe also passed their exact size boundaries. Network ingress and authenticated sessions remain open.

- **SEC-001, offline route isolation.** The [Founder route fixture](software-validation.md#founder-setup-interface-route-coverage) denied all 16 GET and eight POST handlers on the simulated setup interface. Individual operator authorization and device acceptance remain open.

- **CORE-003 / CFG-001, Founder .393.** [Manual event history](software-validation.md#manual-pump-journal-consistency-on-founder-393) now rejects five contradictory ring states with valid checksums. The Founder host suite, S3 build and package verification passed. This software check did not exercise the physical pump.

- **TEST-003, browser acceptance.** The [lost-acknowledgement test](software-validation.md#equipment-save-poll-order) now observes the pending save before reconciling status. All 13 local browser suites passed. Both GitHub workflows passed at `d1eabe9`.

- **CORE-003 / CFG-001, Founder .392.** [Scheduled pump journal tests](software-validation.md#scheduled-pump-journal-consistency-on-founder-392) reproduced a repeated pulse for two inconsistent records with valid checksums. Six invalid records now block release and retain the stored evidence. The Founder host suite, S3 build and offline image and package verification passed. Physical power interruption and cutoff remain open.

- **PERF-002, offline HTTP regression.** [An interrupted compressed status write](software-validation.md#compressed-status-disconnect-on-the-host) released the workspace and the next request completed. The Founder host suite passed. Physical WLAN timing remains open.

- **PERF-001, host MQTT status.** [Exact packet and append limits](software-validation.md#mqtt-status-byte-boundaries) produced full, compact or empty results as expected in both equipment capacity fixtures. Physical heap peaks remain open.

- **SEC-004, offline image verification.** [Chip revision limits](software-validation.md#empty-founder-silicon-compatibility-range) now reject a standalone application whose only candidate is the reserved upper bound. The .391 image passed. Production trust and physical recovery remain open.

- **TEST-004, offline fixture comparison.** [Saved status pairs](software-validation.md#build-and-silicon-in-bench-snapshot-pairs) now check reported build environment and chip revision for both pump and analog evidence. Ten pump and five analog tests passed. Physical measurements remain open.

- **OTA-001, offline Pause checks.** [Status and archived receipts](software-validation.md#pause-evidence-in-ota-receipts) now reject pending schedules, active Run intent and failed Pause saves. All 59 OTA and backup tests and 15 update tests passed. No update was performed.

- **HIST-004, host archive.** [Invalid database limits](software-validation.md#recovery-from-invalid-archive-size-limits) blocked writes and backup publication while retaining read-only export. The 40 history and actuation tests passed. Controller storage and PSRAM measurements remain open.

- **CORE-003, Founder .391 host tests.** [Six cold starts](software-validation.md#pump-reservations-across-cold-starts) covered manual, scheduled and sensor-driven pumps before and after the daily budget write. No interrupted request replayed. Physical cutoff and power-loss timing remain open.

- **CFG-001, Founder .391 software.** [Transient boot read failures](software-validation.md#unreadable-release-during-equipment-repair-on-founder-391) could hide a valid release until the restart following repair. Both ordinary saves now leave NVS unchanged and require Pause. All six repairs passed in the Founder host suite, including separate Pause and the dashboard's paused save. The S3 build, embedded version and package digest passed offline checks.
  **Hardware acceptance remains open.** No physical interruption or GPIO timing was measured.

- **CFG-001, Founder .390 software.** [Equipment repair](software-validation.md#equipment-repair-before-schedule-restart-on-founder-390) previously let an old release start a restored plan. The full Founder host suite passed with missing and truncated records, an unpinned legacy release and failed Pause writes. All four repairs stayed paused through another cold start until explicit release. The S3 build and offline application and package checks passed.
  **Hardware acceptance remains open.** Power interruption and output timing still require bench evidence.

- **CFG-001, Founder .389 host regression.** [Cold starts after each write](software-validation.md#equipment-change-and-release-write-boundaries) held Pause through four intermediate states. Only the completed release resumed. A stale assignment or stale release also held Pause through a second cold start after repair.
  **Hardware acceptance remains open.** The fixture models stale storage. Physical power interruption and output timing were not tested.

- **TEST-004, saved analog status context.** The worksheet can compare two saved local endpoint snapshots with the same identity checks as pump traces. Matching zero reports leave a blank worksheet inconclusive. Five worksheet tests and nine pump trace tests passed with synthetic data. Electrical acceptance remains open.

- **PERF-002, .389 dashboard disconnect regression.** The host fixture recovered a fragmented header byte for byte, released a socket returning zero after seven payload bytes and delivered the next complete response. The 106,356-byte gzip fixture expands to the same 385,770-byte page. No WLAN timings inferred.

- **OTA-001, archived update receipts.** Both saved receipts now use the same phase/count/byte checks as status. The .310 to .327 replay also confirmed that the capture recorded valid SDK state and application acceptance. All 14 update tests and 58 status checks passed offline.

- **OTA-001, offline receipt consistency.** Nine malformed failure snapshots produced receipts before the fix. All nine are now rejected, including a zero count with a reported phase and a positive count without one. All 58 mocked OTA checks passed, including legacy phase-only status.

- **OTA-001, Founder .389 host regression.** All eleven [boot scenarios](software-validation.md#founder-ota-boot-state-matrix) passed. Five additional SDK states kept a previously released configuration paused without confirming the image. Physical rollback remains open.

- **TEST-004, offline analog worksheet.** The [meter worksheet](board-bringup.md#offline-analog-worksheet) grades each channel independently against a supplied tolerance. Four synthetic tests passed. The blank form remains INCONCLUSIVE for accuracy. Kai separately confirmed the return to off on both ports for the [functional check](board-bringup.md#founder-funktionstest-je-ausgang).

- **CFG-001 / CFG-002, display geometry.** Opt-in format 8 captures only active controller, rotation and offset, comparing these during preview and across OTA. The loopback archives passed independently and with RTC and hostname options. All 57 OTA and 13 update tests passed, including mid-capture changes and digest mismatch. The .327 receipt still matched. Display hardware and coordinated restoration remain open.

- **OTA-001 / TEST-004, preflight consistency.** A matched receipt now checks any recorded health pair and both analog setpoints independently of output duty. All 12 update tests passed. The .310 to .327 archived handoff confirms both optional checks and a slot change. These are software-reported values. Electrical validation remains separate.

- **CFG-001 / CFG-002, archived rules.** The backup verifier accepted rules without sources or signals that the dependency preview needs. All 16 device and fan variants now reject incomplete pairs, control characters or sources exceeding the 39-byte payload limit. All 55 OTA tests and the archived .310 to .327 receipt check passed.

- **TEST-004 / CORE-003, offline trace evidence.** A pair of local status files with a changed equipment revision previously yielded a counter delta. The analyzer now compares available hardware profile, equipment revision and running OTA slot and records the uptime window. All nine synthetic trace tests passed. A fixture mismatch leaves the independent electrical result intact. Physical load testing remains open.

- **SEC-002, .389 host coverage.** All eight operational POST handlers now run in the same browser origin, media type and declared-length regression. The targeted host scenario and all five route table tests passed. Framework ingress timing and individual authorization remain open.

- **CFG-001, Founder .389.** The named-sensor graph now requires readback before publishing a revision or permitting a new schedule release. A stale 3,148-byte registry previously passed the reset test as a successful write. The new simulated failure and explicit repair passed, along with the full Founder host runner and all 13 browser suites. The S3 image and package verified offline (1,862,848 application bytes, SHA-256 `33fea490352cb6a18ec3e60f6ebc0b541c733b3bd20e1f50fdbfd29f6fc39fb3`). Power interruption remains open.

- **TEST-005, reproducible .388 regression.** The [offline Python runner](software-validation.md#offline-controller-python-tests) and an independent filtered run agreed on 436 passing tests. Five Mosquitto integrations were excluded and one Windows symlink test lacked privileges. All three PlatformIO environments, both native runners, 13 browser suites and first-flash verification passed. The S3 binary retained its .388 digest.

- **CFG-001 / PERF-001, Founder .388.** An acknowledged but stale broker record used to disconnect a simulated client. MQTT broker and input configuration and dashboard saves and resets now require exact readback. The Founder runner, 25 lifecycle and 17 Wi-Fi scenarios and 13 browser suites passed. The larger combined case reached 57,878 status bytes and 4,645 compact MQTT bytes. S3 package verification passed (1,861,568 application bytes, SHA-256 `9e03e8a7187b695dd49396e5879e87f0400c4998edca67e146d354f746dcb69a`). Physical memory peaks remain open.

- **PERF-003, .327 run identity.** The [13 December handoff](board-bringup.md#verify-the-board-2-stage-handoff-from-recorder-files) now supplies a digest for the exact first two records. Using it against the completed 10 December archive rejected the mismatch before replay (exit 2). The independent older audit still returned FAIL (exit 1). All 162 soak tests passed. The newer 24-hour result remains unknown.

- **SEC-004, image segments.** Both offline verifiers accepted an invalid segment length with matching checksum and digest. They now enforce the same four-byte length rule as the pinned esptool writer on each segment. All 54 OTA tests passed, 60 package tests passed and the Windows symlink case skipped. The archived .327 image, .310 to .327 transition evidence and .387 first-flash package verified. No on-device enforcement is claimed.

- **HIST-004, offline archive.** Optional `export --max-bytes` caps staged UTF-8 data for files and pipes. Exact-size, one-byte-short, empty and multibyte cases passed in 57 history and 16 temperature tests. CLI checks passed for JSON Lines and Influx. Controller retention and physical storage remain open.

- **CFG-001, Founder .387.** Time zone, RTC policy, climate targets and source pairs, and OLED preferences now verify small records on save. Six clock scenarios, display and climate regressions and the full Founder host suite passed. The S3 build and package verified (1,861,328 application bytes, SHA-256 `b38796366c68db7b5d08aac6c7a576b20f8d1e7da6821f858009b0f3bcca05cb`). Bench persistence remains open.

- **CFG-001, Founder .386.** A simulated unreadable write previously returned success. Device assignments and first-clock plan baselines now require byte-exact readback. Seven focused scenarios and the full Founder host suite passed. The S3 build and package verified offline (1,860,464 application bytes, SHA-256 `68fe2bca994b821e93216c8b9835bd1ae981cf2cf3577de288dcc54572a65cfa`). Power interruption and on-target allocation remain open.

- **PERF-002 / PERF-003, offline recorder.** The optional .385 dashboard window preserves outcome deltas and separates observed occupancy from elapsed and step peaks. All 162 soak tests passed. Replaying both .327 archives preserved the failed 10 December verdict and the separate 13 December pretest pass and start evidence.

- **PERF-002, Founder .385.** Local status reports dashboard transfer outcomes and separate elapsed and per-step peaks. The full Founder host suite passed, including a 5,000 ms simulated timeout and a 37 us send step. The S3 application and package verified offline (1,860,624 application bytes, SHA-256 `91dea8b2084127dc023118729423dfad389e634d46cdef02e79b7d8db9144c87`). Bench measurements remain open.

- **PERF-002 / UI-013, Founder .384.** The [dashboard sender](software-validation.md#founder-dashboard-transfer) advances one of two pending responses per loop. Both host suites, five HTTP route tests and 13 browser suites passed offline. With a stalled simulated socket, the second page and status completed. The S3 build and package verified (1,860,032 application bytes, SHA-256 `d98536f557939a178ae2eb4173e8c9ff7ff5ff3689b076c472a2b4537a6392dd`). Real WLAN, heap and cutoff timing remain open.

- **CORE-003 / TEST-004, cutoff counter consistency.** Four inconsistent deadline histories previously produced a port comparison. The offline analyzer now rejects impossible peak changes and requires the global latest lag to belong to a newly expiring port. Simultaneous expirations and unchanged snapshots remain supported. Eight trace and 121 recorder tests passed. No loaded trace was captured.

- **CORE-003 / CFG-001, Founder .383.** The host controller suite covered a changed event checksum, unreadable pump budget and truncated schedule reservation immediately after a nominally successful write. All three blocked even a transient start at the simulated output. The S3 image and package verified offline (1,858,944 application bytes, SHA-256 `fd1bf920c078cf1e4413a50af5639502bfeada28467901f5887c3f6af06e5d69`). Physical timing and storage interruption remain open.

- **CFG-001, Founder .382.** Both host suites passed. [Readback checks](software-validation.md#founder-pause-and-release-write-order) held Pause on an inconsistent release intent or Rest byte. The focused test also covered a failed compensating write. The S3 application and package verified offline (1,858,512 application bytes, SHA-256 `1de6b7003993b3c2e598e02732266f459e6a4d16aef98a50720bc20ed71be00f`). Physical interruption remains open.

- **PERF-003, historical .310 comparison.** The old documented command failed with exit 2 after the 27 s qualification plan became mandatory. The digest-pinned `--historical-310` replay restores the original comparison FAIL (exit 1) without emitting a qualification. All ten route attempt gaps exceeded 300 s. The .279 and .327 completed captures retained their FAIL results. All 160 soak tests passed.

- **PERF-003, full attempt coverage.** The .327 run ending 10 December still failed. Across all 3,201 status attempts the maximum logged gap was 27.00 s elapsed and 31.94 s by wall clock. The 320 attempts for each failed history route had maximum gaps of 297.01 s (weekly) and 297.00 s (selected series). Failed reads explain the over-limit intervals between successes. The separate 13 December pretest still passed and only its qualification start was confirmed. All 159 soak tests passed.

- **OTA-001 / TEST-004, slot transition evidence.** The optional [capture receipt and slot check](history-backup.md#check-an-ota-transition-offline) matched the archived .310 preflight ZIP and JSON with the accepted .327 postflight and standalone image. The boot changed from `4d4aba78cb9722d1` to `e9062396dbfea71c` and the slot from `ota_0` to `ota_1`. Requiring a silicon observation failed as expected on these older files. The three offline suites passed 124 tests with one skip. No new board run.

- **HIST-004, SQLite reimport.** An overlapping import without sample ages previously accepted a corrupted saved age. Imports now apply the same stored-point checks as backup and export. Four corrupt ages rolled back an earlier insertion after reopening. A valid 9,999 ms age allowed retry. All 56 history and 16 temperature tests passed offline.

- **SEC-002, Founder .381 Fetch Metadata.** The Controller suite rejected foreign or inconsistent site metadata on four operational POST routes before application body access. Both host suites passed, including 25 lifecycle and 17 Wi-Fi scenarios. The Founder S3 image and package passed offline checks (1,858,320 application bytes, SHA-256 `6e11ed8bdaee4752151a8e471b61c0fcca9b7e9feb9e7bec964be6e647193b79`). Operator authorization and socket read deadlines remain open.

- **SEC-004, first-flash partition metadata.** Four internally consistent packages formerly passed with an unaligned data offset or unexpected flags on NVS, OTA data or the second application slot. All four now fail. The .378, .379 and .380 packages passed, with 60 package tests passing and one skip.

- **PERF-001, shared layout capacity.** Both combined host fixtures (zero and 13 curves) saved and returned the full 8,192-byte JSON layout using 8,206 stored bytes. One extra JSON byte and a one-byte-short reservation failed without changing simulated storage. A short response buffer returned HTTP 503, then the next GET restored the complete record. The dashboard regression scenario also passed. Target heap and fragmentation remain open.

- **OTA-001 / SEC-004, installed receipt checks.** Both catalog formats now reject a recorded silicon check without an observation, an inconsistent revision or a Boolean in place of a revision. The release selector and postflight verifier share that check. Package, OTA and update tests passed (121 passed, one skipped). This adds no board evidence.

- **CFG-001, Founder .380 shared layout.** The host suite verified migration on explicit save, one mutation at each byte position and every shorter length of the saved fixture. Damaged records blocked writes. The 52 offline OTA and backup tests passed. The S3 application (1,858,064 bytes, SHA-256 `186b8b0687421fca364ed5f5199e79f4c7021001c8b588653e4ec966796162a3`) and first-flash package verified offline. See [downgrade limits](history-backup.md#shared-dashboard-layout).

- **CFG-001, Founder .379 OLED preferences.** The controller host suite passed with simulated panel byte changes, truncated data, a failed read and a failed page save. Corrupt brightness, idle and page values used their own defaults. Legacy preferences remained readable without startup writes. The S3 build, standalone image and first-flash package passed offline checks (1,857,584 application bytes, SHA-256 `3cf229f38558ceffda4975ef8e9753c85ea8babda734377cd118e9bfa68ad0e2`). Physical persistence remains open.

- **SEC-004, offline OTA slot sizes.** The first-flash verifier previously accepted a checksummed 4,097-byte `ota_0` partition. It now rejects partial sectors in either application slot. A valid application filling exactly one 4 KiB sector passed, as did the archived .378 package pinned to the application SHA-256 above. The package suite passed 59 tests with one skip. This verifies package layout only.
- **PERF-003, .327 archive replay on 14 December.** The run ending 10 December remains FAIL. All 3,201 status attempts were logged at most 27 s apart. The 54 s gaps between successful samples include a short body (5,642 of 17,915 bytes) and a separate request without a recorded HTTP status. Weekly and sensor-series history each logged one request without a status in a 540 s gap. These three `URLError` records do not establish where the response was lost. The separate 13 December pretest passed. Only the start and first sample of its 24-hour stage were available locally, so its verdict remains open.


- **DIAG-002 / AUTO-008.** On 14 December the operator confirmed both states of the switched 5 V output and six voltage setpoints on each analog port. [Manual output measurements](board-bringup.md#manual-output-measurements-on-14-december-2026)

- **PERF-002 / MQTT-003, Founder .378.** Broker reconfiguration invokes the MQTT disconnect writer only with an established connection. In the host fixture, retained offline took 75 ms and the blocked disconnect used the remaining 25 ms across timer wrap. An offline repeat issued no disconnect. The final regression passed both native suites, all three builds, all 13 browser suites, 430 Python tests and package verification. One Windows symlink test was skipped because its required privilege was unavailable.

- **HIST-004.** The maximum measured-age selection (64 series by 120 captures) hit a real SQLite page ceiling. The transaction restored the prior point and discarded all partial series. With a larger limit it inserted 7,680 points, preserved 768 null gaps, expired the prior point once and deduplicated all 7,680 points on replay. Host-only evidence.

- **OTA-001.** Archived postflight verification independently checks an observed ESP32-S3 silicon revision against the local application's verified header. Optional strict mode requires this observation. Host fixtures covered both range endpoints, an out-of-range receipt, inconsistent reported checks, missing data and legacy compatibility.

- **CFG-001, Founder .377.** Explicit RTC policy saves now write a checked mode and complement. Legacy settings stay readable until an explicit save. All 510 possible single-byte substitutions in the new enabled record and three malformed lengths disabled RTC calendar access even with an enabled legacy flag present. Failed repair preserved the fault; a successful save recovered it. Both native runners, three firmware builds, 13 browser suites and the standalone and packaged images passed offline.

- **OTA-001 / TEST-004.** Offline update receipts report both boot sessions and can require a restart even when reinstalling the same image. Ten receipt tests passed. The archived .327 Board 2 preflight and postflight passed the strict gate for their original application and slot; this supplies no later-build qualification.

- **HIST-004.** Multi-source measured-age pulls reject a wall-clock collision across shifted capture windows. A fixture repeated one epoch at two distinct uptimes, unique within each individual response. The transaction preserved the archive.

- **MQTT-003 / PERF-002, Founder .376.** A host reproduction showed that a failed retained offline publish during broker reconfiguration still sent a clean disconnect, suppressing the old broker's Will. Reconfiguration now closes the socket on failure and shares one write allowance on success. Native tests exercised both paths and reconnect. All three firmware builds, 13 browser suites, the standalone image and first-flash package passed offline.

- **CORE-003 / TEST-004.** The saved-trace analyzer derives water-stop delay only for one complete pulse within the sampling-gap limit. Synthetic traces retain the independent visual interval with an incomplete or undersampled waveform. No physical timing was measured.

- **HIST-004 / SENS-001.** The host archive pulls measured ages for up to 64 exact sensor series in one transaction. A two-source test kept A's missing value and age null while B retained its own value, unit, age and timestamp across shifted windows. Identity changes, inconsistent shared timestamps and late failures left the archive unchanged. All 36 history tests passed.

- **OTA-001.** Interrupted-transfer postflight can match a verified local candidate to the declared size of one new partial transfer in the preflight boot session. The local digest identifies the candidate only. Hardware interruption and recovery remain open.

- **OTA-001.** Opt-in USB serial progress reports written and declared bytes during the blocking ArduinoOTA transfer. Native callback tests covered repeated progress, bad totals, disconnected USB, a full transmit buffer, interruption, completion and the default-off state. All three firmware builds and the .375 first-flash package passed. Supervised transfer and physical recovery remain open.

- **CFG-001 / MQTT-003.** Saved broker settings now have a checksum covering endpoint, credentials and optional CA. All 336 plaintext and 354 TLS fixture byte mutations disabled MQTT and preserved the stored evidence. Legacy records loaded in place and migrated only after a successful save. Full native suite, .374 build and first-flash package passed.

- **PERF-001 / HIST-004.** Daily, weekly and monthly aggregate responses now size the initial reservation using the retained empty bucket count. The 720-bucket monthly fixture retained one valid bucket and 719 explicit gaps in 93,606 bytes with a 100,993-byte reservation under a 102 KiB ceiling. Dense and exhausted responses, Founder native tests, .373 build and first-flash verification passed.

- **PERF-002 / MQTT-003.** MQTT session subscriptions and retained online publication now share the loop pass write allowance with command replies. Under simulated backpressure across clock wrap, a 75 ms subscription left 25 ms for the availability write. The session closed at 100 ms and reconnected on retry. Native tests, Founder .372 build and first-flash verification passed. Physical loop latency remains open.

- **PERF-001.** Live history sizes the initial JSON reservation from retained finite samples and explicit gaps. A 64-series fixture with 57 sparse probes previously returned 503 under a 70 KiB allocation ceiling. Build .371 returned all 120 captures in 54,710 bytes with a 62,727-byte reservation. Dense and exhausted cases, Founder native suite and packaged image passed.

- **CFG-003.** System diagnostics now offers a confirmed factory reset for each individual fan with an unreadable policy. Cancellation issued zero commands, confirmation issued one boot-bound command, and the control disappeared after recovery. Founder native checks, all 13 browser suites, build .370 and its first-flash package passed.

- **SEC-004 / OTA-001.** First-flash verification now requires overlapping ESP32-S3 revision ranges for bootloader and application. An optional observed revision checks both binaries. Tests covered overlap boundaries and disjoint images. The package suite ran 60 cases, with 59 passing and one Windows symlink case skipped.

- **CFG-001.** New fan policy writes carry a versioned checksum. Existing version 1 records load without a write and migrate on successful save. Native tests rejected all 268 individual byte mutations, truncated checked data and invalid legacy modes, and retained the old record on failed migration. All three firmware builds and the Founder .369 image/package passed.

- **HIST-004.** Host SQLite backup validation now streams every retained point through the same identity, provenance and measurement checks as export. Five logically invalid rows passed SQLite structural checks and were refused before publication. Expired rows were removed from the copy, with the source intact. All 35 archive and history tests passed.

- **CFG-002.** Version 7 host configuration backups optionally capture the saved OTA hostname prefix, including an empty factory prefix or a change pending restart. Capture, preview and postflight validate the saved setting independently from the active hostname. The 50 OTA/backup and nine postflight tests passed.

- **CFG-001.** Unreadable fan policy records now remain available for diagnosis and hold Founder release. Missing defaults must persist successfully. The local boot-bound repair saves Pause before restoring just the affected fan. Native storage failure injection and command guards, three firmware builds and the .368 first-flash verification passed.

- **OTA-001.** The postflight application check now verifies the ESP32-S3 silicon revision at each status checkpoint against the same locally verified image. Malformed revision ranges fail before status access. Legacy status without a silicon revision leaves this check unclaimed. The 50 OTA/backup tests passed, with 58 package tests passing and one Windows symlink case skipped.

- **TEST-004 / CORE-003.** The offline pump trace worksheet now correlates local before/after status counters for the selected digital port across one board, firmware, ELF and boot. The report separates other ports and missing or inconsistent evidence from the electrical verdict. Six trace tests passed using synthetic inputs. These results describe the analyzer only.

- **SENS-004.** The SCD4x reference picker now exposes cached temperature and humidity alongside CO2 for the same serial. Native tests compare sample values, age and timestamp with exact-source reads and verify no additional bus polling. All 13 browser suites passed, including independent corrections for three channels. Founder S3 image and first-flash package verified. Meter comparison remains open.

- **CFG-001 / CORE-003.** Fan mode changes now persist before activating a new demand. An explicit stop still takes effect immediately on a failed write and reports the storage error. Production fan policy failure injection, Founder native tests, 13 browser suites and all three firmware builds passed. No electrical output was exercised.

- **CFG-001, Founder .365.** With a valid schedule release, a corrupt Pause byte previously allowed resumed drive in the host simulation. Boot now accepts only a recorded zero as a release. Values 2, 255 and a wrong length held Pause, preserved the record, rejected release and recovered after an explicit successful Pause save. Both host runners, all three firmware builds, the standalone image and first-flash package passed offline.

- **CFG-003, Founder .364.** The local settings page can reset just the two climate targets in Pause. The native test checked boot and target guards, write failure, unchanged neighboring records and reload. Browser cancellation sent zero commands and confirmation sent one. Native tests, the S3 build and image and package verification passed.

- **PERF-003, offline stage handoff.** The auditor can verify the qualification start and first status sample after replaying a passed pretest. The 13 December saved records matched the .327 image, board, boot, slot, revision and ten-route plan. All 16 auditor tests passed, including incomplete records and changed identities. The 24-hour verdict remains open.

- **OTA-001, Founder .363.** Local OTA receipts retain the SDK’s full ESP32-S3 chip revision. Release selection from a manifest or ZIP checks the image header against that observation. Native status, 49 receipt tests, legacy and extended revision boundaries, S3 build and first-flash verification passed offline. On-device rejection and rollback remain open.

- **UI-003, Founder .362.** The overview editor and schema 2 profile presets support a memory widget for free internal heap and PSRAM. Desktop and mobile browser tests covered zero bytes, missing readings, hiding and sharing the existing System renderer. The native Founder suite, 13 browser suites and the S3 image and package passed offline.

- **PERF-001, Founder .361.** Daily, weekly and monthly history catalogs serialize one metadata row at a time. The native full-capacity test read all three catalogs with 57 sensor probes and seven output series. The Founder suite, S3 build and standalone image verification passed. Physical heap and fragmentation measurements remain open.

- **CFG-002, RTC backup scope.** Version 6 configuration archives optionally capture the RTC calendar enable setting and compare it during preview and OTA postflight. Both flag values, missing or invalid evidence and combinations with earlier scopes passed offline (48 OTA/backup tests and eight postflight tests).

- **HIST-004, host archive.** SQLite backup now checks the saved page budget before copying and uses the same committed snapshot through the copy. A concurrent WAL writer committed a new retention setting while the backup retained the old one. An over-budget archive stopped before page copying. All 34 archive and history tests passed.

- **CFG-001, Founder .360.** Invalid stored RTC enable values block clock settings readiness and calendar access until an explicit successful save. Native tests covered two invalid byte values, a wrong length, failed repair and reload. The Founder host suite, S3 build, standalone image and first-flash verification passed offline.

- **SENS-001, software tested.** With the temperature rule bound to SHT4x channel 1 and channel 0 fresh at 26 °C, the simulated requests were 100%, 17% (configured fallback), then 100%. Channel 1 history retained 30 °C, null, then 30 °C. Channel 0 stayed at 26 °C. Both valid channel 1 frames retained the 123 ms measurement age. The diagnostic dashboard showed the bound source as stale and displayed its value again on recovery. Physical I²C loss and timing remain open.

- **OTA-001, Founder .359.** Local System diagnostics show the last failed transfer’s written and declared bytes. The browser covered zero, partial and full writes, missing fields and inconsistent counts. The native Founder suite and all 13 browser suites passed, including compressed dashboard delivery. The standalone application and first-flash package passed offline verification. Live progress, physical interruption and rollback remain open.

- **PERF-003, authorized Board 2 run.** The 35-minute comparison started on 13 December 2026 at 19:08:35 UTC on verified .327, slot ota_1, healthy in Pause, revision 0, with both commissioned sensors and zero output setpoints. Fresh status confirmed boot `e9062396dbfea71c`. Bench run `perf003-20261213t190801` uses recorder/auditor commit `c9a1594`. The detached runner audits the pretest before starting the authorized 24-hour stage and audits the final artifacts. The saved pretest result and audit agreed on PASS at 19:43:35 UTC (79 status reads, 48 history reads and 30 snapshots, zero failures). The separate qualification log starts at 19:43:36 UTC with a planned 86,400 s and a first sample on the same boot and ELF. The final result was BLOCKED after 80,406 s. These records apply only to .327.

- **PERF-003, .327 status write evidence.** The offline gap audit now includes the firmware's recorded write details if exactly one new same-boot send failure brackets the attempt. In the 54.01 s wall-clock gap the response counter advanced by three and the failure counter by one. The firmware reported a body deadline at 5,642 of 17,915 bytes, exactly the client's byte counts. The shared window prevents unique request attribution. All 15 auditor tests passed and the original capture still returned exit 1.

- **PERF-003, matched recorder windows.** The archived .327 pretest and first 2,100 seconds of the failed 24-hour capture used the same pinned image, equipment and ten-route workload. Each half-open window contained 78 successful status samples and zero status errors. Maximum wall gaps were 27.02 s (pretest) and 27.11 s (24-hour prefix). The ten comparison tests passed. The complete 24-hour verdict remains FAIL.

- **CFG-001 / NET-002, hostname receipt.** The optional .358 post-boot OTA check verifies the commissioned label against the saved prefix, MAC suffix, active status and prefix health. Defaults and custom names passed. Pending renames, damaged records, wrong board suffixes and missing evidence were rejected. All 48 offline OTA checker tests passed. LAN discovery remains open.

- **SENS-006, rule demand arbitration.** New running captures retain whether the pinned priority won, its requested percent and the equipment demand. The optional selected-recovery check rejected a competing winner at each position in a primary/fallback/fallback/primary sequence and missing arbitration evidence. All 14 recorder tests passed. Native Founder status replay showed 50%, 100%, 100%, 50%, 0% (quorum loss), then 50%. A second native fixture paired the assigned policy with an independent exact-source rule on the same fan. The exact-source rule continued to request 100%; the assigned rule requested 50%, 100% and 50% across failover and return. The winner changed twice while total demand stayed at 100%. Physical acceptance is open.

- **SENS-006, running decision timing.** Replay brackets fallback and return with the controller's evaluation ticks. An unordered or indistinguishable evaluation can no longer establish a recovery. Wraparound, equal and backwards ticks, the 13 recorder tests and the saved native running-rule trace passed offline. Physical disconnect and return timing remain open.

- **PERF-003, interrupted body reads.** A simulated timeout after three HTTP body bytes used to discard the byte count. Status and history now preserve the read phase, delivered bytes and advertised length when known. Four interrupted-read cases, the 121 recorder tests and 14 auditor tests passed. Replaying the original .327 artifacts still returned FAIL. Its two uncoded history attempts have no historical evidence of a body read.

- **CORE-003, Board 1 preparation.** Five offline tests covered electrical width at either polarity, uncertainty and missing edges, retriggering, synchronized water-stop bounds, and HTTP/MQTT events during a simulated pulse. The worksheet accepts saved scope and traffic captures. The branch CI workflow runs the simulated trace tests. These simulations establish no physical readings.

- **HIST-004 and HIST-005, host archive.** A standalone SQLite backup copies committed history during a writer transaction, expires old records in the copy and checks integrity before publication. Offline tests recovered sample age and boot identity, excluded an uncommitted write, removed expired data, and kept the source intact. File collisions and corrupt retention settings stopped publication.
- **PERF-003, ten-route plan.** The 24-hour selected-series audit now checks the original 27 s workload cadence, route-gap plan and equipment digest just as the pretest and long stages do. All ten-route stages check that the two commissioned sensors and zero analog setpoints were required during capture. Altered plans were rejected before replay, and the archived .327 result remained FAIL with agreeing artifacts.
- **CFG-001 and NET-002, Founder .358.** A checked hostname record detects a change from one valid prefix to another. Native recovery preserved damaged bytes at boot, retained valid legacy names, upgraded on explicit save and advertised the saved name through the OTA adapter. The local status flag, browser fault message and Founder S3 build passed offline.
- **CFG-002, Founder .357.** Verified archive v5 and the browser export the same scoped MQTT binding file. Local restore checks Core, boot, Pause and expected bindings before replacing the list. Archive preview identifies the slot, priority, source order and expected signal for primary and reserve MQTT references. All 47 OTA/backup tests, the native restore, browser workflow and S3 build passed offline.
- **SENS-006, Founder .356.** The history preview and rule wizard can now replay one assigned policy by priority, exposing the selected source, reason and primary quality per retained frame. Native draft checks rejected missing assignments and use outside replay. Missing, fallback and recovered frames, the browser workflow and the S3 build passed offline.
- **PERF-001, Founder .355.** Retained automation replay indexes only distinct available series using byte-sized slots. The Xtensa function entry reserves 896 bytes in .355 versus 1,408 in .354. A six-rule simulation with eight candidate sources per rule checked fallback, missing history, repeated bindings, separate quantities and uptime wrap. The S3 build passed. This compiler-frame comparison leaves runtime stack qualification open.
- **PERF-001 and SENS-006, Founder .354.** Rules on the same device now share identical validated, immutable source tables. A six-rule fan fixture with eight ordered sources retained four tables. Changes in quorum, spread or source order each retained a distinct table. Both local status routes returned all six policies after a simulated reload. Founder S3 built offline.
- **OTA-001, Founder .353.** Local status and the OTA checker retain the last failed transfer’s written and declared byte counts. Native callbacks covered connect before writing, interrupted receive, failed finalization and clearing older evidence. The receipt checker distinguished partial, zero and complete writes; Founder S3 built offline. Physical interruption and rollback remain open.
- **PERF-003, offline gap audit.** `--explain-gaps` reproduced the .327 FAIL with one recorded failure in each widest over-limit window. Status was short by 12,273 bytes and the same-boot send-failure count rose by one. Neither history failure had a recorded HTTP status or a change in the bracketed route counters. Transport cause remains unknown. [Reproduction](board-bringup.md#founder-327-24-hour-workload-on-10-december-2026).
- **CORE-003 and PERF-002, Founder .352.** Local status and the diagnostics download identify each expired digital port and its timer lag. A delayed simulated interrupt expired two ports at 3,000 and 2,000 µs late in one tick. A stalled control acknowledgement produced one expiry on the commissioned simulated port. The diagnostics browser check and Founder S3 build passed. The [Board 1 worksheet](board-bringup.md#board-1-worksheet-for-core-003-and-analog-outputs) records optional electrical and flow measurements.
- **SENS-006, offline recorder.** A read-only [running-rule capture](virtual-sensors.md#recording-physical-failover) pins the slot, rule priority, assigned policy and equipment revision. Replay of native Founder status observed primary, fallback, return and quorum loss, then rejected a changed policy. All 13 recorder tests passed. Physical failover remains open.
- **PERF-001 and SENS-006, Founder .351.** On failure to allocate an assigned rule policy, the equipment parser rejects the configuration. A simulated allocation failure preserved the previous equipment export and a retry succeeded. The Founder S3 image built offline. Physical memory margins remain open.
- **CFG-002 and OTA-001, offline tools.** An optional manifest v5 scope captures external MQTT input IDs and signals. A loopback capture, archive verification, preview and simulated postflight checked changed, missing and empty assignments. Telemetry changes do not change the binding digest. See [configuration backup](history-backup.md).
- **NET-002 and SENS-006, Founder .350.** A local operator in Pause can save an OTA hostname prefix for the next boot. The MAC suffix keeps two simulated units distinct. Rule diagnostics and event history identify the selected source and switch reason. Native hostname checks, diagnostics and event browser checks, and the Founder S3 build passed offline. Physical naming and failover checks remain open.
- **CFG-001, Founder .349.** New MQTT input binding records carry a checksum over the stored binding list. A simulated cold load rejected a syntactically valid changed source ID, preserved a legacy v1 list without a boot write, and upgraded it on an explicit change. The simulated external-input scenario and the Founder S3 build passed. The portable equipment release fingerprint still uses the same byte-wise checksum.

- **VS-004, Founder .348.** Read-only history recipes now provide minimum, maximum, arithmetic mean and population standard deviation over three or five consecutive captures. The host HTTP preview and independent offline evaluator agreed on 262 requests. Six offline recipe tests passed, including missing samples, gaps, negative values, zero and uptime wrap. The Founder S3 build passed. On-target timing and memory measurements remain open. [Recipe semantics](api.md#current-founder-esp32-s3-api)

- **CFG-001 / CFG-002, Founder .347.** Equipment with a source policy now saves and exports schema 8. An older reader limited to schema 7 rejects that configuration before applying a primary-only rule. Existing single-source configurations retain their previous schema. Offline archive validation accepts both new exports and the earlier .345/.346 policy shape, and validates the nested source order, type and bounds. The S3 build, simulated policy export, three archive tests and browser backup workflow passed. Hardware restore remains open.

- **SENS-001 / SENS-006, Founder .346.** Each running rule decision, live diagnostic snapshot, preview and event observation now evaluates all its input ages at one monotonic timestamp. Previously each source read could advance the clock and turn a true 2,000 ms difference into an apparent skew violation. A host fixture exercised the exact boundary across uptime wrap with a ticking clock. The running fan policy, preview and override diagnostic scenarios passed. The S3 application built and its version and image were verified offline (SHA-256 `1ab1b173a7cea113b019b85cbbd8856b53422587d3074505439539f01124ca9c`). Physical timing remains open.

- **PERF-003.** The offline auditor can check a completed 72-hour, seven-day or 30-day stage. It requires the ten-route profile at 27 s, a pinned equipment digest, alternating status encodings and the exact planned duration, and passes that same duration to the recorder's acceptance checks. All twelve auditor tests passed. The original .327 24-hour capture supplied as a 72-hour run was rejected before qualification (exit 2). No long-stage capture was started.

- **PERF-003.** Replay of the original .327 files again returned exit 1.
  All three maximum gaps contain failed attempts. The short status body had
  a matching firmware write-deadline byte count; the two history routes
  showed no response-counter increment. The underlying cause of three URL
  errors remains unknown. New captures preserve a received HTTP status on
  status-body failures. 120 recorder and 11 auditor tests passed.
  [Board 2 pretest and Board 1 worksheet](board-bringup.md#board-2-recorder-comparison-prepared-on-13-december)

- **SENS-006, Founder .345.** A simulated running fan requested 50% on the
  primary, 100% on the explicitly assigned reserve after primary expiry, and
  0% with neither usable or quorum unmet. Recovery restored 50%. The host
  checked selection diagnostics, a single fallback event over repeated reads,
  equipment export, preview and the existing single-source override scenario.
  The automation browser test passed explicit assignment, reload and removal.
  The Founder S3 target built offline with `pio run -e grova_founder_s3`.
  `python tools/firmware_image.py .pio/build/grova_founder_s3/firmware.bin --require-embedded-version`
  verified the 1,832,496-byte image (SHA-256
  `e01f99fc576efb9e06400436c0173a36be03c07b63707931e3ea3b86480b8e3c`).
  Physical disconnect/reconnect acceptance remains open.
  [Rule assignment and diagnostics](virtual-sensors.md#assigning-a-source-policy-to-a-running-rule)

- **OTA-002 · .344 package handoff.** Clean-checkout assembly from the
  existing S3 components reproduced the factory image from all three saved
  .344 packages. The independently hashed application matched each package
  and the selected beta ZIP. The build ELF matched the embedded fingerprint.
  Physical installation and recovery remain open. [Hashes and scope](software-validation.md#pinning-the-selected-distribution-application)

- **INS-007 · matching recorded clocks.** The original and later Board 1
  histories agreed on wall time for all 109 shared SHT4x captures and 110
  shared SCD41 captures. Replay rejects a changed time or a timestamp
  present in only one copy. Two undated copies can still be compared by
  uptime. All 50 forecast, archive and history-pattern tests passed.

- **PERF-003 · planned qualification stage.** The 24-hour auditor now
  checks the declared run duration and, for selected-series runs, the
  alternating status encoding. The saved .327 pretest supplied as a
  24-hour run produced exit 2. Replaying the .279, .310 and .327 full runs
  produced their established FAIL verdicts (exit 1). All 11 auditor tests
  passed. The longer qualification stages remain open.

- **TEST-005 · integrated offline regression at `f50efa7`.** Python
  discovery ran 392 tests. 391 passed and Windows skipped one package test
  because the process could not create symbolic links. The Founder C++ host
  suite passed, including read-only restore preflight while operating.
  The legacy host passed 25 lifecycle and 17 Wi-Fi scenarios. All 13
  Chromium suites passed with the dashboard and blank status generated by
  that Founder host build. These runs used simulated hardware.

- **CFG-002 · second fan port over loopback HTTP.** The archive CLI
  identified the missing named sensor in a rule on the second fan port
  and exited 1 with a valid archive. After simulated registry recovery
  it exited 0 using the target boot, sensor revision 5 and equipment
  revision 7. The recorded HTTP traffic contained only status and registry
  reads and scope previews. The ZIP retained its original bytes. All 44
  checker and backup tests passed. Physical recovery remains open.

- **INS-008 · variable-load capture timing.** Across uptime rollover, a
  30,000 ms meter window qualified and a 29,999 ms window was rejected for
  calibration, estimation and independent comparison. All 19 usage tests
  passed. Physical power and flow meter comparisons remain open.

- **AI-002 · reviewed reference after evidence changes.** A new archive
  reading changed a previously accepted proposal. Offline preview showed
  the new proposal separately from the accepted 20 °C receipt. After
  retention removed training days it reported insufficient coverage and
  preserved that receipt. All nine baseline and review tests passed.
  Installation validation remains open.

- **HIST-005 · archived measurement integrity.** JSON Lines and Influx
  export now check retained values and timestamps before publishing any
  selected rows. Regression tests rejected text and out-of-range readings
  and invalid uptimes, including a missing reading. The saved Board 1 SHT4x
  archive exported 120 temperature points at its recorded end time. All 31
  actuation and archive tests passed. Controller storage qualification remains open.

- **INS-007 · forecast input coverage.** Replay confirmed ten readings in
  each saved Board 1 five-minute forecast window. The observed errors were
  −0.0274 °C (SHT4x) and −0.0522 °C (SCD41). All six replay tests passed,
  including rejection of missing input values, inconsistent counts and a
  45,001 ms gap. The two same-room observations give no general accuracy bound.

- **SENS-006 · slow recovery responses.** Offline replay at a five-second
  cadence counted a recovery whose observation window spanned ten seconds.
  A completion one millisecond later broke continuity. The returned primary
  still counted and served as the baseline for the next recovery. All 12
  recorder tests passed. Physical disconnect/reconnect timing remains open.

- **CFG-002 / TEST-005 · backup receipt identity.** Offline verification
  accepted Board 2's version 1 archive from .279 and Board 1's version 3
  archive from .325. The .325 archive matched its capture receipt. Pairing
  that receipt with the Board 2 archive reported the Core mismatch before
  differences in boot or revisions. All 43 backup and OTA checker tests
  passed. Full controller Python discovery at `c2ac532` passed 385 of 386
  tests, with one Windows symlink test skipped for lack of permission.
  Recovery on two physical boards remains open.

- **HUB-006 · repeated observations.** A private event ID lets the local
  journal count one observation across concurrent submissions and retries.
  CLI tests cover a conflicting attachment, retry after closure and a separate
  manual entry at the same time. Independent pilot observations remain open.

- INS-006 offline opening replay now checks whether the CO2 readings bracket
  the measured dark-to-bright transition. Regression coverage includes cached
  values on either side, incomplete ages, uptime wrap and mismatched boot.
  Physical confirmation of enclosure openings remains open.

- **INS-006 · measured humidity after a pump command.** The offline watering analysis can use an identified humidity export to distinguish measurement time from capture time. A cached reading at the first off command moved the assessment to the next two readings. A competing output change in that extended interval suppressed the hypothesis. Eleven pattern and 30 actuation/archive tests passed. Independent physical observations of watering remain open.

- **INS-005 · units and capture spacing.** The offline actuator comparison now requires percentage units for the selected and competing ports. A synthetic capture interval of 29,999 ms suppressed the comparison; the 30,000 ms boundary passed across uptime wrap. All 30 archive and actuation-history tests passed. Physical correlation remains open.

- **CFG-002 · partial sensor recovery.** A verified ZIP referenced two missing sensors. After one definition was supplied in the simulated installed registry, the new preview reported only the remaining source and kept equipment blocked at revision 8. A concurrent equipment revision change invalidated the result. Once both sources were present, a fresh preview succeeded at sensor revision 7 and equipment revision 8. The CLI used only status, registry and preview calls. All 43 checker and backup tests passed. Two-board recovery remains open.

- **INS-008 / TEST-005 · digital usage input and offline regression.** The estimator now uses the recorder's JSON reader for both status files. Duplicate boot or counter fields and non-finite numbers caused exit 1 before the existing ledger changed. All 18 usage tests passed. Full Python discovery ran 381 tests: 380 passed and Windows skipped the package symlink test because the process lacked link creation privileges. Physical meter qualification remains open.

- **PERF-003 · timing of the widest gaps.** Replaying .327 located the widest status gap from 34,749 to 34,803 elapsed seconds. The independent wall-clock endpoints were 34,749.055428 and 34,803.062099 seconds after start. Weekly history had its 540-second gap at 23,814.06–24,354.06 seconds and the selected series at 82,809.06–83,349.06. All 119 recorder and nine auditor tests passed. These are intervals between successful reads; the physical cause remains open.

- **INS-008 · coverage of digital usage windows.** The host ledger reports uncovered uptime between windows within each boot. A 100-second gap fell to zero after the bridge was imported. Two simultaneous overlapping writers committed exactly one window and retrying it preserved the totals. All 17 usage tests passed. Physical load and meter validation remain open.

- **AI-001 · daily reference comparison.** Replay identifies the actual training blocks and compares the seven-day reference with the preceding day's mean on identical eligible days. In a synthetic warming series with one missing day, two paired blocks gave mean absolute errors of 5.5 °C and 2 °C respectively. The saved Board 1 block had 60 observed slots but zero qualifying training days. All nine baseline and review tests passed. Representative multi-day measurements remain open.

- **INS-007 · shared capture sequence.** Forecast replay now compares the retained sequence ending at the forecast origin, including all timestamps, values and ages. Tests rejected an interior omission and a one-millisecond timestamp change. All five tests passed. The saved Board 1 histories matched across 109 SHT4x and 110 SCD41 captures, reproducing errors of −0.0274 °C and −0.0522 °C in that room.

- **INS-008 · variation across calibration windows.** The offline holdout report shows the training duration, meter total and observed range of rates at each command setting. Two synthetic full-command windows measured 30 W and 75 W. Their total of 1.5 Wh over 90 seconds gave a fitted 60 W. Sixteen usage tests passed, including flow units and holdout isolation. Physical meter qualification remains open.

- **PERF-003 · client failures by route.** The .327 audit matched two failed status reads, one weekly history read and one selected-series read. All four lacked a recorded HTTP status code. No HTTP 503 was recorded. The original transport cause remains unknown for the three URL errors. Nine auditor tests passed, including partial route evidence and historical reports without route counters.

- **CFG-002 · match ZIP to capture receipt.** The saved Board 1 version 3 archive matched its original .325 preflight receipt. The later .336 postflight receipt failed at the boot ID. Both local verification and preview accept the original receipt; mismatched metadata stops preview before contacting the controller. All 43 checker and configuration tests passed. Two-board hardware recovery remains open.

- **OTA-002 · application identity in saved receipts.** Offline selection reproduced the Board 1 .336 application digest and identified the .344 beta ZIP as an upgrade. Plain catalog and ZIP tests rejected different bytes with the same embedded version and ELF when the receipt included the application digest. Older receipts still use the version and ELF. Of 58 package tests, 57 passed and the Windows symlink test skipped. Physical installation and production trust remain open.

- **HIST-005 · stored point identity.** Both export formats rejected incomplete or malformed Core/boot pairs, including on a null reading. Reimport rolled back an earlier insertion in the same transaction. Both exports retained the correct identity on all 120 points in the saved Board 1 archive. All 28 archive and actuation-history tests passed. Controller-side persistence remains open.

- **SENS-006 · request timing during failover.** New captures retain host completion times for successful and failed preview attempts. A delayed-response fixture bounded the observed switch to fallback between 0 and 9.9 seconds and recovery between 5 and 14 seconds. Eleven recorder tests passed, including loopback capture and older start-only records. Physical switching latency remains open.

- **HIST-005 · atomic archive export to a host file.** JSON Lines and InfluxDB file exports matched the previous stdout results. A host process exited after writing a complete staged point and before publishing it. The prior destination survived and a retry published the staged bytes. Simulated flush and replacement failures preserved the old result. All 27 tests passed. Controller flash wear and power-loss behaviour remain open.

- **PERF-003 · incomplete responses.** The audit now reports the byte measurements present in both the saved report and the raw replay. The .327 status response contained 5,642 of 17,915 advertised bytes. The eight auditor tests include older reports with only a shortfall and multiple short reads whose individual advertised sizes cannot be recovered from extrema.

- **PERF-003 · completion receipt time.** The .327 raw capture finished at 10:40:37.706467 Swiss time and its result was dated 10:40:41.329735. Replaying the original three files returned exit 1. Substituting a result dated before the raw finish returned exit 2 with no qualification. Seven auditor tests passed, including equal instants in different time zones and legacy results without a timestamp. Physical workload qualification remains open.

- **CFG-002 · damaged ZIP member.** Local verification and restore preview both exited with code 1 and named the damaged compressed manifest. The preview made zero controller requests and the archive bytes stayed unchanged. All 42 OTA checker and configuration backup tests passed. Same-Core hardware recovery remains open.

- **TEST-005 · offline regression at `a6d14a3`.** Python discovery ran 369 controller tests. 368 passed; Windows skipped the package symbolic-link fixture because the process lacked the link creation privilege. Recounting the 116 distinct matrix IDs reproduced the status table above. Replaying the original three .327 completion files returned auditor exit 1 with matching artifacts.

- **HIST-005 · identified snapshot export.** With explicit identity inclusion, the direct SHT4x export produced 120 points from a saved Board 1 snapshot. All 115 timestamps shared with the separately saved SQLite archive had identical InfluxDB lines, including values, age, uptime and boot identity. The other five points of each export lay outside the overlap. All 25 archive and actuation-history tests passed. Controller-side persistence and interrupted flash writes remain open.

- **INS-005 · paired dashboard exports.** The offline comparison can join a full live history with an identified single-sensor measurement-age export from the same boot. A shifted fixture across uptime wrap retained three valid readings per window. Wrong controller or boot, conflicting values and skipped captures were rejected. Hardware correlation is pending.

- **INS-005 · offline comparison.** When measurement ages are present, both the capture and the sensor reading must fall in the same comparison window. The host fixture covers a cached reading on each boundary across uptime wrap, unknown age and the three-of-four coverage threshold. Legacy snapshots report capture-only timing. Physical correlation remains open.

- **INS-007 · Forecast history consistency.** Offline replay verified 109 shared SHT4x and 110 shared SCD41 captures across the saved Board 1 history pairs, checking values and measurement ages. The original five-minute errors reproduced at −0.0274 °C and −0.0522 °C. Five tests passed, including contradictory shared history and an ambiguous repeated origin tick. Both measurements come from the same prior room observation.

- **SENS-006 · Multiple reserve sources.** A six-observation replay followed the primary, first reserve, second reserve, first reserve and recovered primary. It recorded both reserve changes, suppressed a duplicate event while the second reserve stayed selected and counted one complete recovery. All ten recorder tests passed. Physical multi-sensor failover remains open.

- **SENS-006 · Reasons for selecting a fallback.** Offline replay counts the observed reason for each skipped higher-priority source. A three-source test selected the third source when the first was stale and the second had an unknown measurement time. An intervening timeout added no source diagnosis. Nine recorder tests passed, including rejection of contradictory exact ages and values. Physical failover remains open.

- **SENS-006 · Timing of observed failover and recovery.** Replay now retains the actual request-start times of the last primary, first and last fallback and recovered primary observations. Eight tests passed, including two cycles at irregular cadence, a single fallback observation, and interrupted sequences. Physical disconnect/reconnect latency remains open. [Recorder evidence](virtual-sensors.md)

- **OTA-002 · Application pin across distribution formats.** Both the .344 first-flash package and the beta channel selected from its OTA ZIP matched the independently hashed S3 application. Tests exercised plain and ZIP catalogs, an exact digest, the other channel's digest and an invalid digest. Of 58 package tests, 57 passed and the Windows symlink case skipped. The workflows now check their build outputs against the application digest. The checks were run locally. [Offline selection](software-validation.md#pinning-the-selected-distribution-application)

- **OTA-002 · Build ELF consistency.** The packager verified the independent SHA-256 of the selected .344 ELF against the application descriptor before assembling the factory image. Tests accepted matching and component-only builds and rejected a mismatched ELF in the selected build directory. The .344 factory image passed application-pinned verification. Of 57 package tests, 56 passed and one Windows symlink test skipped. Physical recovery remains open.

- **OTA-002 · First-flash application identity.** The .344 package manifest records the verified application's embedded version and ELF fingerprint. The 1,888,704-byte factory image matched the separately selected application and had SHA-256 `8473dd6d36a0007c5d36203ca49894eb0d9cd18a91e38f4421f2a5f57bc49b8e`. Packages with and without the new identity object passed offline verification. The verifier rejected mismatched identity fields. Of 57 package tests, 56 passed and the Windows symlink case skipped. Physical first-flash and recovery remain open.

- **PERF-001 / HIST-004 · History PSRAM budget in offline replay.** The reporter can check the .344 fixed budget of 1,159,176 bytes on every memory read alongside the full-allocation check. Tests covered the exact limit, an earlier snapshot one byte over, partial allocation and missing evidence. All 119 recorder tests, ten comparator tests and six auditor tests passed. The .327 log contains no memory-block reads. Physical .344 budget and fragmentation measurements remain open. [Replay options](software-validation.md#founder-fixed-history-allocation)

- **TEST-005 · Founder .344 offline checks.** Three PlatformIO builds, both host runners and 13 browser suites passed. Of 359 Python tests, 358 passed and the Windows symlink case skipped. The visibility test initially counted one extra history request. It now waits for the panel toggle handler and the resulting foreground read before measuring hidden-tab traffic. The affected suite passed three more consecutive runs. Physical qualification remains open.

- **HIST-004 / PERF-001 · Founder .344.** The 30-second capture interval bounds each hourly series count at 120. Byte counts save another 84 KiB in the S3 history allocation. The complete Founder host suite verified three full hours, a 360-value summary and uptime wrap. The S3 image verified. Physical PSRAM fragmentation and capture latency remain open. [Count bounds and target sizes](software-validation.md#founder-344-aggregate-count-bounds)

- **HIST-004 / PERF-001 · Founder .343.** Moving the aggregate series counts into their own arrays reduced measured S3 history PSRAM requests from 1,417,224 to 1,245,192 bytes at the same retention and precision. The Founder host suite, aligned and reversed capture benchmarks, S3 build and image check passed. Physical fragmentation and capture latency remain open. [Target allocation sizes](software-validation.md#founder-343-aggregate-history-storage)

- **HIST-005 · Multi-series SQLite export.** With 32 series and 1,000 timestamps each, selecting 16 series across 800 timestamps produced 12,800 byte-identical JSON Lines records. The export used approximately 473,800 SQLite VM instructions versus 1,792,200 before (SQLite 3.50.4, sampled every 100 instructions). Tests checked requested order, duplicate and absent selections, boot and time filters, null values and identical SQLite file contents after export. All 22 actuation/history and eight temperature-baseline tests passed. This measures host database work.

- **HIST-004 / HIST-005 · Interrupted retention change.** A host process stopped after a version 3 SQLite archive gained a page budget and expired one point, before commit. Reopening passed SQLite integrity checking and recovered the original schema, two-day retention and all 11 samples. Retrying applied the one-day retention and ceiling together. All 21 actuation/history tests passed. Physical storage power-loss and wear checks remain open.

- **PERF-003 · Firmware counters around failed workload reads.** The offline reporter grouped .327's two failed history reads into one same-boot window per route. Neither window showed an additional firmware response or send failure. The cause of the client errors remains open. All 118 recorder tests, ten comparator tests and six auditor tests passed. The selected-series auditor reproduced the 24-hour FAIL. [Counter evidence and limits](board-bringup.md#founder-327-24-hour-workload-on-10-december-2026)

- **PERF-003 · Selected history series in elapsed-window comparisons.** The comparator reports the source and signal selected by each recorder. The first 2,100 seconds of the .327 pretest and the 24-hour recording both selected `SHT4x@ch3/0x44` temperature and had 78 successful status reads, zero status errors and a 27 s maximum elapsed status gap. The full 24-hour qualification failed. All ten comparator tests passed, including different signals requested through the same route.

- **CFG-002 · Final status evidence.** With climate targets in the archive, the CLI rejected a null final status, a foreign Core and a different boot before interpreting the final climate settings. Each case exited 1 with an identity diagnostic and no compatibility report. All 41 archive/OTA tests passed. Four archived Board 1 and Board 2 configuration ZIPs from .252, .279, .310 and .325 verified offline. Their registries were empty, so the named-sensor recovery evidence comes from the simulated tests.

- **CFG-002 · Incomplete set of archived sensor definitions.** A valid ZIP had one missing device-rule source with an archived name and a second missing source referenced by both fans. The read-only CLI identified both once and listed only the unarchived source in its recovery instruction. The unchanged archive passed a new preview after both definitions were installed in the fixture at a new revision. All 40 archive/OTA tests passed. Physical recovery remains open.

- **TEST-005 · Founder .342 offline qualification.** Three firmware builds, both host suites and 13 browser suites passed. Of 355 Python tests, 354 passed and one required Windows symlink privileges. Image and first-flash package verification passed. Board 2 qualification still refers to the .327 evidence above. [Build and test evidence](software-validation.md#founder-342-history-recipe-storage)

- **CFG-002 · Saved dashboard layout size.** Offline ZIP verification accepted a compact 8,192-byte record at revision 9. At revision 10 the same layout grew to 8,193 bytes and was rejected, preserving the previous ZIP. All 40 archive/OTA tests passed and the archived Board 1 preflight ZIP verified. Physical restore remains open.

- **PERF-001 · Founder .342.** The bounded recipe object occupies 952 bytes on S3, down from 1,464. The recursive compiler visit frame decreased from 176 to 160 bytes. The complete host suite passed, including the 32-node/120-capture limit, allocation failure recovery and 213 HTTP/offline comparisons. Five offline recipe tests and the S3 build and image verification passed. Runtime heap and stack under load remain open. [Target measurements](software-validation.md#founder-342-history-recipe-storage)
- **TEST-005 / PERF-001 · Founder .341.** Three platform builds, both host runners, 13 browser suites, image and package verification passed. Python ran 354 cases with one Windows symlink-permission skip. The compiled S3 recipe object occupies 1,464 bytes. Peak stack and heap during physical requests remain open. [Qualification and artifact digests](software-validation.md#founder-341-offline-qualification)
- **VS-004 · Founder .341.** Schema-2 history recipes can name a trailing median of three or five readings and reuse it in other expressions. Incomplete windows, missing readings and capture gaps above 45 s yield null. The Founder HTTP and offline evaluators agreed on 213 requests, including windows across the ring boundary. Five Python recipe tests, the Founder host suite, Chromium history UI, S3 build and image verification passed. Replaying 120 archived Board 1 temperatures yielded 118 three-point and 116 five-point medians. Physical CPU and memory costs remain open. [Recipe API](api.md#history-window-summary)
- **CFG-002 · Rechecking the same native equipment backup.** The Founder host fixture exported equipment with an actual named fan-rule binding. A replacement with the same numeric sensor ID and a different source token blocked the preview. An injected storage failure during simulated sensor restore kept it blocked. After the simulated registry recovery, the identical equipment request passed with current boot and revision evidence while live measurements were still unavailable. Each preview made zero storage and driver writes and kept the operating mode. The Founder host suite and ZIP recovery regression passed. Physical two-board recovery remains open.
- **PERF-001 · Board 2 memory floors.** All 3,199 successful .327 samples carried complete memory counters. Recomputed minimum margins were 36,868 bytes for heap low-water, 65,524 for the largest heap block, 1,564 for loop stack, 2,552,907 for PSRAM low-water and 2,752,500 for the largest PSRAM block. The fixture had two valid sensors, zero configured equipment and zero automatic rules. Full-configuration fragmentation qualification remains open. [Memory evidence](board-bringup.md#board-2-memory-floors-during-the-327-workload)
- **CFG-002 · Founder .340.** An earlier rule with an unsupported quantity could mask an absent virtual sensor elsewhere in the native equipment preview. The host regression reproduced the missing diagnostic on .339. With .340, rules on the same fan and across two fans identified the absent source, with zero storage write attempts and unchanged operating mode and driver-write count. The complete Founder host suite, Chromium backup UI, 39 archive/OTA tests and the S3 build passed. Physical restoration remains open.
- **HIST-005 · Retained history export.** The SQLite archive exports selected points as local InfluxDB line protocol with its existing retention, time and identity filters. An offline replay matched 120 archived Board 1 temperature points to their JSON Lines values, timestamps, measurement ages and provenance. All 20 actuation/history and eight temperature-baseline tests passed. A disposable loopback InfluxDB 1.8.10 accepted the export twice and returned exactly 120 distinct points with matching fields. Controller-side persistent retention remains open. [Archive formats](history-backup.md#local-history-retention)
- **PERF-003 · Recorder transport diagnostics.** New recordings capture a bounded transport category when the HTTP client supplies a typed exception, including a timeout or refused connection wrapped by `URLError`. Offline replay counts these by route and leaves older unclassified errors unresolved. All 117 recorder and six auditor tests passed. The .327 replay retained its 24-hour FAIL. The new field has simulated evidence only.
- **CFG-002 · Archived virtual sensor definitions.** Offline ZIP verification now checks unique sensor names, physical input roles, comparison references and the Founder's three-definition dew-point dependency limit. Tests accepted the maximum depth and reciprocal comparison references. They rejected cycles, missing definitions, deeper chains and drying calculations without a reference. All 39 archive/OTA tests passed, and the archived Board 1 preflight ZIP for the .336 update still verified. Physical restoration remains open.
- **TEST-005 · Founder .339.** All three PlatformIO targets built. The Founder host suite, 25 V1 lifecycle and 17 Wi-Fi scenarios, all 13 browser suites, the embedded JavaScript check and the route documentation check passed. Python discovery ran 349 cases at the .339 qualification checkpoint with one Windows symlink-permission skip. The independently hashed application matched the verified first-flash package. Physical acceptance remains open. [Image digests and test scope](software-validation.md#founder-339-offline-qualification)
- **PERF-003 · Incomplete recorder runs.** The auditor reads both completion documents before opening the raw capture. Its CLI returned exit 2 and named the first missing file for each of the three missing-artifact cases. Six auditor tests passed. Offline replays retained exit 1 for the completed .310 24-hour run and exit 0 for the .327 35-minute pretest.
- **CFG-002 · Read-only preview.** The host storage adapter counts every attempted write, including a repeated write of the same bytes. Equipment, named virtual sensors and dashboard layout previews made zero write attempts in the success and rejection cases. The missing named fan-rule sensor case also kept the operating mode and driver-write count unchanged. The Founder and V1 host suites passed.
- **TEST-005 · Branch CI coverage.** The PlatformIO workflow now includes the Board 2 soak auditor, the bench update evidence verifier and the prospective temperature comparison. Their 15 offline tests passed locally. A hosted workflow run is still pending.
- **UI-013 · Founder .338.** The browser defers building System diagnostic rows when the section is closed or another view is active. Opening the section or following a warning uses the latest status sample. The simulated status update under a closed section caused zero mutations in its diagnostic rows. Controller loop latency with concurrent physical clients remains open. [Browser evidence](software-validation.md#founder-dashboard-background-polling)
- **INS-007 · Repeated temperature comparisons.** The offline verifier can compare multiple disjoint five-minute horizons for one Core and temperature source. Four host tests passed, including the CLI calculation of forecast and persistence errors and rejection of mixed sources or overlapping windows across uptime rollover. Separate replay of the two .310 Board 1 captures reproduced their signed errors. Retrospective replay of the .340 estimator over six disjoint horizons per archived source measured mean absolute errors of 0.01084 °C on SHT4x and 0.01842 °C on SCD41, versus 0.01200 and 0.01767 °C for persistence. Both sensors observed the same stable room. [Replay method and limits](software-validation.md#retrospective-replay-of-the-archived-board-1-temperatures). [Comparison procedure](software-validation.md#prospective-board-1-temperature-estimates-on-8-december-2026)
- **INS-008 · Independent meter window.** The offline curve calibration can verify a separate meter window against the fitted curve. It rejects overlap with training observations in the same boot, including uptime rollover, and requires complete command coverage on the selected Core and port. A synthetic Wh holdout produced 0.50 Wh estimated against 0.51 Wh measured. All 16 usage and calibration tests passed. A comparison with installed power or flow instrumentation remains open. [Meter workflow](history-backup.md#calibrate-a-curve-from-meter-observations)
- **PERF-003 · Offline audit summary.** The auditor reconciles history and snapshot successes and failures, body-length failures by route, both status gap measurements, route gaps and minimum loop-stack reserve. It includes failed checks with the recorder's measured values and thresholds. Five host tests passed. Replays confirmed the original verdicts for .279 and .310 (24-hour FAIL) and for the .327 35-minute pretest (PASS). The subsequent .327 full-run audit is recorded above.
- **DIAG-001 / OTA-001 · Archived Board 1 evidence.** The .336 postflight records the expected software reset, 11 tasks, free and minimum heap, and the loop-stack low-water mark in one identified S3 boot. Offline verification matched the preflight ZIP and application image. Six update-verifier tests passed. The later diagnostic comparison covers a separate .336 boot. [Measurements and receipt fingerprint](board-bringup.md#board-1-application-ota-on-9-december-2026)
- **SENS-006 · Failover evidence.** The recorder and offline replay check the returned value against the selected source observation, including zero, and verify measured spread against the recorded fresh readings. Seven host tests passed, including simulated primary/fallback transitions, rounding, blocked selections, serial replacement and interruption. Physical disconnect/reconnect qualification remains open. [Policy replay](virtual-sensors.md)
- **CFG-002 / OTA-001 · Climate input selection.** The optional version-4 ZIP scope captures automatic pairing or the two configured fixed sources. Read-only preview and post-update verification compare the configuration independently of live measurements. Loopback CLI tests covered all combinations with targets and timezone, a fixed-to-auto comparison and a changed digest. Host checks covered changing inputs during capture and preview and missing or changed post-update evidence. Physical retention of the assignments across an update remains open. [Backup options](history-backup.md#three-scope-configuration-backup)
- **CFG-002 · Founder .339, native equipment preview.** A rule referencing an absent named virtual sensor now returns its source ID and asks the operator to restore virtual sensors first and repeat the equipment preview. An installed sensor lacking the requested signal retains a separate diagnostic. The host fixture verified both cases, a compatible reference, stale revision rejection and unchanged simulated storage, mode and output-write count. The host suite, Chromium backup UI, 38 Python archive/OTA tests and Founder S3 build passed. Physical restore and output acceptance remain open.
- **CFG-002 · Founder .337, browser preview.** The embedded dashboard clears a native equipment or virtual-sensor preview when the selected file, Core, boot session or either configuration revision changes, or the connection drops. Chromium verified that changing only the sensor revision cleared the equipment result and discarded a delayed success response. A fresh check succeeded, then a simulated reboot cleared it despite unchanged revisions. Changing only the equipment revision also cleared the sensor result. Reconnecting left the previous result cleared. These checks sent no control commands. The 37 Python archive/OTA checks and the Founder S3 build passed. Both dashboard representations in the .337 image matched the tested source. Device acceptance remains open.
- **CFG-002 · 10 December, archive preview.** The ZIP preflight identifies missing named virtual sensors in equipment and fan rules by source ID and reports their archived names when available. A valid ZIP can return a blocked equipment scope. Restore the virtual sensors first and repeat the preview against the current boot and both revisions. All 37 tests in `check_ota_test.py` passed, including a verified ZIP, a same-name sensor with a different identity, a successful fresh preview after simulated sensor restoration, and rejection of a foreign Core or stale evidence. The compiled Founder host suite also passed. Its restore preview checked NVS, operating mode and driver writes. Physical backup/restore acceptance on two compatible boards remains open.
- **Founder .336, local software checkpoint.** Equipment restore rejects unexpected envelope fields before Pause and accepts legacy metadata. [Host and browser checks](software-validation.md#equipment-backup-metadata-on-founder-336)
- **Founder .335.** A checked pump ledger now rejects an impossible day or reservation duration. Paused repair retains representable future reservation days. [Host acceptance](software-validation.md#pump-reservation-value-bounds-on-founder-335)
- **Founder .334.** Virtual sensor restore validates the same field limits during preview and local control. [Host acceptance](software-validation.md#virtual-sensor-restore-fields-on-founder-334)
- **Founder .333.** The Signals endpoint handles up to four external MQTT sources one row at a time. [Host acceptance and S3 build](software-validation.md#external-signal-rows-on-founder-333)
- **Founder .332.** Stored climate source pairs now have fault-injection coverage. [Validation and downgrade behavior](api.md#export-scope) and [test results](software-validation.md#checked-climate-source-selection-on-founder-332). Version-3 configuration backups can capture and preview climate targets. Core V1 and Founder S3 bring-up also compiled at .331.

- **Founder .326.** Host tests cover exclusive output arbitration, time-weighted and median predicates, multi-zone profile preview and calibration reference import. Two Chromium clients loaded the compiled dashboard concurrently. The .326 build has software evidence only. [Validation results and limits](software-validation.md#founder-326-software-checkpoint)

- **MESH-003 · Founder .324.** The provisioning tool rejects cycles in a declared automation sharing plan. The receiver resolves competing humidity rules locally. Host cases cover highest and lowest demand, a configured limit, loss of one source and recovery after a fresh measurement. The analog demand calculation now preserves an exact 30% result at a deviation of 3 and a band of 10. A partition test with physical boards remains open.

- **MESH-002.** The external sensor adapter announced a versioned capability over private TLS on an isolated loopback broker. A simulated zero-humidity reading reached the Core account, a late subscriber discovered the retained capability and withdrawal cleared it. Replacement accounts could not write each other's input. All nine broker/adapter tests and the compiled Founder host suite passed. Physical sensor modules remain to be qualified.

- **AI-002.** An offline tool proposes a reference for one sensor and UTC half-hour from qualified daily observations. Explicit review creates a local receipt. Conflicting daily evidence, changed proposals, expiry and concurrent decisions passed host tests. Field validation remains open.

- **INS-009.** The offline meter comparison can suggest checking a load's calibration against complete, identified observations and an operator-selected tolerance. Acknowledgement applies to the exact evidence in the exported report. Sample installation review remains open.

- **VS-005 · Founder .323.** The History page shows estimated PPFD for the latest measured lux using the selected Core and sensor's reference pair. Host and browser checks cover light exposure, partial days and complete-day DLI. The installed-spectrum reference-meter comparison remains open.

- **INS-008.** The offline calibration tool derives a board- and port-specific rate curve from fixed-command meter windows. Separate synthetic check intervals exercised the resulting energy and volume estimates. Physical meter comparison remains open.

- **HUB-005.** The optional community catalog page packages only revisions selected by SHA-256. Chromium verified search, exact firmware filtering, review and byte-identical download with networking disabled. The downloaded package passed the portable profile validator.

- **MESH-001.** Two host-compiled Founders shared a simulated physical reading through a private-CA MQTT relay. The receiving rule continued locally through loss and recovery of the source. Two-board verification remains open. [Test and timing limits](software-validation.md#founder-core-to-core-sharing)

- **MQTT-005 · Founder .322.** Two simulated Founders with the same sensor name received independent values over private TLS. Broker restart and fresh readings exercised local rule fallback and recovery. Physical verification remains open.
- **VS-007 · Founder .321.** The History page evaluates a typed user recipe over the retained captures. The production preview route and the offline evaluator agreed on 203 requests covering units, invalid input and bounds. Chromium exercised the operator workflow.
- **HUB-006 / INS-006.** A private host journal records independent observations. The history analyzer can compare opening and watering candidates to entries for the same Core and time window. A real pilot cycle remains open.
- **MQTT-003 / PERF-003.** The offline recording report can require a TLS session at every sample and qualify the TLS handshake peak. Physical S3 resource and latency measurements remain open.

- **INS-007 / TEST-004 · Founder .319.** An explicitly identified history summary carries the same controller and boot fields as live history. The offline prospective comparison can require matching identity in the original summary and both history snapshots. Legacy .310 captures remain replayable.

- **SENS-005 / UI-004 · Founder .318.** The one-minute chart now uses preceding retained samples for its five-point median and shows the filtered and raw values in point inspection. Chromium verified all three plotted medians across a device uptime wrap. The .318 standalone application and first-flash package passed independent verification. [Qualification and hashes](software-validation.md#founder-318-qualification-on-8-december-2026)

- **AI-001.** A read-only archive analysis computes the prior-week reference for one exact temperature source. Three complete daily blocks are needed. The fresh Board 1 archive correctly withheld the reference. [Sampling and weighting](history-backup.md#temperature-reference-for-the-same-utc-half-hour)

- **INS-007.** On Board 1 two prospective five-minute temperature estimates were checked against later readings of the same physical source. The estimates were 0.0274 C and 0.0522 C below the corresponding observations. [Conditions, timing and persistence baseline](software-validation.md#prospective-board-1-temperature-estimates-on-8-december-2026)

- **HIST-005.** The SQLite archive retains the board and boot identity of newly archived points. Board 1 supplied 120 SHT4x readings with measured ages. A repeat pull deduplicated all 120. Legacy archives migrate on import and overlapping boot conflicts roll back. [Archive contract](history-backup.md)

- **TEST-005 / PERF-003.** Founder .317 passed the three-target build, Founder and V1 host checks, 12 browser suites and independent image/package verification. Python discovery ran 247 tests with one skip. [Verified .317 images](software-validation.md#founder-317-qualification-on-8-december-2026)

- **MQTT-004.** Home Assistant 2026.12.1 and Mosquitto 2.1.2 ran on an internal Docker network with dedicated credentials, storage and no published ports. The provisioning tool and generated ACL registered two simulated Cores with five sensors each (temperature, humidity, pressure, CO2 and illuminance). Updating A preserved B's five values and update timestamps. Re-provisioning preserved all ten unique IDs and entity IDs. An empty retained discovery payload removed A from the registry and live states. After restarting both services, A stayed absent and all five B sensors received new readings under their original IDs. The three ACL/discovery regressions, Founder network scenarios, MQTT output replay and ten MQTT recorder/comparison tests passed. [Provisioning](api.md#founder-home-assistant-discovery). Follow-up on 9 December 2026 with the same versions and two simulated Cores also passed an HA-only restart. To repeat on an isolated broker, provision A and B using the linked commands, publish retained online availability and distinct environmental telemetry, and record the device IDs, entity IDs, unique IDs, states and units (°C, %, hPa, ppm, lx) in HA. Update A alone and compare B's values and update timestamps. Re-publish A's config and check all ten IDs and both device assignments. Remove A with the documented empty retained publish and check its five entries are absent from the entity registry and live states. Restart only HA, leave the broker running, then publish fresh B telemetry. A stayed absent and all five B readings updated under their original IDs. The broker container's start time was unchanged.

- **SENS-005 · Founder .317.** The history summary computes an optional bounded three- or five-capture trailing median for the selected exact series. The browser shows the raw and filtered latest values. Host tests cover spikes, insufficient samples, exact gap boundaries and uptime wrap. Automatic rule use remains open.

- **SENS-006 / UI-004 · Founder .316.** A two-source preview shows the measured sample time difference and the controller limit. Wrong source order, quorum or timing evidence invalidates the preview before it can be saved. The browser exercised the Board 1 maximum of 2,861 ms.

- **SENS-006 / TEST-004 · Board 1, 8 December.** Seven mixed SHT4x/SCD41 previews preserved both serials. Four selected the primary, three withheld selection because the captures were more than two seconds apart. No physical disconnect was performed. [Observed skew ranges and remaining test](board-bringup.md#board-1-mixed-source-policy-timing-on-8-december)

- **SENS-004 · Founder .315.** A serial-bound SCD4x CO₂ reference comparison uses cached ppm and timing evidence. The browser fixture paired 525 ppm with 550 ppm and previewed 605 ppm on a later 580 ppm reading. Physical reference verification needs a simultaneous independent CO₂ reading. [Procedure](virtual-sensors.md#compare-an-scd4x-reading-with-a-reference-meter)

- **TEST-005 / PERF-003 · 8 December.** Founder .314 passed three builds, host and browser tests, Python discovery and offline package verification. [Image hashes and test scope](software-validation.md#founder-314-qualification-on-8-december-2026) Board 2 completed its first .310 comparison hour with 120 of 120 successful status reads versus 119 of 120 on .279. [First-hour evidence](board-bringup.md#board-2-december-8-workload)

- **INS-009 · Founder .314, partially implemented.** An isolated sensor reading can prompt a source-specific reference check. The live history UI shows the measured departure and selected threshold, suppresses expired or inconsistent evidence and allows local acknowledgement. [Review workflow](history-backup.md#review-an-isolated-sensor-reading)

- **HIST-005 / SENS-001 · 8 December.** Board 1 returned 120 dated SHT4x temperatures on channel 2. A selected-series pull enriched the same 120 archived points with measured ages of 2–2,944 ms. No duplicate points were inserted. [Archive procedure](history-backup.md#pull-identified-history-into-sqlite)

- **INS-008 · 8 December.** Variable-load estimates accept cumulative Wh or mL readings bound to the same board, boot, port and capture endpoints. Partial coverage suppresses the signed difference. Rollover and mismatched records passed offline checks. Physical comparison requires a synchronized reference meter on the fitted load. [Meter record](history-backup.md#compare-with-cumulative-meter-readings)

- **HIST-005 · 8 December.** A host can fetch one board-identified live snapshot directly into the local SQLite archive. Board 1 yielded 120 dated output points; the repeated pull recognized all 120. [Command and retention](history-backup.md#pull-identified-history-into-sqlite)

- **INS-005 · Founder .313.** The live history view compares a sensor before and after an observed output change. Gaps, other port activity and incomplete readings suppress the result. Physical correlation needs a controlled environmental run.

- **PERF-002 / UI-013 · Founder .312.** The dashboard requests deflate on its ordinary status poll. The server accepts the unweighted encoding lists supplied by Chromium and WebKit. Both engines rendered a zlib-compressed loopback status fixture. Board 2 continues its separate .310 workload. Physical failure-rate qualification remains open.
- **PERF-002 · 8 December.** Final .279 replay found all 46 short reads stopped at 8,632 bytes. Nineteen matched status writes reached the 250 ms deadline. Early .310 compressed responses fit below that observed byte count. [Comparison and remaining qualification](board-bringup.md#board-2-december-8-workload)
- **PERF-003, 8 December interim checkpoint.** The .279 baseline failed. The .310 dashboard follow-up started at 08:36:12 UTC. At 18 minutes all 37 polls succeeded, but the ten-route rotation already exceeded its 300 s limit by up to 0.14 s. The first 5,400 s yielded 179/180 successful reads on .279 and 180/180 on .310, including 90 per encoding (replay with `compare_soak.py --status-window-s 5400`). The 90 paired .310 reads measured a mean +5.26 ms for deflate versus identity, while deflate used 26.9% of the decoded bytes. Window comparisons enforce matching observed equipment digests whenever either capture pins one. Offline replay and both comparison modes now also check the recorded board, boot, slot, ELF and equipment revision in every status sample. Both captured sensor IDs, the two-sensor minimum and zero analog setpoints passed across the 75-minute window under the recorded requirements. Before the separate qualification, update to the latest verified application, save pre/post evidence and derive recorder identity pins with `verify_soak_update.py`. Use a 27 s interval and `--plan-route-gap-s 300`. New recordings carry the acceptance limit into replay and completed comparisons. [Board identity, acceptance and artifacts](board-bringup.md#board-2-december-8-workload)
- **SENS-006.** Founder .311 saves available source serials with the browser policy. Reopening it checks the current inventory and identifies a replacement at the same lane. The mocked browser exercised a changed serial across a board switch. A separate mixed-sensor disconnect/reconnect test still needs observed fallback and recovery with serial checks.

**Founder Core overview · 7 December 2026 (UI-001, UI-002, UI-005)**

- **Implemented.** The embedded Founder page groups the live readings, four calculated climate values, device controls and next action. Connection, output pause and schedule release use confirmed status. Layout editing has a separate dialog, layout files are in System, and event filters are in History.
- **Software tested.** The Founder-S3 build and the twelve mocked Chromium regression suites passed. The overview also passed in WebKit. At 390 × 844 the four live cards and climate block fit above navigation. Checks included 320 px, 820 × 1180 and 1440 × 900, independent device expansion, missing/stale/offline readings, source selection, layout persistence, and read-only overview rendering. [Phone fixture](screenshots/core-overview/uebersicht.png) · [Desktop fixture](screenshots/core-overview/desktop.png)
- **Board 1 and iPhone.** Board 1 accepted the dashboard build (.310, slot ota_0, boot a00ed3fb7a3bfa4c) and served the updated page. Equipment revision 31, virtual sensor revision 44 and the dashboard digest matched preflight. Pause and zero setpoints were verified after reboot. On 8 December 2026, the owner tested the updated overview on their iPhone and reported no issues. A separate check of device operation under load remains open.

- **TEST-004 · Board 1 FAN2, 7 December 22:50 CET.** The second fan port reached 1,107 RPM at a 50% target and returned to 0 RPM in Pause at equipment revision 31. [Measured results](board-bringup.md#board-1-light-and-fan-load-test)

- **TEST-004 · Board 1 under load, 7 December 22:43–22:45 CET.** Both configured 12 V light channels passed separate off/on/off checks with the VEML7700. FAN1 produced a tachometer response and returned to standstill. The owner also confirmed the 5 V output by manual measurement. Board 1 finished in Pause at equipment revision 29. [Measured results](board-bringup.md#board-1-light-and-fan-load-test)

- **PERF-002 / DIAG-001 · Founder .280.** Status retains the cause and accepted/requested write sizes of its latest incomplete HTTP status send. The recorder preserves that optional evidence. [Validation](software-validation.md#founder-280-incomplete-status-writes)
- **TEST-005 · Browser downloads.** The Linux diagnostics test timed out on its eleventh programmatic download. Four field-level checks now inspect the serialized payload without issuing a download. The final manual-clock test clicks the real download button. The local pinned Chromium suite passed.
- **TEST-005.** Both the [push CI](https://github.com/grovahome/grova-cube-firmware/actions/runs/47754609231) and [PR CI](https://github.com/grovahome/grova-cube-firmware/actions/runs/47754615627) passed on `9c0958a`, including the isolated MQTT permissions test.
- **Offline handoff · .278.** All three firmware targets built, the Founder host suite and twelve Chromium suites passed, and the image and first-flash package verified. The Windows package suite recorded one skipped symlink case. [Results and artifact hashes](software-validation.md#founder-278-offline-qualification-on-6-december-2026)
- **CFG-001 · Founder .279.** A fresh process loaded a valid alternative temperature input behind the same named VPD fan rule and registry revision. The saved release was revoked in Pause. The unchanged registry resumed, and an older release with a named binding required review. [Firmware and host validation](software-validation.md#founder-279-release-and-restart)
- **PERF-003 · Board 2.** The .248 recording finished after 86,400.07 seconds with 33 failed reads. Local replay confirmed the server result. Updated recorder fixtures retain the advertised and received byte counts for incomplete HTTP bodies. [Measurements](board-bringup.md#board-2-sensor-soak)
- **CFG-001 / AUTO-012 · Founder .281.** Both single-write revocation fault scenarios passed on a further fresh boot with the original registry restored. The scheduled-action preview now includes the slot exactly at startup-lock expiry. [Restart and timing regression](software-validation.md#founder-281-revocation-and-startup-boundaries)
- **PERF-001 / HIST-004 · Founder .282.** A full live recorder omitted one of 65 submitted measurements. Its cumulative count remained visible after a clean capture. The four selectable tier checks require an observed capture and complete counters. [Capacity qualification](software-validation.md#founder-282-history-capacity-counters)
- **CORE-003 / AUTO-008 · Founder .283.** The shared driver now reaches PWM targets between configured step sizes. Startup boost and tacho supervision handle timestamp zero across uptime rollover. [Driver checks](software-validation.md#founder-283-fan-ramp-and-tacho-clock)
- **VS-006 · Founder .284, partially implemented.** Per-fan status reports commanded PWM runtime and off-to-on transitions since boot. The console displays the counters for enabled fan ports. Driver tests included sub-millisecond intervals, repeated duty updates, force-off, independent channels and durations longer than 32-bit milliseconds. [Counter semantics](api.md#commanded-fan-usage)
- **VS-006 / CORE-003 / PERF-003 · Founder .285.** All seven physical output ports expose volatile commanded runtime and start counts. The host verified that an interrupt ends pulse accounting during a blocked HTTP reply, and that a zero 12-bit analog duty accrues no runtime. The optional soak check detects short excursions between paused samples. [Validation](software-validation.md#founder-285-seven-port-command-usage)
- **DIAG-002 / VS-006 · Founder .286.** The local diagnostic download exports validated commanded time and start counts by physical port. [Browser checks](software-validation.md#founder-286-diagnostic-port-counters)
- **PERF-003 · Offline replay.** The .248 log shows 30 short status bodies in 22 windows with matching firmware send-failure increases. The first .279 short read coincided with one counter increment. Neither firmware recorded a socket reason. [Interpretation](board-bringup.md#board-2-sensor-soak)
- **VS-006 / INS-008.** The offline estimator compares same-boot command counters for an assigned digital load and applies explicit fixed rates for energy and volume. [Usage and limitations](../tests/README.md#fixed-rate-digital-usage)
- **PERF-003 / DIAG-001 · Founder .287.** Firmware distinguishes a failed HTTP header write from a failed body write. The System view and diagnostic download include the retained reason and local byte counts when available. [Validation](software-validation.md#founder-287-status-write-diagnostics)
- **PERF-003.** Future captures retain validated Wi-Fi RSSI. The report includes the observed range and the latest pair around a bracketed short read. Both existing Board 2 captures lack RSSI fields.
- **AUTO-012 · Founder .288.** The regular-action preview covers 24 elapsed hours through daylight-saving transitions. It evaluates pump catch-up at a skipped hour, suppresses consumed repeated slots and follows level changes across the clock jump. [Preview semantics](scheduling.md#next-regular-action)
- **AUTO-012 · Founder .289.** Both automation preview paths report the next change of a calendar-dependent condition over 24 elapsed hours with sensor inputs held fixed. [API contract](api.md#calendar-dependent-preview)
- **PERF-001 · Founder .289 host.** Seven 15-node conditions, 42 rules and thirteen six-point curves occupied 12,254 of 12,288 configuration bytes. Another curve was rejected with the committed revision and NVS unchanged. Both HTTP status aliases and compact MQTT passed. [Capacity results](software-validation.md#founder-complex-configuration-capacity)
- **PERF-003 / CFG-001.** An optional pin on the rotating equipment export verifies the revision-inclusive checksum from OTA preflight. Capture and replay retain only the digest and require evidence from every equipment read. Cross-run comparisons with a pin require equivalent evidence on both sides. [Bench usage](../tests/README.md#pin-the-equipment-configuration-for-a-bench-run)
- **CFG-003 / CORE-003 · Founder .290.** A local, paused repair rereads the stored pump reservations. When replacing a missing or damaged ledger, all three digital ports are fully reserved for the current UTC day. A healthy budget or a larger or unsupported record stays intact. [Recovery checks](software-validation.md#founder-290-pump-budget-recovery)
- **CFG-002 · Offline tools.** The local ZIP combines the three supported backup scopes on a stable, paused controller. Native import files and scope digests can be verified offline. A never-saved shared dashboard is recorded explicitly. [Backup and verification](history-backup.md#three-scope-configuration-backup)
- **CFG-002 / CORE-006 · Founder .291.** Both backup views can explicitly ask the controller to validate a selected native backup before restoration. The host exercised both scopes during operation and checked driver writes and NVS. [Read-only preview](history-backup.md#check-a-backup-against-the-controller)
- **PERF-002 / PERF-003 Board 2 replay.** All 22 matched .248 windows ended with sends of 250,573 to 251,539 microseconds. The first .279 window recorded 250,553 microseconds send and 18,744 microseconds build. The recorded length matched the advertised 17,064 bytes.
- **PERF-002 · Founder .292.** Both status aliases can return the same JSON as a zlib stream on explicit request. The recorder verifies the stream and reports wire and decoded sizes. Hardware compression time, fallback frequency and the short-read rate remain to be measured.
- **CFG-002.** A verified configuration ZIP can be checked against its original controller using its current boot session and equipment/sensor revisions. Both controller previews run while operating. The dashboard is checked locally. [Archive preflight](history-backup.md#check-a-backup-against-the-controller)
- **CFG-002 · Founder .293.** The browser and archive CLI can check a saved dashboard against the controller's current revision, layout validator and serialized storage ceiling. The preview uses the production save path through serialization and returns before the storage write.
- **HIST-005.** Selected live series export locally in InfluxDB line protocol with observed timestamps and gap counts. The Board 1 .190 reference produced 120 zero-duty OUT12_1 points. [Command](history-backup.md#export-selected-live-series-for-influxdb)
- **HIST-005.** The local SQLite archive persists a per-controller retention window and selected dated history. Replaying the Board 1 reference inserted 120 points once and recognized all 120 on the second pass. Conflict rollback, expiry and null-versus-zero passed on the host. [Local retention](history-backup.md#local-history-retention)
- **HIST-005.** Archive readback exports selected series in a UTC window and enforces retention before the next prune. A terminated writer and a full SQLite database both rolled back the entire import. A real Board 1 reference yielded the expected single point at the inclusive window start.
- **PERF-002 / PERF-003 · Founder .294.** The opt-in response now reports its measured encoder duration and outcome. Recorder reports include peak duration and outcome counts across successes and body failures. A fallback response is fully read before the encoding check fails. [Encoder evidence](software-validation.md#founder-294-status-encoder-evidence)
- **PERF-001 · Founder .295.** The optional memory snapshot reports free bytes, largest block and block count per byte-addressable RAM capability. A minimum largest-block gate requires complete evidence on the selected route. The pinned S3 compiler measured a 167,744-byte codec workspace. [Bench procedure](board-bringup.md#byte-addressable-memory-workload)
- **PERF-002 / PERF-003.** The recorder can alternate identity and deflate within one boot on one firmware. The attempt order survives a truncated body. A synthetic comparison kept both timing/byte summaries and failed its normal acceptance as expected. [Comparison procedure](board-bringup.md#comparing-both-status-transports-on-one-firmware)
- **INS-008.** An offline estimate integrates a supplied fan or 0–10 V rate curve across sampled command changes and their actual durations. Uncovered intervals are classified separately. The physical power/flow comparison needs the installed load and reference instrument. [Variable-load estimate](history-backup.md#estimated-use-of-a-variable-load)
- **HIST-005 / INS-008 · Founder .296.** An opt-in live history download binds the snapshot to its board and boot. Archival/export source pins and board-specific rate curves reject missing or mismatched identities. Ordinary cached downloads still work offline. [Capture identity](history-backup.md#identify-the-source-of-a-live-snapshot)
- **VS-005 · Founder .297.** A local lux/PPFD reference pair belongs to one board and exact light source. The browser distinguishes observed photon dose from estimated full-day DLI. Sparse or uncalibrated data yields no estimate. A reference-meter comparison on the installed spectrum remains open. [Calibration and coverage](history-backup.md#light-history-with-a-local-photon-reference)
- **SENS-003 · Founder .298.** The local descriptor route exposes validated SHT4x and SCD4x serials. Replacement on the same lane invalidates the old cached measurement and increments the per-slot replacement count. Existing bindings retain the exact source ID. [Validation](software-validation.md#founder-298-cached-sensor-serials)
- **SENS-004 · Founder .299.** A local read-only SHT4x reference comparison checks the board, boot, lane, serial and sample freshness. It reports the raw reading, simultaneous reference and proposed offset. Simulated stale readings and a replacement on the same lane were rejected. Physical reference qualification remains open.
- **SENS-004 · Founder .300.** An explicitly saved browser reference binds the board, source, serial and quantity. A later fresh sample shows raw and corrected preview values. A different serial, stale sample or out-of-range projection yields no corrected value. The reference can be removed. All twelve browser suites and the Founder build passed.
- **SENS-006 · Founder .301.** The local API and sensor view select a primary or fallback only from the requested sources and trace the observed qualities. The host exercised disagreement, exact quorum and skew boundaries across uptime wrap, stale primary and recovery. [Policy semantics](virtual-sensors.md#physical-source-redundancy-preview)
- **SENS-006 · Founder .302.** The read-only bench recorder checks the responding board, boot, ordered physical sources, quantity and quorum. Its replay reports observed policy transitions and complete primary/fallback/recovery cycles. Request failures, boot changes and sampling gaps start fresh baselines. The loopback fixture exercises capture and replay. [Bench command](virtual-sensors.md#recording-physical-failover)
- **SENS-006 · Founder .303.** The browser can save and remove a checked two-source policy per controller. Manual checks show up to twelve observed state changes. A failed check breaks continuity. Switching controllers loads only that controller's saved selection. Physical disconnect/reconnect validation awaits a separate mixed-sensor fixture. Board 2 was running the .279 soak at that checkpoint.
- **AUTO-004 / HIST-001 · Founder .304.** Retained raw history can preserve each sensor sample's measured age. Replay now distinguishes 2,000 from 2,001 ms cross-source skew, including across uptime rollover. Missing timing evidence makes a two-reading comparison unknown. [Replay contract](api.md#automation-demand-preview)
- **AUTO-004 · Founder .305.** An explicit right-hand historical rule operand reads a same-quantity source 1–59 minutes before the left sample. Live and replay evaluation share the lookup and the ordinary condition gates. The equipment editor can save the lookback. Cold start, missing source and incomplete timing yield unknown. [Operand contract](api.md#automation-demand-preview)
- **AUTO-004 / AUTO-011 · Founder .306.** Saved and draft simulations can trace the selected historical capture, measured sample time, value and lookup failures per historical leaf. The browser reports the evidence for the selected expression. [Trace fields](api.md#automation-demand-preview)
- **AUTO-003 · Software tested on .307.** Stored and draft conditions support rising and falling trend thresholds over 1, 5 or 15 minutes. Host tests cover measured timestamps, slope equality, near-zero rates, fresh starts and missing or uneven samples. Saved equipment reloads the predicate. The browser can edit and inspect it. [Trend semantics](api.md#automation-demand-preview)
- **AUTO-004 · Software tested on .308.** Comparators resolve a typed configured target, including the target in equipment installed from a portable profile. Stored expressions, the browser editor and simulations preserve the target selection and signed offset. A physical cross-port skew test still requires a separate bench. [Operand contracts](api.md#automation-demand-preview)
- **SENS-001 / HIST-001 · Founder .309.** The exact sensor-series JSON export includes per-capture measurement ages. The normal bulk payload retains its existing format. The selected-series browser download verifies the requested board, boot and series, and respects the existing identity checkbox. [Selection and timing](history-backup.md#exact-sensor-sample-times)
- **HIST-004 / HIST-005 · Offline archive.** SQLite and Influx retain optional measured ages at each dated capture. The archive upgrades version 1 transactionally during import and supports read-only version 1 export. Regression tests cover missing and enriched timing, conflicting ages, rollover, interrupted writes and full storage. [Archive behavior](history-backup.md#exact-sensor-sample-times)
- **PERF-001 / PERF-003 · Bench report.** The recorder preserves the typed history age-allocation flag. Offline acceptance can require allocation in every sample plus advancing captures in the same boot. The Board 2 .279 snapshot correctly reports no allocation evidence. [Qualification](board-bringup.md#qualifying-retained-sensor-timing)
- **PERF-002 / PERF-003 · Founder .310.** The optional sensor-series workload validates board and boot, source and quantity, capture order and measured ages. The controller tracks its timing independently of bulk history. [Bench command and limits](board-bringup.md#qualifying-retained-sensor-timing)
- **Offline qualification · .310.** All three firmware builds, the Founder controller host suite, 25 lifecycle and 17 Wi-Fi scenarios, all twelve Chromium suites, and offline image and first-flash verification passed. Python discovery ran 241 tests on the final tooling checkpoint with one Windows symlink skip, including the isolated MQTT broker check. [Artifact hashes and test scope](software-validation.md#founder-310-roadmap-checkpoint)
- **SENS-003 / SENS-006 · Offline fixture qualification.** The bench recorder optionally brackets the policy run with serial inventories. Its report distinguishes a return of the expected source from a detected device replacement on the same connector. Fixture tests cover swapped serials, swap-back counters, missing evidence and a changed boot. [Serial check](virtual-sensors.md#recording-physical-failover)
- **AUTO-012 · Founder .278, partially implemented.** After a simulated rollback from 08:00 to 07:58, the preview skipped the consumed 08:00 pump pulse and reported 08:01. The read left the output and ledger unchanged. A separate check crossed the end of leap year 2028 and retained the first eligible January slot. The local console labels the 24-hour horizon. Future advanced-condition timing and instrumented output correlation remain open.

- **CFG-003 · Founder .277, partially implemented.** A confirmed local reset clears the named climate sensor definitions in Pause. Host tests verified rejection while running, with a bound fan rule, over MQTT, on stale revision and after a simulated storage write failure. A successful reset changed only the registry blob and preserved its next ID through reload. The browser checked disabled, cancel and confirm states. Other reset scopes and real reprovisioning remain open.

- **AUTO-008 · Software tested on .276.** A rising PWM curve and a falling 0–10 V command curve received the same inputs. The host checked both endpoints, two 500 ms slew steps, missing-input fallback, recovery to midpoint and immediate Pause. Existing unit tests cover duplicate knots and uptime wrap; browser tests cover wizard editing. PWM duty and physical output voltage still require measurement.

- **PERF-002 / PERF-003 · Offline control acknowledgment report.** The optional report check `--require-no-control-send-failures` needs counter coverage on every sample, an increase in dispatched responses and zero new send failures. Older recordings remain readable. Eight simulated counter combinations exercised missing, malformed, decreasing, idle and successful windows in the 91-test recorder suite. The report reads a local recording. No board workload was run.

- **CORE-003 · Founder .276, partially implemented.** The pump’s ten-minute startup lock now uses the 64-bit boot timer in command validation, automation, next-action and status paths. Simulated time held the pump off at 599,999 ms; the lock reached zero at 600,000 ms and stayed released across the 32-bit millisecond rollover. A subsequent 100 ms command shut off and its consumed event ID remained blocked. Three builds and offline package verification passed. Independent protection inputs and instrumented cutoff remain open.

- **VS-003 · Software tested on .276.** A named dew-point-margin graph received 249 input updates across uptime wrap. The cached value and sample timestamp held until its 250 ms refresh; age kept increasing. The next refresh consumed the newest value. Losing humidity triggered the configured 25% fallback, and recovery restored 44%. Cycle, depth, skew, expiry and restore checks passed in the same host suite. Physical update latency remains open.

- **PROF-003 · Software tested on .276.** At a 390 px viewport, the onboarding workflow required both role assignments, downloaded the prior revision, and saved the reviewed profile in Pause. Canceling the release sent no command. A separate confirmed release started operation. The full twelve-suite Chromium run and Founder host suite passed. Verify outputs stay off during import on an instrumented board.

- **CFG-001 / NET-003 · Founder .275.** A fresh host process loaded the same plan with a different valid timezone and durably revoked its release before any output started. Old 8-, 16- and 24-byte releases migrated on successful resume. The new 32-byte record checks the timezone and its complement. Three builds, Founder host tests, twelve browser suites and offline package verification passed. Whole-system configuration recovery and physical power interruption remain open.

- **PERF-001 · Combined host capacity on .275.** Five assigned devices, two fan ports with full rule lists, eight named climate sources and 64 events produced a 51,523-byte HTTP status. The MQTT virtual-signal body used 6,119 bytes of its 16 KiB limit. Compact MQTT status used 4,520 bytes. Both aliases recovered from an injected incomplete equipment write. These are serialized sizes. Internal heap, fragmentation and latency on the S3 remain open.

- **AUTO-005 · Software tested on .274.** A pump plan spanning the last day of leap year 2028 ran its first 2029 slot once. A fresh host process loaded the persisted ledger with no clock, recovered first to the previous date and then to the consumed slot, and activated only the next scheduled minute. The DST skip, catch-up, repeated-hour and clock-step tests also passed. Physical RTC retention and NTP correction remain open.

- **SEC-002 / PERF-002 · Founder .274, partially implemented.** Operational API JSON rejection replies now share the same 250 ms socket write deadline as successful reads and control acknowledgments. Simulated backpressure on 403, 404 and 415 responses closed the client without dispatching a command or modifying storage. The next client read fresh status. Founder host checks, 25 legacy lifecycle and 17 Wi-Fi scenarios, twelve browser suites, three builds and offline package verification passed. Incoming connection handling and hardware load testing remain open.

- **VS-008 · Software tested on .273.** After a rename, one named air VPD source retained its identity across the fan rule, status, chart history and MQTT payload builder. The host compared values and timestamps where exposed, verified the history gap and 25% fallback on expiry, then checked recovery. Chromium selected the named VPD chart alongside the physical series. The physical sensor-to-fan path and live broker delivery on this firmware remain unqualified.

- **PERF-002 / UI-013 · Founder .273, partially implemented.** A simulated slow client received no acknowledgment for an accepted 100 ms pump command. The timer reached the off state at 100 ms, the HTTP writer closed at 250 ms, the next client read fresh status, and repeating the event ID left the pump off and ledger unchanged. The complete Founder host suite, twelve browser suites, three builds and offline image/package checks passed. Physical cutoff, concurrent LAN clients and heap measurements remain open.

- **AUTO-012 · Founder .272, partially implemented.** The host checked local override precedence at 55% and 0%, one start/end event per transition and return to the 50% rule demand on expiry. The evaluated rule and applied command remain separately visible. All twelve browser suites, the Founder host suite, all three firmware targets and offline package verification passed. Future advanced condition timing and measured output correlation remain open.

- **UI-012 · Software tested on .271.** Chromium touch navigation reached all five views. The accessibility tree exposed the release warning and scheduled equipment name. The review focused Cancel, Tab reached Release, and Escape restored focus without a control write. Visible controls had accessible names and the checked solid-background text passed contrast thresholds in light and dark themes. Twelve browser suites, Founder host tests, three builds and offline image/package verification passed. Real phone and screen-reader navigation still require hands-on acceptance.

- **SENS-001 · Founder .270.** The exact signals query and automation now share physical and named-derived reads. The host verified the same VPD, units and age in the rule and HTTP response, null stale values, a missing source without alias substitution, invalid queries and uptime wrap. The complete Founder host suite, three builds and offline image/package checks passed. External-source ingestion and real sensor-loss timing are still open.

- **CFG-001 · Founder .269.** Automatic resume also checks a fingerprint of the portable equipment configuration. A valid schedule edit retaining the same revision triggered durable Pause. A shortened current record could not be mistaken for a legacy release. Both legacy formats migrated on normal resume. All Founder host cases, three builds and offline image/package checks passed. Broader coordinated recovery and interrupted physical persistence remain open.

- **OLED-001 / AUTO-001 · Software tested on .268.** The OLED carousel retained its selected pages through restart, displayed missing calculated values, rejected a zero-page selection, and kept prior settings after a failed write. Separate host runs reloaded schema 1 simple and schema 2 conditional pump policies. Both honored startup lock, output ownership, Pause and pulse deduplication. The added condition alone blocked the later otherwise eligible pulse. The browser saved and removed the advanced condition without losing simple rules. All eleven browser suites, Founder host tests, three builds and offline image/package checks passed. Physical display readability and representative actuator checks remain open.

- **UI-005 · Software tested on .267.** Scheduled and sensor-driven pumps expose a budget-blocked demand. A browser test showed the output command as off, explained an insufficient positive balance, and issued no control request during refresh. Pause took precedence. The Founder host and eleven browser suites, three builds and both offline image checks passed. Switch, fan and actual water-delivery feedback require physical instruments.

- **API-001 / API-002 · Software tested on .266.** Both status aliases report the v1 contract. Host fixtures exercised legacy fields and typed reads of signals, events, equipment backup and the profile catalog without storage changes. Invalid JSON, invalid parameters, a failed NVS write, a network interlock, clock unavailability and an unknown route returned documented identifiers. MQTT and low-memory rejection fallbacks carried an error string. The Founder host suite, all three builds and offline image and first-flash checks passed. API-001 still needs latency qualification with concurrent physical clients. API-002 has no bench gate.

- **NET-003 · Software tested on .265.** Five persisted controller timezones are selectable during Pause. The clock tests covered reload, damaged storage, repair and failed writes. Forty comparisons at EU and US DST boundaries matched the browser timezone database. The host and eleven browser suites, three builds and offline image and first-flash checks passed. RTC retention, battery switchover and electrical timing remain open.

- **PROF-002 · Software tested on .264.** Two fresh processes imported the same `temperature-ventilation` example. One bound mux channel 0 and FAN1, the other channel 1 and FAN2. Binding the disabled fan failed with storage unchanged. The reviewed configuration retained its exact source and fan after reload, in Pause with both fan commands zero. Repeat on two physical layouts.

- **UI-010 · Software tested on .264.** A direct HTTP client saved a scheduled light in Pause, released revision 1 and read the retained assignment after simulated restart. Offline recovery waited for valid time, then switched the simulated output on and off at the scheduled boundaries. The Founder host, Wi-Fi lifecycle and browser suites passed. Phone onboarding and radio handover still require a board.

- **CFG-001 · Founder .264.** New release records bind the equipment revision. A different valid revision durably paused the simulated controller through a second boot. An incomplete revision pair blocked release until an explicit Pause repaired it. An eight-byte legacy run record resumed normally and migrated. System-wide configuration recovery and physical power interruption remain open.

- **TEST-003 · Software tested on .264.** All eleven mocked Chromium suites passed. Three invalid pump budgets produced no requests. With the acknowledgement dropped after a valid save, reload recovered the exact limit and the request log contained one paused save and no release. Real phone and assistive-technology checks remain open.

- **CORE-003 · Founder .263.** The optional [UTC-day pump runtime limit](scheduling.md#daily-pump-runtime-limit) reserves the full duration on the physical port before manual, scheduled or sensor-driven pulses. Tests covered exact exhaustion, early stop, reassignment, reload, day rollback and write failure. The UI saved and reloaded 12.345 seconds. All Founder host and eleven mocked browser suites passed, all three targets built, and the final S3 image and first-flash package verified offline. Actual cutoff under load and independent feedback remain open.

- **TEST-002 · Software tested on Founder .262.** For a bound drying rule, the output service and HTTP status agreed on 36% demand, 25% stale fallback and 0% after Pause. The live history route contained those three setpoints in order. The event route identified the lost virtual source and the 25% fallback at the transition time. In a commissioned station/broker outage, a scheduled output transitioned while the passive recovery AP was active and retained its command after reconnection. The final Founder host suite passed. Confirm a representative end-to-end run on an S3 with measured output. The 24-hour recording review remains lower priority.

- **TEST-001 · Software tested for the current feature set.** Independent five-point reference vectors remove each observation in turn and check mean, median, population standard deviation and trend eligibility at 80% coverage. Ordinary values and values scaled by 2^126 pass across a 32-bit uptime wrap. At 60% coverage the summary omits statistics. The Founder host suite and all 19 profile-format tests passed locally. The checked-in CI workflow runs these suites; no remote CI run was requested.

- **CORE-004 · Software tested on Founder .262.** A 15-second simulated transfer failure on channel zero left its SHT4x stale with its original timestamp. The same-address sensor on channel one continued sampling and supplied the selected alias. Clearing the fault restored channel zero. The application host test observed scheduled OFF and ON transitions while MQTT was disconnected, and unchanged demand on reconnection. The full host suite also passed its fault-reset, short-restart and broker transport regressions. Bench acceptance still needs reset/retention checks and a physically stuck bus; the injected timeout did not reproduce electrical bus locking.

- **CORE-002 · Software tested on Founder .262.** With simulated GPIO latches initially high and PWM duty preloaded, all seven output enables and all four PWM attachments observed zero first. A timed pulse and two analog setpoints were active when the OTA inhibit cleared their drive and deadline. Competing direct and wrong-owner requests could neither extend the pulse nor restart outputs. Founder and V1 host suites, eleven mocked browser suites, all three firmware builds and offline image and first-flash checks passed. Scope MOSFET, analog and PWM signals across reset, fault and release with suitable loads.

- **CORE-006 · Software tested on Founder .260.** Null revision, start and pause flags each rejected a valid equipment draft before changing NVS, revision or outputs. Omitted flags still permit the existing save. Host regressions covered restore validation, write failure, migration and restart. All three firmware targets and offline image and first-flash verification passed. Physical power interruption during a saved configuration update remains open. The last browser check used .259: all eleven Chromium suites passed on repeat after a diagnostics assertion failed on the first run. No .260 browser run was performed.
- **CORE-005 · Software tested on Founder .261.** An MQTT Stop cleared an active override. Local and MQTT release during a paused service test left Pause and NVS intact. A local Stop cancelled the analog test, replay of the rejected remote release failed, and a remote Pause ended the PWM test. A pending schedule waited for the test to finish. The full Founder host suite, all eleven mocked browser suites, three builds and offline application and first-flash verification passed. Verify local stop and restart with representative loads on the bench.

- **SEC-003 · Software tested on Founder .259.** The network host test injected a private nested response field and an untrusted response ID. MQTT published only the actual outcome, message, error code and ID from the validated receipt. Seven local snapshot routes returned valid JSON without the synthetic credentials or broker host. Shareable diagnostics and restore-file identity scopes are documented separately. The Founder host suite, three builds and offline verification of the image and first-flash package passed.

- **HUB-004 · Software tested for portable format v1.** All 74 shared cases passed the offline validator and both Founder HTTP preview handlers, including self- and mutual device references, credential fields in bound and skipped roles, required-field omissions and 16 seeded JSON round trips with truncated counterparts. Both HTTP responses omitted the synthetic credential marker. The simulated controller stayed paused with stable configuration, zero output commands and no NVS changes. All 19 profile-format tests passed and the four indexed packages verified. Physical confirmation that outputs remain de-energized during import is pending.

- **CORE-001 · Software tested on Founder .258.** Two simulated SHT4x units at the same I²C address on different mux channels supplied single- and mixed-source climate inputs. When the selected alias switched to the surviving sensor, the explicitly bound pair still reported the lost input as stale. The Founder host suite, all three builds and offline image and first-flash checks passed. Compare physical service behavior on both S3 boards when available. [Signal and output ownership](architecture.md#founder-signal-ownership)

- **NET-001 · Software tested on Founder .257.** A commissioned controller continued station retries and preserved its operating mode and credentials throughout a simulated 24-hour outage. Initial commissioning and saved direct mode keep their existing AP lifetimes. The Founder and legacy host suites, all three builds, eleven mocked Chromium suites and offline image and first-flash verification passed. A supplemental Edge run failed at the manual-clock button assertion. Real router-loss, DHCP recovery and mobile captive portal acceptance remain open. [WLAN recovery policy](api.md#wlan-diagnostics)

- **DIAG-001 · Software tested on Founder .256.** The host suite forced simultaneous application-storage and output-driver faults and checked both HTTP and MQTT status for the same two causes, primary warning and task count. Healthy startup, missing optional capabilities and injected single failures also passed. The status serializer retains its allocation and MQTT packet limits. All three targets built, and the .256 image verified offline. Compare the task count, reset cause and reported measurements on an S3 at the next diagnostics bench check.

- **MQTT-002 · Software tested on Founder .255.** A local Mosquitto 2.0.15 broker with two synthetic board identities exercised scoped board, operator and observer permissions, live command delivery and retained redelivery after broker restart. The Founder host suite separately verified exact-topic and retained-frame rejection, boot binding, replay windows and deadlines. All three firmware builds and the standalone image check passed. Production broker configuration was untouched. [Topic grants and command semantics](api.md). The physical broker-restart test with isolated loads remains open.

- **CORE-004 · Founder .254.** A short software restart sequence now enters the existing fault-Pause path on its third start. The host test exercises ordinary resume on the second start, persistent Pause on the third, zero auxiliary outputs, a cold start and the 59,999/60,000 ms boundaries across timer wrap. The full Founder host suite and all three firmware builds passed. The final ELF places the four-byte counter in `.rtc_noinit`, and the application passed offline verification. [Recovery contract](api.md#schedule-recovery-after-a-fault-reset). Board acceptance still needs an isolated software-reset sequence to verify retained RAM and output state. Power cycling, brownout and electrical bus-lock qualification remain open.

- **NET-003 · Founder .253, 6 December 2026.** Switching the RV-3032 back on checks its calendar immediately even when NTP is active. The host regression starts with calendar use disabled in simulated NVS, verifies independent backup configuration and retry, rejects a failed settings write, enables the RTC without disturbing NTP and confirms that disabling it again stops calendar accesses. The complete Founder host suite, all 11 mocked browser suites, embedded JavaScript syntax, five HTTP route checks and all three PlatformIO builds passed. The final .253 application (SHA-256 `6c43a88a51db266d42d301e1c47561322e441c0f7ad4c99771925cc441ed9a6e`) and its first-flash package passed offline verification. Physical retention and battery switchover remain open. No controller was accessed.

- **VS-001 · Software tested, 6 December 2026.** The climate reference suite passed for air and leaf VPD, vapor pressures, dew point, absolute humidity, wet-bulb estimation, differences and drying potential. New fixtures cover the inclusive leaf temperature endpoints and pressure below, at and immediately above the mixing-ratio singularity. The full Founder controller host suite also passed, including named climate inputs, measured/estimated leaf modes, two-source CO₂, missing inputs and history. [Units, supported ranges and worked values](virtual-sensors.md). Hardware acceptance remains open for comparison to reference instruments, including two CO₂ sensors and measured station pressure in the drying-potential calculation.

- **SEC-004 · 6 December 2026.** First-flash verification requires exactly one partition named `nvs` with the data/NVS type, start 0x9000 and size 0x5000 specified by the Founder's pinned partition table. Six incorrect configurations were rejected with consistent component and merged-image hashes. The retained Founder .244 package passed offline verification. Of 45 package/release tests, 44 passed and the symlink fixture skipped because Windows denied symlink creation. Production signing and board qualification remain open.

- **OTA-001 / PERF-003 · 6 December 2026.** The OTA receipt checker and soak recorder reject ambiguous fields and non-finite numbers in controller JSON. The streaming offline report rejects duplicate fields and non-object records with a line number, including in interim mode. All 26 mocked OTA checks and 90 recorder/report tests passed. Offline replay of the retained 2 December .92 reference reached its recorded finish at 50.25 seconds. The Board 2 workload and interrupted-update bench qualifications remain open.
- **SEC-003 · Profile library follow-up.** Rejected clone and archive requests with a private role reference and a restore with a private storage path produced no output file and kept the injected marker out of both console streams. All 19 profile-format tests passed, including successful round trips and identity mismatch checks. The separate validator checkpoint below records the preceding 18-test run.

- **SEC-003 · 6 December 2026.** The offline profile validator reports a schema rule, JSON position or error category for rejected inputs. Host regressions injected a private marker into an invalid field, an unknown role reference, a duplicate catalog key and an input filename. The individual-file, comparison and catalog commands rejected their fixtures without printing the marker. All 18 profile-format tests passed. The four example profiles and their catalog also passed validation. This CLI change requires no board acceptance. SEC-003 remains partial. Next, check rejected clone, archive and restore operations in the separate profile library CLI for the same disclosure paths.

- **UI-001 / UI-005 / UI-009 · 6 December 2026.** Board 1 accepted Founder .252 via OTA. The embedded UI puts measurements first, shows device state and reason, and provides five main views. A read-only LAN browser check rendered all five and matched four displayed readings to live status. Equipment revision 26, virtual sensors and dashboard layout matched preflight. Pause persisted and all seven outputs reported zero. Physical iPhone Safari remains open. [Screenshots, size comparison and Board 1 acceptance](core-ui-abnahme.md)

- **Board 1 on .251 · PERF-001 / TEST-004 passed.** The representative 105.16 s run completed with 173,684 B internal low-water (floor 131,072 B) and a 178 ms HTTP peak (limit 1,000 ms). The early history capture at uptime 31 s took 837 µs versus 5,718 µs on .250. Revision 26 restores the original equipment contents. The final receipt confirms Pause, all outputs off, both analog setpoints at zero and matching equipment, virtual sensor and dashboard contents. The prior PERF-002 broker acceptance applies to .248. [Measurements, artifacts and verified end state](board-bringup.md#board-1-startup-and-representative-memory-on-founder-251)

- **HIST-004: Founder .251** New series clear only retained aggregate slots. The first full-width capture after reset took 100 microseconds on the host versus 132 on .250. All three firmware targets and the C++ controller suite passed. [Benchmark and coverage](software-validation.md#full-width-aggregate-history-capture)
- **PERF-001 / TEST-004: PASS on Board 1 .250** The representative fixture passed all memory and latency guards over 105.11 seconds with 22 samples and 21 workload reads. Hardware history capture peaked at 473 µs across four new captures. The original equipment was restored and verified in Pause at revision 24. [Thresholds, logs and end state](board-bringup.md#board-1-representative-memory-recheck-on-founder-250)
- **HIST-004 / TEST-004** On Board 1 .248 the populated MQTT run recorded four new history captures with a peak of 802 µs. A fresh 90.11-second status-only run recorded three with a peak of 527 µs. Offline reports can independently limit capture latency between status samples when every new capture is identified in one boot. [Raw logs and reports](board-bringup.md#board-1-history-capture-timing-on-founder-248)
- **HIST-004 / PERF-002** Founder .250 checks the next live history slot before scanning all source/metric pairs. A full-width host benchmark including live storage and all three aggregate tiers measured 6.616 ms per 2,000 captures versus 55.656 ms on .249. Board 1 subsequently exercised the populated fixture and the status-only timing comparison. [Benchmark and regression](software-validation.md#full-width-aggregate-history-capture)
- **HIST-004 / PERF-002** Founder .249 caches aggregate history series positions and checks the source and metric at each use. Full-width host tests cover reassigned live slots. All three firmware targets built, and the .249 image passed offline verification. ESP32-S3 timing remains open. [Full-width capture measurements](software-validation.md#full-width-aggregate-history-capture)

- **PERF-001 / PERF-003 comparison** Memory and HTTP peak comparisons show measured sample counts. Each delta requires complete evidence for that metric in both runs. The paused .190 references recorded minimum free internal heap of 188,832 and 188,684 bytes across all 11 and 61 samples respectively.
- **PERF-003 memory trend** Offline reports compare the first and last five samples of each fully observed free-memory metric in one boot. On the 22-sample Board 1 .248 MQTT run, median free internal heap rose from 185,496 to 185,552 bytes. The median largest internal block held at 163,828 bytes. Both PSRAM medians were unchanged. All four fields passed an offline replay with an allowed median drop of zero bytes. Future runs can set a separate drop budget per field before qualification.
- **PERF-003 recorder validation** The offline report rejects an incomplete append after a terminal record, invalid capture duration or cadence, and a finish time earlier than a recorded observation. An open recording remains readable while its last sample is being written. The reader passed an interim check on Board 2 and a final check on the completed Board 1 MQTT capture.
- **PERF-003 comparison** The offline comparison checks for changes to the controller, ELF, slot, equipment revision and population within either capture. This catches a mid-run increase that leaves the reported minimum unchanged. The 50.09 s and 300.11 s Board 1 references also passed the optional disconnected-MQTT check across all 11 and 61 samples. New recordings retain missing or invalid MQTT telemetry as unknown.
- **PERF-002 / MQTT-003** Host tests interrupt a partial .248 status publish by dropping Wi-Fi or changing the broker. Both verify failure accounting, a new MQTT session and delivery of a fresh status without bytes left over from the previous connection.

- **Board 2 recovery** The owner restored power and Board 2 returned on `.156` in a new boot session. A completed 90.12-second check confirmed Pause, zero duties, both sensors and success on all nine read-only workload routes. [Bench record](board-bringup.md#paused-board-1-read-only-reference-on-5-december-2026)

- **CORE-004 / PERF-003 (P0)** Paused workload reports can require a stable I²C topology, continuing root scans and zero new root-scope or probe transport faults. A new Board 1 capture verified five completed scans with zero new failures. [Validation](software-validation.md#founder-bench-i2c-root-scan-continuity)

- **DIAG-001 / PERF-003 (P0)** Founder .247 exposes a zero digital timer expiry baseline. Offline paused workload reports can require the count to stay unchanged. [Validation](software-validation.md#founder-paused-digital-timer-counter)

- **UI-013 / TEST-003** Founder .246 suppresses follow-on history reads when an in-flight response finishes in a hidden tab. The browser regression checks that a status reply reporting a restart resumes history reads on return. [Validation](software-validation.md#founder-dashboard-background-polling)

- **PERF-003 (P0)** The offline comparison checks fixture and sensor identity before comparing completed captures. The two paused Board 1 references exercised it. [Validation](software-validation.md#founder-comparison-of-paused-bench-captures)

- **PERF-001 / PERF-003 (P0)** Offline bench reports can cap the received HTTP body size for each recorded route. Board 1's retained five-minute reference exercised the daily-route check. [Validation](software-validation.md#received-http-body-limits-in-bench-reports)

- **HIST-005 (P2)** Founder .245 downloads the full cached live-history snapshot as compact JSON for offline analysis. [Validation](software-validation.md#founder-live-history-json-download)

- **INS-005 (P2)** An offline live-history comparison reports sensor medians before and after an observed output change, with checks for overlapping changes and incomplete evidence. [Validation](software-validation.md#offline-comparison-around-an-observed-actuator-change)

- **PERF-003 / TEST-004 (P0)** Board 1 on .190 completed 300.11 seconds of read-only workload with 61 paused samples, 60 successful workload reads and 300 seconds of uptime growth in one boot. Two additional samples passed the reported analog setpoint check. [Bench record](board-bringup.md#paused-board-1-read-only-reference-on-5-december-2026)

- **TEST-005 (P0)** Founder .244 passed the Founder build, controller host tests, all ten browser suites and offline app and first-flash verification. The shared Wi-Fi handover changes passed all three firmware builds on .238.

- **PERF-003 / TEST-004 (P0)** Paused bench captures and reports can require zero setpoints on both analog outputs. [Validation](software-validation.md#founder-analog-setpoints-in-paused-bench-reports)

- **PERF-003 (P0)** Offline reports can require an independently specified controller uptime advance in one boot, with evidence in every status sample. [Validation](software-validation.md#soak-recorder-terminal-record-consistency)

- **OTA-001 (P0)** Founder .244 counts error callbacks since boot. The bench checker can require a newly observed failure and the expected phase on the same paused boot. [Validation](software-validation.md#founder-ota-failure-receipts)

- **NET-002 (P1)** Founder .243 displays the configured OTA mDNS hostname in local System while station-only OTA is ready. Both installed boards resolved from Windows and returned distinct controller IDs after Board 2 power was restored. [Validation](software-validation.md#founder-ota-hostname-in-local-status)

- **HIST-006 (P1) · Software tested** Founder .242 adds typed event categories and combines category and warning filters in the dashboard. The four event areas, severity, valid or unknown time, wrap, deduplication and reboot-safe pagination have software coverage. [Validation](software-validation.md#founder-event-severity-and-warning-filter)

- **HIST-006 / API-002** Founder .241 can bind a paged event request to the current boot session so a reboot invalidates its cursor explicitly. [Validation](software-validation.md#founder-boot-session-checks-for-event-pages)

- **HIST-006 (P1)** Founder .240 classifies retained events by severity and adds a keyboard-operable warning filter. The event export retains all recorded entries. [Validation](software-validation.md#founder-event-severity-and-warning-filter)

- **OTA-002 (P2)** The offline builder creates a new stable or beta catalog from verified images and their embedded versions. [Validation](software-validation.md#founder-ota-catalog-creation)

- **SEC-004 (P0)** First-flash verification requires ordinary files for the manifest and every image, keeping the package self-contained. [Validation](software-validation.md#offline-founder-first-flash-manifest-signature-verification)

- **SEC-004 (P0)** The first-flash verifier can check a detached package-manifest signature. First-flash and OTA signatures use distinct namespaces. [Validation](software-validation.md#offline-founder-first-flash-manifest-signature-verification)

- **SEC-004 (P0)** The offline OTA selector verifies detached Ed25519 catalog signatures against an independently supplied publisher key before checking the release artifact. [Validation](software-validation.md#offline-founder-ota-catalog-signature-verification)

- **API-002 (P1)** Founder .239 classifies shared dashboard layout command failures with stable API error codes. [Validation](software-validation.md#founder-dashboard-layout-command-errors)

- **PERF-003 (P0)** Interim soak reports can detect when an open capture stops producing records. The retained Board 2 log exercised the stale-record check. [Validation](software-validation.md#soak-recorder-terminal-record-consistency)

- **SEC-001 / OTA-001 (P0)** Founder .238 scopes the ArduinoOTA listener and mDNS advertisement to station-only Wi-Fi and reopens them after WLAN recovery. [Validation](software-validation.md#founder-ota-station-only-listener)

- **PERF-003 / DIAG-001 (P0)** Founder .237 counts initialized MQTT sessions. The recorder can qualify one unchanged session across a steady-state workload, including reconnects between status samples. [Validation](software-validation.md#founder-mqtt-session-continuity-in-bench-reports)

- **OTA-001 / OTA-002 / SEC-004** Founder .236 embeds its status version in the application. Offline tools can require the record and compare it with the catalog or running firmware. [Validation](software-validation.md#founder-embedded-ota-version)

- **PERF-002 / PERF-003 (P0)** Founder .235 reports the shared dashboard layout route in snapshot telemetry. The paused recorder can include the route in its workload. [Validation](software-validation.md#founder-shared-dashboard-layout-download-timing)

- **OTA-001 (P0)** Read-only preflight receipts can pin the versioned shared dashboard layout for post-OTA comparison. [Validation](software-validation.md#shared-dashboard-layout-in-founder-ota-receipts)

- **UI-012 (P1)** Founder .234 keeps keyboard focus on a port or device button across status-driven updates. When the focused device disappears, the port editor remains reachable from the next focused control. [Validation](software-validation.md#founder-keyboard-focus-during-port-and-device-updates)

- **PERF-003 (P0)** The recorder writes an explicit operator abort on Ctrl+C. Automated final reports can fail on an incomplete capture without supplying a separate duration floor. [Validation](software-validation.md#soak-recorder-terminal-record-consistency)

- **TEST-005 (P0)** Founder .233 passed all three PlatformIO builds, both host runners, ten browser suites and offline application and first-flash verification.

- **PERF-003 (P0)** Reports can check the first send of an untouched history, snapshot or preview route with an explicit zero baseline and a subsequent measured send counter. [Validation](software-validation.md#founder-preview-response-checks-in-bench-reports)

- **DIAG-001 (P0)** Founder .233 shows incomplete history, preview and snapshot sends by group in System and the bounded diagnostics export. [Validation](software-validation.md#founder-http-route-send-diagnostics)

- **PERF-003 (P0)** Offline reports can qualify Founder preview response peaks and incomplete sends from the controller counters while a separate client runs the preview workload. [Validation](software-validation.md#founder-preview-response-checks-in-bench-reports)

- **PERF-003 (P0)** Offline soak reports check the final elapsed time and reconcile terminal sample, failure and uptime discontinuity counts before qualifying duration. [Validation](software-validation.md#soak-recorder-terminal-record-consistency)

- **PERF-003 (P0)** Offline reports can require unchanged MQTT transport write and receive-limit disconnect counters with complete sample coverage. A short paused Board 1 reference on .190 passed all nine read-only routes and terminal-record checks. [Validation](software-validation.md#mqtt-transport-counter-checks-in-bench-reports) [Bench record](board-bringup.md#paused-board-1-read-only-reference-on-5-december-2026)

- **CFG-003 (P1)** Founder .232 supports an explicit, revision-protected reset of the shared dashboard layout. [Validation](software-validation.md#founder-shared-dashboard-layout-reset)

- **SENS-005 (P2)** Founder .231 offers a trailing median overlay for live measurements, with explicit gap handling. [Validation](software-validation.md#founder-live-history-median-overlay)

- **OTA-002 (P2)** The offline release selector defaults to stable, verifies the selected Founder artifact and requires explicit beta and channel-switch choices. [Validation](software-validation.md#offline-founder-ota-channel-selection)

- **PERF-002 (P0)** Founder .230 bounds the write phase of read-only automation, climate-score and profile previews. [Validation](software-validation.md#founder-preview-socket-write-budget)

- **PERF-002 (P0)** Founder .229 applies the 250 ms socket write budget to history and snapshot bodies and headers. Each route tracks its incomplete sends and the offline report can require zero new failures under load. [Validation](software-validation.md#founder-history-and-snapshot-socket-write-budget)

- **CFG-002 (P1)** Founder .228 exports a bounded dashboard layout backup and previews it before local restore. [Validation](software-validation.md#founder-dashboard-layout-backup)

- **UI-002 (P2) · Software tested** Founder .227 saves and loads a shared card layout with revision checks. Local preferences remain available. Physical memory and latency measurements are open. [Validation](software-validation.md#founder-shared-dashboard-layout)

- **PROF-007 (P2) · Software tested** The offline profile library clones and archives validated files and restores an explicitly selected revision for paused review. [Validation](software-validation.md#portable-profile-revision-comparison)

- **PROF-007 (P2)** The host validator compares portable revisions of the same profile and lists changed metadata fields and role entries. [Validation](software-validation.md#portable-profile-revision-comparison)

- **API-002 / HIST-006** Founder .226 adds bounded event pages with an exclusive sequence cursor. Existing event calls retain their full response. [Validation](software-validation.md#founder-event-snapshot-pagination)

- **API-002 (P1)** Founder .225 and the legacy setup handler add stable Wi-Fi request errors for authorization, throttle, trial, scan and direct access. [Validation](software-validation.md#wi-fi-setup-http-request-errors)

- **INS-006 (P2)** Founder .224 detects sustained illuminance changes. The offline analyzer also checks possible opening and watering events against selected sensors and recorded outputs. Physical examples with independent observations remain open. [Usage and validation](software-validation.md#offline-opening-and-watering-patterns)

- **VS-005 (P2)** Founder .223 estimates sampled lux-hours for the last two completed local days with at least 75% coverage. Photon budgets remain open. [Validation](software-validation.md#founder-sampled-calendar-day-illuminance-exposure)

- **OLED-002 (P2) · Software tested** Founder .222 can rotate Home, Climate, Outputs and Fans while idle. Controller faults take priority. An encoder turn or press restores the previous screen. [Validation](software-validation.md#founder-idle-oled-carousel)

- **PERF-003 (P0)** Offline reports can cap client HTTP read time independently for status, history and snapshot routes. The retained Board 2 recording exercised the check. Board 1 still reported Pause, zero configured equipment and no broker session. [Validation](software-validation.md#client-http-read-limits-in-bench-reports)

- **SEC-004 (P0)** The first-flash verifier bounds manifest reads to 16 KiB and rejects duplicate fields in the manifest and its component entries. [Validation](software-validation.md#founder-first-flash-manifest-bounds)

- **SEC-004 (P0)** The first-flash verifier checks the standalone bootloader segment layout and image checksum and rejects partitions in the reserved bootloader and partition-table area. The actual .221 package and 135 Python tests passed. [Validation](software-validation.md#founder-bootloader-segment-and-checksum-verification)

- **SEC-004 (P0)** Offline verification requires the partition table checksum and erased padding after its end marker. The .221 first-flash package passed the check. [Validation](software-validation.md#founder-first-flash-partition-checksum-and-padding)
- **TEST-005 (P0)** Founder .221 passed the Founder build, controller host suite and all ten browser suites locally. GitHub PlatformIO also passed for .221. The refreshed offline package and 136 Python tests passed locally after the packaging changes. [Passing .221 GitHub run](https://github.com/grovahome/grova-cube-firmware/actions/runs/47496941240)

- **API-002 (P1)** Founder .221 distinguishes profile validation, firmware incompatibility, stale equipment revision and unavailable previews. [Validation](software-validation.md#founder-http-request-error-codes)

- **API-002 (P1)** Founder .220 adds machine-readable codes for operational HTTP request checks while retaining the status and acknowledgment fields. [Validation](software-validation.md#founder-http-request-error-codes)
- **TEST-005 (P0)** Founder .220 passed the Founder build, controller host suite and route checks locally. The earlier .217 GitHub run failed in the browser suite after compilation. Both .218 GitHub runs passed. [Failed .217 run](https://github.com/grovahome/grova-cube-firmware/actions/runs/47495719516) [Passing .218 run](https://github.com/grovahome/grova-cube-firmware/actions/runs/47496004937)

- **PERF-003 (P0)** The offline report can qualify a broker session in every status sample during a steady-state workload. [Validation](software-validation.md#founder-mqtt-session-coverage-in-workload-reports)

- **HUB-003 (P3) · Software tested** Founder .219 loads checksum-verified curated examples from the controller. It checks package metadata and sends a selected example through the existing role review and paused import. [Validation](software-validation.md#founder-bundled-profile-catalog)
- **TEST-005 (P0)** Founder .219 passed all three PlatformIO builds, the controller host suite, all ten browser suites, route and JavaScript checks, and 131 Python tests.

- **UI-012 (P1)** Founder .218 adds a keyboard skip link to the current content and a visible textarea focus outline. The Founder build, embedded JavaScript and all ten browser suites passed. The physical phone and screen-reader audit remains open. [Validation](software-validation.md#founder-keyboard-skip-link)

- **DIAG-001 (P0)** Founder .217 shows incomplete HTTP status sends since boot in System and in the bounded diagnostics download. [Validation](software-validation.md#founder-http-status-send-diagnostics)
- **PERF-003 (P0)** Offline reports distinguish missing, aborted and short recordings and show the last observed wall-clock time. [Bench report](board-bringup.md#board-2-sensor-soak)
- **TEST-005 (P0)** Founder .217 passed all three local PlatformIO builds, ten browser suites, embedded JavaScript syntax and 131 Python tests.

- **INS-003 (P2) · Software tested** Founder `.216` adds a read-only climate score with configurable ranges and weights for up to three exact series. It explains the contributions and withholds the score if any series lacks coverage. [Validation](software-validation.md#founder-weighted-climate-score)
- **TEST-005 (P0)** The `.216` checkpoint passed all three PlatformIO targets, both host runners, ten mocked browser suites, embedded JavaScript, 131 Python tests and the catalog validator.

- **HUB-001 (P2) · Software tested** CI and both production Founder profile previews pass shared schema-1 conformance cases. The host validator can check the same target firmware version as the controller. Unknown schema revisions are rejected before preparing a draft. [Validation](software-validation.md#founder-portable-profile-conformance)

- **HUB-002 (P2) · Software tested** The Git-tracked catalog indexes all four curated profiles with versioned metadata, licenses and checked SHA-256 digests. CI validates the index and each package. The documented pull-request workflow covers review of new library entries. [Catalog](../profiles/catalog.json) [Validation](software-validation.md#founder-profile-catalog)

- **Board checkpoint** Board 1 (.115) runs Founder .190 in ota_1. Board 2 (.118) remains on Founder .156 with the same boot ID. The 4 December capture ended at Windows shutdown after 57,060.06 seconds and 1,903 healthy samples. The 5 December retry ended with its command session. The owner accepted the 24-hour uptime test. The 5 December read showed 46 h 23 min of uptime in the same boot session. Workload measurements cover the recorded 15 h 51 min. [Bench record](board-bringup.md#board-2-sensor-soak)
- **CFG-001 / DIAG-004 (P0)** `.214` lets an explicit Pause repair a corrupt operation-intent record. The browser uses the existing Pause retry, keeps operation paused and requires a separate review to release it. [Validation](software-validation.md#founder-operation-intent-repair)
- **PERF-002 / PERF-003 (P0)** Offline reports can require firmware build, send and byte limits per read-only route. Board 2's retained evidence exercised the check with a since-boot status send peak of 3.94 s and a build peak of 17.8 ms. [Validation](software-validation.md#founder-http-response-limits-in-bench-reports)
- **PERF-002 (P0)** `.215` gives both status aliases one socket write budget for the header and body. The controller host verifies timeout, connection close and recovery. [Validation](software-validation.md#founder-status-socket-write-budget)
- **PERF-003 (P0)** The recorder retains incomplete status send counts, and the offline report can require complete evidence of zero new failures. [Validation](software-validation.md#founder-status-socket-write-budget)
- **TEST-005 (P0)** `.215` passed the Founder build, both host runners, ten browser suites and route checks. The standalone application and first-flash package passed offline verification.
- **CORE-005 / CFG-001 (P0)** `.213` persists both Pause records before saving fan settings. A fresh release from Pause closes the stored Rest gate before replacing the operation intent, then saves zero fan requests and commits the release. Host tests exercise split records and cold restart followed by explicit retry. [Validation](software-validation.md#founder-pause-and-release-write-order)
- **TEST-005 (P0)** The `.213` checkpoint passed all three local PlatformIO targets, both host runners, ten browser suites, embedded JavaScript and 124 Python tests. The standalone application and first-flash package passed offline verification.
- **PERF-002 (P0)** A temporary authenticated broker on the bench PC accepted paused Board 1 on `.190` and delivered status and virtual signals to a subscriber. The populated `.212` measurement is pending. [Live reference](board-bringup.md#bench-availability-on-4-december-2026)
- **PERF-002 / PERF-003 (P0)** Offline reports can check selected loop stages with independent limits and complete sample coverage. [Validation](software-validation.md#founder-loop-stage-limits-in-bench-reports)
- **TEST-005 (P0)** The branch CI passed for `fd4be7d` (Founder `.212`). The same checkpoint passed all three local PlatformIO targets, the controller host suite, ten browser suites and 124 Python tests. The first-flash package was assembled from the clean source checkpoint and verified offline. [Branch CI](https://github.com/grovahome/grova-cube-firmware/actions/runs/47381062240)
- **DIAG-001 (P0)** `.212` shows compact MQTT status sends in System and the allowlisted diagnostics download. [Validation](software-validation.md#founder-compact-mqtt-status-diagnostics)
- **CORE-005 / DIAG-004 (P0)** `.211` reports an incomplete Pause save while outputs stay off. The browser retries Pause and exports the warning. [Validation](software-validation.md#founder-incomplete-pause-persistence-warning)
- **PERF-003 (P0)** The offline broker report can require full status publishes throughout the qualified workload without a new compact fallback. [Validation](software-validation.md#founder-full-mqtt-status-qualification-in-offline-reports)
- **PERF-001 / MQTT-001** `.210` sends a marked operational MQTT summary when a full status exceeds the packet budget and counts successful summary sends. Full local status keeps equipment and events. [Validation](software-validation.md#founder-compact-mqtt-status-under-the-packet-budget)
- **OTA-001 / CFG-002** The read-only OTA checker records and compares the named virtual-sensor digest with its revision pinned across the export. Board 1 passed the same-boot equipment and virtual-sensor comparison. [Validation](software-validation.md#founder-virtual-sensor-ota-receipt)
- **SENS-001 / VS-002** `.209` uses one evaluation time for named virtual inputs and shares the physical snapshot timestamp in Status, Signals and history. [Validation](software-validation.md#founder-named-virtual-signal-evaluation-time)
- **SENS-001 (P0)** `.208` aligns selected aliases, environment shorthand and the physical climate preview with the device-row timestamp. Stale aliases retain source and age and omit a measurement value. [Validation](software-validation.md#founder-shared-timestamp-for-status-signal-quality)
- **SENS-001 (P0)** `.207` uses one monotonic time for physical sensor status rows and both physical history visitors. [Validation](software-validation.md#founder-consistent-physical-signal-freshness-snapshots)
- **SEC-004 / OTA-001 (P0)** The first-flash verifier also requires a usable secondary OTA slot sized for the packaged application. [Validation](software-validation.md#founder-secondary-ota-slot-in-first-flash-packages)
- **PERF-003 (P0)** The offline broker report can require complete failure counters and zero new status or virtual-signal snapshot failures. [Validation](software-validation.md#founder-mqtt-snapshot-failure-checks-in-offline-reports)
- **TEST-005 (P0)** The workflow pins Python 3.11 and PlatformIO Core 6.1.19 to the locally validated toolchain.
- **DIAG-001 / SEC-003 (P0)** `.206` shows separate MQTT status and virtual-signal publish counts and timings in System and the allowlisted diagnostics download. [Validation](software-validation.md#founder-mqtt-publish-diagnostics-in-system)
- **OTA-001 (P0)** The read-only checker can require a new boot relative to preflight and valid health across the equipment export. The paired positive and negative checks ran on paused Board 1. [Validation](software-validation.md#founder-post-update-boot-and-health-checks)
- **SEC-004 / OTA-001 (P0)** The offline first-flash verifier checks the reserved two-sector OTA data region and the size of `boot_app0.bin` against it. [Validation](software-validation.md#founder-first-flash-ota-metadata-layout)
- **CORE-005 / CORE-002 (P0)** `.205` lets a dispatched global Pause or Stop all cancel automatic recovery during a Wi-Fi trial or OTA inhibit. The host verifies the OTA latch and Pause through restart. [Validation](software-validation.md#founder-explicit-pause-during-output-interlocks)
- **MQTT-002 (P0)** `.204` retains boot-bound MQTT command IDs through expiry, even when other commands fill the ordinary duplicate cache. Stamped stops remain available when every output reservation is in use. [Validation](software-validation.md#founder-mqtt-output-replay-window)
- **SEC-002 (P0)** `.203` applies same-origin checks to control and all three operational POST previews when a browser supplies an Origin. Host checks cover rejection before body reads, matching-origin dispatch and a local client without Origin. [Validation](software-validation.md#founder-operational-post-origin-checks)
- **SEC-003 (P0)** `.202` keeps the board IP and broker configuration details in local status. MQTT retains the boot ID and equipment revision for command binding. [Validation](software-validation.md#founder-mqtt-status-privacy)
- **PERF-003 / MQTT-001 (P0)** `.201` records independent successful MQTT status and virtual-signal sends. An offline report can require progress and cap each send peak separately. [Validation](software-validation.md#founder-mqtt-publish-qualification)
- **MQTT-002 (P0)** `.200` requires the current boot session for MQTT output-enabling commands and RTC configuration. Stamped stops still work without a boot ID. The existing legacy dashboard needs a Founder command adapter before it can release operation over MQTT. [Validation](software-validation.md#founder-required-mqtt-boot-session)
- **PERF-003 (P0)** the recorder retains per-sample output evidence. A fresh Board 1 log passed the independent Pause and all-seven-zero check. [Validation](software-validation.md#founder-recorder-output-evidence)
- **CORE-005 / TEST-003 (P0)** `.199` binds browser operation release to the reviewed boot session and equipment revision. A change disables the open confirmation, and stale requests fail at dispatch. [Validation](software-validation.md#founder-reviewed-operation-release)
- **TEST-005 / SEC-004 (P0)** `.199` passed the Founder build, controller host and browser checks. The verified first-flash package was assembled from clean commit `2bbe219`. The latest completed branch CI at this checkpoint passed for `6d4795f`; the `.199` run was still in progress at the recheck. [Package](software-validation.md#founder-reviewed-operation-release) [Branch CI](https://github.com/grovahome/grova-cube-firmware/actions/runs/47326348657)
- **PERF-003 (P0)** `--report --interim` checks sample health and all selected limits through the latest complete row of an open recording. Board 2 passed the interim checks. The 24-hour command still requires the completed recording. [Validation](software-validation.md#founder-interim-soak-checks)
- **MQTT-001 / PERF-002** `.198` counts and measures status and virtual-signal MQTT snapshots independently. The host acceptance covers caps, separate timing, failures and recovery. [Validation](software-validation.md#founder-virtual-mqtt-telemetry-acceptance)
- **SENS-002 / VS-002** software acceptance covers same-address mux lanes, exact restored VPD inputs, alias changes and recovery without implicit remapping. [Validation](software-validation.md#founder-exact-sensor-and-virtual-binding-acceptance)
- **PROF-004** four curated examples pass schema validation and the paused Founder binding preview. Their guides describe the assumptions and hardware limitations. [Validation](software-validation.md#founder-curated-profile-examples)
- **HIST-004 / PERF-002 / PERF-003 (P0)** `.197` exposes capture timing and count independently of history HTTP. The offline report can require observed captures and a since-boot peak cap. [Validation](software-validation.md#founder-history-capture-timing)
- **HIST-002** software acceptance covers coverage, rollover and clock correction on all three aggregate tiers. Persistence and long-running physical qualification remain open. [Validation](software-validation.md#founder-aggregate-retention-acceptance)
- **UI-004** `.196` completes software acceptance of source-specific sensor status and removal impact. The editor names direct and affected dependent rules before removal. [Validation](software-validation.md#founder-sensor-dependency-acceptance)
- **DIAG-004 (P0)** `.195` completes software acceptance of startup checks. Corrupt optional climate inputs and targets use defaults and produce a repairable warning. The host distinguishes missing optional hardware or an unavailable clock from storage and output failures that block release. [Validation](software-validation.md#founder-startup-diagnostics-acceptance)
- **TEST-005 (P0)** the branch CI run for `.192` passed all three targets, host and browser suites, route and profile checks, offline package verification and the compile-only legacy pump job. The first-flash package also verified locally from the clean source commit. [Validation](software-validation.md#founder-ci-acceptance)
- **UI-006 / UI-012** `.194` completes software acceptance of the nested condition editor. Keyboard add and touch removal place focus on a usable condition operator. [Validation](software-validation.md#founder-nested-condition-editor-acceptance)
- **HIST-004 / PERF-002 (P0)** `.193` prunes the live history ring using one retained count per series. Each capture checks at most 64 outgoing slots for expiry. [Validation](software-validation.md#founder-history-ring-pruning)
- **PERF-001 / PERF-003 (P0)** Board 1 passed a 100.11-second paused reference with nine read routes, 21 healthy status samples and three valid sensors. The representative equipment and broker measurements still require their bench fixtures. [Board measurements](board-bringup.md#bench-availability-on-4-december-2026)
- **UI-001 / UI-007 / UI-008** `.192` completes software acceptance for responsive measurement cards, the single- and dual-series chart and its event timeline. The chart exports the plotted aggregate means, and event markers update with status and show the recorded event number. [Validation](software-validation.md#founder-dashboard-cards-and-chart-acceptance)
- **UI-013 / TEST-003** `.191` suspends timed dashboard requests while the tab is hidden. Returning requires a fresh status response before controls are available and detects restarts from the controller boot session. [Validation](software-validation.md#founder-dashboard-background-polling)
- **TEST-005 / SEC-004 (P0)** the current `.190` checkpoint passed all three PlatformIO targets, Founder host coverage, ten browser suites, 111 Python controller tests and portable profile validation. The first-flash package built from clean commit `77fbaf7` passed offline verification. [Validation](software-validation.md#founder-aggregate-ranges-in-the-measurement-chart)
- **UI-007 / HIST-002** `.190` switches the existing chart between live values and the 24-hour, seven-day and 30-day aggregate tiers. The evaluation and target controls can be collapsed. [Validation](software-validation.md#founder-aggregate-ranges-in-the-measurement-chart)
- **NET-003 / UI-010 (P0)** `.189` offers an explicit, verified hardware-clock write from paused local setup. Failed writes retain the running time, and NTP retains priority on return. [Validation](software-validation.md#founder-explicit-manual-hardware-time)
- **CORE-006 / CFG-001 (P0)** `.188` validates the exact persisted equipment record with the strict JSON reader and allocates only its stored length. Host tests cover recovery and Pause on corrupted records. [Validation](software-validation.md#founder-exact-stored-equipment-json)
- **PERF-003 (P0)** the recorder report checks wall-clock sample gaps independently of elapsed gaps. The active Board 2 sample passed both interim checks. [Validation](software-validation.md#founder-recorder-wall-clock-coverage)
- **PERF-002 / MQTT-001 (P0)** `.187` spreads periodic status and virtual-sensor sends across separate loop passes. Host tests cover independent fallbacks and reconnect; live broker timing remains open. [Validation](software-validation.md#founder-mqtt-publishes-at-most-one-periodic-snapshot-per-pass)
- **SEC-004 / TEST-005 (P0)** the first-flash verifier checks the complete OTA application and erased gaps outside the declared components. Package staging protects the existing destination from validation failures. All 110 Python controller tests passed. [Validation](software-validation.md#founder-first-flash-application-integrity-and-erased-gaps)
- **UI-010 / TEST-003** `.186` hands off first-time network setup to device assignment, an optional profile and explicit operation review. Browser tests cover the paused flow and read-only navigation. [Validation](software-validation.md#founder-guided-setup-handoff)
- **UI-010 / NET-001 / SEC-001** `.185` saves a paused direct Wi-Fi setup, exposes the controller on the protected AP and changes to station mode only after a successful home Wi-Fi trial. Host and browser checks cover the new flow. Phone and radio acceptance remain open. [Validation](software-validation.md#founder-direct-access-commissioning)
- **PERF-001 / HUB-004 (P0)** `.184` generates profile candidates from cached source quality and builds the import draft in the response document. Host coverage includes the larger catalog, stale sources, response caps and paused import. [Validation](software-validation.md#founder-profile-preview-memory)
- **PERF-001 (P0)** `.183` builds compact virtual-sensor snapshots for Signals and MQTT one row at a time. The eight-slot host fixture verifies the compact response and recovery after an eighth-row write failure. [Validation](software-validation.md#founder-compact-virtual-sensor-snapshot-memory)
- **PERF-003 (P0)** bench reports reject concatenated recordings and preserve interim inspection. The recorder checks typed health during preflight. All 107 Python controller tests passed. [Validation](software-validation.md#founder-bench-recording-boundaries)
- **PERF-003 / PERF-002 (P0)** offline reports can qualify observed MQTT TCP, handshake and worker stack limits and require an active-session sample. The recorder and report count empty workload responses as errors. All 105 Python controller tests and portable profile validation passed. [Validation](software-validation.md#founder-broker-bench-report-limits)
- **NET-003 / TEST-003 (P0)** `.181` confirms browser time in System and sends it to the paused controller with the current boot ID. [Validation](software-validation.md#founder-browser-time-while-paused)
- **NET-003 (P0)** `.180` offers a local paused command for temporary manual time. A valid NTP update replaces this monotonic source. [Validation](software-validation.md#founder-paused-manual-time)
- **DIAG-001 / PERF-003 (P0)** `.179` includes rejected MQTT frames in System, diagnostics exports and the bench recorder. Legacy samples retain their existing receive deadline metrics. [Validation](software-validation.md#founder-mqtt-rejected-frame-diagnostics)
- **PERF-002 (P0)** `.178` assembles connected MQTT frames across loop passes with a byte budget per pass and a separate incomplete-frame deadline. [Validation](software-validation.md#founder-incremental-mqtt-receive)
- **PERF-001 / HUB-004 (P0)** `.177` constructs the equipment backup and profile import configuration without producing an intermediate backup string. [Validation](software-validation.md#founder-direct-equipment-backup-construction)
- **PERF-002 / MQTT-002 (P0)** `.176` reuses the command reader's validated ID in MQTT acknowledgments. Outcome and fallback acknowledgment tests pass with simulated transport. [Validation](software-validation.md#founder-single-pass-mqtt-command-decoding)
- **CORE-006 / CFG-001 (P0)** `.175` validates complete equipment and backup identifiers before storage and uses strict JSON for automation drafts. Timed device commands also validate the whole event ID before reservation. [Validation](software-validation.md#founder-equipment-identity-and-draft-validation)
- **OTA-001 (P0)** the bench OTA check verifies that the identity, boot session, running slot and paused state match on both sides of a successful equipment export. The read-only check passed on board 1. [Validation](software-validation.md#founder-ota-equipment-read-and-boot-session)
- **SEC-002 (P0)** `.174` checks the complete decoded MQTT settings before writing storage or disconnecting a session. [Validation](software-validation.md#founder-mqtt-settings-text-validation)
- **SEC-002 / CORE-006 (P0)** `.173` shares one strict JSON object reader across Founder control and portable profile previews. Invalid syntax, malformed Unicode and duplicate keys are rejected before a command can change state or consume its ID. [Validation](software-validation.md#founder-shared-strict-json-intake)
- **PERF-001 / TEST-004 (P0)** both `.156` boards had zero configured slots and rules in the pinned preflight. Board 2 now has two sensors and a fixed location. The populated memory measurement still needs the equipment configuration, verified supply and load isolation. [Bench record](board-bringup.md#memory-margin-bench-availability-on-3-december-2026)
- **PERF-003 (P0)** offline reports independently pin board, ELF, slot, revision and boot session across all samples, in addition to inventory floors and exact sensor sources. Board 2's first 62 samples matched its expected boot session. [Boot verification](software-validation.md#founder-pinned-bench-boot-session) [Source qualification](software-validation.md#founder-exact-sensor-qualification)
- **PERF-002 (P0)** `.171` runs both TCP dialing and the MQTT broker handshake in the connection worker. The control loop picks up the finished session and owns subscription, commands and telemetry. Live broker timing and stack margin remain open. [Worker validation](software-validation.md#founder-mqtt-handshake-worker)
- **DIAG-001 / PERF-003 (P0)** System and the soak recorder now distinguish DNS, TCP and broker handshake and retain the connection worker stack margin. [Diagnostics validation](software-validation.md#founder-mqtt-connection-phase-diagnostics)
- **DIAG-001 (P0)** System and the diagnostics export show broker lookup and transport counters plus timed digital cutoff counts and firmware lag. The browser fixtures reject invalid or private fields. [MQTT transport diagnostics](software-validation.md#founder-mqtt-transport-diagnostics-in-system) [Digital cutoff diagnostics](software-validation.md#founder-digital-cutoff-diagnostics-in-system)
- **DIAG-004 / CORE-004 (P0)** `.162` reports the first prerequisite blocking a pending automatic restart. Host and browser tests cover waiting for time, setup, and the absence of a blocker after the waiting state ends. [Resume diagnostics](software-validation.md#founder-pending-resume-diagnostics)
- **HUB-004 / CORE-006 (P0)** the portable schema and Founder previews agree on integral numeric values. Local drafts store validated portable integer fields as integers. [Profile validation](software-validation.md#founder-portable-profile-integer-compatibility)
- **TEST-005 (P0)** the controller host suite runs checked-in portable examples through the Founder HTTP bindings preview in Pause. Schema coverage continues in the package validation job. [Profile example coverage](software-validation.md#founder-portable-examples-through-http)
- **HIST-004 / PERF-003 (P0)** the `.165` dashboard shows mini-history sample progress after restart. The bench report can enforce a coverage gap separately for each workload route, including the beginning and end of a completed run. [Mini history](software-validation.md#founder-mini-history-warm-up) [Workload coverage](software-validation.md#founder-workload-route-cadence-in-offline-reports)
- **NET-003 (P0)** `.166` checks the RTC calendar range before writeback, reports RTC read success and identifies an invalid clock snapshot as having no time source. Clock tests cover the hardware boundary and periodic work across millisecond wrap. [Clock validation](software-validation.md#founder-rtc-calendar-boundary-and-timing)
- **MQTT-002 (P0)** Founder rejects retained MQTT frames at intake and exposes a discard count. Since `.168`, clients can bind HTTP or MQTT commands to the observed boot session. [MQTT intake](software-validation.md#founder-retained-mqtt-frame-rejection) [Command boot binding](software-validation.md#founder-command-boot-binding)
- **SEC-001 (P0)** `.169` keeps normal status, history and snapshot data off the setup interface. The provisioner continues to use its existing WLAN routes. [Setup interface validation](software-validation.md#founder-setup-interface-data-boundary)
- **PERF-001 / PERF-003 (P0)** status builds one temporary row at a time for equipment and named virtual sensors. Reports can pin board, build, slot and revision and require equipment, rules, sensors, memory, cadence, loop timing, route coverage, HTTP counts and duration. The `.92` read-only reference reached all nine routes in 100.08 seconds with zero read errors. [Status validation](software-validation.md#founder-virtual-sensor-row-status-memory)
- **PERF-002 / CORE-004 / SENS-001 (P0)** AHT20, BME280 and VEML7700 initialization yield across sensor passes. SCD41 polls at a bounded cadence, and root discovery requires mux isolation and a complete initial inventory. Selected signals expire during root scans. System reports mux state, scan age and faults. [Sensor architecture](architecture.md#i2c-devices)
- **CORE-002 / NET-003 / DIAG-002 (P0)** simulated coverage verifies digital cutoff retention, Pause on unknown resets, valid RTC writeback and both analog test ports' cooperative stop. [Pulse and reset](software-validation.md#founder-pulse-cutoff-and-unknown-reset-handling) [Clock](software-validation.md#founder-sntp-and-rtc-writeback-range) [Analog ports](software-validation.md#founder-scan-freshness-and-analog-port-tests)
- **PERF-001 / TEST-004 and PERF-002 (P0)** Board 1 passed the representative memory check on .190 and the populated MQTT workload on .248 after the snapshot write fix. [Memory and broker measurements](board-bringup.md#board-1-populated-memory-and-mqtt-workloads-on-5-december-2026) · [MQTT acceptance](board-bringup.md#perf-002-fix-and-hardware-acceptance-on-founder-248)

Audit baseline: `4fa7c7a` on GitHub `main`, dated 29 November 2026.
Target: `grova_founder_s3` on the GROVA Core ESP32-S3. The historical
`founder-dev.20261125.1` checkpoint and later board installs are recorded in
[board bring-up](board-bringup.md).
This document is the feature matrix and the prioritized implementation backlog.

## Product boundary

GROVA Core is the product. The Cube demonstrates one environment. The same
local controller should support growing, water and air management, terrariums,
storage and monitoring across supported hardware. Application-specific behavior
belongs in declarative profiles and explicit sensor and equipment bindings.
Core control, configuration and history work locally. Optional MQTT, integrations
and profile sharing extend local operation. Profile sharing never gates it.

## Repository audit and evidence

| Area | Verified baseline and decision |
| --- | --- |
| Build and boundaries | [PlatformIO](../platformio.ini) selects the integrated S3 app, isolated S3 bring-up and separate V1 reference. Review `src/controller/` first; shared fan, signal, Rest and WLAN sources also affect V1. Keep legacy-only MQTT, pump and grow-mode features out of S3 status claims. |
| Hardware | [Board definition](../include/boards/grova_core_s3.h) and [schematic and pinout](hardware/core-s3/README.md) identify the N16R8, TCA9548A, RV-3032 and fixed output capabilities. Switches use GPIO4/5/6 (12 V / 5 V / 12 V), analog GPIO7/40 and PWM/tacho GPIO10–13. Verify the actual assembly and electrical limits before changing or energizing any interface. ADC, 1-Wire, RS485, UART and protection pins require feature-specific qualification. |
| Sensor ownership | `devices.cpp` owns bounded physical probing and exact readings keyed by type, mux lane and I²C address. `signal_registry.cpp` holds six selected quantities. Rule source bindings and history series use exact instances. Climate input pairs use one resolver for cached single-device and independently sampled mixed-device values. |
| Actuator ownership | `equipment.cpp` owns assignment, modes and lifecycle; `outputs.cpp`, `timed_digital.cpp` and the shared fan driver own actuation. OLED service tests are a bounded exception while paused. Retain the independent timed digital cutoff and evaluate generic output, fan and service paths together. |
| Rules and state | [Automation](automation.md), [scheduling](scheduling.md) and [command safety](command-safety.md) describe existing limits, hysteresis, priority, sensor fallback, local intent and timed journal. Board-specific safety OFF during boot/setup/OTA differs from a validated running fallback. Sensor regulation currently also depends on valid time in the coordinator. |
| Persistence and history | [History and backup](history-backup.md) documents schema/revision, paused restore and a RAM ring. Equipment payload is capped at 12 KiB and backup handling at 16 KiB. Per-actuator rule cap is six, daily plan cap eight slots, event ring 64 records. Recent history has 120 captures at 30 s and 64 series. No persistent time-series storage is implied. |
| Local interfaces | Embedded web status/control, history and configuration routes, device/WLAN wizards, responsive layout and [OLED/encoder controls](display-ui.md) are present. The versioned [API](api.md) distinguishes Founder routes from V1. OLED and HTTP share the application policies where possible. |
| Network and trust | `wifi_ota.cpp`/`wifi_web.cpp` implement protected provisioning and retries. `controller/network.cpp` implements optional MQTT telemetry, status, acknowledgement and commands. Normal LAN writes rely on network trust. HTTP request checks and MQTT deadlines are different concerns from authentication, encryption and reboot-safe replay protection. |
| Releases and evidence | [Changelog](../CHANGELOG.md), [validation](software-validation.md) and [hardware record](board-bringup.md) separate new features, simulated tests and real checkpoints. USB/OTA, I²C and some RTC/WLAN checks exist. Full loads, analog calibration, tachometer faults, recovery and soak tests remain open. |
| Quality assurance | [Test guide](../tests/README.md) and [CI](../.github/workflows/platformio.yml) cover host, browser and builds of all environments. The embedded legacy pump job compiles only. CI passing is software evidence. |
| Board blockers | The H2/U10-EN supply issue and GPIO46/R58 strap interaction remain board-specific acceptance items. A successful USB flash alone does not close manual recovery or supply-path validation. See [bring-up](board-bringup.md#1-power-and-boot). |

## Approved architecture and remaining implementation work

The [13 decisions of 18 December](founder-decisions.md) set the product
direction. Each affected row links to its numbered decision. Implementation
and evidence still follow the acceptance criteria in that row.

- **Authority and state.** Apply the [output authority rules](architecture.md#output-authority-on-the-esp32-s3)
  to manual, scheduled, fan and paused test requests. Qualify the
  protection and fallback for each load separately.
- **Signal addressing.** Existing display aliases and exact rule bindings
  serve different purposes. Preserve the persisted source strings while a
  stable instance+quantity key and quality contract are introduced.
  Require confirmation before rebinding automation after a detected
  sensor replacement. Review calibration separately.
- **Time and failure boundaries.** Keep safety cutoffs on monotonic time.
  Preserve the [opt-in clock-loss policy](automation.md#continuous-sensor-control-during-clock-loss)
  for continuous sensor control. Measure cooperative loop blocking before adding
  asynchronous services or more simultaneous clients.
- **Configuration and trust.** A board backup, a portable profile and
  diagnostic evidence have separate scopes. Keep imports paused through
  review and save. Require explicit release. Apply the approved access
  model to future operational commands and preserve offline recovery.

## Matrix legend

Status is the strongest demonstrated milestone for the stated scope.
**Not started**, **Partially implemented**, **Implemented**, **Software tested**,
**Hardware validation pending**, **Hardware validated** and **Blocked** distinguish
implementation, tests and measured evidence. A row with **H** still needs the
listed bench evidence even when its current subset has passed software tests.
An implementation-only or compilation-only result does not count as a test.
Published hardware claims need observations for the relevant build, board and load.

Flags: **G** technical foundation available, **N** feature absent, **S** software
test missing for the target scope, **H** hardware validation missing, **A**
architecture decision needed. “Already fully available” is assessed per explicit
subset, for example the current bounded RAM history and equipment backup.
A broad row can remain partial even when those subsets are fully available.
The tests column specifies what must pass to close the row. The hardware column
uses — for work with no distinct bench gate beyond its dependencies.

A row marked **Software tested · H** counts toward development while
hardware validation remains open. The [Action long runs](#action-after-development)
can remain open at 100% development. Report their results separately
from development progress and retain the hardware flag until the
required evidence is available.

P0 = safety, stability, architecture; P1 = core customer value; P2 = maturity;
P3 = long-term. Dependencies are sequencing prerequisites for the next slice,
not a requirement to finish every long-term item in a parent feature first.

## Delivery sequence

1. **Founder stabilization (P0).** Keep the build baseline. Audit actuator
   entry points and specify Rest, maintenance, fault and emergency precedence.
   Define LAN/MQTT trust boundaries and command replay requirements. Instrument
   loop, heap and stop latency. Record board-specific validation separately.
2. **Signal foundation (P0/P1).** Unify freshness classification first. Next
   define stable instance+quantity keys and resolve exact physical samples
   without changing persisted rules. Add a bounded dependency graph with
   age/skew checks. Ship reference-tested air VPD, dew point and absolute
   humidity in small slices. Then connect the existing rule engine, histories
   and clients to one computed value.
3. **Dashboard (P1).** Improve compact sensor cards, coverage and keyboard/mobile
   navigation first. Add configurable widgets and event markers when the
   underlying metadata and history tiers exist.
4. **Advanced automation (P1/P2).** Introduce typed comparisons and bounded
   conditions, then dry run and multi-action arbitration. Curves precede PID.
   Preserve simple mode and current timed protections.
5. **Profiles (P1/P2).** Define roles, schema and validators first. Reuse the
   preview/backup/paused import sequence. Add curated examples after acceptance.
6. **Insights (P2).** Grow the existing ring with aggregates and coverage,
   then add local trends, summaries and evidence-qualified suggestions.
7. **Connect (P1/P2).** Harden existing Wi-Fi, clock and MQTT early. Add full
   integration contracts, discovery and external sources once identity and
   network budgets are stable.
8. **Dynamic profiles and community (P2/P3).** Add restart-safe phases, zones
   and journals before optional sharing services.
9. **Adaptive systems (P3).** Validate read-only models and suggestions first.
   Any predictive or distributed actuation stays opt-in and bounded by the
   existing actuator and safety policies.
10. **[Action](#action-after-development) after 100% development.** Run the
    72-hour, 7-day and 30-day workload checks on a qualified setup.

## First P0 implementation slice

`SENS-001` / `CORE-006`: use a shared pure signal-quality classifier for
automation evaluation, rule diagnostics and event handling. A sample with no
known age is missing. An aged sample is stale at the existing ten-second
boundary. A recent sample rejected by its producer or non-finite is invalid.
Existing supported IDs, the selected-signal registry, rule bindings, public
diagnostic labels and actuation policy are preserved. The classifier is a
reusable prerequisite for virtual inputs. The physical resolver was added in the
following slice. Explicit offline and warm-up states, timestamp alignment and
the derived graph remain open.

### Evidence for this slice

The audited GitHub commit passed [PlatformIO CI](https://github.com/grovahome/grova-cube-firmware/actions/runs/45568397350).
This working change passed all three PlatformIO builds (Founder S3, S3 bring-up
and legacy V1), both host runners, embedded JavaScript syntax and all ten mocked browser suites. The new
classifier assertions cover unknown age, valid zero, the exact stale threshold,
invalid producer values, NaN and infinity. Bench acceptance remains open.

Next small implementation steps:

1. Completed for the scheduled pump slice. Documented the current
   [output authority](architecture.md#output-authority-on-the-esp32-s3).
   Host regressions cover schedule versus manual start, setup, Pause, same-event
   replay prevention and the OTA latch. The registered OTA callback is tested
   separately through host adapters. Full hardware validation and future system
   modes remain open under CORE-002 and CORE-005.
2. Completed for physical inputs. The exact-instance resolver reads the existing
   cache by persisted source and quantity. Tests cover distinct readings at the
   same I²C address on two ports, loss/recovery and the stale boundary.
3. The [status API](api.md#physical-signal-references) exposes per-measurement
   quality, age and sample time with the existing source and quantity IDs.
   The selected alias still feeds the existing overview and other consumers.
4. Completed for the initial air calculations. The read-only
   [virtual climate preview](virtual-sensors.md) uses one exact physical pair
   and reports the oldest input timestamp. The formulas are tested with
   reference vectors and dry, saturated, stale and misaligned input cases.
5. Added independently selectable, persisted physical inputs for the
   single climate preview. Host coverage includes validation, write failure,
   reload and a missing configured source.
6. Added the stable `climate.air_vpd_kpa` quantity for PWM fan rules. The
   physical source is part of the binding. The device cache feeds the overview,
   existing automation and event diagnostics. Host tests cover rule demand,
   stale fallback, recovery and Pause. Electrical fan acceptance remains open.
7. The same source and quantity are recorded in the bounded RAM history.
   Existing output metrics retain their identities. Stale readings remain
   gaps, and new VPD series are added after physical and output series.
8. The OLED Climate screen shows the same preview in kPa. Host tests exercise
   landscape, portrait and the unavailable placeholder.
9. Named virtual climate sensors reuse exact physical references and the
   existing evaluator, with a versioned eight-entry store and stable IDs.
   Host tests cover failure to persist, reload, duplicate names, capacity,
   deleted-ID non-reuse and stale values without implicit source switching.
10. Named air VPD feeds PWM fan rules through a controller-qualified key.
    In-use inputs cannot change or be removed. The bounded RAM history
    records named VPD, dew point and absolute humidity under that key.
    Exact physical VPD bindings retain their original semantics.
11. Scoped named-sensor backup and paused restore preserve identities and exact
    input pairs. New keys are independent of the numeric ID counter. Host
    tests cover legacy migration, erase simulation, wrong board, a bound
    input edit, corrupt storage and failed writes.
12. Added the first typed virtual dependency for dew point margin. The
    compiler rejects missing names, cycles and chains longer than three named
    entries before commit. Storage versions 1 and 2 migrate without rekeying.
13. Added leaf VPD with a measured leaf temperature or an explicit estimated
    offset. Status, backup and history preserve the distinction. Tests cover
    reference values, misaligned samples, expiry, migration and restore.
14. Estimated wet-bulb temperature uses the existing selected air inputs and
    history, with range checks and a saturation boundary test.
15. Temperature and relative humidity differences compare two user-assigned
    physical source pairs from named climate sensors. Each quantity applies its
    own freshness and timing checks. Publish results and gaps in RAM history.
16. CO₂ comparison uses two distinct physical CO₂ bindings, separate timing
    checks, history and backups. Run hardware comparison with two real sensors
    once available.
17. Ventilation drying potential compares humidity mixing ratios using
    explicit standard pressure or selected station-pressure sources.
    Status and history preserve the distinction.
18. Named virtual signals share quantity IDs, units and freshness across
    status and history. The web sensor cards display each quantity's quality.
    The existing named air VPD rule consumes the same sample.
19. PWM fans can use named dew point or absolute humidity through the
    shared signal and rule paths. Validate ranges and use the configured
    fallback for an unavailable sample.
20. Expose a bounded MQTT snapshot of named virtual readings, reusing
    the HTTP signal IDs and units. Validate deletion and unhealthy storage
    semantics before adding Home Assistant discovery.
21. Qualify pressure-backed comparisons, multiple simultaneous dependents,
    PWM ventilation control and broker interoperability on hardware.

The physical signal slice passed the Founder S3 build and controller host suite.
The host bus test used different temperatures at the same address on two mux
channels and checked exact binding, the freshness boundary and recovery.
Real sensor removal and MQTT payload size with a fully populated inventory
remain to be measured.

The virtual climate preview and fixed source selection passed the S3 build,
controller host tests and all ten browser suites. The
[29 November OTA checkpoint](software-validation.md#virtual-climate-preview-checkpoint--29-november-2026)
records live same-source and cross-port readings on one controller. This covers
the read-only preview and leaves general rule integration and instrumentation
validation open.

The PWM-fan VPD rule, per-source RAM history and OLED preview passed the S3
build, controller host suite and all ten browser suites. The
[live checkpoint](software-validation.md#vpd-rule-and-history-checkpoint--29-november-2026)
confirms real VPD in the history API. Actual fan output under load and visual
OLED acceptance on the panel remain open.

The named virtual sensor store passed the S3 build, controller host suite
and all ten browser suites. The [live named-sensor checkpoint](software-validation.md#named-virtual-sensor-checkpoint--29-november-2026)
confirms distinct physical input pairs and stable IDs across rename.

Named rule bindings and history passed the S3 build and both controller and
browser checks. The [live history checkpoint](software-validation.md#named-history-and-rule-checkpoint--29-november-2026)
confirms all three named readings on the paused board. Fan demand, fallback
and configuration guards were checked in the host suite.

Virtual-sensor backup and identity migration passed the S3 build, host suite
and browser suites. The [live recovery checkpoint](software-validation.md#virtual-sensor-recovery-checkpoint--29-november-2026)
confirms an export/restore round trip with the same source identity via the
production API. Full erase is covered by host simulation.

Typed dew point margin dependencies passed the S3 build, host and browser
checks. The [live dew point margin checkpoint](software-validation.md#dew-point-margin-checkpoint--29-november-2026)
confirms a named dependency, measured values in status and history, and the
versioned backup. Surface instrumentation and load tests are still open.

Leaf VPD passed the S3 build, controller host tests and browser suite.
The [live leaf VPD checkpoint](software-validation.md#leaf-vpd-checkpoint--29-november-2026)
confirms separate measured-input and estimated history streams and the
version-3 backup. The test used an air sensor as input for both modes.

Estimated wet-bulb temperature passed the S3 build, controller and browser
checks. The [live estimate checkpoint](software-validation.md#wet-bulb-estimate-checkpoint--29-november-2026)
confirms reported status and history from real input samples. Comparison
with an independent wet-bulb instrument remains open.

The temperature and relative humidity comparison passed the S3 build,
controller host and browser suites. The
[live comparison checkpoint](software-validation.md#climate-comparison-checkpoint--29-november-2026)
confirms two real source pairs, separate history series and the version-4 export.

The CO₂ comparison passed the S3 development build, controller host tests
and all ten browser suites. The
[software validation](software-validation.md#co₂-comparison-development-build--29-november-2026)
covers pair selection, input expiry, recovery, backups and history. A
second physical CO₂ source is needed for a live comparison.

Ventilation drying potential passed the S3 build, controller host tests
and all ten browser suites. The
[live standard-pressure checkpoint](software-validation.md#ventilation-drying-potential-checkpoint--29-november-2026)
confirms the result from two real input pairs, the estimated history series and
the format-6 export. Validation with measured pressure remains open.

Named virtual signal metadata and freshness passed the S3 development
build, controller host suite and all ten browser suites. The
[software validation](software-validation.md#named-climate-signal-development-build--29-november-2026)
records API, history and browser coverage for that checkpoint.

Named dew point and absolute humidity rule bindings passed the S3 build,
controller host suite and all ten browser suites. The
[software validation](software-validation.md#named-climate-pwm-rules-development-build--29-november-2026)
covers validity, stale-input fallback and recovery. A live fan-load test
remains open.

The compact MQTT snapshot passed the S3 build, controller host suite and
all ten browser suites. The
[software validation](software-validation.md#named-climate-mqtt-development-build--29-november-2026)
covers full sensor capacity, shared signal payloads, deletion, cadence and
reconnect using a simulated transport. Live broker delivery remains open.

The Climate menu's calculated and named sensor pages passed the S3 build
and host OLED checks for portrait and landscape. The
[OTA checkpoint](software-validation.md#oled-climate-navigation-checkpoint--29-november-2026)
confirms display detection and preserved settings on the SH1107 board.
Physical text and encoder acceptance remain open.

The recent history summary passed the S3 build, controller host suite
and browser tests. The
[live history checkpoint](software-validation.md#history-summary-checkpoint--29-november-2026)
confirms a short-window result against retained measurements and declining
to report statistics during warmup. Long-term retention remains open.

Time in a selected range passed the S3 build, controller host suite and
browser tests. The [live range checkpoint](software-validation.md#history-target-range-checkpoint--29-november-2026)
confirms inside, outside and unknown durations on the same physical series.
Configured target binding and daily aggregation remain open.

The median and population standard deviation passed the S3 build, host
tests and browser suites. The
[software validation](software-validation.md#history-distribution-development-build--29-november-2026)
covers sample coverage, missing data and numerical stability. Rule bindings
for historical statistics remain open.

The extra windows and endpoint rate passed the S3 build, host and browser
suites. The [live rate checkpoint](software-validation.md#history-rate-checkpoint--29-november-2026)
confirmed a short-window rate using actual capture timestamps. The full
hour and ring rollover were checked in software.

The five-minute daily tier passed the S3 build, host tests and browser
suite. The [live PSRAM checkpoint](software-validation.md#daily-history-checkpoint--29-november-2026)
confirmed allocation and comparison against two raw captures. Long-running
hardware load and a full 24-hour soak remain open.

The weekly tier passed the S3 build, host and browser suites. The
[live weekly checkpoint](software-validation.md#weekly-history-checkpoint--29-november-2026)
confirms that both PSRAM tiers were allocated and the first weekly bucket
matched the live capture values. A seven-day hardware run remains open.

## Feature matrix

### Core and signals

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| CORE-001 | P0 | Hardware validated | Board, bus, equipment, outputs, evaluation and presentation are separate. [Founder PWM fan authority](architecture.md#founder-pwm-fan-output-authority) maps normal equipment demand, the paused OLED test, stop paths and the shared driver that owns both PWM channels. The [cooperative loop map](architecture.md#founder-cooperative-loop) identifies service order, input and output gates, independent timer ownership and the scope of each stage peak. The [signal ownership map](architecture.md#founder-signal-ownership) identifies producers, exact and selected readings, virtual caches and rule inputs. The preview and named nodes share the temperature/humidity pair resolver. [Both S3 boards](board-bringup.md#founder-services-and-history-on-18-december-2026) reported all eight service stages, fresh sensor readings and unchanged output activity in Pause. | — | architecture; keep S3 and V1 build boundaries, map all writers and owners | One documented owner and dependency direction per resource; no duplicate engine | PWM call paths reviewed and [host suites passed](software-validation.md#founder-pwm-output-authority-review); build all variants for code changes | Check service behavior on both S3 boards |
| CORE-002 | P0 | Software tested · H | Generic outputs enforce ownership and Rest/setup/OTA. An armed digital cutoff survives repeated ON requests at the GPIO driver. The fan arbiter and supervised local diagnostics use their own driver paths. Host checks cover boot latch ordering across the seven outputs, assignment contention, interlocks and driver faults. Electrical behavior during reset remains open. | CORE-001 | outputs, timed_digital, fan arbiter, output_test; route all intents through shared arbitration and retain independent cutoff | Every writer passes equivalent interlocks; electrical OFF distinguished from configured fallback | Scheduled pump interlocks and OTA callback host-tested. Production PWM host regressions cover [test isolation, competing demand and the deadline](software-validation.md#founder-pwm-port-test-regression) and [stall cutoff and restart rejection](software-validation.md#founder-pwm-port-test-stall-regression) on both channels. Preloaded GPIO and PWM latches and competing assigned/direct demands exercised in the .262 host suite. | Scope MOSFET, analog and PWM states under reset and fault |
| CORE-003 | P0 | Software tested · H | Timed cutoffs, pump startup lock, durable deduplication/journal, sensor fallback and tacho faults exist. Founder .565 [tests continuous fan supervision](software-validation.md#founder-565-clock-and-fan-checks) through a full timer cycle. The [PWM trace check](board-bringup.md#fan-stall-evidence) bounds cutoff latency after a marked loss of tachometer feedback. An optional cumulative runtime limit now applies to all pump start paths and survives slot reassignment on the same port. [Short pump budget records](software-validation.md#short-pump-budget-records-on-founder-329) retain newer version tags and survive read faults during repair. [Founder .335](software-validation.md#pump-reservation-value-bounds-on-founder-335) validates each port’s stored UTC day and duration and preserves later reservation days during repair. Founder .383 verifies event, schedule and daily budget reservations by readback before timed starts. [Scheduled](software-validation.md#scheduled-pump-journal-consistency-on-founder-392) and [manual](software-validation.md#manual-pump-journal-consistency-on-founder-393) journals also check record consistency on load. [Founder .436](software-validation.md#pump-journal-presence-on-founder-436) detects single-key loss of a marked manual or schedule journal. [Founder .437](software-validation.md#daily-budget-history-on-founder-437) retains the budget requirement when the limit is temporarily removed. [Founder .472](software-validation.md#founder-472-clock-checks-after-reservation) rechecks pulse eligibility after storage. [Port and slot guards](software-validation.md#pump-slot-changes-on-founder-481) survive reassignment. [Run-state validation](software-validation.md#scheduled-journal-state-checks-on-founder-488) and [command deadlines](software-validation.md#explicit-command-deadlines-on-founder-494) block contradictory inputs. [Founder .510](software-validation.md#pump-software-acceptance-on-founder-510) adds a monotonic cooldown on both slot and port. Kai confirmed [pump switching on `OUT5_1` (5 V)](board-bringup.md#founder-funktionstest-je-ausgang). No repeat is needed. This observation establishes neither exact cutoff timing nor independent protection. [Decision 4](founder-decisions.md#4-core-003) | CORE-002, CORE-004 | equipment, timed_digital, fan; add capability-specific limits first; independent hardware protection for critical loads | No unsafe replay or unbounded pulse; minimum airflow only for explicitly qualified loads | cutoff, cooldown, journal corruption, power loss, time loss | Qualify independent leak, level, current, temperature and flow feedback before use |
| CORE-004 | P0 | Software tested · H | Sensor grace/reprobe, Wi-Fi and MQTT retries and paused backup recovery exist. The status API exposes the last ESP32 reset cause and minimum free heap. Brownout, panic, watchdog and unknown resets suppress automatic schedule resume and revoke a stored release using the existing Pause setting. A failed Pause write still revokes the separate operation record when available, while signaling a resume failure. Simultaneous storage failures leave the current session paused. Root transactions require either a confirmed absent mux or a successful channel deselect. An initial timeout gates root access. Downstream discovery requires a complete root inventory, and a successful root deselect restores access after a mux fault. Repeated short software restarts use retained RAM to enter persistent Pause on the third start. Injected downstream transaction timeouts left the healthy mux channel sampling. Local schedules continued through simulated broker loss. Physical reset-loop and electrical bus-lock recovery checks remain open. | CORE-002 | main, i2c_bus, devices, network; record reset causes and bound retry and recovery work | One channel or broker fault leaves unaffected control available; recovery starts safe | injected bus lock, brownout/boot-loop simulation, retry and restore | Physical stuck channel, brownout and manual BOOT/RESET |
| CORE-005 | P0 | Software tested · H | Rest, setup, device modes, confirmed resume, 15-minute RAM override and timed port tests exist. Dispatched global stops can cancel saved automatic recovery during a temporary output interlock. [Operating transitions](architecture.md#founder-operating-transitions) define supervised maintenance, fault recovery and software stop semantics. Active service tests block release and global stops cancel the test reservation. [Overlapping HTTP requests](software-validation.md#overlapping-http-commands-on-founder-430) cannot carry an earlier start across a global stop or release. | CORE-002, CORE-003 | app, equipment, output_test; specify state/transition table and safety precedence | Pause/setup/fault cancel overrides or tests as specified; emergency stop semantics explicit | scheduled pump setup/Pause/OTA host-tested; clock loss, override expiry, pending recovery, and competing local/MQTT commands during service tests host-tested | Verify local stop and restart with representative loads |
| CORE-006 | P0 | Software tested · H | Typed JSON, size/range limits, exclusive port mapping, revisions and staged backup validation exist. Virtual-sensor and equipment backups reject unsupported physical inputs before pause or writes. Automation drafts share the strict JSON reader. Persisted equipment records also require a complete strict JSON object. Equipment backups check complete format, board and equipment identities. Pause-and-save requires the current equipment revision before it can change operation or write settings. Both profile previews use the same portable validation path. The offline validator and both firmware routes pass the 113-case shared contract, including schema 2 views, phase plans and zone membership. Founder .260 rejects explicit null save flags and revision before mutation. [Founder .334](software-validation.md#virtual-sensor-restore-fields-on-founder-334) checks export field sets before preview and durable Pause. [Founder .336](software-validation.md#equipment-backup-metadata-on-founder-336) checks equipment backup metadata and rejects unknown envelope fields before Pause. [Founder .501](software-validation.md#output-demand-types-before-reservation-on-founder-501) validates pulse and demand fields before reserving IDs. Physical interruption during a save is pending. | CORE-001 | app, equipment, automation, cfg; reuse parse-validate-commit and add graph bounds before import | Bad or oversized transactions leave stored/running state unchanged | fuzz, range, references, interruption, NVS failure/migration | Cut power during saved configuration updates |
| LED-001 | P2 | Software tested · H | **12‑V‑LED‑Dimmen per PWM** may be developed before Founder completion. [Decision 12](founder-decisions.md#12-led-001) requires separate qualification for release. Neither port is enabled in .556. | CORE-002, CORE-003 | Manual `light_pwm_12v` for explicitly PWM-rated LEDs. Both existing 12 V switches, pumps, fan PWM and 0–10 V retain their functions. | Zero means electrically off. Pause, reboot, OTA and faults cancel the ramp without flashes or automatic restart. | [Host and Chromium](software-validation.md#founder-556-led-pwm) exercised both simulated ports, 0/50/100%, interrupted transitions, driver faults, restart and legacy operation. | [Pending per port](equipment.md#led-001-port-qualification). Verify PCB revision, MOSFETs and gate drive. Scope zero, transitions and all stops under load. Qualify frequency, allowable current, switching and temperature before release. |
| SENS-001 | P0 | Software tested · H | Founder .576 adds VL53L0X distance in millimetres to the six existing selected quantities. Aliases expire at the existing stale boundary during a root scan. The physical resolver exposes the exact source and quantity, real sample time, age and quality. Physical device rows and history captures each evaluate freshness from one timestamp. Named derived and physical values now share exact selection by source and quantity. Explicit external MQTT bindings now share exact-source readings, rule fallback and history. Their whole-second publisher timestamps provide a conservative age bound. The descriptor and signal APIs identify configured MQTT bindings and their units. [Both profile previews](software-validation.md#mqtt-inputs-in-portable-profile-previews) resolve these exact sources by quantity and current quality. The native exact-temperature rule test kept a fresh second source available across loss and return. The selected-history route retained a null gap and reconstructed valid sample timestamps from capture uptime and age. The diagnostic browser test displayed the bound source’s stale quality and recovery. [Founder .541](software-validation.md#founder-541-expired-sensor-samples) prevents expired physical measurements from becoming fresh when their age wraps. Physical loss and timing qualification remain open. | CORE-001, CORE-006 | signal_registry, signal_quality, devices; converge source+quantity IDs, metadata, age and quality iteratively | All consumers can resolve one exact source with time/units/status; unknown stays unavailable | quality boundary, NaN, missing/invalid, timestamp wrap, adapter parity | Verify I²C source loss and timestamps |
| SENS-002 | P1 | Software tested · H | The exact resolver distinguishes same-address sensors on separate mux ports. Host tests cover stale readings during loss and alias fallback, recovery and swapping simulated sensor readings between ports. Source IDs follow the port. [Validation](software-validation.md#founder-exact-sensor-and-virtual-binding-acceptance) | SENS-001, SENS-003 | devices, equipment, automation UI; document capacity and explicit remapping | Duplicate-address devices stay independent; no silent rule remap | per-port stubs, remove/replace/reorder tests | Multiple same-address sensors, including fault on one lane |
| SENS-003 | P1 | Software tested · H | Root/mux addressing and known-driver probing work without module metadata. [Founder .543](software-validation.md#founder-543-sensor-replacement) pins SHT4x and SCD4x serials by position. A detected change requires local confirmation in Pause and a new sample before existing rules can use the source. Calibration remains serial-specific. Optional EEPROM is deferred under [decision 5](founder-decisions.md#5-sens-003). | SENS-001 | devices, i2c_bus and bounded serial readers | Existing sensors work without metadata; bad descriptors fall back without ID collision | truncated descriptors, CRC, conflicting identity | Qualify EEPROM-equipped modules and hot replacement |
| SENS-004 | P2 | Software tested · H | Local SHT4x comparisons and SCD4x CO₂, temperature and humidity comparisons and a browser-saved, serial-bound reference show raw and corrected previews for a verified instance. A browser reference can be downloaded and restored after a fresh check of Core, serial and measurement channel. The preview needs an explicit save. [Founder .458](software-validation.md#founder-458-serial-bound-display-offsets) stores eight local display offsets for temperature and humidity. Replacements do not inherit them. CO₂ supports reference comparison only. Raw control inputs remain unchanged. | SENS-001, SENS-003 | drivers, storage, API/UI; add sensor-specific methods and explicit applied calibration | Raw/corrected status visible; unsuitable calibration commands refused | offset boundaries, storage migration, unsupported operations | Reference instruments and sensor-specific CO₂ checks |
| SENS-005 | P2 | Hardware validated | The browser overlays a three- or five-capture trailing median on the live series and leaves gaps visible. The controller exposes the latest raw and filtered value for the selected width. Numeric condition gates can use a three- or five-capture median from the exact source. Host and browser tests cover spikes, steps, gaps, replay timing, raw limit precedence and fallback. [Five physical drivers](board-bringup.md#median-delay-on-two-paused-s3-boards) supplied 11 series and 60 separated CO₂ transitions. Load-specific delay limits remain an installation check. | SENS-001, CORE-003 | signal processing; bounded raw/filtered paths and quality propagation | Missing data stays missing; safety path meets delay budget | step response, outliers, reset and invalid inputs | Measure latency on real drivers |
| SENS-006 | P1 | Software tested · H | Founder .345 applies an explicitly assigned ordered source policy to live automation, enforces quorum, skew and spread, and exposes source changes and primary quality. Browser previews remain board-specific. Physical mixed-sensor failover and recovery remain open. | SENS-001, SENS-002, VS-003 | signal resolver, automation, events; explicit redundancy policies on top of exact sources | Configured fallback only; transitions emitted and visible; minimum quorum enforced | failover, recovery, stale primary, conflicting values | Disconnect/reconnect mixed sensor sets |

### Virtual sensors

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| VS-001 | P1 | Software tested · H | Air VPD, dew point, absolute humidity, saturation and vapor pressure are calculated and previewed. Both vapor pressures are available as named status, history and MQTT signals. Dew point margin combines a physical temperature with a named dew point. Leaf VPD distinguishes measured and estimated leaf temperatures. The standard-pressure wet-bulb estimate is available in status and named history. Temperature and relative humidity differences are available in status and named history. CO₂ difference is available in status and history with two physical inputs. Ventilation drying potential compares moisture mixing ratios with either standard or measured pressure. Host integration tests cover two independent CO₂ sources, invalid and stale readings, removal and recovery, and history. A paused .53 board check produced valid temperature and humidity differences and estimated drying potential from SHT4x and SCD41. Two-sensor CO₂ comparison and measured-pressure drying potential still need hardware validation. | SENS-001, VS-002, VS-003 | pure math module; start with air VPD, dew point and absolute humidity, then leaf VPD, pressure, wet bulb, differences and drying potential | Document units, valid ranges and reference values; distinguish estimated leaf temperature | reference vectors, singularities, humidity/dry-air boundaries | Compare representative inputs to reference instrumentation |
| VS-002 | P1 | Hardware validated | Eight named definitions can retain exact independent physical pairs and stable IDs. Host tests cover duplicate names, restored pairs and loss and recovery during an alias change. The comparison and dew point margin can reference another named climate sensor. [Two physical pairs](board-bringup.md#named-climate-pairs-and-physical-vpd-series) retained distinct identities. [Host validation](software-validation.md#founder-exact-sensor-and-virtual-binding-acceptance) | SENS-001, CORE-006 | schema, resolver, web editor; reference exact signal keys and allow derived inputs through graph validator | Two VPD definitions can use separate ports and never follow implicit aliases | duplicate names, missing source, import round-trip | Named pairs on 29 November, physical series on both boards on 18 December |
| VS-003 | P1 | Software tested · H | The preview and named entries propagate quality and check input timestamps. Named PWM rules use the existing fallback. Dew point margin uses a bounded topological order with cycle and depth validation on save and restore. [.544](software-validation.md#founder-544-dew-point-dependencies) also checks the complete chain in the editor and backup preview. [.546](software-validation.md#founder-546-dew-point-timing) checks the entire three-input time span and the fan fallback at the 2 s boundary. [.548](software-validation.md#founder-548-vapor-pressure-inputs) reuses both named vapor pressures in drying potential. [.549](software-validation.md#founder-549-named-air-for-leaf-vpd) allows a typed vapor pressure input for leaf VPD. Mixed dependencies pass the three-level, cycle, skew, burst, expiry and recovery tests. Physical latency remains open. [Decision 6](founder-decisions.md#6-vs-003) | SENS-001, CORE-006 | signal quality, bounded DAG and scheduler; topological evaluation, timestamp skew and rate gates | Cycles/depth rejected; invalid/stale inputs invalidate output and activate existing fallback | cycles, depth, skew, burst, expiry/recovery | Measure dependency update latency |
| VS-004 | P2 | Hardware validated | Recent history summarizes 1, 5, 15, 30 and 60 minutes with coverage, distribution statistics, endpoint change and change per minute. Target dwell is estimated between adjacent samples. Completed 6 h, 24 h and 7-day windows report weighted mean, min/max and sample coverage via the history API. Saved rules can compare same-source measured trends, short medians and time-weighted 1, 5 or 15 minute means. The host verified clipped unequal intervals, replay across uptime wrap, missing coverage and configuration round trips. Read-only schema-2 recipes can reuse named three- and five-sample median operands. Schema-3 recipes also support three- and five-capture extrema, means and population standard deviations. [All five live windows](software-validation.md#coverage-at-each-live-history-window) passed the coverage boundaries, timestamp wrap and dwell tests. [Both paused S3 boards](board-bringup.md#founder-services-and-history-on-18-december-2026) retained the PSRAM margin and reproduced live statistics across all five windows. | VS-003, HIST-002, HIST-003 | history aggregations, signal resolver; coverage and minimum-sample checks | Min/max/mean/median/deviation/trends and dwell valid only with adequate coverage | gaps, window boundaries, known series, clock jumps | Verify sustained PSRAM budget |
| VS-005 | P2 | Software tested · H | Measured light history supplies threshold durations and lux-hours. A Core- and source-specific reference gives estimated PPFD at the latest capture, photon dose over observed spans, and DLI for fully sampled completed days. Sparse coverage, stale captures and source isolation have software coverage. The [history browser regression](software-validation.md#history-poll-during-a-controller-change) synchronizes the controller identity before checking its light reference. [Calibration and units](history-backup.md#light-history-with-a-local-photon-reference) | VS-003, HIST-003, SENS-004 | signal recipes; separate measured light, inferred periods, lux-hours, calibrated PPFD and DLI | No universal lux conversion; estimates labelled; measured and commanded state remain distinct | day boundary, no sensor, calibration, sparse integration | Calibrated light sensor comparison |
| VS-006 | P2 | Software tested · H | The two PWM fans and five auxiliary outputs report commanded on-time and starts since boot. The browser displays fan usage beside current demand. An offline estimator and optional host SQLite ledger accumulate commanded runtime and starts across disjoint same-boot windows for a fixed digital load. Retry, restart, overlap and changed assignment tests passed. [Founder .464](api.md#fixed-rate-usage-meters) supports reviewed persistence and non-actuating threshold rules for estimated fixed-rate water and energy use. Physical metering and qualification of additional conservative limits remain open. Estimates cannot authorize watering or override protection. [Decision 9](founder-decisions.md#9-vs-006) | SENS-001, HIST-003, CORE-003 | equipment events and virtual signals; monotonic duration, bounded counters | Runtime and cycles survive as specified; water/energy estimates labelled and usable in rules | boot interruption, short pulse, counter wrap, estimator units | Tacho, flow/energy meters where supported |
| VS-007 | P3 | Software tested | Founder .321 evaluates [schema-1 virtual-signal recipes](software-validation.md#typed-virtual-signal-recipes) over retained samples in the History page and read-only API. The offline tool evaluates saved histories. [.546](software-validation.md#founder-546-climate-recipes) supports pp and g/kg. The API and offline tool passed 298 general and 40 named climate requests. The History browser workflow passed. | VS-003, HUB-004 | bounded typed expression tree; fixed operators, no executable code | Reject unit mismatch, divide by zero, cycles and complexity overflow | operator/unit matrix, malformed payloads, bounds | — |
| VS-008 | P1 | Software tested · H | The dashboard reads the preview from status JSON. PWM and 0–10 V fan rules and diagnostics support exact physical and named air VPD, plus named dew point, absolute humidity, saturation and vapor pressure, estimated wet-bulb temperature, dew point margin, CO₂ difference, temperature difference, relative humidity difference and both drying potential modes. Host integration tests cover dew point margin fallback and protect the active rule binding during edits and backup restore. Hardware validation is pending. History tracks named VPD, dew point and absolute humidity. The OLED Climate menu shows the preview and a four-value summary plus leaf VPD, dew point margin and both vapor pressures for each named sensor. Host OLED tests cover the detail page and the estimate label. Display validation on hardware is pending. MQTT publishes named derived signals with the same IDs and units as status and history. Leaf VPD is exposed as a virtual signal in status, history and MQTT, with separate measured and estimated IDs. Both leaf VPD modes can drive PWM rules. Host and browser tests cover distinct IDs, stale fallback, rule binding and protection against changes to bound inputs. [Named VPD discovery](software-validation.md#named-vpd-discovery-on-founder-543) and a selectable dashboard card use the exact source and signal through loss and recovery. [Discovery for all 14 quantities](software-validation.md#named-climate-discovery-on-founder-545) preserves controller values through expiry and recovery. [Profile previews](software-validation.md#founder-547-named-climate-roles) preserve the same IDs and source quality. Live Home Assistant and physical PWM validation remain open. [Decision 7](founder-decisions.md#7-vs-008) | VS-001, VS-002, VS-003, MQTT-001 | route derived signals through same registry; thin adapters for UI/OLED/HA/history/profiles | One VPD calculation feeds rule, chart and MQTT under same stable identity | end-to-end virtual source with loss, recovery and export | Real sensor to fan on a safe test load |

### Automation

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| AUTO-001 | P1 | Software tested · H | Existing simple rules and optional versioned advanced conditions share the equipment output and safety path. The browser can add or remove the condition independently. | CORE-002, VS-003 | automation/equipment; extend versioned semantics and keep current simple configuration intact | Old configuration behaves identically; both modes use same output ownership and safety path | golden decisions and migration, UI mode switching | Representative actuator regressions |
| AUTO-002 | P2 | Software tested | Acceptance complete for bounded nested AND/OR/NOT groups in preview, replay and stored equipment rules. The parser compiles up to four levels and 15 nodes. Host tests cover three-valued truth tables, trace parity, malformed trees, both limit boundaries, storage round-trip and safety precedence. The wizard can save, reopen, edit and remove stored groups within the paused save workflow. A paused board checkpoint confirmed nested save and reopen. [Validation](software-validation.md#acceptance-of-bounded-automation-conditions) | AUTO-001, CORE-006 | bounded condition AST, typed predicates, explicit unknown policy | Nested groups deterministic and bounded including unknown operands | truth tables, malformed AST, depth limits | — |
| AUTO-003 | P2 | Software tested | Saved, draft and replay conditions share numeric tolerance, inclusive range, availability, target and measured trend predicates. History-backed rates require observed coverage of the selected window. | AUTO-002, SENS-001 | typed comparators with unit-aware epsilon and availability/trend operators | Finite comparisons and uncertain data behave explicitly | threshold equality, near zero, invalid input, trend coverage | — |
| AUTO-004 | P2 | Hardware validated | Saved and draft conditions compare two same-quantity readings with optional offset. Live and replay evaluation reject excessive skew. A saved numeric comparison can use an exact-source historical operand with bounded age. Configured target operands resolve the target installed by a profile, with matching quantity and optional offset. [Physical previews](board-bringup.md#cross-port-condition-preview-on-two-boards) confirmed skew, offsets and stale history on both port layouts. | AUTO-003, VS-003, PROF-001 | typed left/right source resolver with units and offsets | Source-to-source and historical comparisons reject mismatched or stale inputs | units, skew, unavailable operands | Board 1 .336 and Board 2 .327, paused draft evaluation |
| AUTO-005 | P1 | Software tested · H | Daily windows and intervals, time sync, selectable schedule timezone and monotonic safety cutoffs already exist. Advanced groups accept daily local time windows through the API and wizard, including selected weekdays, overnight and unknown clock states, plus inclusive Gregorian date ranges. [Decision 8](founder-decisions.md#8-auto-005) | NET-003, CORE-003 | schedule_policy/clock; add calendar/event/phase conditions before optional solar events | DST, RTC/NTP jumps and missing time do not repeat timed activation | midnight, forward/back clock, power loss, DST | RTC retention and synchronization correction |
| AUTO-006 | P2 | Software tested · H | [Local typed actions](software-validation.md#founder-456-local-action-groups) validate all manual targets, then apply stops, continuous demands and at most one journalled pulse. Remote requests and automated owners are excluded. Saved rules retain one owner per output. | CORE-002, AUTO-002, API-004 | typed action intents routed through existing coordinator, journal and protocol boundaries | Invalid targets or unauthorized actions rejected; compound actions deterministic | action/permission matrix, mixed targets, replay | Representative timed and PWM controls |
| AUTO-007 | P2 | Software tested · H | Hysteresis, proportional demand, pulses, ramp/startup handling and schedules exist. Custom linear curve demand is available through the configuration API. A [PID policy](software-validation.md#founder-465-pid-replay) with anti-windup, rate limits, transfer tracking and input guards can be exercised in read-only history replay. Live PID actuation remains gated on load qualification. [Decision 10](founder-decisions.md#10-auto-007) | CORE-002, CORE-003, AUTO-008 | controller policies; introduce curves first, PID only for qualified actuators | Controller honors bounds, anti-windup, valid input and bumpless mode changes | step response, saturation, rate, invalid measurement | Plant identification and real actuator/load qualification |
| AUTO-008 | P2 | Software tested · H | PWM and 0–10 V rules support validated multi-point curves with clamped interpolation. The device wizard can edit, validate and preview curves. Optional per-curve hysteresis and slew limits the normal contribution. Both analog ports passed six manually measured setpoints. Curve-driven output and PWM verification remain open. | SENS-001, CORE-002 | pure interpolation utility with sorted knots, clipping, hysteresis and slew limit | Monotonic order checked, out-of-range clamps and rates bounded | ascending/descending, duplicate knots, edge cases | 0–10 V setpoint vs measured voltage and PWM |
| AUTO-009 | P1 | Software tested · H | Per-device normal demand supports highest, lowest, first active or exclusive. Two active rules in exclusive mode give zero normal demand and report the conflict for each contributor. Native tests cover ties, unequal demands, recovery, limit actions and missing-input fallback. Host integration confirmed a running simulated pump is interrupted on conflict, cooldown blocks a restart, PWM recovers, and each port records exactly one warning and one ending. The browser saves and reloads the policy. [Founder .443](software-validation.md#per-output-demand-arbitration-on-founder-443) tested 2,916 six-rule combinations, fan limits and manual contention. Automatic pulses report cooldown and clock or minute blocks. Instrumented concurrency remains open. Group commands are tracked under AUTO-010. | CORE-002, AUTO-001 | automation/equipment; keep deterministic tie-breaking, expose selected policy and separate safety veto | Decisions explain winner and hardware caps; safety always wins | simultaneous demands, ties, veto, manual/auto contention | Verify concurrent requests at same output |
| AUTO-010 | P2 | Software tested · H | [Request-scoped groups](equipment.md#local-action-groups) use explicit member lists bound to the current boot and equipment revision. Native checks covered overlap, missing members, invalid combinations and global Pause after partial execution. No persistent groups or role-based expansion. | AUTO-006, AUTO-009 | equipment grouping; expand requests to protected individual intents | Groups cannot double-command or bypass a member's constraints | overlap, membership removal, partial rejection | Representative mixed load group |
| AUTO-011 | P2 | Software tested | Acceptance complete for the read-only previews of saved automatic rules and unsaved drafts. The wizard supports bounded synthetic readings and historical replay with coverage, per-capture results and optional nested conditions. Host checks verify zero output-driver calls or NVS writes and identical status and event data across successful and rejected previews. Live .87 test readings and replay preserved Pause, outputs, configuration and events. [Validation](software-validation.md#automation-preview-isolation-acceptance) | AUTO-002, AUTO-009, CORE-002 | use evaluator with isolated state, mock samples and no actuator sink | Preview shows result/conflicts without output, journal or persistence writes | assert no hardware calls, missing input, historical replay | — |
| AUTO-012 | P1 | Software tested · H | Rule diagnostics include local override precedence, evaluation time and transition events. The live exclusive-demand path emits deduplicated conflict warnings and endings for PWM fans and auxiliary devices. The next regular timer action is available. A read-only preview projects calendar-driven condition changes with fixed input values and quality. [Founder .427](software-validation.md#rule-evaluation-time-on-founder-427) shows age and controller tick separately from measured input age and suppresses winner labels under a block. Instrumented output correlation remains open. | AUTO-009, SENS-001 | automation diagnostics, history, UI; carry reason, winning rule, limits and commanded vs measured values | Modes, blockers, timestamps and next scheduled action consistent across consumers | diagnostic API/browser and multi-rule decisions | Correlate status and instrumented actuation |

### Profiles, history and insights

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| PROF-001 | P1 | Hardware validated | A versioned portable schema, worked example and host validator cover role-based simple automation. The controller previews explicit role mappings, including exact configured MQTT inputs, and supports reviewed, paused import. [Schema 2](PROFILE_FORMAT.md#portable-profile-schema-2) adds a reviewed browser-local overview preset. Both Founder preview routes also validate ordered portable phases and zone ownership before binding. The host cycle journal can import phases for manual confirmation. A [combined descriptor](software-validation.md#portable-profile-descriptors-on-founder-427) passed both previews and the host validator. The [physical capability check](board-bringup.md#physical-role-candidates-on-18-december) matched all nine example roles per board. Automatic transitions belong to PROF-005. | CORE-006, SENS-001, PROF-002 | profile format and validator; extend existing configuration parser with a declarative schema | Versioned descriptors cover roles, capabilities, rules, phases and views; no executable content | schema compatibility, limits, missing roles | Match profile requirements to board capabilities |
| PROF-002 | P1 | Software tested · H | The controller lists candidates by quantity and capability. The web UI previews role selections. The controller resolves explicit bindings into a validated local configuration for manual devices. The browser can confirm and apply the reviewed configuration while paused. [Board previews](board-bringup.md#physical-role-candidates-on-18-december) accepted both exact Board 1 sources and rejected an unavailable fan on Board 2. [.547](software-validation.md#founder-547-named-climate-roles) covers 28 bindings for all named quantities. [Board 2 on .561](founder-562.md#profilimport) applied the humidity profile. A second physical layout remains open. | SENS-002, CORE-002 | equipment and profile resolver; separate semantic roles from local bindings | Profile imports on two layouts with explicit bindings and no silent reassignment | required/optional role mapping and duplicate allocation | Two board layouts |
| PROF-003 | P2 | Hardware validated | Settings previews file and role mappings. The browser rechecks the reviewed draft and downloads an equipment backup before sending a paused save with a revision guard. Browser tests cover changed previews, unavailable backups, cancellation during backup, confirmed rejection, a missing save reply with changed or unchanged revision on reconnect, and successful paused import. Founder host tests exercise the production paused save and backup restore commands, including an injected storage failure. Mobile onboarding now exercises role selection through backup, paused save and explicitly confirmed release. [Board 2 on .561](founder-562.md#profilimport) blocked a missing role and applied a reviewed, backed-up profile in Pause. All seven driver counters remained at zero starts and zero on-time. [Decision 11](founder-decisions.md#11-prof-003) | PROF-001, PROF-002, HUB-004 | reuse wizard, backup, preview and staged save pipeline | Missing required roles block activation; preview/backup precede paused import and explicit start | mobile, failed save, incompatible hardware, canceled import | Board 2, .561, same boot and no commanded actuation during import. Independent electrical evidence remains under HUB-004. |
| PROF-004 | P2 | Software tested · H | [Four curated examples](PROFILE_FORMAT.md#example-profiles) cover temperature ventilation, humidity exhaust, storage sources and enclosure observation. They pass schema and paused role preview checks and document install-specific limits. | PROF-003, HUB-001 | documented profile examples with tunable assumptions and constraints | All proposed use-case examples validate and describe their limitations; sensitive environments need qualified limits | schema fixtures and review for each example | Representative installations before endorsement |
| PROF-005 | P2 | Software tested · H | The [host cycle journal](software-validation.md#local-cycle-journal) persists a versioned phase cursor and active-time minimums from a portable plan or manual entry. CLI tests cover restart, backwards time, long pauses, competing transitions and rollback. The [Founder .463 clock](api.md#profile-phase-clock) counts released time on the S3. Checkpoints and individual transitions require saved Pause. Phase-driven device changes are excluded. Multi-day bench acceptance remains open. | PROF-001, AUTO-005, CFG-001 | persist phase cursor and policy; explicit pause accounting and transition triggers | Restart preserves phase without repeating hazardous actions | pause, RTC jump, phase entry, activation and power loss | Multi-day bench activity |
| PROF-006 | P3 | Software tested · H | Portable schema 2 can partition device roles into up to seven zones, with explicit sensor access per zone. Both previews reject ambiguous ownership and out-of-zone rule inputs. Host integration verified two distinct fan slots, targets and source bindings plus rejection of a repeated slot. [Founder .468](software-validation.md#founder-468-zone-ownership) stores one zone per imported automatic slot. Conflicting actuator claims are rejected before saving. Simultaneous demand, independent fallback, restore preview and restart passed on the host. Shared actuation is unsupported. | PROF-002, AUTO-009, PERF-001 | bounded zone namespace and resource ownership | Zones isolated; shared output arbitration deterministic | zone caps, name collisions, simultaneous demand | Multi-zone physical topology |
| PROF-007 | P2 | Software tested | The host tools compare validated revisions, clone portable profiles and archive and recover exact revisions without overwriting files. Recovered files can be reviewed in the existing paused import. | PROF-001, PROF-003, SEC-003 | profile store, revision diff, clone/export via allowlisted data | Preview, version comparison and rollback preserve secrets and avoid actuation | round-trip, clone, archive, version restore | — |
| HIST-001 | P1 | Software tested · H | 120 RAM captures at 30 s, 64 series including seven outputs, null gaps and omitted-series count documented and host-tested. | — | history_policy, history, web; benchmark buffer and serialization at limits | Reproduce time window, unit isolation, pruning and peak-memory budget | history and browser regression plus high-series benchmark | Measure heap and loop latency on full setup |
| HIST-002 | P2 | Hardware validated | Five-minute, half-hour and hourly buckets cover 24 hours, seven days and 30 days in PSRAM. [Host acceptance](software-validation.md#founder-aggregate-retention-acceptance) covers retention, series recycling, gaps and clock correction. [Both paused boards](board-bringup.md#founder-services-and-history-on-18-december-2026) retained consecutive buckets within their capacity and PSRAM limits. Longer persistent history is tracked under HIST-004 and HIST-005. | HIST-001, HIST-003, PERF-001 | reuse recorder, bounded aggregates for day/week/month and optional long term | Per-tier coverage and retention match configured bounds | rollover, retention, gaps, clock correction | PSRAM, sustained recording |
| HIST-003 | P2 | Software tested | Acceptance complete for numeric history aggregates and time in a manually selected range. Daily, weekly and monthly buckets expose min/max/mean and capture counts. Automatic target binding is tracked under INS-001. | HIST-001, SENS-001 | summarize valid points and time over observed spans | Missing spans never count as zero or in-range | [Host and browser regression](software-validation.md#history-aggregate-and-target-range-acceptance) covers gaps, irregular spacing and boundaries | — |
| HIST-004 | P0 | Software tested · H | Bounded RAM ring, buffered serialization and flash-free sampling. Per-series retained counts make pruning one pass over 64 slots. Each aggregate tier caches the matched position for each live series. Full-width host measurements cover aligned and reassigned slots. Status and offline reports can measure capture latency independently of HTTP. [Validation](software-validation.md#founder-history-capture-timing) [Fixed storage and allocation-failure tests](software-validation.md#founder-fixed-history-allocation) cover all four PSRAM objects and continued live history under exhaustion. The [host SQLite archive](software-validation.md#bounded-host-history-database) supports a persisted page budget, validated WAL backups and atomic measured-age pulls for multiple exact sensors on one boot. [Snapshot export](software-validation.md#sqlite-history-export-with-a-slow-consumer) releases the archive read lock before delivery. [Fragmented allocations](software-validation.md#founder-433-memory-pressure) preserve smaller tiers when a larger one fails. [Founder .439](software-validation.md#history-rendering-under-load-on-founder-439) bounds large JSON builds and services test deadlines during formatting. [Founder .457](software-validation.md#founder-457-history-retention) can skip or release unused PSRAM tiers. [Founder .461](history-backup.md#manual-sensor-checkpoint) can persist up to eight explicit USB sensor snapshots on a prepared filesystem. Automatic logging stays on the host. The browser checks [live response integrity](software-validation.md#live-history-integrity-on-founder-500) before caching or export. Physical persistence and peak benchmarks remain open. | HIST-001, PERF-001, PERF-002 | measure actual heap, then choose PSRAM and batched writes for longer tiers | History cannot starve control or exceed documented memory/wear limits | resource stress, allocation failure, slow renderer | PSRAM fragmentation and latency over time |
| HIST-005 | P2 | Software tested · H | The dashboard exports selected aggregates and the full live RAM snapshot. The compact live JSON retains exact series IDs, timestamps and null gaps. An offline adapter exports selected series in InfluxDB line protocol. A host SQLite archive implements configurable retention and an optional file-size ceiling. Identified points retain their controller and boot IDs on export. [Offline selection by controller and boot](software-validation.md#history-export-by-controller-and-boot) reproduced 120 Board 1 points. Direct pulls from Board 1 passed with repeat deduplication. [Malformed saved retention](software-validation.md#invalid-sqlite-history-retention) stops host expiry and export until repaired. [Founder .457](software-validation.md#founder-457-history-retention) saves the configured RAM history limit across restarts. Lowering it drops the excluded tiers and disables their exports. Durable measurements remain on the host. | HIST-002, HIST-004, SEC-003 | opt-in retention and streaming export formats; optional MQTT/Influx adapters | Retention survives reboot as configured; exporting never bypasses privacy or delays control | export schema, disk/flash full, power interruption | Flash-wear and interrupted-write checks |
| HIST-006 | P1 | Software tested · H | The 64-entry RAM ring retains rule, configuration, system and operation events with context, categories and severity. Status and event pages expose the same event rows. A boot-session check rejects stale page cursors, and the UI combines category and severity filters while retaining the complete JSON export. [Validation](software-validation.md#founder-event-severity-and-warning-filter) | SENS-001, CORE-005 | event policy, status and UI; extensible categories, severity, context and recovery event | Unique records and bounded duplicates; time validity and severity visible | Wrap, repeat fault, reboot, context rules and filters passed | Sensor fault and operator action correlation |
| INS-001 | P1 | Software tested | Acceptance complete for the numerical trend, coverage and configured warning range in the history overview. A linear fit uses valid captures at their actual times. A shared pair of saved warning bounds for the exact series provides the range when no manual range is set. Conflicting pairs leave automatic binding unavailable. Anomaly detection is tracked under INS-004. | HIST-003, SENS-001 | compute local trends over qualified windows and expose summaries | Numerical trend and coverage shown; unavailable when samples insufficient | [Trend](software-validation.md#linear-history-trend) and [configured range](software-validation.md#configured-history-warning-range) checks passed | — |
| INS-002 | P2 | Hardware validated | Seven-day history compares the last two completed local days. The 30-day history reports the last completed local week and month from eligible hourly buckets. The month distinguishes retained hours, usable hours and full-period sample coverage. Reports aggregate recorded values. [Two running S3 boards](board-bringup.md#calendar-boundaries-on-16-and-17-december) reproduced the local days and withheld statistics for insufficient coverage. | HIST-002, HIST-003, INS-001 | summarize calendar periods with valid-data coverage and clock consistency | Daily/week/month summaries distinguish measurements and estimates | [Daily comparison](software-validation.md#completed-calendar-day-comparison), [week](software-validation.md#completed-calendar-week-report) and [month](software-validation.md#completed-calendar-month-report) checks passed | Long run spanning day boundary |
| INS-003 | P2 | Software tested | The [climate score](history-backup.md#climate-score) normalizes configurable weights over up to three exact climate series. It explains coverage and contributions and withholds the total when evidence is insufficient. | INS-002, PROF-001 | configurable normalized weighted indicators | Explain each contribution; suppress score when coverage is inadequate | Host weights, missing signals, boundary and normalization; browser configuration and display | — |
| INS-004 | P2 | Software tested · H | The history summary checks isolated sensor spikes with a configurable minimum deviation and five contiguous captures. It reports the latest suspect value and its interpolated baseline. [Normal variation on both boards](board-bringup.md#sensor-reference-review-on-two-installations) reproduced 15 candidates. Identified sensor faults remain open. | INS-001, HIST-006 | compare a candidate with its neighboring baseline and nearby variation | Isolated deviations traceable to valid captures, with drift and steps distinguished in the fixture | [Host and browser evidence](software-validation.md#isolated-history-spike-check) covers spikes, drift, steps, gaps and stale data | Real fault comparison |
| INS-005 | P2 | Software tested · H | Founder .313 and the offline tool compare sensor medians around a selected output change and withhold the difference for missing evidence or overlapping commands. The history dashboard uses the selected live range. [Validation](software-validation.md#offline-comparison-around-an-observed-actuator-change) Physical correlation remains open. | VS-006, HIST-003, HIST-006 | compare pre/post windows and label concurrent actuations and uncertainty | Report a sampled difference with adequate evidence and indicate overlapping changes | Controlled time series, overlap and gaps tested offline | Controlled environmental bench runs |
| INS-006 | P2 | Software tested · H | The history summary detects sustained changes around a user-selected illuminance threshold and returns timing, direction and neighboring measurements. Offline opening and watering hypotheses include supporting readings and suppress matches with incomplete or competing output evidence. [Journal comparisons](software-validation.md#repeated-clock-times-in-history-patterns) distinguish hypotheses from observations even after a clock rollback. Independently observed physical examples remain open. [Validation](software-validation.md#founder-sustained-illuminance-changes) | INS-004, VS-005, HIST-006 | annotated pattern matching with confidence and evidence | Separate observed and inferred events | known scenarios, false positives, missing input | Physical opening/light/watering examples |
| INS-007 | P2 | Hardware validated | The five-minute air temperature view shows a five-minute linear estimate only when recent captures support a stable, bounded extrapolation. Gaps, stale data, excessive residuals or fast drift suppress it. | INS-001, INS-004 | reuse the recent history fit and bound residual and extrapolation | Forecast suppressed without stable evidence and labelled as estimate | [Host and browser checks](software-validation.md#short-horizon-air-temperature-estimate) cover steady and changing series, spikes, steps, gaps and stale data | [Measured five-minute comparisons on Board 1](software-validation.md#prospective-board-1-temperature-estimates-on-8-december-2026) |
| INS-008 | P2 | Software tested · H | Digital estimates use command counters and fixed ratings. The [variable-load workflow](history-backup.md#calibrate-a-curve-from-meter-observations) calibrates from matched meter windows, integrates covered commands and reports measured and estimated amounts separately. Eleven host tests passed. Qualification with a physical power or flow meter remains open. | VS-006, HIST-003 | optional device ratings, curves and rates; integrate duration with explicit units | Measured and estimated energy/water separate; no PWM-to-power shortcut | unit conversions, missing curves, pulse integration | Compare to power/flow measurements |
| INS-009 | P2 | Hardware validated | The live sensor reference-check hint expires with its evidence. The [offline meter review](history-backup.md#review-an-estimate-against-a-meter) checks coverage and tolerance and binds acknowledgement to the selected interval, readings and curve. [Installation review](board-bringup.md#sensor-reference-review-on-two-installations) confirmed the live suggestion and acknowledgement on both boards’ data in the .516 browser. Meter comparisons remain offline. | INS-004, INS-005, INS-008 | rule-based evidence summaries and user acknowledgement | Traceable suggestions never write configuration implicitly | recommendation evidence, conflicting signals and timeout | Board 1 .336 and Board 2 .327 responses, .516 browser |

### Adaptive intelligence

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| AI-001 | P3 | Hardware validated | The host computes an evidence-gated temperature reference for the same UTC half-hour over seven previous days. A [daily replay](history-backup.md#evaluate-daily-temperature-references) measures bias and absolute error on later completed blocks. Synthetic drift and missing-day tests passed. The one-day saved archive had no qualifying training days. The Founder weekly temperature response now calculates a bounded current-interval reference from up to six earlier days, with a 48/60 sample floor per day, at least three days, corroborated UTC and a coverage score. Host replay exercised seven days, clock changes, wrap, eviction and restart. [Two S3 boards](board-bringup.md#measured-weekly-temperature-references) confirmed availability and withholding. A paired replay favored the previous day on all four series. | INS-005, HIST-002 | bounded local moving averages/regression with confidence score | Model updates only with sufficient representative data | replay, drift, bias and memory bounds | Controlled training datasets |
| AI-002 | P3 | Software tested · H | A [temperature comparison reference](history-backup.md#review-a-proposed-temperature-reference) can be proposed, accepted or rejected offline. The receipt preserves the scope, measured evidence, tolerance and decision. Acceptance never changes controller settings. A controlled holdout passed; real installation validation remains open. | AI-001, INS-009 | read-only parameter proposals with review history | Suggestions are explained and require explicit acceptance | low confidence, conflicting suggestions, state drift | Validate advice experimentally |
| AI-003 | P3 | Software tested · H | A [read-only comparison](software-validation.md#founder-469-forecast-comparison) uses the existing fan policy and prior forecast errors. Local checks covered opt-in, steady input, bounded demand and rollback. [Target timing](software-validation.md#forecast-target-timing-on-founder-490) and [shared captures](software-validation.md#shared-observations-across-forecast-windows) are checked before scoring. [Thermal feedback](software-validation.md#founder-537-temperature-feedback-and-delayed-limits) tested simulated fallback and pending limits. [.544 host isolation](software-validation.md#temperature-preview-during-ordinary-fan-operation) confirmed that the comparison cannot change ordinary demand or its stale-input fallback in the tested sequence. Scope ends at simulation. No live predictive actuation or automatic model promotion. [Decision 13](founder-decisions.md#13-ai-003) | AI-001, AI-002, CORE-002, CORE-003 | explicit opt-in, bounded demand using existing controller and rollback | Fallback under degraded model and immutable safety limits | stability, extreme extrapolation, disabled control | Supervised long-run on qualified hardware |

### Web and OLED

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| UI-001 | P1 | Hardware validated | The [.562 overview](founder-562.md) puts the next action and device states below readings, with memory and logged warnings under Details. It links to source history. Exact age and port are available in Sensors. It keeps cards for previously seen invalid signals, labels cached readings on disconnect, and links to the matching recorded series. Cards show a five-minute change and chart when recent history is continuous. [Browser acceptance](software-validation.md#founder-dashboard-cards-and-chart-acceptance) covers phone, tablet and desktop widths. The series links passed a live ESP32 browser check. In a separate [iPhone check](founder-562.md#manuelle-abnahme-durch-kai), Kai found a reading on the overview. Shared layout storage is tracked under UI-002. | SENS-001, UI-012 | dashboard/overview.js responsive cards and shared trend metadata | Two cards per row when readable; status and age visible at phone width | phone/tablet/desktop, stale/offline | Board 1 .310 overview tested on the owner’s iPhone on 8 December. [Scope and browser regression](core-ui-abnahme.md#nachtrag-zur-mobilen-übersicht) |
| UI-002 | P2 | Hardware validated | Measurement cards can be shown, hidden and reordered with controller-specific browser preferences and mobile-friendly buttons. Cards can use the default width or span the full row and can follow the automatic source or a specific physical sensor. Named virtual quantities and exact physical sources can be added independently, including multiple sources of the same quantity. The Sensors view can toggle those cards directly and the card picker supports search. A versioned controller record supports explicit save and load across browsers, with revision checks and local preferences retained. [Validation](software-validation.md#founder-shared-dashboard-layout) [Board 1 memory and read latency](board-bringup.md#dashboard-load-on-board-1-on-18-december) passed with an empty versioned layout. Controller writes were tested on the host. | UI-003, CFG-001 | bounded versioned layout store with accessible reorder controls | Persist layout; missing widget graceful; mobile reorder works without drag | reload, migration, mobile reorder | Controller memory/latency |
| UI-003 | P2 | Hardware validated | [Eight widgets](software-validation.md#founder-453-overview-widgets) share the existing status, event log, history and reviewed profile draft. Layout and schema 2 presets preserve independent operation and warning banners. A boot change invalidates draft data. [Eight-widget load](board-bringup.md#dashboard-load-on-board-1-on-18-december) passed against the live Board 1 API with a local warning and two-zone draft. | SENS-001, VS-008 | common widget descriptors for metrics, trends, schedule, profiles, alerts, resources and zones | Validated widgets consume shared data; no duplicate computation | renderer, unknown widget, profile preset | Performance at maximum widget count |
| UI-004 | P1 | Software tested · H | The sensor page shows exact locations, readings, age, quality and history links. It retains configured sources and their dependencies during a disconnect. The named sensor editor lists dependent sensors and exact affected rule quantities before removal. [Browser acceptance](software-validation.md#founder-sensor-dependency-acceptance) covers same-address ports, missing sensors and blocked deletion. [.551](software-validation.md#founder-551-indirect-sensor-rules) traces rules on named sensors to each affected physical reading. [MQTT settings](software-validation.md#founder-553-mqtt-input-dependencies) show affected rules and fixed climate sources. [.555](software-validation.md#founder-555-climate-inputs-on-sensor-cards) shows leaf, dew point and pressure inputs on the sensor card. Calibration is tracked under SENS-004. | SENS-001, SENS-004, VS-003 | sensor UI over instance resolver and reverse dependencies | Per-source age/status and affected rule references visible before deletion | same-address ports, missing sensor, impact preview | Real hot-plug/status check |
| UI-005 | P1 | Hardware validated | Compact device rows show the applied state and reason. [Founder .562](founder-562.md) shows rule requests and warnings before technical parameters. [Kai confirmed](founder-562.md#manuelle-abnahme-durch-kai) that the device state was understandable on an iPhone. Expanding a row exposes its existing controls and details. The wizard, collapsible port map, manual controls, modes, warnings and timetable previews remain available. [Switch and fan feedback](board-bringup.md#switch-and-fan-feedback-replay) covers two light outputs and both fan ports on .252, with 57 readings replayed in both .521 dashboard languages. | CORE-002, AUTO-012, VS-006 | extend existing device cards with runtime, protection and active-state provenance | All staged/blocked requests explained; physical evidence separate from setpoints | owned port, pause, overlay, offline mutation | Switch and fan command/feedback |
| UI-006 | P2 | Software tested | The wizard edits and saves nested conditions with typed comparisons and calendar periods. The plain-language expression and per-branch simulation verdicts show the logic before save. [Browser acceptance](software-validation.md#founder-nested-condition-editor-acceptance) covers keyboard and touch focus, preview safety, saved rules and rejection of incompatible calendar settings. Compound actions are tracked under AUTO-006. | AUTO-002, AUTO-003, AUTO-011 | accessible visual bounded editor with expression preview | Nested rules understandable and validated before activation | keyboard, touch, live truth, rejected unsafe input | — |
| UI-007 | P2 | Software tested · H | The chart compares two sources of the same quantity and unit, with separate summaries and null gaps. Live windows constrain chart, events and raw CSV together. The 24-hour, seven-day and 30-day ranges align aggregate means by bucket uptime and export the plotted values. A touch and keyboard slider exposes the exact values and timestamp of the selected capture. [Browser acceptance](software-validation.md#founder-dashboard-cards-and-chart-acceptance) covers export, incompatible units, gaps and range changes. [Kai opened the matching history on an iPhone](founder-562.md#manuelle-abnahme-durch-kai). | HIST-002, HIST-003, UI-012 | reuse chart with labeled scales, touch and event overlay | No misleading shared units; multi-series and gaps render correctly | mixed units, gap, zoom, export, event markers | Low-end phone performance |
| UI-008 | P1 | Software tested · H | The chart overlays retained events within its uptime window, refreshes markers when status changes and correlates entries with the event log and JSON export using their sequence number. [Browser acceptance](software-validation.md#founder-dashboard-cards-and-chart-acceptance) covers unknown clock time, repeated events and marker alignment. | HIST-006, UI-007 | event IDs and time alignment in existing lists/charts | Event and measurement share a bounded timeline; unknown time handled | null date, repeated events, markers | Compare sensor disconnection to recorded timeline |
| UI-009 | P1 | Software tested | Acceptance complete for Overview, Devices, Sensors, History and System navigation and the shared operation and warning banners. Browser tests verify 320, 390 and 1180 px, keyboard navigation, warning links and offline recovery. [Validation](software-validation.md#founder-navigation-and-shared-banners) | UI-012, UI-006, PROF-003 | shared banners outside the active view | Pause/warning state visible throughout and responsive | Viewport navigation, focus and offline states passed | — |
| UI-010 | P1 | Software tested · H | `.185` saves and restores the direct AP choice and supports a later home WLAN trial with rollback to direct on failure. Local dashboard, history, and paused control pass host checks. `.186` links those checks to device assignment, optional profile review and explicit release. [.560 browser tests](software-validation.md#founder-560-setup-and-device-assignment) cover setup from the root page, per-Core monitor choice, port filtering, explicit light modes, paused save readback and history links in both languages. [.561 Chromium checks](software-validation.md#founder-561-contextual-help-and-rule-decisions) cover bound sensor links, companion supply conflicts, paused completion and a change of deciding rule at constant fan command. The [iPhone check](founder-562.md#manuelle-abnahme-durch-kai) covered the overview and history only. | NET-001, NET-003, PROF-003, SEC-001 | Link existing screens with optional profile, explicit safety review and a choice between direct local access and home WLAN. Persist the chosen mode. Keep the ESP32 access point active in direct mode and apply the local access policy to the operating UI. Let users add home WLAN from Settings and switch off the access point only after a successful connection. Keep direct access available if the connection attempt fails. | A new board completes onboarding with or without a profile. Direct mode supports setup, dashboard, sensor history, device settings and local automation without a router, internet or cloud account, including after reboot. Adding a working home WLAN switches access to that network and turns off the ESP32 access point. | Skip WLAN, restart in direct mode, verify local functions, retry invalid credentials, add working WLAN and verify handover | Full phone setup on a Dev board, including direct access, restart and WLAN handover |
| UI-011 | P2 | Software tested · H | The event log with [central warnings](software-validation.md#warning-language-on-founder-493), [period history](software-validation.md#history-by-period-on-founder-489) and [boot diagnostics](software-validation.md#boot-and-update-languages-on-founder-482) support a [common language and individual overrides](software-validation.md#founder-513-common-language-selection), localized numbers and readable fallbacks. Browser checks cover persisted choices, filters, offline state and zero control writes. [Founder .467](software-validation.md#founder-467-oled-languages) adds a tested OLED catalog and a browser guide with shared caption IDs. [Founder .502](software-validation.md#live-analysis-languages-on-founder-502) adds localized statistics and reference checks. [Founder .512](software-validation.md#founder-512-diagnostics-in-german-and-english) adds system diagnostics, OTA naming and the output test panel. [Founder .515](software-validation.md#founder-515-overview-and-layout) adds the overview and reading card editor. [Founder .518](software-validation.md#founder-518-device-controls) covers device status and manual controls. [Founder .519](software-validation.md#founder-519-primary-views) adds sensor status, port mapping and settings. [History forms](software-validation.md#founder-520-history-tools) include climate score, custom expressions and PID simulation. [Backup review](software-validation.md#founder-523-backup-review) covers files and four reset scopes. [Founder .534](software-validation.md#founder-534-browser-language-coverage) completes the local browser checks for profiles, sensor sources, device assignments, schedules, simulation and diagnostics. Eleven catalogs passed pair and placeholder checks. [.552](software-validation.md#founder-552-missing-virtual-inputs) localizes blocked rule imports for both source ID formats. Physical OLED glyphs and spacing remain open. | UI-009, PERF-001 | bounded catalog with locale/number formats, shared stable IDs | English/German covered and fallback text clear | locale switch, missing keys, firmware size | OLED glyph/spacing check |
| UI-012 | P1 | Software tested · H | ARIA labels, keyboard map, responsive layouts and mobile tests exist. A browser regression verifies keyboard focus stays on a history link during dashboard refresh. A central rule warning opens and focuses the selected device diagnosis across status refreshes. A keyboard skip link goes directly to the current content region. Browser checks cover shared navigation, pause and warning text contrast in both themes. A populated mobile accessibility fixture checks five views and the release dialog. [On an iPhone](founder-562.md#manuelle-abnahme-durch-kai), Kai found a reading on the overview, understood the device state and opened the matching history. | — | audit contrast/focus and fit; encode status as text | Keyboard, touch, screenreader and contrast acceptance | automated accessibility and manual interaction checks | Remaining phone navigation and hands-on screen-reader checks |
| UI-013 | P1 | Hardware validated | Periodic requests and follow-on history reads skip hidden tabs. On return, controls wait for a fresh status response and the boot session also detects restarts when uptime has increased. Closed rule diagnostics defer DOM construction until opened and show the latest sample immediately. The event log also defers its rows while closed or off screen. The dashboard serves a precompressed page to browsers that offer gzip. Two pending page transfers share one nonblocking write per loop. Two concurrent Chromium contexts loaded the compiled response from loopback and received simulated status. [Three simulated clients](software-validation.md#dashboard-downloads-during-a-timed-pulse) exercised the independent cutoff, overload and recovery. [Paired clients](board-bringup.md#paired-dashboard-clients-on-board-1) met heap and loop limits on Board 1 with .336. [Concurrent .521 downloads](board-bringup.md#board-1-live-dashboard-on-founder-521) exercised the nonblocking sender on the paused S3. The 361,215 µs loop peak stayed below 750,000 µs. Loaded cutoff remains under CORE-003. [Validation](software-validation.md#founder-dashboard-background-polling) | PERF-002, HIST-004 | profile polling, payload and UI redraw; transports only after measurement | Concurrent UI does not delay cutoff or exceed heap/latency budgets | slow-link/device load, DOM churn, reconnect | Measure controller loop under clients |
| OLED-001 | P1 | Software tested · H | Fixed home, climate/network/devices/service pages. Climate includes calculated readings and one page per saved named sensor. Carousel users can select individual pages and add calculated air values. [Kai confirmed readability](founder-562.md#manuelle-abnahme-durch-kai) during normal menu navigation. Panel type and orientation were not documented separately. | VS-008, DIAG-001 | extend current menu with bounded page presets and supported signal metadata | Selected pages persist and degrade cleanly on missing inputs | page config, large labels, unsupported signals | Verify readability in both landscape and portrait on a 128×64 panel |
| OLED-002 | P2 | Software tested · H | An optional persistent idle mode rotates four read-only pages every five seconds. An active controller fault takes priority and an encoder turn or press returns to the previous screen. [Validation](software-validation.md#founder-idle-oled-carousel) | OLED-001, HIST-006 | add optional carousel plus prioritized warning overlay and return | Fixed/manual mode unaffected; return after warning or input | timing, alert precedence, sleep/wake | Encoder interaction and apparent flicker |
| OLED-003 | P1 | Software tested · H | [Kai confirmed normal menu navigation with the physical encoder](founder-562.md#manuelle-abnahme-durch-kai). [Founder .563](software-validation.md#founder-563-oled) checks operation, device and service actions against current mode and revision. Host tests cover cancellation, timeout, wake and repeated input. | CORE-005, CORE-002 | display/inputs; reuse command policy and test confirmation surfaces | Critical actions confirmed with stable revision and valid mode | navigation, detent bounce, stale review, cancel and timeout | Encoder confirmation of critical actions with mode and revision checks, device controls with safe loads |
| OLED-004 | P1 | Software tested · H | Contrast presets, idle modes, multiple panel mappings and headless boot exist. [Founder .563](software-validation.md#founder-563-oled) wakes Screen Off and GROVA Saver for new active faults. [Founder .564](software-validation.md#founder-564-overlapping-oled-warnings) applies the 60 s limit and early return on recovery independently to each fault. | OLED-003, HIST-006 | display driver and panel presets; controlled alert wake policy | Display absent does not block control; presets and timing work on supported panels | missing device, restart persistence, saver bounds and warning policy | Wake, return, orientation and onboarding readability on SH1107 and SSD panels |

### Connectivity and external interfaces

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| NET-001 | P1 | Software tested · H | Founder .257 bounds passive recovery to one ten-minute AP window per station outage. Manual SSID, DHCP failure, credential rollback, timer wrap, radio-close retry and simulated 24-hour loss passed. Physical router and phone qualification remains open. | CORE-004, SEC-002 | wifi_ota/wifi_web; separate active provisioning from passive reconnect and preserve local rules | Router loss does not unexpectedly pause commissioned automation; recovery access bounded | bad DHCP, hidden SSID, long outage, credential failure | Real routers and mobile captive portals |
| NET-002 | P1 | Software tested · H | MAC-derived identities, DHCP and IP display exist. Station-only OTA advertises a per-board mDNS name, and local status exposes the configured hostname. Windows discovered both installed boards by name and verified their distinct identities. Optional custom prefixes passed simulation in .350. [Founder .445](software-validation.md#dashboard-target-on-founder-445) prevents accidental control of another Core after address reuse. [Founder .446](software-validation.md#station-lease-changes-on-founder-446) restarts the connection trial window on an address change and refreshes the station OTA service after lease replacement. An optional [host check](software-validation.md#ota-hostname-and-station-address) compares both local name lookups to the station address before publishing a receipt. [Static address validation](software-validation.md#station-ipv4-input-validation) covers private subnets and the recovery AP boundary. [Founder .449](software-validation.md#guarded-station-trials-on-founder-449) supports an opt-in static IPv4 trial and return to DHCP through the setup API. The [.450 wizard and name recovery](software-validation.md#founder-450-address-wizard-and-name-conflicts) cover an address switch and recovery by operator-selected prefix. Real LAN and power-loss checks remain open. | NET-001, CFG-001 | bounded optional network settings and unique mDNS service names | Two units never impersonate each other; collisions recover | duplicate names, DHCP change, bad static network | DHCP address change and name collisions on LAN |
| NET-003 | P0 | Software tested · H | RV-3032, NTP and Berlin TZ are available. Each equipment pass, timed baseline save and status response derives its calendar fields from one epoch. The reservation timestamp bounds the run journal after a backward correction. Eligible continuous outputs can explicitly opt in to [clock-independent sensor control](architecture.md#continuous-sensor-demand-during-clock-loss) after observing valid time in the same release. SNTP notifications, wall-clock range and the RTC's supported calendar range gate RTC writes. The runtime probe and write cadence is tested across millisecond wrap. The paused local API can set temporary manual UTC time when NTP time is unavailable. System can confirm and copy browser time during Pause. An explicit action can verify and save this time in the enabled RTC for offline startup. A local paused command and browser confirmation select a persisted timezone. Founder .565 records the initial RV-3032 seed separately from later recovery. Hardware timing qualification remains open. | CORE-003 | clock/equipment; split elapsed-time safety and wall-clock scheduling; only qualify sensor-only flow | Bad clock blocks timed actions; device safety never depends on wall-clock jumps | DST, invalid RTC, NTP correction, sensor-only behavior | Long RTC retention and battery switchover |
| MQTT-001 | P1 | Software tested · H | MAC-scoped status, availability and acknowledgment topics retain their contracts. The bounded virtual-signal snapshot carries stable identity and freshness. Both snapshots expose separate timing, size and failure counters, and an oversized status can fall back to a marked operational summary. [Host and recorder acceptance](software-validation.md#founder-virtual-mqtt-telemetry-acceptance) covers caps, unavailable signals and topic isolation. | SENS-001, MQTT-003 | controller/network; version topics and publish useful state with bounded payload | Existing clients remain compatible; new state carries stable ID and freshness | payload caps, unavailable signals and topic isolation | Broker/network and multiple boards |
| MQTT-002 | P0 | Software tested · H | Commands require a complete bounded payload and share app validation and deduplication. Expiry and the timed-start limit share one dispatch sample. Timed starts check the deadline again after storage. Founder drops PUBLISH frames marked retained before command parsing. Output-enabling commands and RTC configuration require the current boot session. Explicit stop commands can omit the boot ID. The boot-bound group retains IDs until expiry in a separate bounded window and caps deadlines at 60 seconds. The guarded command dispatcher and generated per-controller broker ACL passed host and loopback tests. Physical reconnect evidence remains open. | SEC-001, CORE-002, MQTT-003 | command policy, broker ACL and session-safe authorization; keep durable pulse ledger | Retained/replayed commands cannot energize hardware after restart | reconnect, replay, duplicate IDs, deadline and existing journals | Broker restart with paused loads isolated |
| MQTT-003 | P1 | Software tested · H | Username/password, retained availability and Will, and fixed timeouts exist. During a broker change, failure to send retained offline availability keeps the old broker's Will armed. Repeated connection failures back off from 30 seconds to five minutes. Founder .320 host checks cover wrap, recovery with current snapshots, a shared service-write budget and reconfiguration. An authenticated loopback broker verified the retained offline Will and clean-session command delivery. Private-CA TLS passed production network-module interoperability on loopback, including certificate renewal and rejected trust, name and date checks. Home Assistant 2026.12.1 verified two simulated Cores over TLS through removal and restart of both services. [Combined timer and network test](software-validation.md#mqtt-stalls-and-timed-output-cutoffs) covered DNS, a pending worker and socket backpressure. Physical S3 memory and worst-case latency remain open. [TLS acceptance](software-validation.md#founder-320-private-ca-tls-acceptance) | PERF-002, SEC-002 | transport limits, optional trusted TLS and backoff; test DNS/connect stall | Unreachable broker cannot starve control; verify TLS and queue bound | timeout, backpressure, certificates, disconnect | Physical worst-case loop latency |
| MQTT-004 | P2 | Software tested | Home Assistant 2026.12.1 registered five sensors for each of two simulated Cores. Isolated updates, stable IDs and registry removal passed. On 9 December, A stayed absent after restarting only Home Assistant with Mosquitto 2.1.2 still running, and B received all five new readings. | MQTT-001, SENS-001, SEC-003 | S3 discovery adapter with stable unique IDs and removal messages | Verified entities appear, update and disappear without duplicates | topic snapshots, deletion, two controllers | Home Assistant and broker interoperability verified |
| MQTT-005 | P2 | Software tested · H | Founder .322 ingests up to four explicitly bound readings through exact ACL topics. The production transport, resolver and rule evaluator passed a private-TLS Mosquitto restart with expiry, duplicate handling, fallback and recovery. Browser setup passed. [.553](software-validation.md#founder-553-mqtt-input-dependencies) shows affected bindings and the timing limit for paired calculations. Physical fallback verification remains open. [Acceptance](software-validation.md#founder-322-external-mqtt-readings) | SENS-001, MQTT-003, CORE-006 | allowlisted decoders, units, timeout, identity and quality | External values are finite and bounded; offline invokes configured rule fallback | format, stale data, duplicates, malicious-size input | Broker outage with real local fallback |
| API-001 | P1 | Hardware validated | Founder status, control, history and configuration have v1 routes. The read-only signals route serves the physical inventory and compact named virtual measurements. The read-only events route exposes the existing RAM event log and passed a live comparison to status. Host and live board checks passed for the signal snapshot. Two simultaneous clients completed a short [live read check](software-validation.md#local-signal-snapshot-checkpoint--30-november-2026). The v1 compatibility fixture checks common status and snapshot fields. The [Board 1 three-client workload](software-validation.md#concurrent-founder-api-reads-on-board-1) passed the 1,000 ms per-read limit across 21 overlapping groups. | SENS-001, SEC-001 | extend schema and endpoints additively; preserve status alias | Current clients work and new domains have explicit contracts | golden schema, legacy aliases, oversized data | Device latency under concurrent reads |
| API-002 | P1 | Software tested | Control retains ok/message and HTTP status. Operational HTTP request checks return stable error identifiers for interface, origin, headers, framing, size and slots. Profile previews also return stable validation, compatibility, revision and availability identifiers. Wi-Fi setup rejections also include stable codes. Events accept a bounded page size and an exclusive sequence cursor. Every control rejection has a stable code, including the generic rejection fallback. Operational snapshot, preview and unknown-route errors expose machine-readable families. | API-001, CORE-006 | add stable error code fields, units and timestamp metadata where needed | All error families parse consistently; existing fields unchanged | fixtures for validation, storage, unavailable and network states | — |
| API-003 | P1 | Hardware validated | Acceptance complete for the documented Founder HTTP API. The route inventory matches the registered handlers. Founder and V1 contracts are separated, and read-only examples were checked on the paused .86 board. [Validation](software-validation.md#founder-api-documentation-acceptance) | API-001, SEC-001 | Maintain the versioned [API guide](api.md) as routes change | Examples agree with production routes, auth and payloads | Route, request and response cross-check complete | Read-only samples confirmed on Founder S3 |
| API-004 | P2 | Software tested · H | The optional [host webhook](api.md#optional-host-event-webhook) filters warnings and recoveries by port and severity. Loopback tests verified bounded batching, gap reporting, replay, retry limits, lost acknowledgements and subscription isolation. A separate CLI run with two loopback servers verified receiver outage, process restart, real cooldown and recovery. Installed LAN and gateway qualification remains open. | SEC-002, HIST-006, MQTT-003 | optional outbound adapters with rate/dedup/cooldown/ack | No notification flood and recovery reports remain bounded | failure loops, cooldown, replay, delivery retries | LAN outage and gateway tests |

### Security, updates and configuration

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| SEC-001 | P0 | Software tested · H | The Founder provisioning interface rejects operational routes. Explicitly commissioned direct AP access requires the per-board protected WLAN and AP IP authority, with a local request header for control. The [15 December LAN access decision](architecture.md#founder-local-access-decision) retains full operational access for reachable local clients. CI compares the [role matrix](founder-access.md#future-command-permissions) with all 40 commands. The [paired lab build](founder-access.md#paired-lab-profile) checks USB enrollment, revocation, per-request roles over [board-specific HTTPS](founder-https.md), signed MQTT commands and offline recovery. The [memory probe](founder-https.md#measure-two-concurrent-sessions) checks two simultaneous sessions and slot reuse. Phone access, concurrent load and physical recovery still require a Core. The lab image contains a per-board private key and is excluded from distribution. [Decision 1](founder-decisions.md#1-sec-001) | CORE-002, CORE-006 | web/app/MQTT boundary; document trust model and design local pairing, read/operator/admin permissions | Unauthenticated clients cannot mutate; USB recovery and legitimate sessions work | authorization matrix, privilege boundaries and regression for allowed requests | Phone pairing and offline recovery |
| SEC-002 | P0 | Software tested · H | Setup throttling and bounded JSON exist. Founder control and previews check the exact JSON media type and framed body length at dispatch. All nine operational JSON POST handlers reject oversized requests before the application copies the body. Control and portable profile previews reject duplicate decoded keys and nonstandard JSON. MQTT configuration validates full decoded strings before committing. The same nine routes reject nonempty foreign browser origins and nonempty Sec-Fetch-Site values other than same-origin before copying the body. [Founder .426](software-validation.md#founder-426-wi-fi-request-origins) extends the checks to WLAN submission, direct commissioning and both scan methods. [Founder .428](software-validation.md#bounded-founder-http-input) applies receive budgets before dispatch on two connections. [Setup routes through the receiver](software-validation.md#commissioning-through-the-founder-http-receiver) passed for station and direct mode. [Founder .441](software-validation.md#founder-441-browser-and-request-isolation) isolated 48 interleaved requests and restricted page framing to the same origin. Sessions remain deferred under SEC-001 and the [local access decision](architecture.md#founder-local-access-decision). Live network qualification remains open. | SEC-001, PERF-002 | bound ingress/connection handling; protect authenticated browser operations; external access via qualified gateway/VPN | Slow/invalid clients cannot starve control; unsafe cross-origin mutation rejected | defensive request validation, browser security checks, session expiry if sessions are introduced under SEC-001 | Network load and provisioning on real S3 |
| SEC-003 | P0 | Software tested | Offline by default with optional MQTT. Equipment backups exclude credentials. The versioned diagnostics export allowlists health fields and aggregate sensor/rule counts and excludes controller identity, network details and raw payloads. MQTT status omits the board IP and broker host, port and username while retaining command-binding fields. The seven local snapshot routes and MQTT acknowledgment allowlist were checked with synthetic private markers. [Export scope](api.md#export-scope) distinguishes restore identities and operational IDs from the shareable diagnostic format. | CORE-006 | allowlist export fields and sensitivity policy for logs/telemetry | No credential or private identity leak through exports or error paths | secret injection, scrubbed export snapshots | — |
| SEC-004 | P0 | Partially implemented · H | The first-flash packager verifies declared Founder target metadata, offsets and artifact SHA-256 values offline with a bounded manifest and unique JSON fields and checks the application's embedded ESP32-S3 chip ID and its byte-for-byte inclusion in the merged image. The full standalone application check and erased merged-image gaps are required. The packaged and merged partition tables and boot_app0 images match. The partition table requires a valid checksum and erased padding after its end marker. The OTA data partition and its image occupy the same two sectors. Both OTA application slots must span whole 4 KiB sectors and fit the application. The verifier checks the standalone bootloader segment layout and image checksum. The merged bootloader must match the standalone ESP32-S3 bootloader after applying the expected flash header and optional embedded SHA-256 update. The verifier rejects overlaps between any two partitions. Every declared partition must occupy a nonempty range inside the 16 MiB flash and outside the reserved bootloader and partition-table area. Binaries are also limited to that capacity. Development and production trust boundaries are documented in [architecture](architecture.md#firmware-release-trust-boundaries). The offline OTA and first-flash verifiers can verify detached Ed25519 signatures against a separately trusted key, with distinct signature namespaces. The [.442 callback](software-validation.md#staged-application-identity-on-founder-442) checks the staged Founder record before activation. [Founder .460](software-validation.md#founder-460-running-image-verification) verifies running app content independently of the ELF descriptor. Offline checks also cover [mapped payload offsets](software-validation.md#founder-s3-flash-mapping-offsets). [Founder .517](software-validation.md#founder-517-staged-load-layout) checks visible load ranges before SDK finalization. [Founder .538](software-validation.md#founder-538-signed-ota-qualification) verified a signed application in the native receiver and rejected eleven unsafe transfers. The optional S3 profile pins an Ed25519 public key. [Founder .540](software-validation.md#founder-540-staged-entry-point) checks the S3 chip ID, declared segment count and loaded entry point in both profiles before header restoration. The [rotation rehearsal](founder-signing.md) uses two disposable publisher keys and verifies local evidence for a replacement. The [offline release check](founder-signing.md#qualify-one-release-offline) verifies an approved first-flash package, catalog and transfer. A USB report links the running application to the reported protection settings. Production provisioning, custody, rotation, physical recovery and irreversible hardware qualification remain open. [Decision 2](founder-decisions.md#2-sec-004) | CORE-004 | separate development and production keys, qualify recovery on designated hardware before irreversible settings | Corrupt/incompatible image rejected; developers can still flash own firmware | image metadata, signature and recovery tests | Use designated boards for irreversible production qualification |
| OTA-001 | P0 | Software tested · H | **Normal paused update path accepted on hardware.** Both Founder boards moved to .87 with matching application fingerprints and retained configuration. [Milestone](#ota-001-normal-paused-update-path) The status checker can pin the boot session or require a different session from preflight. It compares controller identity and safe state around equipment reads and can require valid health throughout. ArduinoOTA parks outputs and verified updates preserve config. The read-only bench checker matches board ID, build target, profile, OTA readiness, Pause, zero reported output duty and equipment revision, and can check the expected slot, valid SDK state, application acceptance, ELF fingerprint and equipment payload digest after restart. The paused .84 bench update matched the full fingerprint and preserved the equipment export at revision 16. Offline checks verify the unsigned application header, descriptor, slot size and image integrity before a host-side build comparison. The status API reports the running OTA slot, SDK boot state and last transfer error. Host callbacks confirm that failure after transfer start preserves Pause and output inhibition. The [bench procedure](board-bringup.md#interrupted-ota-bench-check) and a local recovery image are prepared. Physical recovery and load isolation are pending. The [application acceptance gate](architecture.md#founder-ota-boot-acceptance) confirms pending slots after local safety checks and holds drive inhibition on failure. The .86 bench update reported application acceptance and preserved the equipment export. The [offline first-flash check](software-validation.md#founder-dual-slot-package-check) rejects any third application partition and compares the initial boot selector with the pinned toolchain template. The [isolated .335 build](software-validation.md#packaging-the-selected-platformio-build-directory) also passed first-flash package verification. [Independent application pinning](software-validation.md#first-flash-package-pinned-to-the-selected-application) distinguished the verified .335 and .336 packages. The .359 System panel shows byte counts for the latest failed transfer. The opt-in USB console reports live progress during transfer. A [later Board 1 boot](board-bringup.md#board-1-same-boot-diagnostics-on-founder-336) confirmed a valid SDK slot across the equipment export. SDK-only receipts are restricted to preflight. [Offline application staging](software-validation.md#verified-application-export-from-a-local-catalog) writes the exact selected bytes to a new file after all requested checks. [Founder .440](software-validation.md#ota-start-on-founder-440) requires durable Pause before an application transfer and rejects other commands reaching the start callback. [Founder .442](software-validation.md#staged-application-identity-on-founder-442) refuses a staged image without an intact Founder descriptor and version record. [Founder .451](software-validation.md#ota-progress-on-founder-451) adds an opt-in, pre-opened web progress stream. [Recovery file checks](software-validation.md#local-recovery-files-before-ota-export) can match the previous application and configuration ZIP to the same installed receipt before staging. [Founder .455](software-validation.md#founder-455-slot-confirmation-readback) requires a valid slot readback after SDK confirmation. [Founder .460](software-validation.md#founder-460-running-image-verification) verifies the running partition digest and separates accepted boot from recovery evidence. The [journal reader check](software-validation.md#pump-journal-reader-capability-on-founder-485) covers activation. Offline checks include [boot confirmation](software-validation.md#ota-confirmation-within-one-boot) and [silicon compatibility](software-validation.md#candidate-silicon-range-after-an-interrupted-update). [Live progress and strict handoff](board-bringup.md#live-ota-progress-and-acceptance-on-founder-522) passed on Board 1. [.535](software-validation.md#founder-535-ota-connection-failure) preserves the connection error and announced byte count through cleanup. [Failed boot protection](software-validation.md#founder-536-recovery-slot-protection) preserved the fallback slot in software. [The original .522 reader](software-validation.md#founder-522-settings-after-a-rejected-536-boot) loaded all three host snapshots. [.539](software-validation.md#founder-539-ota-buffer-cleanup) released the held header on abort and on a successful simulated retry. [.542](software-validation.md#founder-542-ota-return) tested a single SDK rollback request, paused return and explicit release between compatible builds on the host. The [three-receipt comparison](board-bringup.md#check-an-interrupted-transfer-and-recovery-together) ties partial progress and a return to the same backup. The [rollback checker](founder-rollback.md) compares archived receipts, images and the post-boot marker. Physical interruption, return, settings and output checks remain open. [Decision 3](founder-decisions.md#3-ota-001) | SEC-004, CORE-004, CFG-001 | versioned metadata, staged activation, migration and backup using existing OTA transport | Wrong/corrupt images rejected; abort or bad boot recovers safe state and config | interruption, bad image, migration and interlocks | Interrupted USB/OTA, rollback and reboot at bench |
| OTA-002 | P2 | Software tested | The offline host tool selects and verifies releases from a versioned manifest, defaults to stable and rejects same-channel downgrades. A manually dispatched workflow packages a channel-matched build and runs the recipient's selector on the ZIP before artifact upload. The [command sequence](software-validation.md#offline-release-workflow-round-trip) passed locally. [Local bundle acceptance](software-validation.md#founder-ota-channel-bundle) passed. [Signed distribution bundles](software-validation.md#signed-founder-ota-distribution-bundle) passed a local producer and recipient check with a test key. The [direct ZIP selector](software-validation.md#direct-ota-bundle-selection) verifies the chosen application without extracting any files. [Receipt-based selection](software-validation.md#offline-release-selection-from-a-saved-boot) checks the recorded installed version and ELF for the selected Founder. A [local interruption and competing producer](software-validation.md#interrupted-local-ota-bundle-publication) preserved the final bundle name. [Channel separation](software-validation.md#distinct-ota-channel-artifacts) rejects shared application digests and case-insensitive filename collisions in offline catalogs. [Preflight checks](software-validation.md#preflight-checks-before-release-selection) cover recorded health, setpoints, transfer failures and slot evidence in both formats. [Verified export](software-validation.md#verified-application-export-from-a-local-catalog) checks the staged bytes before publishing the selected channel locally. [Founder .452](software-validation.md#founder-452-channel-selection) checks the staged channel and version before activation. A channel change requires an exact, one-use local USB selection. Hosted publication and production trust remain separate from offline selection. | OTA-001, SEC-004 | versioned source/channel manifest; opt-in policy and manual recovery | Stable never receives beta without consent | channel matrix, downgrade and offline | — |
| CFG-001 | P0 | Software tested · H | Automatic resume verifies the equipment revision and configuration, timezone and named-sensor registry against the release. Equipment schema/revision and NVS/journal checks exist. Equipment and virtual-sensor exports and equipment configuration writes verify complete bounded JSON. [81 simulated release-record faults](software-validation.md#interrupted-schedule-release-record-on-the-host) held Pause on a cold start. [Founder .331](software-validation.md#checked-climate-targets-on-founder-331) verifies stored climate target integrity and upgrades legacy values on explicit save. [Founder .332](software-validation.md#checked-climate-source-selection-on-founder-332) protects the persisted fixed source pair on change. Checked records also cover the fan policy, MQTT broker configuration, RTC calendar policy and newly saved OLED preferences and shared dashboard layouts. Release verifies the stored intent and Rest byte. [Equipment writes](software-validation.md#equipment-readback-on-founder-386) require exact readback. Invalid Pause storage inhibits schedule release. [Founder .391](software-validation.md#unreadable-release-during-equipment-repair-on-founder-391) prevents a repaired assignment from inheriting a release hidden by a failed read. [Founder .425 handoff](#offline-handoff-on-founder-425) links the release matrix, repair and storage fault tests. [Founder .432](software-validation.md#founder-432-ota-hostname-readback) checks the next-boot hostname on write and keeps the active name separate. [Founder .434](software-validation.md#checked-equipment-mappings-on-founder-434) checks newly saved mappings and schedule baselines and passed eight bidirectional .433/.434 host restarts. [Founder .435](software-validation.md#local-equipment-storage-diagnostics-on-founder-435) distinguishes assignment, manual journal, scheduled journal and budget failures in local diagnostics. [Journal presence checks](software-validation.md#pump-journal-presence-on-founder-436) passed 30 simulated cold starts. [Founder .438](software-validation.md#coordinated-restart-recovery-on-founder-438) passed all 63 paired boots with mandatory storage failures. The [system inventory](founder-settings.md) and [twelve cross-version cases](software-validation.md#founder-settings-upgrade-and-inventory-on-438) cover the software milestone. [Restore planning](software-validation.md#restore-planning-across-two-paused-reads) compares reported usage and pump records across the preview. [.554](software-validation.md#founder-554-named-air-storage) rejects a version 8 record with no remaining air links. Interrupted flash writes and physical upgrades still require bench evidence. | CORE-006 | extend existing stores incrementally with migrations, checksums and staged commit | Round-trip and upgrade preserve mappings; invalid NVS never resumes by accident | legacy migration, fault injection, factory defaults | Interrupted persistence and upgrade |
| CFG-002 | P1 | Software tested · H | Equipment and named virtual sensor backups support separate paused restoration. Dashboard layout backups have their own versioned file and explicit browser restore. A local ZIP collects those scopes with board and boot identity. The optional version 2 archive records the schedule timezone. A loopback CLI test captured and verified the ZIP and previewed an archived Asia/Tokyo setting against UTC on a second simulated endpoint. Host checks also cover changing and unsupported zones. Serial-bound browser calibration references also have a separate versioned export and reviewed local restore. [Version 3](software-validation.md#climate-target-backup-and-preview) can capture and compare the two climate targets. The [virtual sensor archive check](software-validation.md#virtual-sensor-backup-field-validation) rejects unknown fields through format 6. Archive verification also checks the Founder identifier, equipment creation timestamp and declared equipment schema before preview. The [nested equipment archive checks](software-validation.md#nested-equipment-fields-in-configuration-archives) cover plans, rules, curves and conditions. Version 4 can also compare configured climate input sources. The [read-only ZIP preview](history-backup.md#check-a-backup-against-the-controller) identifies missing rule sources by ID and archived name and names any definitions needed from another same-Core backup. [Changed inputs](software-validation.md#virtual-inputs-in-the-zip-preview) under a reused source ID also block the equipment preview. A fresh preview after sensor recovery checks the current boot and both configuration revisions. The optional RTC policy and version 7 saved OTA hostname prefix are also verified independently of the active hostname. Version 8 can compare active display geometry. A [read-only plan](history-backup.md#review-a-restore-in-pause) checks saved Pause, compares live scopes and orders a manual review. [Loopback tests](software-validation.md#same-core-restore-planning) include indirect MQTT dependencies. [Founder .454](software-validation.md#founder-454-restore-dependencies) binds dashboard restores to both revisions and the boot. The planner protects retained fixed climate inputs when replacing MQTT assignments. [Version 9](software-validation.md#founder-457-history-retention) adds the confirmed history limit. [Founder .459](history-backup.md#stage-a-single-restore-step) adds one reviewed step at a time for all eleven supported scopes. Credentials, diagnostic exports and sensor display offsets stay separate. The ZIP is same-Core only. [.550](software-validation.md#founder-550-compact-backup-downloads) reopens large formatted files and checks the complete request size. [.552](software-validation.md#founder-552-missing-virtual-inputs) distinguishes missing sensors and quantities. The [archive check](software-validation.md#archived-rule-quantities) checks each required quantity after replacement. [Board 2](founder-562.md#sicherung-und-wiederherstellung) restored its original equipment. The second board and other restore scopes remain open. | CFG-001, SEC-003, PROF-001 | allowlisted formats per scope: full, profile, sensors, rules, layout and diagnostics | Scopes serialize only approved fields and import compatibly | schema round-trips, secret stripping and scope confusion | Backup/restore on two compatible boards |
| CFG-003 | P1 | Software tested · H | WLAN can be re-provisioned. The shared dashboard layout has a confirmed reset that preserves other stored configuration. As of .277, resetting the named climate sensor registry requires local Pause, a current revision and no equipment or fan bindings. A local repair can recover the pump reservation ledger while preserving the current UTC-day limit. Climate targets have a local, confirmed reset to 23 °C and 65% in Pause. A confirmed local repair can replace damaged fan settings after durable Pause. [Founder .444](software-validation.md#scoped-equipment-reset-on-founder-444) adds a local, boot-bound equipment reset in confirmed Pause. Four restart pairs preserved earlier pump reservations. [Founder .447](software-validation.md#independent-resets-on-founder-447) rejects mixed reset scopes. All 24 reset orders and 96 write failures survived simulated reboot. [Founder .448](software-validation.md#reset-selection-on-founder-448) groups the four independent actions in one [selection flow](founder-settings.md#resetting-one-scope). Physical reset and re-provisioning remain open. | CFG-001, CORE-005 | explicit partitioned reset with confirmation and safe reinitialization | Each scope resets only requested data and leaves actuation safe | cancel, scope combinations, persistence fault | Real reset/re-provisioning |

#### OTA-001 normal paused update path

Accepted for the Founder S3 development LAN. The verified application was
installed on both identified boards. Both reported the checked ELF digest,
SDK state `valid` and GROVA acceptance. Their equipment digests and
revisions matched before and after, and all seven reported duties were
zero. See the [dual-board checkpoint](software-validation.md#founder-diagnostics-export-acceptance).

Remaining acceptance covers interrupted updates, corrupted or incompatible
images at the device boundary, failure-triggered rollback and migration
recovery. A rollback bench needs a verified local recovery path, a known
fallback build, configuration readable by both builds and disconnected loads.

### Diagnostics, resource budgets and tests

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| DIAG-001 | P0 | Hardware validated | HTTP and MQTT report all active controller health faults in priority order, with the existing primary warning and a scalar task count. Status exposes firmware, runtime, heap, total flash/PSRAM, sensors, network state, RTC and output gates. Initialized PSRAM adds current free bytes, low-water mark and largest free block to status, System and the diagnostics download. The same surfaces include available station RSSI, the loop task's minimum free stack in bytes and the firmware ELF fingerprint. The full fingerprint was verified against the application image on the S3 bench board. [Founder .328](software-validation.md#founder-328-task-count-diagnostics) shows the task count in System and the diagnostics download. The [bench receipt](software-validation.md#runtime-diagnostics-in-the-bench-receipt) can pin the reset cause and retain the measurements from one status read. The [Board 1 comparison](board-bringup.md#board-1-same-boot-diagnostics-on-founder-336) matched both status samples, System, diagnostic downloads and a separate receipt. System and the diagnostics export include MQTT lookup and connect timing, transport failures and independent status and virtual-signal publish timing, failure counters and successful sends. System and the diagnostics download also expose firmware-side timed digital cutoff counts and lag. Status and history include HTTP response and 503 counts since boot. System and the diagnostics download expose the incomplete HTTP status send count and separate totals for history, preview and snapshot sends. | PERF-001 | collect reset reason, low-water marks, PSRAM use, RSSI, tasks/counts and faults in bounded status | Reported health identifies degraded subsystems; no credentials | status contract, forced failures, missing capabilities | Board 1 .336, 15 December, boot `fdd845948ee0ecbc`. |
| DIAG-002 | P0 | Software tested · H | Serial I²C/LED and guarded timed port tests; board and application diagnostic targets exist. Both analog test ports passed simulated deadline and setup cancellation. All seven [functional checks](board-bringup.md#founder-funktionstest-je-ausgang) passed. Founder .565 distinguishes paused fan tests and latched stalls on each channel. The [status check](board-bringup.md#fan-stall-evidence) requires one start and unchanged usage on the other outputs. Diagnostic lockouts and timeout behavior still need separate hardware evidence. | CORE-002 | keep one-port diagnostics separate from everyday device controls; expand only supported tests | Explicit authorization, correct port, stop/timeout and no conflicting activation | test lockouts, timed cutoff, unsupported port behavior | Guarded diagnostics on MOSFET, PWM and 0–10 V ports, tach, RTC and I²C |
| DIAG-003 | P1 | Hardware validated | Acceptance complete for the System diagnostics JSON download. It bounds the UTF-8 file to 4 KiB and exports typed firmware, health, resource and aggregate sensor and rule data. Browser fixtures cover malformed fields, confidential data and the byte limit. Live downloads passed on both .87 boards. [Validation](software-validation.md#founder-diagnostics-export-acceptance) | DIAG-001, HIST-006, SEC-003 | versioned local aggregate with a typed allowlist and byte cap | Export useful without credentials or private network data | redaction and malformed/missing sections passed | Live download on both Founder S3 boards |
| DIAG-004 | P0 | Software tested · H | Boot validates storage, pauses equipment and reports readiness per subsystem. Status distinguishes optional MQTT, virtual sensor and preview settings. Corrupt climate sources and targets use defaults and identify the affected setting. The System view reports sensor readiness, I2C scan and transport faults, and missing or unsupported rule references. [Host and browser acceptance](software-validation.md#founder-startup-diagnostics-acceptance) covers optional and required failures, partial boot and repair. | CORE-004, CFG-001, DIAG-001 | report startup checks per subsystem and distinguish optional peripherals from blockers | Missing optional parts do not disable unrelated services; failed integrity blocks affected outputs | invalid NVS, bad registry/clock and partial boot | Missing sensor/OLED and physical reset cases |
| PERF-001 | P0 | Software tested · H | Fixed bounds for slots, rules, events and history exist. Live history responses are limited to 384 KiB and aggregate responses to 192 KiB, with HTTP 503 and a program-memory error body on incomplete construction. Both status aliases return HTTP 503 on construction or write failure in any status section. The root JSON document is released before equipment and events are appended. Equipment status releases JSON storage between fan, catalog and equipment sections. Configured auxiliary equipment and named virtual sensor rows each reuse one temporary object. Compact virtual-sensor Signals and MQTT snapshots also reuse one row, with the existing 16 KiB cap. [Founder .333](software-validation.md#external-signal-rows-on-founder-333) serializes the four external MQTT inputs one row at a time in the Signals response. Event serialization reuses the JSON storage for one row. The events and signals routes verify their standalone snapshots, including final buffered writes. Equipment backups and profile import drafts build the portable configuration directly in their JSON document. Profile candidate construction reads typed measurement caches directly and stops at the 12 KiB response cap. Import builds the proposed configuration directly in its response. Both profile previews verify complete writes and return HTTP 503 on failure. Automation previews verify writes and use a 32 KiB response cap. The bench recorder summarizes PSRAM, internal-heap and loop-stack low-water marks. The 32 KiB MQTT packet buffer is deferred until a configured broker is needed. The representative four-device, five-rule fixture passed the memory and latency limits on Board 1 through .251. The [combined host Signals fixture](software-validation.md#combined-signal-capacity-on-founder-336) verified eight virtual and four external rows alongside full equipment and events. The [full inventory fixture](software-validation.md#combined-sensor-and-equipment-capacity-on-founder-427) adds 64 simulated sensors and 136 readings. [Founder .433 memory pressure](software-validation.md#founder-433-memory-pressure) covered contiguous block limits, receiver recovery and 32 overlapping status requests. [Founder .471](software-validation.md#founder-471-settings-capacity) separates response capacity from the smaller persistent storage limit. The full host fixture retained 20% or more of the response budgets. S3 maximum-configuration and fragmentation qualification remain open. | CORE-001 | baseline memory and allocation peaks; set limits before profiles and graphs | Maximum valid configuration fits budgets with guard margin | [History failures](software-validation.md#bounded-history-response-construction), [root status failures](software-validation.md#founder-root-status-memory-failure), [outputs write failures](software-validation.md#founder-outputs-status-memory-failure), [full equipment and events](software-validation.md#founder-full-equipment-status-capacity), profile cap, max graphs, fragmentation and OOM | Real low-water/stack sampling under load |
| PERF-002 | P0 | Software tested · H | Cooperative loop, I²C timeout/mux isolation and independent timed digital cutoff exist. The timer reports expiry counts and firmware deadline lag. Status exposes loop timing plus separate build, send and size peaks for status, history, control, automation and profile previews, events, signals and both configuration downloads. Timings were verified on board for both status aliases on .91 and for live and monthly history on .88. The paused-bench recorder retains status timing with independent peaks, verified in a short .92 reference run. The status builder uses a bounded size estimate to reduce buffer growth, with a 15.10 ms median build observed on .92. Regular flush and runtime OLED initialization send at most two pages per pass, with a 13.25 ms `display_input` peak observed on .90. SCD41 setup releases the bus while awaiting a stop command. Readiness polling runs at most once per second with reprobe after a read failure. AHT20 releases the bus between reset, calibration and conversion polls. BME280 yields during reset, NVM-copy polling and measurement warm-up. VEML7700 configuration advances one operation per pass. The root scan probes one address per loop and commits only complete results. MQTT TCP and protocol read each use a one-second timeout, with connection, connected-session service and status publish timings reported separately. Broker IPv4 resolution runs in the lwIP thread and status reports its time separately. Failed lookups and failed connections each get a full retry interval. The connected MQTT receive path places at most 512 bytes per pass in a bounded frame buffer and closes incomplete packets after one second. Only complete validated frames enter the library. MQTT socket writes retry within one 100 ms budget and close on an incomplete write. TCP setup and the broker handshake share one short-lived FreeRTOS task, with separate timing and a stack low-water mark. Connected reads, publishes and command callbacks remain in the loop. Status and virtual-sensor periodic publications use separate passes. [Dashboard contention](software-validation.md#dashboard-downloads-during-a-timed-pulse) passed with a simulated timer. [Request framing](software-validation.md#bounded-founder-http-input) uses a single nonblocking receive per pass and an absolute timeout. [Founder .429](software-validation.md#founder-429-http-receive-diagnostics) reports receive outcomes and peak step and connection times separately. [Overload tests](software-validation.md#founder-431-overload-tests) cover stalled root and mux probes, DNS and broker delays, plus concurrent writes during all seven service tests. [Overload behavior](architecture.md#founder-overload-behavior) distinguishes independent digital timing from cooperative service. Hardware timing and electrical cutoff evidence remain open. | CORE-002, CORE-004 | instrument tick duration and stop latency, bound bus/network waits first | Slow drivers/clients cannot block safety deadlines; overload behavior documented | [Status timing](software-validation.md#founder-status-http-timing), [status buffer comparison](software-validation.md#founder-status-buffer-reservation), [history workload](software-validation.md#founder-bench-history-workload), [OLED page budget](software-validation.md#founder-oled-page-budget), stalled bus, slow client/DNS/broker, concurrent test/write | Logic analyzer for cutoffs, loop jitter and bus recovery |
| PERF-003 | P0 | Software tested · H | The bench recorder samples a paused controller and requires each of the five auxiliary IDs once and numeric zero duty on all seven outputs. A missing or changed equipment revision aborts recording. Workload reads follow the status sampling cadence, with one rotating route after each eligible sample. The recorder detects changes in the ELF fingerprint when available and uses boot-session IDs and uptime to detect restarts. Optional MQTT connect, connected-service and status-publish timings are retained with separate peaks and observed status-publish failure deltas. The recorder bounds status, history and snapshot download bodies, rotates optional read-only workloads, rejects redirects and reports observed HTTP counter changes, including separate preview and snapshot download peaks and count deltas. Client-observed read peaks are tracked separately and can be capped per route with complete timing evidence. The recorder can require a selected controller ID and minimum equipment, automatic rule and valid sensor counts. It can pin the qualified ELF, OTA slot and equipment revision. The streaming report records client body sizes and can require memory floors a firmware deadline-lag ceiling and maximum status coverage gaps on both time bases, including the start and finish. It can independently enforce equipment, automatic rule and valid sensor floors in every status sample. Applying limits also requires coverage of every selected workload route and complete samples for each selected floor. An optional check requires observed HTTP response deltas without new 503s. An explicit firmware marker supplies a zero baseline for previously untouched routes. The report can independently enforce the completed soak duration. Host tests covered the recorder and report. The [auditor tests](../tests/controller/soak_audit_test.py) check the duration and coverage limits for all three long stages. The report can qualify measured MQTT TCP and handshake peaks, connection worker stack margin, an observed session or a session in every sample, full status sends, clean publish counters and selected loop-stage peaks. Empty workload reads fail the recording and offline checks. Preflight requires typed health fields and the report requires one recording boundary per file. The first Board 2 capture ended at recorder-host shutdown. The 4 December capture also ended at recorder-host shutdown, and a 5 December retry ended with the command session. The owner accepted the 24-hour uptime test. The 4 December recording covered 15 h 51 min. Board 1 passed the representative populated memory checks on .190, .250 and .251 and the .248 broker workload check. Board 2 completed 24 hours on .248 (33 failed reads, 180 s maximum gap) and .279 (46 truncated status reads, 210 s maximum gap). The completed .310 audit confirmed FAIL (2,862 successful status reads, 19 failed, 60 s maximum gap). All ten routes exceeded 300 s, with live history at 689.97 s. Minimum loop-stack reserve was 540 bytes against a 1,024-byte floor. [Replay and observed failures](board-bringup.md#board-2-december-8-workload). The .327 pretest passed in 2,100.06 s. The [24-hour .327 audit](board-bringup.md#founder-327-24-hour-workload-on-10-december-2026) confirmed FAIL on four reads and on the status and two history-route gap limits. Minimum loop-stack reserve passed at 2,588 bytes. The [13 December capture](board-bringup.md#board-2-sensor-stop-and-retry-on-founder-327) stopped below the sensor floor. [Three simulated faults](board-bringup.md#distinguishing-sensor-loss-in-the-host-harness) produced zero valid sources on both .327 and .427. **24 h complete.** The owner accepted the [15–16 December retry](board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026) with two status timeouts (54 s gaps against 45 s, auditor FAIL). Recheck during “Action” testing. Strict matching windows now check [source and image identity](software-validation.md#identity-guards-in-matching-workload-windows) and optional [idle counters](software-validation.md#idle-counters-in-paused-workload-comparisons). Offline replay distinguishes a missing commissioned source from a low count and retains validated bus and source diagnostics when recorded. | PERF-001, PERF-002, TEST-004 | repeatable telemetry and pass/fail thresholds; comparable hardware configs | Record achieved duration, min heap, faults and restart counts, not projected results | Recorder, replay and trend analysis in software | **24 h accepted** · [Action after 100% development](#action-after-development) · 72 h, 7 d and 30 d on a qualified setup |
| TEST-001 | P0 | Software tested | The branch CI invokes the host runners for the implemented control policies, virtual climate math and bounded graphs, profile schema and history statistics. Reference vectors cover missing observations, numerical scale, variance and trend eligibility across uptime wrap. Extend the suites with each future feature. | SENS-001, CORE-006 | extend host tests incrementally with each feature and reference fixtures | Finite/invalid/boundary cases pinned, regressions run in CI | existing host suites plus feature-specific vectors | — |
| TEST-002 | P0 | Hardware validated | Host app tests cover assignment, downtime, schedules, journaling, fallback and backups. A backward wall-clock step during a scheduled pump pulse preserves cutoff and no replay in the host harness. A [simulated blocked HTTP send](software-validation.md#founder-timed-cutoff-during-http-send) shows the timer callback cutting drive before the next control pass settles the ledger. A named drying sensor going stale is covered across the production analog output service, status, history and events HTTP routes. A separate scenario covers local schedule transitions through broker and station loss and reconnection. [Board 1](board-bringup.md#board-1-operation-events-and-output-history) passed the selected real S3 check for a recorded release, analog commands and return to Pause. | TEST-001, VS-008, OTA-001 | keep actual application entry points under test and inject driver/storage failures | Outputs, API/history and event consequences agree on full scenario | source loss, time jump, restart, bad OTA and broker/router loss | Selected end-to-end checks on real S3 |
| TEST-003 | P0 | Software tested · H | [Eighteen Chromium suites](founder-562.md#software-getestet) cover responsive UI, wizards, automation, history, events, diagnostics and backup. [Founder .545](software-validation.md#founder-545-late-status-after-a-lost-command-reply) ignores an in-flight status after a missing command reply and requires a fresh read before reconnecting. Lost profile save coverage includes a status reply that began before the command. Invalid pump limits, dropped replies after commit, reload and exact command counts are covered. [Kai confirmed the overview-to-history path on an iPhone](founder-562.md#manuelle-abnahme-durch-kai). | UI-012, UI-013 | add feature/slow-link/localization/accessibility coverage to existing suite | Assertions prove safe offline/error states and no unintended writes | mocked UI and network scenarios by feature | Remaining mobile navigation and accessibility checks on a physical phone |
| TEST-004 | P0 | Partially implemented · H | The [dated bench matrix](board-bringup.md#test-004-bench-matrix-on-18-december-2026) separates observed results from simulations. The [optional OFF trace check](software-validation.md#minimum-pulse-width-for-sampled-off-traces) compares the sample gap with a specified pulse width. The [offline sensor check](board-bringup.md#offline-comparison-of-a-sensor-interruption) requires a fresh reading after loss on the same boot and can check the observed interval against a declared limit. The [performance acceptance records](board-bringup.md#founder-performance-acceptance-records) specify evidence for physical memory, soak and cutoff results. Board 1 passed representative memory testing on .251 and the MQTT concurrency test on .248. The [13 December retry](board-bringup.md#board-2-sensor-stop-and-retry-on-founder-327) was blocked at 22 h 20 min 6 s. The [10 December run](board-bringup.md#founder-327-24-hour-workload-on-10-december-2026) failed the 24-hour limits. The owner closed the [15–16 December .327 retry](board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026) with two documented status timeouts (auditor FAIL). All seven [Founder outputs](board-bringup.md#founder-funktionstest-je-ausgang) passed the basic load check. The [offline RTC comparison](board-bringup.md#offline-rtc-comparison) checks saved status against an independent interval. [Fan evidence](software-validation.md#fan-stall-evidence-checks) pairs a measured duty trace with three status files. The [reset check](founder-bench-qualification.md) binds an independent trace of all seven outputs to two paused boots. The [bench preparation tool](founder-bench-qualification.md#leeres-archiv-anlegen) creates empty worksheets and validates the plan. The [nine-stage comparison](founder-bench-qualification.md#gemeinsame-prüfung-der-werkbankdaten) checks one board and baseline across archived captures. Physical [fault and recovery checks](board-bringup.md#open-physical-checks) remain open. Track the three long runs separately in [Action](#action-after-development) after development reaches 100%. | CORE-003, DIAG-002, PERF-002 | Record one result and a short observation per port, with board and build when known. For separate bench measurements retain date, board, build, fitted components, instrumentation and limits. | A suitable load switches on and back off. Adjustable outputs respond to a setpoint change and return to off. Keep real observations separate from simulations. | Bench inspection, sensor/bus faults, reset, basic output check and supervised OTA | H2/U10, GPIO46, RTC retention, sensor and bus recovery, fan stall, reset and interrupted OTA. Long runs in Action only. |
| TEST-005 | P0 | Software tested | Branch CI builds all three targets, compiles legacy pump bench tests and runs host, browser, embedded JavaScript, route, soak, OTA, portable profile and package checks. The Founder build verifies the standalone application and assembles and checks a first-flash package. Firmware profile preview fixtures preserve Pause and stored configuration. [CI and local package evidence](software-validation.md#founder-ci-acceptance) passed. | TEST-001, CORE-006, HUB-001 | pin reproducibility where useful; add schema/profile/docs and defensive checks when artifacts exist | Changes verified automatically for supported variants; embedded compile labelled separately | CI workflow with success and failure fixtures | No board flashing by CI |

### Community and distributed systems

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| HUB-001 | P2 | Software tested | [Schema 1](../profiles/schema.json) and shared conformance cases cover the host validator and both Founder preview routes. The browser passes UTF-8 profiles to the controller for validation. Version checks reject unsupported formats before a draft. Schema 2 adds overview presets and ordered phase plans. Shared fixtures exercise both versions and reject unknown versions or malformed presets. | PROF-001, CORE-006 | versioned schema, semantic validation and explicit version handling | Schema-1 format and bounds covered across browser, CI and firmware | Valid/invalid packages, exact firmware matching and unsupported format versions passed | — |
| HUB-002 | P2 | Software tested | [Catalog schema 1](../profiles/catalog.json) indexes the four curated packages with version, category, license and SHA-256. CI verifies index completeness and package contents. The [submission workflow](PROFILE_FORMAT.md#profile-catalog) defines review and versioning for library additions. | HUB-001, PROF-004, HUB-004 | GitHub versioned index, checksums and reviewed submissions | CI rejects invalid packages; stable categories/metadata | Schema, invalid digest, missing license, duplicate version and completeness passed | — |
| HUB-003 | P3 | Software tested | Founder bundles the curated examples and loads them on request in System. The build verifies the checked-in hashes. The browser checks response size, schema and metadata and reuses the role preview and paused import. The file picker remains available. | HUB-002, PROF-003, SEC-004 | serve verified examples from the controller and reuse the local import wizard | Works offline and entering the preview does not change equipment | [Host and browser validation](software-validation.md#founder-bundled-profile-catalog) covers setup exclusion, unavailable or invalid catalog, incompatible profile and reviewed save | — |
| HUB-004 | P0 | Software tested · H | The paused import workflow has browser coverage. Settings rejects invalid UTF-8 and a leading BOM before requesting role candidates. Both previews validate portable rule ranges, references, fallback and pulse limits for bound and unbound roles. The import preview also checks bound rules against the local equipment configuration. Both previews validate the profile ID, version, required text metadata, exact firmware compatibility, safety notes, allowed top-level fields and role declarations. Host tests cover rejection without a draft and valid skipped entries. The import preview reuses parsed profile and candidate documents. Both requests enforce byte and nesting limits, require standard JSON numbers, double-quoted keys and valid string escapes, and reject duplicate keys and extra data after the request object. Both previews and the package validator reject malformed raw UTF-8 and unpaired Unicode surrogates. The portable integer fields accept values expressed with a decimal point or exponent when the value is integral and within range. The import canonicalizes those fields for local equipment validation. The shared v1 contract covers role-reference cycles, structured credential fields and generated JSON representations. [Board 2 on .561](founder-562.md#profilimport) confirmed the paused import at the driver level. Independent electrical observation remains open. | CORE-006, PROF-001, SEC-003 | untrusted declarative import, hard resource/graph/compatibility gates | No activation or limit override without reviewed explicit consent | portable automation, metadata and safety note checks host-tested; byte and depth limits host-tested; paused save and rollback host-tested; seeded parser variants, self/mutual references and credential-field rejection host-tested | Bench proof import leaves outputs unenergized |
| HUB-005 | P3 | Software tested | The [standalone community page](PROFILE_FORMAT.md#optional-community-download-page) reuses reviewed catalog revisions, requires explicit digest selection and supports offline search, review and download. Browser acceptance passed with two versions of one profile. | HUB-002, HUB-003, HUB-004 | optional service for discovery/review/versioning; keep controller independent | Controller remains local-first and offline-importable | search/version compatibility, publication consent | — |
| HUB-006 | P3 | Software tested · H | The [local cycle journal](software-validation.md#local-cycle-journal) records timestamped operator observations and optional private attachment references. Open and completed cycles have reproducible exports. An explicit share option emits counts, duration and cycle state. [Export checks](software-validation.md#cycle-summary-integrity) reject inconsistent dates and verify byte-identical shared summaries despite different private metadata. Pilot use remains open. | PROF-005, HIST-005, SEC-003 | cycle metadata and optional external attachments with explicit publication | Private by default; cycle summaries reproducible | export, privacy, incomplete cycles | Pilot user workflow |
| MESH-001 | P3 | Software tested · H | An opt-in relay forwards one exact physical signal to one distinct Core input over TLS. Scoped ACLs, conflicting routes, broker restart and a source-only partition passed software tests. Two physical boards remain open. [Acceptance](software-validation.md#founder-core-to-core-sharing) | MQTT-003, MQTT-005, SEC-001 | try broker-mediated sharing before any custom mesh | Offline controller remains autonomous; no identity collisions | duplicate IDs, network partition, reconnect | Multiple boards |
| MESH-002 | P3 | Software tested · H | A [local sensor gateway](api.md#discover-and-bind-an-external-sensor-node) announces exact hardware and measurement identities, publishes rate-limited fresh readings to an explicitly bound Core input and withdraws its descriptor on decommissioning. Physical sensor qualification remains open. | MESH-001, SENS-001, MQTT-005 | versioned sensor-node identity, capabilities, timeout and quality contract | Stable identities, local fallback and bounded traffic | identity replacement, payload/cadence, stale data | Physical modules for supported measurements |
| MESH-003 | P3 | Software tested · H | [Automation shares](api.md#use-shared-readings-in-local-automation) have exact measurement-only ACLs and a commissioning-time cycle check. Private TLS broker restart and receiver-side arbitration, expiry, replay rejection and recovery passed software tests. Physical multi-board qualification remains open. | MESH-001, MESH-002, AUTO-009, SENS-006 | external readings feed existing rules; local authority and loop detection | Partitions/loops cannot create unsafe or conflicting commands | cycle, conflicting intent, broker outage and fallback | Partitioned multi-board bench |

## Maintenance and definition of done

In each change, reference the feature ID, review affected consumers and tests,
update status based on executed evidence, and add the smallest compatible test
coverage. Update the relevant existing contract and Unreleased changelog.
Before claiming completion, verify configuration versioning and migration,
input/failure handling, API/UI/OLED/MQTT/history effects where relevant, memory
and timing limits, and real hardware results or explicitly open acceptance.
Record unresolved questions with the owner or prerequisite, and distinguish
compiled, simulated and physical evidence. Do not make channel, voltage or
hardware capability changes from a roadmap assumption.
