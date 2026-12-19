# Founder .562 · Übersicht und Abnahme in Pause

19. Dezember 2026 · [PR 2](https://github.com/grovahome/grova-cube-firmware/pull/2) · `codex/master-roadmap`

| Stand | Quellstand und PlatformIO-Lauf | SHA-256 der Anwendung |
| --- | --- | --- |
| `founder-dev.20261219.561` | [290f9cf](https://github.com/grovahome/grova-cube-firmware/commit/290f9cf4bb39aba89c56769cfbe942a236794349) · [#1258](https://github.com/grovahome/grova-cube-firmware/actions/runs/50477699214) | `7ecf71a52c66600099c53b167bb70f35c9dec38950ef5a2759afe50c03a16a8e` |
| `founder-dev.20261219.562` | [cf64cee](https://github.com/grovahome/grova-cube-firmware/commit/cf64ceece81cc2aff07f3d8686bef9bb9919d0e1) · [#1260](https://github.com/grovahome/grova-cube-firmware/actions/runs/50504873714) | `116b1cbb8ca8ffff2ae26699792f6829f19562dffc6344270980c033494f9e53` |

## Software getestet

**UI-001, UI-002, UI-003, UI-005, UI-011, UI-012 und TEST-003** · Beide Sprachen bei 320 × 844, 390 × 844 und 1440 × 900. Die Vergleiche in der folgenden Tabelle verwenden pro Bildpaar dieselben lokalen Testdaten in Chromium. Die Lüfterregel fordert im simulierten Beispiel 60 % an, die Ansteuerung beträgt 45 %, der Messwert 980 U/min.

| Breite | Deutsch, vorher und nachher | Englisch, vorher und nachher |
| --- | --- | --- |
| 320 px | [.561](assets/daily562/before-daily-de-320.png) · [.562](assets/daily562/after-daily-de-320.png) | [.561](assets/daily562/before-daily-en-320.png) · [.562](assets/daily562/after-daily-en-320.png) |
| 390 px | [.561](assets/daily562/before-daily-de-390.png) · [.562](assets/daily562/after-daily-de-390.png) | [.561](assets/daily562/before-daily-en-390.png) · [.562](assets/daily562/after-daily-en-390.png) |
| 1440 px | [.561](assets/daily562/before-daily-de-1440.png) · [.562](assets/daily562/after-daily-de-1440.png) | [.561](assets/daily562/before-daily-en-1440.png) · [.562](assets/daily562/after-daily-en-1440.png) |
| Regeln, 390 px | [.561](assets/daily562/before-rules-de.png) · [.562](assets/daily562/after-rules-de.png) | [.561](assets/daily562/before-rules-en.png) · [.562](assets/daily562/after-rules-en.png) |

- [Layouttest](../tests/controller/check_core_layout.cjs) in Chromium und WebKit. Messkarten, nächste Aktion und erster Gerätestatus oberhalb der unteren Navigation. Details anfangs geschlossen. Die alte Protokollwarnung allein löst keinen Warnbalken aus. Die aktuelle Schutzmeldung bleibt auch bei ausgeblendetem Protokoll sichtbar. Offline sind Warnstatus und Ausgangszustand unbekannt.
- Individuelle Reihenfolge, Breite, Quellenbindung, zusätzliche Quellkarte und ausgeblendete Widgets über Layoutdatei, Export und Neuladen geprüft. Der Vergleich der exportierten Daten schliesst eine unbekannte Widget-ID ein. Kurze Namen, ein Name mit 39 Zeichen, ein fehlender Messwert und alle fünf Ansichten ohne Seitenüberlauf. Keine Steuer- oder Schreibanfrage bei Navigation und lokaler Layoutwahl.
- [Regeltest](../tests/controller/check_setup_ui.cjs) in Chromium. Strikte Unter- und Obergrenzen, Warnung ohne Grenzwertaktion, 0 %, Impuls, Schalter, Kennlinie, Zielrichtung, Einheit, Hysterese, Verzögerung und unbekannte entscheidende Regel. Die Zielregelung behält ihre eigene Logik. Keine Änderung an Operatoren, Geräten oder Berechnungen im Controller.
- **TEST-001, TEST-003 und TEST-005** · Alle 18 Browser-Suiten, eingebettete JavaScript-Syntax, Controller-Hosttests einschliesslich Home Assistant und OTA sowie 25 Lebenszyklus- und 23 WLAN-Szenarien bestanden. PlatformIO baute `grova_core_v1`, `grova_founder_s3_bringup` und `grova_founder_s3`. Das geprüfte S3-Paket enthält 2.363.744 Byte Anwendung. Die unkomprimierte und die dekomprimierte Seite aus dem Image und der Hosttest ergaben jeweils dieselben 682.442 Byte HTML. SHA-256 `f9361594d8530f1560fa68e9ce8e24c055b824d9c803c08ae4580be1c2b07c4d`.

## Am Board bestätigt

Chromium rief HTML und API direkt vom jeweiligen S3 ab. Der mobile Touch-Viewport mit 390 × 844 px ersetzt keine Abnahme auf einem physischen Telefon. Vor Änderungen wurden elf Konfigurationsbereiche mit `check_ota.py` gesichert und mit `configuration_backup.py` gegen den jeweiligen Beleg geprüft. Live-Verlauf, drei aggregierte Zeiträume, Ereignisse und Status liegen getrennt im lokalen Prüfverzeichnis `.cache/daily562/`. Seriennummern und Konfigurationsdateien bleiben lokal.

| Controller und Startzustand auf .561 | Beobachtung |
| --- | --- |
| Board 1 · `grova-core-7C4FADB7F060` · `ota_0` · Boot `dbf0c99c06701cc1` · Rev. 31 | VEML7700@ch1/0x10, SHT4x@ch2/0x44 und SCD41@ch3/0x62. Licht 1 und 2 an OUT12_1 und OUT12_2 sowie FAN2 konfiguriert. Nur gelesen. |
| Board 2 · `grova-core-7C4FADB7F400` · `ota_1` · Boot `0262c4a57592c5a8` · Rev. 0 | SCD41@ch2/0x62 und SHT4x@ch3/0x44. Anfangs keine Zuordnung. Lasttrennung und Verfügbarkeit für die Abnahme und normales OTA von Kai bestätigt. |

Beide meldeten Pause, keine ausstehende Freigabe, Zeitpläne gesperrt, sieben Ausgänge aus, beide analogen Sollwerte 0 V und null Starts. Das Ereignisprotokoll enthielt jeweils nur Boot und Pause. Kein aktiver Test oder laufender lokaler Recorder erkennbar. ELF auf beiden `0c643a294c1c24c2516d66c654bcceff6d2bb847aff799840ebb9b7e7626a20a`.

### Übersicht und Speichern

- **UI-001, UI-004, UI-005, UI-010 und HIST-001** · Board 1, .561. Übersicht → Sensoren → SHT4x an Port 2 (22,55 °C, Alter 1,44 s) → Temperaturverlauf → Übersicht → Licht 1 → OUT12_1-Verlauf. Je 120 Punkte, exakte Serienkennung, 14 GET-Anfragen. [Sensoren](assets/daily562/b1-installed-sensors.png) · [Verlauf](assets/daily562/b1-installed-output-history.png)
- **Dieselben IDs** · Board 2, .561. SHT4x an Port 3 (22,99 °C, Alter 1,43 s) → Sensorverlauf → Einrichtung → Licht, geschaltet, 12 V, OUT12_1, manuell → Speichern in Pause → Bestätigung → Übersicht → Ausgangsverlauf. Genau ein `configure_equipment` mit `start_plans=false`, Rev. 0 → 1. Beide Serien mit 120 Punkten. Ältere Punkte gehören zum Port. Die Anzeige bestätigte die gespeicherte Zuordnung, die Freigabe blieb separat. [Bestätigung](assets/daily562/b2-save561-saved.png) · [Ausgangsverlauf](assets/daily562/b2-save561-output-history.png)

### Profilimport

**PROF-003** · Board 2, .561, gleicher Boot. Das [Feuchteprofil](../profiles/examples/humidity-exhaust.json) blieb ohne passende Lüfterrolle gesperrt. Anschliessend wurde FAN1 lastfrei als manuelle Testzuordnung gespeichert (Rev. 2). Quelle `SHT4x@ch3/0x44` und Slot 5 explizit gewählt. Die beiden Importvorschauen stimmten überein. Der Browser las zuerst die Gerätesicherung aus. Ihr Konfigurationsinhalt war identisch mit dem separat gesicherten Stand vor dem Import. SHA-256 der heruntergeladenen Datei `9deb50a5be2ebddbf4cad6293cfb96e24ce9f95ad0126a1e909edfbd2848dd5f`.

Genau ein Steueraufruf mit `expected_revision=2`, `pause_before_save=true` und `start_plans=false`. Das Board bestätigte Rev. 3, identische Profilregel und Sperrgrund `REST`. Zwischen 12.438 und 12.439 s Laufzeit kam nur Ereignis 5 hinzu, `CONFIGURATION_SAVED` bei 12.439.547 ms. Die sieben kumulativen Treiberzähler meldeten vor, direkt nach und bei der Folgeprüfung jeweils **0 Starts und 0 ms**. Damit ist der Import ohne Ansteuerung am Controller belegt. [Prüfdaten](assets/daily562/import.json)

**PROF-002 und HUB-004** · Ein angewandtes Layout belegt. Das bestehende Setup von Board 1 blieb geschützt. Die zweite physische Belegung und eine unabhängige Prüfung der elektrischen Ausgangspegel beim Import bleiben offen.

Für den Oberflächenvergleich wurde danach in Pause die obere Grenze 75 % mit 60 % Forderung ergänzt (Rev. 4). Ziel 65 %, Band 10 %, Hysterese 2 %, Verzögerung 15 s und Rückfall 0 % blieben erhalten. Es wurde kein Lüfter gestartet.

### Normales OTA und Bildvergleich

**OTA-001, CFG-002 und DIAG-001** · Board 2, .561 → .562. Erst nach erfolgreichem PR-Lauf #1260. Der Workflow prüft die Dateien und stellt kein Firmware-Artefakt zum Download bereit. Das lokale Paket stammt vom sauberen Commit `cf64cee`. Der geprüfte PR-Merge und der Branch hatten denselben Git-Baum `264c2738bdd52cbdc6341f8bf03e72db0b44cd78`. Anwendung und Paket für Chiprevision 2 verifiziert. Erneute Sicherung einschliesslich 120 Live-Zeitpunkten unmittelbar vor dem Update. Nur `firmware.bin` über ArduinoOTA übertragen. Sender-Exitcode 0.

- Boot `5974782a4eb9413e`, Slot `ota_0`, SDK `valid`, Anwendung `accepted`, Reset `SOFTWARE`. ELF `95b78dc9cfef851354a46e8aabda0557d9183d688d67f0242987f9fd6ff7043e`. `verify_soak_update.py --require-handoff` bestätigte Vorgängerdatei, laufendes Image, Slotwechsel, alle elf Sicherungsbereiche, lokale Datensätze, gesperrte Zeitpläne und inaktive Zähler seit dem neuen Boot. Kein Rollback.
- **SENS-001 und TEST-004** · In beiden Boots Status und Sensordeskriptoren direkt nacheinander gelesen. Je fünf frische Rohwerte mit identischen Sample-Zeitpunkten innerhalb des jeweiligen Paars. SHT4x an Port 3 und SCD41 an Port 2 hatten vor und nach OTA dieselben Hersteller-Seriennummern, jeweils null gemeldete Wechsel. Der Multiplexer war in beiden Statusantworten verfügbar. Die Fehlerzähler für Buszugriff und Übertragung standen auf null. Die zwei Boots liefern keinen Ausfalltest im selben Boot.
- **UI-001, UI-003, UI-005, UI-011, TEST-003** · DE und EN, 320/390/1440 px direkt von Board 2. Pro Durchgang 14 GETs, keine Schreib- oder Schaltbefehle und kein horizontaler Überlauf. SHT4x an Port 3 (22,99 °C, Alter 1,18 s im deutschen 390-px-Durchgang) sowie die exakten Temperatur- und OUT12_1-Verläufe abrufbar. Der flüchtige Verlauf begann nach dem Neustart neu. Beim Abruf enthielt er einen Temperatur- und zwei Ausgangswerte.
- **UI-005, UI-008 und HIST-006** · Beim Hochfahren fehlte der erste Feuchtewert für FAN1 bei 944 ms. Bei 3.264 ms folgten `INPUT_RECOVERED` und `FALLBACK_ENDED`. Bei 32 s war der Warnbalken ausgeblendet. [Details](assets/daily562/b2-rules-4-de-562-details.png) kennzeichnete Ereignis 4 als früheren Protokolleintrag. Das ist eine Startphase ohne Stecker- oder Busfehler. Die Regel erschien im Gerät, im [Entwurf](assets/daily562/b2-review-4-de-562-draft.png) und in der [Freigabeprüfung](assets/daily562/b2-review-4-de-562-release.png) mit unveränderten Werten. Entwurf und Freigabe abgebrochen, ausschliesslich GETs.

**Board 2, gleiche Zuordnung in Revision 4** · Die Bilder zeigen echte Messwerte zu unterschiedlichen Zeiten. Die Mini-Verläufe sammeln nach OTA neue Punkte.

| Vorher · .561 | Nachher · .562 |
| --- | --- |
| ![Übersicht vor OTA](assets/daily562/b2-rules-4-de-overview.png) | ![Übersicht nach OTA](assets/daily562/b2-rules-4-de-562-overview.png) |
| ![Regel vor OTA](assets/daily562/b2-rules-4-de-rules.png) | ![Regel nach OTA](assets/daily562/b2-rules-4-de-562-rules.png) |
| [Englische Regel](assets/daily562/b2-rules-4-en-rules.png) | [Englische Regel](assets/daily562/b2-rules-4-en-562-rules.png) |

### Sicherung und Wiederherstellung

**CFG-002** · Board 2, .562. Die ursprüngliche Gerätesicherung aus der .561-Archivdatei gegen Boot und Revision 4 geprüft. Nach positiver Vorschau genau ein `restore_equipment`, anschliessend Status und alle Sicherungsbereiche erneut gelesen. Beide Testzuordnungen entfernt. Geräterevision 0 → 5. Geräteinhalt ohne Revisionsnummer vor und nach dem Lauf identisch, SHA-256 `bb9ae6f0440462fb343abca22b498d13ed17ab42361e52b0f5f524d613c2f10b`. Die übrigen zehn Bereichsprüfsummen stimmen ebenfalls überein. Die Ersteinrichtung für Revision 0 erscheint damit nicht mehr automatisch. Der Assistent ist über System erreichbar.

Endzustand auf Board 2 bei 93 s Laufzeit im selben .562-Boot erneut im Browser geprüft. Keine Zuordnung, beide Sensoren frisch, Pause, alle sieben Ausgänge gemeldet aus. Die Wiederherstellung betrifft nur den Gerätebereich auf diesem Core. Board 1 blieb unangetastet. [Auszug der Prüfbelege](assets/daily562/boards.json)

### Nachtrag zum OTA auf Board 1

**OTA-001, CFG-002** · 19. Dezember 2026. Kai bestätigte die Lasttrennung und gab Board 1 für den Neustart frei. Nach lokaler Sicherung von Konfiguration, Verlauf und Ereignissen erhielt das Board in Pause das geprüfte Update von .561 auf `founder-dev.20261219.562` (`cf64cee`). `verify_soak_update.py` bestätigte den Wechsel auf `ota_1` (Boot `f6309b73d19498fb`, `accepted`) und alle elf Sicherungsbereiche. Geräterevision 31 blieb erhalten. Board 2 lief bereits mit demselben Image und blieb im bisherigen Boot. Beide meldeten Pause und alle sieben Ausgänge aus. Lokale Belege unter `.cache/kai-manual/`.

## Manuelle Abnahme durch Kai

Kai bestätigte beide Bedienchecks mit „Habe ich geprüft, das passt alles.“ Board, exakter Firmware-Build und Prüfdatum sind für beide Checks nicht separat dokumentiert.

- **Echtes iPhone · manuell von Kai bestätigt** (UI-001, UI-005, UI-007, UI-012, TEST-003) · Auf der Übersicht einen Messwert gefunden, den Gerätezustand verstanden und den zugehörigen Verlauf geöffnet. iPhone-Modell und Browser sind nicht separat dokumentiert.
- **OLED und Drehknopf · manuell von Kai bestätigt** (OLED-001, OLED-003) · Menübedienung und Lesbarkeit bei normaler Navigation geprüft. Paneltyp und Ausrichtung sind nicht separat dokumentiert. Gerätesteuerung, Servicefunktionen und Schutzmechanismen am Display waren nicht Gegenstand der Abnahme.

## Offen und blockiert

| ID | Vorhandener Beleg und konkrete Grenze |
| --- | --- |
| CORE-003, TEST-004 | [Alle sieben Ausgangs-Grundfunktionen](board-bringup.md#founder-funktionstest-je-ausgang) bleiben anerkannt. Keine Schalt-, Last- oder Pumpenprüfung in diesem Lauf. Für Versorgung und Reset fehlen die korrigierte H2/U10-Versorgung mit Messwerten, der manuelle GPIO46-Rückweg und unabhängige Pegel beim Reset. Zum RV-3032 fehlt ein Versuch mit vereinbarter Dauer und Referenzuhr. Die separate Blockade- und Schutzprüfung bleibt offen. |
| SENS-001, SENS-002, SENS-003, SENS-006, UI-004, UI-008 | Keine qualifizierte Trennung unter Spannung. Kein betreuter, sicherer Aufbau für den Ausfall einer einzelnen Leitung oder eines Sensors mit Zeitgrenze und Wiederkehr im selben Boot. Spannungsfreies Umstecken würde die Boot-Sitzung wechseln. Kein Eingriff in EEPROM oder Sensoranschlüsse. |
| OTA-001 | Der [dokumentierte Abbruchversuch](board-bringup.md#interrupted-ota-bench-check) nennt Board 1 und den USB-Weg. Der Rechner meldete nur COM1, kein zugeordnetes USB-Recovery-Gerät. Beim ursprünglichen Lauf war die Lasttrennung nur für Board 2 bestätigt. Ein lokales Vorgängerimage ist vorhanden. Es fehlen der tatsächlich verfügbare Rückweg und für Rollback ein kontrolliert abgelehnter Boot mit Rückkehr, lesbarer Konfiguration und gesonderter Freigabe. Kein Abbruchversuch. |
| SEC-001 | [Founder-LAN bleibt bestehen](founder-decisions.md#1-sec-001). Individuelle Kopplung, Rollen und lokale Offline-Wiederherstellung sind späteren Geräten vorbehalten. |
| SEC-004 | [Produktionsfreigabe](founder-decisions.md#2-sec-004), dedizierte Qualifikationsgeräte, nachgewiesene Schlüsselverwahrung und Produktionssignierung sowie erprobter Wechsel, Widerruf und Wiederherstellung fehlen. Keine Änderungen an Schlüsseln, Trust-Einstellungen oder irreversiblen Optionen. |
| UI-007, UI-010, UI-012, TEST-003 | Offen bleiben die Diagrammleistung auf einem leistungsschwachen Handy, die komplette Einrichtung am Handy mit Direktzugang, Neustart und WLAN-Wechsel sowie die weitere Navigation und Barrierefreiheit einschliesslich Screenreader. Die frühere [iPhone-Abnahme von .310](core-ui-abnahme.md#nachtrag-zur-mobilen-übersicht) bleibt separat erhalten. |
| OLED-001, OLED-003, UI-011 | Offen bleiben Lesbarkeit auf 128 × 64 im Hoch- und Querformat sowie Zeichen und Abstände in DE/EN. Für kritische Aktionen fehlen die Bestätigung per Drehknopf mit Modus- und Revisionsprüfung und die Gerätesteuerung an sicheren Testlasten. |
| PERF-003, TEST-004 | [Action](MASTER_ROADMAP.md#action-after-development) bleibt bei 0/3. 72 Stunden, 7 Tage und 30 Tage erst nach 117/117. Der akzeptierte 24-Stunden-Lauf mit zwei Lücken und sein Audit-Ergebnis bleiben unverändert. |
