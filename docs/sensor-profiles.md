# Eigene I²C-Sensoren in GROVA einrichten

Ab Founder .587 speichert der Core bis zu vier zusätzliche Sensorprofile.
Ein älterer Core braucht dafür einmalig ein Firmware-Update. Danach kannst
du passende Module im Dashboard einrichten. Für bereits unterstützte
Chips wie den VL53L0X genügt die normale automatische Erkennung.

Ab .595 schützt GROVA das EEPROM der R02-Module. Antworten **0x54**
und **0x5C** am selben Port, bleiben beide Adressen und **0x50**
für eigene Profile gesperrt. Das gilt auch für gespeicherte Profile
nach einem Sensorwechsel. Ein einzelner BH1750 mit Adresse 0x5C
an einem anderen Port bleibt nutzbar. Für Soil ist kein eigenes
Profil erforderlich.

## In drei Schritten zum Messwert

1. **Anschließen.** Prüfe Versorgungsspannung und Pinbelegung. Schalte den
   Core aus, verbinde das Modul mit einem freien I²C-Port und starte den
   Core. Pausiere die Ausgänge und warte auf die Bestätigung.
2. **Prüfen.** Wähle **Sensoren → Eigenen Sensor hinzufügen → I²C-Anschlüsse prüfen**.
   Der Scan zeigt jeden freien Treffer an den Ports 0 bis 7 einmal pro
   Anschluss und Adresse. Ab .593 bündelt GROVA passende Modelle und
   eigene Vorlagen. Bei mehreren Vorschlägen wählst du den Chip nach der
   Aufschrift auf deinem Modul. Passt keiner der Vorschläge,
   wähle ab .588 **Anderer Chip** oder **Profil öffnen**. GROVA behält
   den gefundenen Port und die Adresse bei. Prüfe eine Abweichung von
   der Datei vor der Messung. Tippe auf **Messung testen**
   und prüfe Wert und Einheit.
3. **Speichern.** Gib bei Bedarf einen Namen ein, wähle **Zum Dashboard
   hinzufügen** und dann **Sensor speichern**. In der Sensoransicht
   findest du den Messwert und seine genaue Quelle für Verlauf und Regeln.

Der Core speichert Profil und Port. Name und Auswahl für das Dashboard
gelten für diesen Browser. Bei einer Änderung der Messparameter, nach
einem Neustart oder nach zwei Minuten ist ein neuer Test nötig. In der
Offline-Demo setzt ein Neuladen die simulierten Anschlüsse zurück.

Hast du mehrere Sensoren angeschlossen? Tippe ab .589 nach dem
Speichern auf **Nächsten Sensor einrichten**. GROVA zeigt die freien
Treffer des letzten Scans an. Wenn du die Verkabelung geändert hast,
starte nach dem Einschalten einen neuen Scan. Die Testmessung und
Bestätigung bleiben für jeden Anschluss einzeln erforderlich.

## Welches Profil passt?

| Chip | Messgröße | Adresse | Beispiel in der Demo |
| --- | --- | --- | --- |
| [BH1750](../profiles/sensors/BH1750.grovasensor) | Helligkeit | 0x23 oder 0x5C | Port 4 · 640 lx |
| [TMP102](../profiles/sensors/TMP102.grovasensor) | Temperatur | 0x48 bis 0x4B | Port 5 · 23,5 °C |
| [MCP9808](../profiles/sensors/MCP9808.grovasensor) | Temperatur | 0x18 bis 0x1F | Port 2 · 21,25 °C |
| [LM75B](../profiles/sensors/LM75B.grovasensor) | Temperatur | 0x48 bis 0x4F | Port 7 · 22,5 °C |

Alle vier Modelle stehen in der **Sensordatenbank**. Du kannst den Namen
auch direkt in den Assistenten eingeben. Beim LM75B ist das Register
bereits eingestellt. Die vorgeschlagene Adresse 0x4F setzt A0, A1 und A2
auf High voraus. Übernimm bei einem Scan die gefundene Adresse. Prüfe
die Adresse bei manueller Einrichtung vor dem Test.

## Eingerichtete Sensoren wiederfinden

Ab .588 zeigt die Suche auch aktive eigene Modelle. Gib im Assistenten
den Modellnamen ein und drücke die Eingabetaste. Bei mehreren Treffern
wählst du den Anschluss. Bei einem einzelnen aktiven Profil kannst du mit
**An weiterem Anschluss einrichten** die Messparameter übernehmen.
Wähle den neuen Port und teste den Sensor vor dem Speichern.

Unter **Meine Sensoren** kannst du ein gespeichertes Profil als
`.grovasensor` herunterladen oder entfernen. Vor dem Entfernen löst du
seine Bindungen in den Regeln, Klimaeinstellungen und virtuellen Sensoren.
Ein Profil enthält nur die Messparameter. Auf einem anderen Core wählst
du den Anschluss erneut und testest die Messung. Die Messungen anderer
Sensoren laufen beim Hinzufügen und Entfernen weiter.

Bei einem Lesefehler sperrt der Core ab .588 die Betriebsfreigabe.
Öffne **Meine Sensoren prüfen** in der Warnung und lade zuerst neu.
Sichere wieder lesbare Profile als Dateien. **Zurücksetzen löscht alle
zusätzlichen Sensorprofile** und erfordert eine eigene Bestätigung in
Pause. Prüfe nach der Neueinrichtung die Zuordnungen und Regeln, bevor
du den Betrieb wieder freigibst.

## Alle Sensorprofile sichern und wieder einrichten

Ab .589 genügt eine Datei für die bis zu vier eigenen I²C-Profile.

1. Öffne **Sensoren → Eigenen Sensor hinzufügen → Meine Sensoren**.
   Tippe auf **Alle Profile sichern**. Bewahre `GROVA-Sensorprofile.json`
   als Kopie auf, zum Beispiel vor einem Update.
2. Wähle auf dem Zielgerät unter **Meine Sensoren** die Schaltfläche
   **Sicherung öffnen**. GROVA zeigt dir Modell, Anschluss und Adresse.
   Beim Öffnen der Datei bleiben die Einstellungen auf dem Core unverändert.
3. Wähle einen Eintrag und vergleiche Port und Modell mit dem Modul.
   Identische Einträge sind als **Bereits eingerichtet** markiert.
   Ist die Adresse am vorgeschlagenen Port belegt, wähle den tatsächlichen
   freien Anschluss. GROVA überschreibt keine Profile.
4. Prüfe in Pause mit **Messung testen** den Wert. Tippe auf **Sensor
   speichern** und bei Bedarf auf **Nächsten Sensor einrichten**.

Die Datei enthält die Messparameter einschließlich Faktor und Korrektur
sowie die Portnummern als Vorschlag. Namen, Dashboard-Karten, Regeln und
Zugangsdaten sind darin nicht enthalten. Die separate Gerätesicherung
enthält diese I²C-Profile ebenfalls nicht. Für ein einzelnes Modul
funktioniert **Profil herunterladen** weiterhin ohne feste Portnummer.

## Einfachen Registersensor selbst anlegen

Öffne **Profil erstellen**, wenn der Sensor von sich aus misst und das
Datenblatt ein direkt lesbares Register beschreibt. GROVA sendet ein
Byte als Registeradresse und liest ein oder zwei Bytes. Nutze das nur
für Module, die genau diesen Zugriff vertragen. Ein einzelnes Byte kann
bei anderen Chips bereits einen Befehl auslösen.

Für den LM75B wählst du Temperatur, Register 0, zwei Bytes, höherwertiges
Byte zuerst, vorzeichenbehaftet, fünf Stellen nach rechts schieben,
Faktor 0,125 und Offset 0. So wird aus dem Registerwert `0x1680` der
Zahlenwert 180 und daraus 22,5 °C. Vergleiche auch negative Werte mit
einem Referenzgerät, bevor du Regeln darauf aufbaust.

Jedes Profil liefert eine Messgröße. Möglich sind Temperatur,
Luftfeuchtigkeit, Luftdruck, CO₂, Helligkeit, UV-Index und Abstand.
GROVA schützt die Systemadressen und die Adressen eingebauter Treiber.
Gleiche Adressen auf getrennten Ports sind möglich. Ein Antwortsignal
auf dem Systembus sperrt diese Adresse auf den Ports.

Der Scan erkennt Adressen. Ein plausibler Testwert allein garantiert
weder die Identität noch die Genauigkeit des Sensors. Unbekannte
Chipprotokolle mit eigenen Messbefehlen, Prüfsummen oder komplexer
Kalibrierung benötigen gegebenenfalls einen [eigenen Treiber](sensor-driver-kit.md)
oder ein [MQTT-Gateway](api.md#external-mqtt-sensor-inputs).
