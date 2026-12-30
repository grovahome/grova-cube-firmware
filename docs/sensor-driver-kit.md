# Einen I²C-Sensor für den Founder S3 ergänzen

Ein bereits unterstütztes Modul braucht keinen neuen Treiber. Die [I²C-Übersicht](i2c-discovery.md)
zeigt, welche Chips die Firmware kennt. Liefert ein externes Gerät fertige Werte,
kann der [MQTT-Eingang](api.md#external-mqtt-sensor-inputs) genügen.

Prüfe zuerst, ob du das Modul als [Sensorprofil](sensor-profiles.md)
einrichten kannst. Damit lassen sich kompatible Sensoren ab .587 direkt
auf dem Core speichern.

Der Baukasten eignet sich für einen neuen Chip mit **einer bekannten Messgröße,
eigener Adresse und fester Messdauer**. Du brauchst das Datenblatt für die
Erkennung, den Messbefehl und die Umrechnung. Das Beispiel `RoomLux` ist fiktiv.

## Direkt im Dashboard

Öffne **Sensoren → Eigenen Sensor hinzufügen**. Der Assistent prüft
Modell und Adresse gegen den Katalog. Bei einem bekannten Chip hilft
dir die vorhandene Einrichtung. Für einen neuen Chip wählst du die
Messgröße und gibst die maximale Messdauer aus dem Datenblatt an.

Mit **Treiberbeispiel für Entwickler** siehst du direkt einen fertigen Entwurf
mit Testwerten. Tippe auf eine Zeile, um den Wert zu ändern. Wähle
danach **Entwurf prüfen** und **Treiberentwurf herunterladen**. Der Browser erzeugt die Patchdatei lokal. Die Firmware
auf dem Core bleibt unverändert.

Lege die Datei im Projektverzeichnis des passenden Quellcodestands ab.
Gehe direkt zu den Git-Befehlen in Schritt 1. Ersetze dabei
`roomlux.patch` durch deinen Dateinamen. Der Entwurf bereitet die
Einbindung vor. Für die Messung braucht der Chip noch die drei
Funktionen aus Schritt 2 und eine neu gebaute Firmware.

## Geführter Einstieg im Terminal

```sh
python tools/new_sensor.py --wizard
```

Gib Modell, 7-Bit-Adresse, Messgröße und maximale Messdauer in Millisekunden
ein. Für die Messgröße genügt die Nummer aus der angezeigten Liste oder die
Kennung wie `light.lux`. Bei einem Konflikt fragt der Assistent nur die
betroffene Angabe erneut ab. Mit `/cancel` kannst du jederzeit abbrechen.

Der Assistent prüft deine Angaben lokal und zeigt dir den passenden Befehl
zum Erstellen der Patchdatei. Du kannst auch direkt
`python tools/new_sensor.py --wizard --output roomlux.patch` verwenden.
Anschließend prüfst du die Datei mit Git wie in Schritt 1.

## Messgröße und vorhandene Treiber finden

```sh
python tools/new_sensor.py --list
python tools/new_sensor.py --list lx
python tools/new_sensor.py --list "SHT41 0x44"
```

Ohne Suchbegriff zeigt `--list` den gesamten lokalen Katalog. Suche nach Modell,
Messgröße, Einheit oder Hexadresse. Bei `0x76` erscheinen BMP280 und BME280.
Für das Beispiel liefert `lx` die Kennung `light.lux`. Übernimm sie in den
nächsten Befehl. Die Suche greift weder auf den Bus noch auf das Netzwerk zu.

Die Grenzen bei der Messgröße gelten für MQTT-Eingänge. Engere Softwaregrenzen
stehen direkt beim jeweiligen Modell, etwa 30 bis 2.000 mm beim VL53L0X.
Den verlässlichen Messbereich des eigenen Sensors prüfst du am Gerät.

## 1. Vorschau prüfen und Entwurf anlegen

Prüfe den Vorschlag zuerst im Projektverzeichnis mit Python 3. Die Messzeit
in Millisekunden muss zur längsten Wandlung im gewählten Messmodus passen.

```sh
python tools/new_sensor.py RoomLux 0x23 light.lux --conversion-ms 25 --check
```

Die Vorschau zeigt die Einheit `lx`, die Beispielquelle `RoomLux@ch0/0x23`
und den geplanten Dateinamen. Sie prüft den lokalen Katalog und erzeugt
keine Patchdatei. Welche Geräte am Bus angeschlossen sind, kann sie nicht
feststellen. Bei Adresskonflikten nennt sie die registrierten Modelle oder
die reservierte Funktion. Die Angaben `0x08` und `8` bezeichnen dieselbe Adresse.

Für dein Modul wählst du einen eigenen Namen aus 1 bis 28 Buchstaben
(A–Z, a–z) und Ziffern, beginnend mit einem Buchstaben. `TestLux` gehört
zum Testprofil. Wenn die Vorschau passt, ersetze `--check` durch `--output`
und den Namen der Patchdatei.

```sh
python tools/new_sensor.py RoomLux 0x23 light.lux --conversion-ms 25 --output roomlux.patch
```

**Patchdatei prüfen** · Die folgenden Befehle gelten für Entwürfe aus
dem Dashboard und aus dem Terminal. Prüfe die betroffenen Dateien und
ob der Entwurf auf deinen Quellcodestand passt.

```sh
git apply --stat roomlux.patch
git apply --check roomlux.patch
```

Wenn beide Prüfungen erfolgreich waren, übernimm den Entwurf und
aktualisiere die Vorlage für den nächsten Sensor.

```sh
git apply roomlux.patch
python tools/generate_driver_kit.py
```

`git apply` legt den Treiber an und ergänzt die Firmware- und
Prüfwerkzeugkataloge. Das Python-Skript erstellt daraus
`src/controller/dashboard/driver-kit.js`. Nimm diese Datei mit in
deine Änderung auf. Eine bereits belegte Adresse braucht eine gemeinsame
Erkennung wie bei BME280 und BMP280.

## 2. Drei Funktionen ausfüllen

In `src/controller/roomlux_sensor.h` bleiben die Platzhalter gesperrt, bis
du den Chip tatsächlich ansprechen kannst. Binde bei Bedarf `<Wire.h>` ein.

| Funktion | Aufgabe |
| --- | --- |
| `identify(address)` | Chipkennung lesen und prüfen. Eine bloße Antwort auf die Busadresse reicht nicht. |
| `start(address)` | Messung auslösen und alle Übertragungen prüfen. |
| `read(address, value)` | Vollständigkeit, Status, ggf. Prüfsumme und Messbereich prüfen. Den Wert in der angegebenen Einheit setzen und `ConversionReading::Sample` zurückgeben. |

Ein unbrauchbares Messergebnis liefert `Invalid`. Ein Busfehler oder eine falsche
Kennung liefert `Failed` und löst die erneute Erkennung aus. Der Core wählt
den Anschluss, plant die nächsten Schritte und behält die Startzeit der Messung.
Lass `Wire.begin()`, `delay()` und Warteschleifen weg. Zwischen zwei Schritten
können andere Geräte den Bus nutzen.

## 3. Prüfen

```sh
python tests/controller/new_sensor_test.py
pio run -e grova_founder_s3
python tests/controller/run_tests.py
```

Die [TestLux-Simulation](../tests/controller/sensor_extension_test.cpp)
zeigt die Integration in Erkennung, Verlauf und Regelung. Der Test meldet
für das vollständig belegte Inventar außerdem die Größe von
`/api/v1/signals` und den Rest bis zum Prüflimit von 48 KiB. Die neun
ursprünglichen Adressen je Anschluss dürfen davon höchstens 80 % belegen.
Zusätzliche Treiber können die Reserve beanspruchen. Die Größen betreffen
die JSON-Antwort, den freien Speicher misst du am Board.

Ergänze für dein eigenes Protokoll simulierte Antworten, verkürzte Übertragungen
und den Wiederanlauf nach Verbindungsabbruch. Prüfe anschließend am Board
den tatsächlichen Messbereich, die Wartezeit, die Busbelegung und das
Verhalten auf mehreren Anschlüssen. Module bis zur elektrischen Freigabe
nur stromlos umstecken.

Für eigene Startsequenzen, mehrere Messgrößen, Seriennummernbindung oder
neue Einheiten gilt die [Treiberarchitektur](architecture.md#adding-a-founder-sensor).
