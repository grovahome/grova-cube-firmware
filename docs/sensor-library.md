# Sensoren finden, vorbereiten und teilen

Öffne **Sensoren → Eigenen Sensor hinzufügen → Sensordatenbank**.
Suche nach Hersteller, Modell oder Messgröße. Mehrere Wörter lassen sich
kombinieren, etwa `NXP Temperatur` oder `Bosch Luftfeuchte`. Findet GROVA
dein Modell nicht, wähle **Profil erstellen** direkt unter der Suche.
**Anschluss & Daten** zeigt die I²C-Adressen, Messgrößen und bei
Registerprofilen auch das Datenformat. Der angegebene GROVA-Bereich
beschreibt die Softwaregrenzen. Für Genauigkeit und Betriebsbedingungen
gilt das Datenblatt deines Moduls.

| Auswahl | Was beim Antippen passiert |
| --- | --- |
| Treiber im Core | GROVA zeigt den eingebauten Treiber und gegebenenfalls bereits angeschlossene Sensoren, etwa den VL53L0X. |
| Profile zum Einrichten | BH1750, TMP102, MCP9808 und das Registerbeispiel LM75B öffnen sich im Profilassistenten. |
| Meine Vorlagen | Dein gespeichertes Profil öffnet sich ohne Portzuweisung. |

## Anschluss prüfen

Schalte den Core vor dem Anschließen aus. Die Symbole sind schematisch.
Vergleiche die Beschriftung an deinem Modul mit der am Anschluss.
Pinfolge und Kabelfarben können abweichen. Verwende nur kompatible
Module mit 3,3-V-Logik. Prüfe die Versorgungsspannung separat.

| Pin | Aufgabe |
| --- | --- |
| VCC | Versorgung des Moduls |
| GND | Gemeinsame Masse |
| SDA | I²C-Daten |
| SCL | I²C-Takt |

Bei **I²C-Anschlüsse prüfen** siehst du ab .593 einen Eintrag je Anschluss
und Adresse. Tippe z. B. auf den Treffer mit 0x48. Diese Adresse passt
zum TMP102 und zum LM75B. Prüfe die Aufschrift auf deinem Modul und
wähle das passende Profil. Auch eigene Vorlagen erscheinen hier, wenn
die Adresse übereinstimmt. Bei gleichem Messprofil erscheint nur ein
Vorschlag, abweichende Korrekturen bleiben getrennt wählbar.
Bei nur einem Vorschlag öffnet sich das Profil direkt zur Prüfung.
GROVA übernimmt Port und Adresse des gewählten Treffers.
Für die Installation bleiben die [Testmessung und die ausdrückliche
Bestätigung](sensor-profiles.md#in-drei-schritten-zum-messwert) erforderlich.

## Eine Vorlage wiederverwenden

1. Öffne ein Profil aus der Datenbank oder über **Profil öffnen**.
   Du kannst auch **Profil erstellen** oder unter **Meine Sensoren**
   einen bereits installierten Sensor wählen.
2. Tippe auf **Als Vorlage speichern**. Gib einen Namen und bei Bedarf
   Hersteller und Anschlusshinweis ein. Wähle **Im Browser speichern**.
3. Unter **Sensordatenbank → Meine Vorlagen → Anschluss & Daten** kannst
   du die Beschreibung bearbeiten oder die Vorlage entfernen. Für eine
   technische Variante öffnest du die Vorlage, änderst die Profilwerte
   und speicherst unter einem neuen Namen.

Bis zu 32 Vorlagen bleiben im lokalen Website-Speicher dieses Browsers.
Löschen der Website-Daten, private Fenster oder ein Wechsel von Adresse
oder Browser können den Zugriff darauf beenden. Das Entfernen einer
Vorlage lässt die auf dem Core eingerichteten Sensoren unverändert.

## Meine Vorlagen sichern und auf einen anderen Core übertragen

1. Öffne in der **Sensordatenbank** den Punkt **Meine Vorlagen sichern
   oder laden** und wähle **Alle Vorlagen sichern**. Die Datei
   `GROVA-Sensorvorlagen.json` enthält alle persönlichen Vorlagen,
   auch wenn du gerade nach einem bestimmten Modell suchst. Namen,
   Hersteller und Anschlusshinweise sind enthalten. Prüfe diese Angaben
   vor dem Weitergeben.
2. Öffne im Zielbrowser die Sensordatenbank des anderen Core. Wähle
   **Meine Vorlagen sichern oder laden → Vorlagensicherung öffnen** und
   die gespeicherte Datei. Die Vorschau zeigt dir jede Vorlage mit Modell
   und Anschlusshinweis.
3. Neue Vorlagen sind vorausgewählt. Identische Einträge bleiben
   unverändert. Ist ein Name bereits anders vergeben, kannst du die
   Vorlage als nummerierte Kopie hinzufügen. Setze dafür den Haken.
   Wähle bei Bedarf weniger Einträge aus, bis sie in die freien Plätze passen.
4. Tippe auf **Auswahl hinzufügen**. Bestehende Vorlagen bleiben erhalten.
   Bei einer zwischenzeitlichen Änderung in einem anderen Tab öffne die
   Datei erneut und prüfe die aktualisierte Auswahl.

Die Datei überträgt ausschließlich Vorlagen in den lokalen Browserspeicher
der Zieladresse. Für die Installation öffnest du dort die gewünschte Vorlage,
wählst einen Anschluss und testest die Messung. Bereits eingerichtete
Sensoren auf dem Core haben eine [eigene Sicherung](sensor-profiles.md#alle-sensorprofile-sichern-und-wieder-einrichten).

GROVA prüft die gesamte Datei vor der Vorschau. Eine ungültige oder
inkompatible Sicherung wird vollständig abgewiesen. Das Format
`grova.sensor-library` in Version 1 erlaubt bis zu 32 eindeutig benannte
Vorlagen und 64 KiB UTF-8-JSON. Für die Übertragung eines einzelnen
Profils ohne persönliche Angaben kannst du einen QR-Code verwenden.

## Mit Datei oder QR-Code übertragen

Wähle **Teilen · QR-Code** unter **Anschluss & Daten** oder im
Profilassistenten. Du kannst einen QR-Code als PNG für ein Etikett
speichern. Bei Profilen kannst du auch eine `.grovasensor`-Datei
herunterladen. Der QR-Code enthält dasselbe kompakte Profil. Eigene
Namen, Anschlusshinweise, Port, Messwerte und Testfreigaben bleiben lokal.
Bei eingebauten Treibern enthält der QR-Code nur einen Modellverweis
wie `GROVA:VL53L0X`. Dafür braucht der empfangende Core den Treiber.

Auf dem Zielgerät öffnest du die **Sensordatenbank**. Wähle
**Profil öffnen** für die Datei oder **QR-Code lesen** für ein Bild.
Auf unterstützten Mobilgeräten kannst du direkt ein Foto aufnehmen.
Für Bilddateien eignen sich PNG, JPEG oder WebP bis 6 MiB und
24 Megapixel. Schneide große Fotos auf den QR-Code mit weißem Rand zu.
Alternativ kannst du den gelesenen Text oder eine bekannte Modellnummer
einfügen, etwa `GROVA:BH1750`. Bei einem Modellverweis prüfst du die
vorgeschlagene Standardadresse.

Die Bildauswertung läuft lokal im Browser, auch in der Offline-Demo.
GROVA öffnet keine Links aus QR-Codes. Es prüft die Profildaten vor der
Vorschau. Vergleiche die Angaben mit einem vertrauenswürdigen Datenblatt,
bevor du eine Messung auslöst. Für eine lokale Kopie wählst du erneut
**Als Vorlage speichern**.

## Gemeinsamer Sensorkatalog für Entwickler

Die [Katalogfunktionen](../src/controller/dashboard/sensor-catalog.js)
verbinden die Treiberliste des aktuellen Core mit den vorbereiteten
Profilen. Suche, Assistent, I²C-Scan, QR-Import und Profilprüfung greifen
darauf zu. Messgrößen, Einheiten und Grenzen stammen aus dem
[Messgrößenkatalog](../src/controller/dashboard/physical-signals.js).
Die Firmware prüft jedes Profil unabhängig. Ein zusätzliches Registerprofil
kann einen unterstützten Lesezugriff beschreiben. Ein neues Busprotokoll
benötigt weiterhin einen [Treiber](sensor-driver-kit.md).

## Offline-QR-Bibliothek für Entwickler

`src/controller/dashboard/sensor-qr.js` enthält den Encoder und Decoder
von [@paulmillr/qr 0.3.0](https://www.npmjs.com/package/@paulmillr/qr/v/0.3.0)
mit vollständiger MIT-Lizenz. Für Builds und zur Laufzeit ist kein
Paketabruf nötig. Das Bundle lässt sich vom Repo-Stamm aus reproduzieren.

```sh
set -eu
out="$PWD/src/controller/dashboard/sensor-qr.js"
work=$(mktemp -d)
cd "$work"
npm pack @paulmillr/qr@0.3.0 --ignore-scripts
test "$(openssl dgst -sha512 -binary paulmillr-qr-0.3.0.tgz | openssl base64 -A)" = \
  '3s/cagXuoXTA2gWSfSfJNanNgm2ifmqgoX8WLOs5//3qrIJ3WWHFjqFqCxvYGf46Afwv6PctT9eAOXLDGwp96Q=='
tar -xzf paulmillr-qr-0.3.0.tgz
echo "export {default as encode} from './package/esm/index.js';export {default as decode} from './package/esm/decode.js';" > entry.js
npx --yes esbuild@0.25.12 entry.js --bundle --minify --legal-comments=none \
  --format=iife --global-name=grovaSensorQR --outfile=sensor-qr.min.js
{
  echo '/* @paulmillr/qr 0.3.0 • bundled for offline use. See docs/sensor-library.md.'
  cat package/LICENSE-MIT
  echo
  echo '*/'
  cat sensor-qr.min.js
} > "$out"
```
