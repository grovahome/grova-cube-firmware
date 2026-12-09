# GROVA Core · Abnahme der lokalen Weboberfläche

Stand vom 6. Dezember 2026. Basis ist Commit `1e35f1c` im Founder-Checkout `grova-cube-firmware`, Arbeitsbranch `codex/master-roadmap`. Die Produktänderung liegt in `src/controller/page.h`. HTML, CSS, Symbole und JavaScript werden gemeinsam aus dem Flash ausgeliefert.

## Ansichten

| Mobile Übersicht, 390 × 844 | Mobile Geräte, 390 × 844 | Desktop, 1440 × 900 |
| --- | --- | --- |
| [Vorher und nachher](assets/core-ui/uebersicht.png) | [Vorher und nachher](assets/core-ui/geraete.png) | [Übersicht](assets/core-ui/desktop.png) |

Alle Bilder zeigen die eingebettete Produktionsseite in Edge mit lokalen Browser-Testdaten. Beide Seiten jedes Vergleichs verwenden dieselbe simulierte Belegung, dieselben vier Messwerte und dieselben elf Verlaufspunkte. „Anpassen“ führt zur bestehenden Kartenwahl. Weitere sichtbare Messgrößen lassen sich unter dem Vierer-Raster einblenden. Über „Geräte“ sind der Einrichtungsassistent, belegte Geräte und der aufklappbare Anschlussplan erreichbar.

## Softwareprüfung

- Beide Builds mit `pio run -e grova_founder_s3` erfolgreich. Das fertige Image enthält die geprüfte HTML-Seite bytegenau.
- Alle elf Suiten des Browser-Testläufers bestanden mit Playwright, Edge und der lokalen Host-Fixture `blank-roadmap-247.json`. Die JavaScript-Syntaxprüfung bestand ebenfalls.
- Die neue Layout-Suite bestand zusätzlich in Playwright-WebKit. Bei 390 × 844 liegen der Betriebszustand und die vier vollständigen Karten oberhalb der unteren Navigation. Alle fünf Bereiche blieben bei 320 und 1440 Pixeln innerhalb der Viewportbreite.
- Geprüfte Testzustände umfassen Pause, freigegebene Automatik, angewandte Leistung, Verbindungsverlust, leere Geräteliste sowie fehlende und veraltete Messwerte. Beide ungültigen Werte erscheinen als Gedankenstrich mit Erklärung.
- Der Layouttest erfasste bei Bereichswechseln, Gerätedetails und Abbruch der Freigabebestätigung null Schreibzugriffe. Die bestehenden Suiten prüften zudem bestätigte Änderungen, Revisionskonflikte, Sperren und verlorene Bestätigungen mit simulierten Endpunkten.

## Größenvergleich

| Messgröße in Byte | Vorher | Nachher | Differenz |
| --- | ---: | ---: | ---: |
| Eingebettete HTML-Seite inklusive CSS und JavaScript, ohne C-String-Terminator | 289.907 | 296.077 | +6.170 |
| Firmware-Image `firmware.bin` | 1.481.344 | 1.487.504 | +6.160 |
| Flash-Belegung laut PlatformIO | 1.480.973 | 1.487.133 | +6.160 |
| Statisches RAM laut PlatformIO | 127.532 | 127.532 | 0 |

Die zusätzlichen rund 6 KiB entfallen auf Navigation und Symbole, responsive Darstellung, Geräte- und Verbindungszustände sowie die kompakte Kartenansicht. Die Screenshots und Testdaten gehören nur zum Checkout.

## OTA und Prüfung auf Board 1

Am 6. Dezember 2026 erhielt Board 1 (`grova-core-7C4FADB7F060`, `192.168.1.115`) per ArduinoOTA die Firmware `founder-dev.20261206.252`. Nach dem Neustart wechselte der aktive Slot von `ota_0` auf `ota_1`. Die Prüfung mit `tools/check_ota.py` bestätigte einen neuen Boot, den ELF-Fingerabdruck des gebauten Images, den gültigen und akzeptierten Slot sowie einen gesunden Boardstatus. Das installierte Image hat 1.487.504 Byte und den SHA-256-Wert `fa075bb7a51ca284d0b651a88259eb23e67749c5e24ae845f7effda043990507`.

Vor und nach OTA meldete der Controller Pause, alle sieben Ausgänge aus und beide analogen Sollwerte bei 0 V. Die Prüfsummen der Gerätebelegung (Revision 26), der virtuellen Sensoren (Revision 44) und des Dashboard-Layouts (Revision 0) stimmten überein.

Ein Browser rief die Seite über das lokale Netz direkt vom Board ab. Der HTML-Inhalt entsprach bytegenau dem Checkout. Bei 390 × 844 Pixeln ließen sich alle fünf Bereiche ohne horizontalen Überlauf öffnen. Die Übersicht zeigte 22,5 °C, 44,4 % Luftfeuchtigkeit, 678 ppm CO₂ und 11,1 lx, jeweils passend zur Statusantwort beim Abruf. Der Browser verwendete ausschließlich GET-Anfragen.

Offen bleibt die Sicht- und Touchprüfung in Safari auf einem physischen iPhone einschließlich Sicherheitsabstand.


## Nachtrag zur mobilen Übersicht

Am 8. Dezember prüfte der Besitzer die aktualisierte Übersicht von Board 1
(.310) auf seinem iPhone und meldete keine Probleme. Zusammen mit dem
dokumentierten Board-Abruf und den responsiven Browsertests schließt diese
qualitative Praxisprüfung UI-001 ab. Für das iPhone liegen keine gemessenen
Ladezeiten vor. Gerätesteuerung unter Last und Screenreader-Bedienung haben
eigene Abnahmekriterien.

Am 9. Dezember bestand `check_core_layout.cjs` erneut in Edge mit
`blank-roadmap-1209.json` bei 320, 390, 820 und 1440 Pixeln. Geprüft wurden
Status, Verlauf, fehlende und veraltete Daten, Verbindungsverlust sowie
Navigation und Detailansicht ohne Schreibzugriffe.
