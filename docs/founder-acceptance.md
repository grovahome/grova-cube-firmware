# Founder · Offene Abnahmen

**75 offen · 115 von 117 entwickelt · 42 von 117 abschließend validiert.**

Stand 24. Dezember 2026 nach der [Funktionsmatrix](MASTER_ROADMAP.md#feature-matrix).
22 Punkte haben ihre Hardwareabnahme bestanden. Bei weiteren 20 erfüllt der
Softwaretest das letzte Abnahmekriterium. Offen sind die 73 softwaregetesteten
Punkte mit Kennzeichen H und die zwei teilweise umgesetzten Punkte
**SEC-004 und TEST-004**. Alle 75 verlangen einen praktischen Nachweis.

## Nächste Schritte

1. **Werkbank vorbereiten.** Für TEST-004 Versorgung, sichere Lasttrennung
   und manuellen Rückweg nachweisen. Kritische Unterbrechungen gehören auf
   einen beaufsichtigten Prüfaufbau mit unabhängigem Stopp.
2. **Getrennte Freigaben klären.** Für SEC-001 die Benutzerrechte auf dem
   Qualifikationsgerät prüfen. Für SEC-004 braucht es die zuständige Stelle
   für Produktionsschlüssel und ein ausgewiesenes Testgerät.
3. **Gemeinsame Versuche auswerten.** Eine Messreihe kann mehrere Punkte
   belegen, etwa Sensorverlust, Ereignis und Anzeige. Das Ergebnis je ID
   nur anhand ihres eigenen Kriteriums eintragen.

Jede ID erscheint einmal unter dem wichtigsten Prüfaufbau. Die Spalte
„Abhängigkeiten“ übernimmt die fachlichen Voraussetzungen der
[Roadmap](MASTER_ROADMAP.md#matrix-legend). Bereits bestätigte Teilfunktionen
können als Grundlage dienen.

Die [Übersicht pro Board](founder-bench-qualification.md#offene-abnahmen-pro-board)
führt diese Liste mit den lokalen Werkbankarchiven und einer optionalen
Aufteilung der Aufgaben zusammen. Gemeinsame Abnahmen zählen einmal.

| Prüfaufbau | P0 | P1 | P2 | P3 | Offen |
| --- | ---: | ---: | ---: | ---: | ---: |
| [Produktversion und Freigabe](#produktversion-und-freigabe) | 2 | 0 | 0 | 0 | 2 |
| [Versorgung, Start und Speicherung](#versorgung-start-und-speicherung) | 7 | 2 | 1 | 0 | 10 |
| [Elektrische Ausgänge und Schutz](#elektrische-ausgänge-und-schutz) | 6 | 3 | 5 | 0 | 14 |
| [Sensoren, Bus und Wiederkehr](#sensoren-bus-und-wiederkehr) | 1 | 7 | 0 | 0 | 8 |
| [Referenzmessung und Auswertung](#referenzmessung-und-auswertung) | 0 | 1 | 7 | 0 | 8 |
| [Speicher und Dauerbetrieb](#speicher-und-dauerbetrieb) | 3 | 1 | 1 | 0 | 5 |
| [Telefon, Display und Bedienung](#telefon-display-und-bedienung) | 1 | 5 | 3 | 0 | 9 |
| [Netz, Broker und Dienste](#netz-broker-und-dienste) | 2 | 5 | 2 | 0 | 9 |
| [Mehrere Geräte und Zonen](#mehrere-geräte-und-zonen) | 0 | 2 | 0 | 4 | 6 |
| [Feldeinsatz und Bedienrückmeldung](#feldeinsatz-und-bedienrückmeldung) | 0 | 0 | 1 | 3 | 4 |
| Gesamt | 22 | 26 | 20 | 7 | 75 |

## Produktversion und Freigabe

Die [Beschlüsse zu SEC-001 und SEC-004](founder-decisions.md#p0--sicherheit-und-wiederherstellung)
lassen den LAN-Zugang und das freie Flashen auf Entwicklungsgeräten bestehen.
Die [individuellen Rechte](founder-access.md#paired-lab-profile) werden
auf `grova_founder_s3_access` über [HTTPS je Core](founder-https.md)
mit deaktiviertem OTA geprüft. Die
[Speichermessung mit zwei Verbindungen](founder-https.md#measure-two-concurrent-sessions)
ergänzt den Test am Telefon. Die [Prüfung eines signierten Starts](founder-signing.md#compare-a-signed-boot-offline)
verknüpft zwei USB-Meldungen mit der freigegebenen Anwendung.
Der [Abgleich zum Herausgeberwechsel](founder-signing.md)
prüft archivierte Dateien und Gerätemeldungen. Irreversible Eingriffe bedürfen
einer eigenen Freigabe auf den dafür vorgesehenen Geräten.

| ID | Prio | Abhängigkeiten | Nächster Schritt | Nachweis für die Abnahme |
| --- | --- | --- | --- | --- |
| SEC-001 | P0 | CORE-002, CORE-006 | Am Qualifikationsgerät den Client mit physischem USB-Zugang koppeln. Die Rollen auf dem Telefon einzeln prüfen, Zugriff entziehen und offline wiederherstellen. | Tatsächliche Lese-, Bedien- und Verwaltungsrechte je Rolle. Ohne Berechtigung und nach Entzug keine Änderungen. Legitime Nutzer erhalten nach Wiederherstellung wieder Zugriff. |
| SEC-004 | P0 | CORE-004 | Mit der für die Schlüssel verantwortlichen Stelle auf einem eigenen Qualifikationsgerät Ausgabe, Wechsel, Sperrung und Wiederherstellung erproben. | Freigabeprotokoll mit Schlüsselkennungen, abgelehnten Images gesperrter Herausgeber, zugelassenem Ersatzimage und getrenntem Entwicklerpfad. Private Schlüssel bleiben außerhalb des Protokolls. |

## Versorgung, Start und Speicherung

Der [Hardwarebefund für .562](founder-562.md#offen-und-blockiert) grenzt die Lücken ein.
Für TEST-004 zuerst Versorgung und Wiederherstellung klären. Dann
[neun Messblätter vorbereiten](founder-bench-qualification.md#leeres-archiv-anlegen).
Der
[gemeinsame Abgleich](founder-bench-qualification.md#gemeinsame-prüfung-der-werkbankdaten)
bezieht sich auf ein Board und eine Ausgangsfirmware. Für die
[Reset-Messung](founder-bench-qualification.md) alle sieben Ausgänge
gleichzeitig aufzeichnen. Der
[RTC-Vergleich](board-bringup.md#offline-rtc-comparison) und der
[Abgleich einer unterbrochenen Übertragung](board-bringup.md#check-an-interrupted-transfer-and-recovery-together)
werten unterschiedliche Versuche aus. Nach einem abgelehnten Start den
[Rollback anhand der archivierten Dateien prüfen](founder-rollback.md).
Die erfolgreiche normale Aktualisierung beider
Boards auf .562 bleibt anerkannt.

| ID | Prio | Abhängigkeiten | Nächster Schritt | Nachweis für die Abnahme |
| --- | --- | --- | --- | --- |
| TEST-004 | P0 | CORE-003, DIAG-002, PERF-002 | Zuerst den korrigierten H2/U10-Versorgungsweg und die manuelle Wiederherstellung mit bestückter GPIO46-Schaltung prüfen. Danach die Einzelbelege für Bus, RTC, Lüfter, Reset und Update zusammenführen. | Messwerte der Versorgungsschienen und Bootprotokoll je Aufbau. Für jeden Fehlerfall zeigen Messreihe und Ergebnis, ob die festgelegte Grenze eingehalten wurde. |
| CORE-004 | P0 | CORE-002 | Bei einer Störung auf einem Buszweig und kontrolliertem Spannungseinbruch jeweils Start und Wiederanlauf beobachten. Den manuellen BOOT/RESET-Weg getrennt prüfen. | Zeitfolge von Resetgrund, Fehleranzeige, Verfügbarkeit der übrigen Kanäle und sicherem Zustand der Ausgänge. |
| CORE-006 | P0 | CORE-001 | Am Testgerät eine Speicherunterbrechung während eines Konfigurationswechsels nachstellen. Nach Neustart gespeicherte und aktive Werte vergleichen. | Vollständiger alter oder vollständiger neuer Stand, bei unlesbaren Daten gesperrte Freigabe. Kein Mischzustand. |
| CFG-001 | P0 | CORE-006 | Ein gesichertes älteres Schema aktualisieren. Unterbrechung vor und nach der Migration getrennt prüfen. | Vergleich von Zuordnungen, Revision, Journal und Startfreigabe. Bei beschädigtem Speicher bleibt der Betrieb gesperrt. |
| DIAG-004 | P0 | CORE-004, CFG-001, DIAG-001 | Ohne optionales OLED und mit fehlender Sensorquelle getrennt starten. Danach die Anzeige bei einem Speicherfehler prüfen. | Startbericht mit Resetgrund und Bereitschaft je Teilfunktion. Unabhängige Dienste bleiben nutzbar, betroffene Ausgänge gesperrt. |
| OTA-001 | P0 | SEC-004, CORE-004, CFG-001 | Mit gesichertem USB-Rückweg Übertragungsabbruch über OTA und USB sowie abgelehnten Erststart getrennt prüfen. Rückkehr mit und ohne nutzbare Vorgängerversion unterscheiden. | Senderprotokoll, Ausgangsspur, Slot, Image, Boot-ID und lesbare Konfiguration. Rückkehr bleibt pausiert, fehlendes Rückfallimage führt in den Wartungszustand. |
| NET-003 | P0 | CORE-003 | RV-3032 mit externer Uhr über die vereinbarte Dauer prüfen. Hauptversorgung, Batterieumschaltung und Zeit vor der ersten NTP-Korrektur erfassen. | Versorgungsnachweis und Referenzzeit mit Unsicherheit. Abweichung innerhalb der Vorgabe, Startwert unabhängig von einer späteren Synchronisierung. |
| AUTO-005 | P1 | NET-003, CORE-003 | Beim Zeitplan Uhrverlust, Korrekturen in beide Richtungen und Zeitumstellung beobachten. Kontinuierliche Sensorregel mit und ohne ausdrückliche Freigabe vergleichen. | Fälligkeiten, Journal und Ausgangsspur ohne doppelte oder neue zeitgesteuerte Aktion bei Uhrverlust. Laufende Impulse enden fristgerecht. |
| CFG-003 | P1 | CFG-001, CORE-005 | Jeweils einen Einstellungsbereich zurücksetzen, eine weitere Rücksetzung abbrechen und das Gerät erneut ins WLAN aufnehmen. | Vorher-/Nachher-Vergleich je Bereich, unveränderte fremde Daten und sicherer Ausgangszustand über den Neustart. |
| HIST-005 | P2 | HIST-002, HIST-004, SEC-003 | Aufbewahrungsfrist nach unterbrochenem Schreiben und Neustart prüfen. Export und Archiv bei knappem Speicher beobachten. | Schreibanzahl und Verschleißabschätzung, erhaltene Auswahl, eindeutige Exportdaten ohne fremde Inhalte. Lücken im flüchtigen Verlauf gesondert kennzeichnen. |

## Elektrische Ausgänge und Schutz

[Sieben Ausgangs-Grundtests](board-bringup.md#founder-funktionstest-je-ausgang)
sind bestanden. Der Pumpen-Grundtest bleibt anerkannt.
Für den [Schutz je Geräteprofil](founder-decisions.md#4-core-003) zählen
die [Abschaltmessung am Lüfter](board-bringup.md#fan-stall-evidence), die
[unabhängige Pegelmessung](board-bringup.md#off-state-trace-check) und der
[Vergleich mit der Resetmarke](../tools/check_reset_trace.py).
Den [LED-Ausgang](equipment.md#led-001-port-qualification) je Port gesondert beurteilen.

| ID | Prio | Abhängigkeiten | Nächster Schritt | Nachweis für die Abnahme |
| --- | --- | --- | --- | --- |
| CORE-002 | P0 | CORE-001 | An allen sieben Ausgängen die Pegel während Reset, Pause, Einrichtung, OTA und Fehler messen. Manuelle, geplante und lokale Testzugriffe vergleichen. | Gemeinsame Zeitachse mit Pegelgrenzen und Messlücken. Elektrisch AUS und ein ausdrücklich erlaubter Ersatzwert sind unterscheidbar. |
| CORE-003 | P0 | CORE-002, CORE-004 | Passend zur Last unabhängige Schutzreaktion bei Trockenlauf, Leck, unzulässigem Pegel, Strom, Temperatur, fehlendem Durchfluss oder Tachosignal prüfen. | Pro Last Sicherheitsgrenze, Messwert, Abschaltzeit und Wiederanlaufsperre dokumentieren. Pumpe und beide Lüfter separat beurteilen. |
| CORE-005 | P0 | CORE-002, CORE-003 | Lokalen Stopp während Handbetrieb, Übersteuerung und Ausgangstest prüfen. Neustart vor erneuter Betriebsfreigabe beobachten. | Ende der Anforderung und gemessener Lastzustand stimmen überein. Abgebrochene Tests und Übersteuerungen starten nicht erneut. |
| DIAG-002 | P0 | CORE-002 | Sperren im laufenden Betrieb sowie Auswahl, Abbruch und Fristende in Pause für Schalter, PWM und 0–10 V prüfen. Tacho-, RTC- und I²C-Diagnose separat auslesen. | Nur der bestätigte Anschluss reagiert. Für jeden Test liegen Start, Stopp, Frist und Zustand der übrigen Kanäle vor. |
| PERF-002 | P0 | CORE-002, CORE-004 | Bei zeitgesteuerter Abschaltung Netzwerk- und Buslast überlagern. Zeitmarken von Analysator und Controller abgleichen. | Gemessene Abschaltverzögerung, Streuung der Schleifenzeit, Buswiederkehr und Netzlast im kritischen Zeitfenster gegen die Vorgaben prüfen. |
| HUB-004 | P0 | CORE-006, PROF-001, SEC-003 | Vorabprüfung, Übernahme und abgelehnten Profilimport in Pause über alle sieben Ausgänge hinweg unabhängig messen. | Durchgehender AUS-Nachweis innerhalb dokumentierter Messgrenzen. Änderungen der Belegung und Schutzgrenzen sind der geprüften Auswahl zugeordnet. |
| AUTO-001 | P1 | CORE-002, VS-003 | Gesicherte einfache Regeln vor und nach der Umstellung sowie gleichwertige erweiterte Regeln am selben Aktor vergleichen. | Gleiche Ausgangsentscheidung bei identischen Messwerten, Sperren und Ausfällen. |
| AUTO-009 | P1 | CORE-002, AUTO-001 | Gleichzeitige Anforderungen auf denselben Ausgang legen und Vorrang, Gleichstand, exklusiven Konflikt und Schutzstopp prüfen. | Entscheidungsgrund und gemessener Ausgang stimmen überein. Der Schutzstopp hat Vorrang. |
| AUTO-012 | P1 | AUTO-009, SENS-001 | Manuelle Übersteuerung, Sperre und nächste planmäßige Aktion mit der realen Lastreaktion vergleichen. | API, Anzeige und Ereignisse erklären dieselbe Entscheidung. Zeitstempel der Eingabe, Auswertung und Schaltung sind zuordenbar. |
| LED-001 | P2 | CORE-002, CORE-003 | Für `OUT12_1` und `OUT12_2` getrennt die PWM-taugliche 12-V-Last und bestückte Revision prüfen. Übergänge, Nullstellung und Abbruch unter Last messen. | Je Port Freigabe für Frequenz, Strom, Gate-Ansteuerung und Temperatur. Kein Aufblitzen oder selbsttätiger Neustart. Ohne positiven Nachweis bleibt PWM gesperrt. |
| AUTO-006 | P2 | CORE-002, AUTO-002, API-004 | Lokale Aktionen für Stopp, PWM und einen zeitlich begrenzten Impuls gemeinsam prüfen. Danach eine unzulässige Zielauswahl vorlegen. | Ablaufspur in definierter Reihenfolge, ein Journaleintrag für den Impuls und keine Teilaktivierung bei abgelehnter Gruppe. |
| AUTO-007 | P2 | CORE-002, CORE-003, AUTO-008 | Das Verhalten eines regelbaren Lüfters bei Sollwertsprüngen vermessen und den PID-Entwurf mit diesen Daten in der Vorschau prüfen. | Stabilität, Begrenzung, Moduswechsel und Rückfall je Last belegen. Die Vorschau schaltet keine Ausgänge. |
| AUTO-008 | P2 | SENS-001, CORE-002 | Kennlinie an den Stützstellen, zwischen ihnen und außerhalb des Bereichs auswerten. Analogspannung und PWM-Tastgrad bei steigender und fallender Anforderung messen. | Soll-/Ist-Kurven mit begrenzten Werten und Änderungsraten. Die früheren sechs Spannungswerte je Port bleiben als Teilbeleg erhalten. |
| AUTO-010 | P2 | AUTO-006, AUTO-009 | Eine Gruppe gemischter Testlasten gemeinsam bedienen. Nach geänderter Mitgliedschaft und bei überlappenden Zielen erneut prüfen. | Pro Ziel höchstens eine Aktion. Alte Revisionen und Konflikte werden vor dem ersten Schaltvorgang abgewiesen. |

## Sensoren, Bus und Wiederkehr

Eine [beaufsichtigte Unterbrechung im selben Boot](board-bringup.md#offline-comparison-of-a-sensor-interruption)
kann mehrere Nachweise liefern. Betroffenen Kanal, Seriennummer, Eingriff und Zeitmarken
festhalten. Beim [Abbruch auf Board 2](board-bringup.md#board-2-sensor-stop-and-retry-on-founder-327)
war die Ursache des Sensorverlusts unbekannt.

| ID | Prio | Abhängigkeiten | Nächster Schritt | Nachweis für die Abnahme |
| --- | --- | --- | --- | --- |
| SENS-001 | P0 | CORE-001, CORE-006 | Genau eine Quelle auf einem dafür ausgelegten Prüfaufbau unterbrechen. Alter, Status und erste neue Messung im selben Boot erfassen. | Quelle mit Typ, Kanal und Adresse, Zeit der Unterbrechung, letzte gültige Probe und frischer Folgewert innerhalb der vereinbarten Erholungszeit. |
| SENS-002 | P1 | SENS-001, SENS-003 | Zwei Sensoren mit identischer I²C-Adresse an verschiedenen Multiplexerkanälen verwenden. Nur einen Kanal ausfallen und wiederkehren lassen. | Fortlaufende Werte des anderen Kanals und unveränderte Regelbindungen. Kein stiller Wechsel des Sensors. |
| SENS-003 | P1 | SENS-001 | Modul am gleichen Anschluss durch ein baugleiches mit anderer Seriennummer ersetzen. Standardmodul ohne EEPROM mitprüfen. Die optionale EEPROM-Variante getrennt führen. | Alte und neue Kennung, Bestätigung in Pause und neue Probe vor Regelfreigabe. Alte Korrekturwerte werden nicht übertragen. Für EEPROM fehlen eigene Modulbelege. |
| SENS-006 | P1 | SENS-001, SENS-002, VS-003 | Bei gemischten Sensoren zunächst den Ausfall der Hauptquelle prüfen, danach die Mindestanzahl gültiger Quellen unterschreiten. Rückkehr und abweichende Werte prüfen. | Auswahl, Quellenwechsel, Mindestanzahl und Ersatzverhalten sind im Protokoll und an der Last nachvollziehbar. |
| VS-003 | P1 | SENS-001, CORE-006 | Änderung und Ausfall eines Eingangswerts bis zur letzten erlaubten Rechenebene und abhängigen Regel verfolgen. | Latenz je Ebene, ungültige Folgewerte, Ersatzreaktion und Erholung anhand derselben Messzeit belegen. |
| HIST-006 | P1 | SENS-001, CORE-005 | Sensorausfall und lokale Bedienhandlung mit unabhängigen Zeitmarken aufzeichnen. Wiederkehr und Neustart getrennt einordnen. | Eindeutige Ereignisse mit Quelle, Schweregrad und gültiger Zeitbasis. Wiederholte Meldungen bleiben begrenzt. |
| UI-004 | P1 | SENS-001, SENS-004, VS-003 | Während des Quellenwechsels die Sensoransicht öffnen und direkt sowie indirekt abhängige Regeln prüfen. | Anzeige vor Ausfall, bei Verlust und nach Rückkehr mit Alter, Ort, Zustand und tatsächlich betroffenen Regeln. |
| UI-008 | P1 | HIST-006, UI-007 | Denselben Ausfall im Diagramm, im Ereignisprotokoll und im Export vergleichen. Eine fehlende Kalenderzeit mitprüfen. | Markierung gehört zur richtigen Messlücke und zum richtigen Boot. Unbekannte Uhrzeit bleibt erkennbar. |

## Referenzmessung und Auswertung

Rohwert, Rechenergebnis und unabhängige Messung getrennt führen.
Die [Referenz für eine Verbrauchskurve](history-backup.md#calibrate-a-curve-from-meter-observations)
braucht eigene Messfenster. Eine [Verbrauchsschätzung](founder-decisions.md#9-vs-006)
kann keine Schutzfunktion ersetzen.

| ID | Prio | Abhängigkeiten | Nächster Schritt | Nachweis für die Abnahme |
| --- | --- | --- | --- | --- |
| VS-001 | P1 | SENS-001, VS-002, VS-003 | Feuchte, Temperatur und Druck mit Referenzgeräten vergleichen. Zwei CO₂-Quellen, Trocknungspotenzial und Blattwerte einbeziehen. | Messpaare mit Einheit, Zeit und Abweichung. Gemessene und geschätzte Blatttemperatur sowie Standarddruck bleiben unterscheidbar. |
| SENS-004 | P2 | SENS-001, SENS-003 | SHT4x und SCD4x mit passender Referenz vergleichen. Seriengebundene Anzeigeabweichung speichern und Rohwerte nach Neustart prüfen. | Roh-, Referenz- und Anzeigewert je Seriennummer, unveränderte Regeleingabe. Für CO₂ nur Referenzvergleich. |
| VS-005 | P2 | VS-003, HIST-003, SENS-004 | Lichtverlauf über einen Tageswechsel mit kalibrierter Referenz messen. Dunkelphase und Lücke einbeziehen. | Quellenspezifischer Vergleich von Dauer, Luxstunden und geschätztem Photonenfluss. Messlücken zählen nicht als gemessene Dunkelheit. |
| VS-006 | P2 | SENS-001, HIST-003, CORE-003 | Starts und Laufzeiten einschließlich kurzer Impulse mit Tacho, Durchfluss- oder Energiemesser vergleichen. Neustartgrenzen gesondert erfassen. | Zählerdifferenzen und Messwerte je Boot. Schätzungen können keine Bewässerung freigeben oder Schutzgrenzen erhöhen. |
| INS-004 | P2 | INS-001, HIST-006 | Dokumentierten Einzelausreißer, langsame Drift und dauerhafte Änderung in einer Messreihe vergleichen. | Je Beobachtung Referenz, benachbarte Messwerte und tatsächliche Meldung. Fehlalarme und übersehene Fälle getrennt ausweisen. |
| INS-005 | P2 | VS-006, HIST-003, HIST-006 | Umweltmessungen vor und nach einer einzelnen Laständerung auswerten. Gegentest mit überlappender Änderung oder Messlücke durchführen. | Zeitfenster, Abdeckung und Medianvergleich. Bei fehlender eindeutiger Zuordnung bleibt die Aussage entsprechend eingeschränkt. |
| INS-006 | P2 | INS-004, VS-005, HIST-006 | Öffnen, Lichtwechsel und Bewässerung unabhängig beobachten und mit der Auswertung vergleichen. | Beobachtungszeiten, erkannte Muster und Fehldeutungen. Ein aus Messdaten abgeleitetes Ereignis bleibt als Vermutung gekennzeichnet. |
| INS-008 | P2 | VS-006, HIST-003 | Für feste und veränderliche Lasten getrennte Kalibrier- und Prüfintervalle mit Strom- oder Durchflussmesser aufnehmen. | Messwert, Schätzung, Abdeckung und Fehler je Intervall. Nur qualifizierte Kennlinien für variable Lasten verwenden. |

## Speicher und Dauerbetrieb

[Board 1 auf .522](board-bringup.md#board-1-history-and-memory-on-founder-522)
lieferte 15 Reihen und 51 erfolgreiche Lesezugriffe in Pause. Für den Vollausbau
bleiben die [Leistungsgrenzen](board-bringup.md#founder-performance-acceptance-records)
und die tatsächlich speicherbare Konfiguration maßgeblich.
Die [drei Langzeitläufe](MASTER_ROADMAP.md#action-after-development) zählen separat
unter „Action“. Die [Prüfung für Board 2](../tools/check_long_workloads.py) liest die
Entwicklungsstände direkt aus der Matrix. Beim Stand von 115 ist der Start gesperrt.
Der [24-Stunden-Lauf](board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026)
bleibt trotz zweier Statuslücken vom Eigentümer akzeptiert. Der Prüfer meldete `FAIL`.

| ID | Prio | Abhängigkeiten | Nächster Schritt | Nachweis für die Abnahme |
| --- | --- | --- | --- | --- |
| PERF-001 | P0 | CORE-001 | Die größte auf dem Gerät speicherbare und ersetzbare Konfiguration bestimmen und unter Parallellast messen. | Minima von Heap, Stack, PSRAM und größten freien Blöcken sowie Latenzen gegenüber vereinbarten Grenzen. Schreibbare und nur simulierte Größen getrennt ausweisen. |
| HIST-004 | P0 | HIST-001, PERF-001, PERF-002 | Längerfristig Messreihen wechseln und Archive abrufen. Speicherbelegung und Regelverzögerung über die Zeit verfolgen. | Zeitreihe von PSRAM-Minimum, größtem freien Block, Aufnahmedauer und ausgelassenen Reihen. Keine Verdrängung der Steuerung. |
| PERF-003 | P0 | PERF-001, PERF-002, TEST-004 | Erst bei 117 von 117 entwickelten Punkten auf qualifiziertem Aufbau 72 Stunden, sieben Tage und 30 Tage jeweils separat messen. | Je Lauf erzielte Dauer, Routendeckung, Leselücken, Speicherminima, Fehler, Neustarts und unabhängiges Prüfergebnis. |
| HIST-001 | P1 | — | Den vollständigen Ringspeicher mit allen 64 Reihen belegen und wiederholt lesen. Veraltete Reihen ersetzen. | Pro Reihe 120 mögliche Zeitplätze, korrekte Einheiten und Lücken. Heap, Latenz und Auslassungen bei voller Belegung messen. |
| PROF-005 | P2 | PROF-001, AUTO-005, CFG-001 | Auf dem S3 mehrere Tage mit Phasenwechsel, Pause, Zeitsprung und Neustart erfassen. Mit dem lokalen Phasenjournal abgleichen. | Nur freigegebene Zeit zählt. Phase und Übergänge bleiben nach Neustart eindeutig. Keine wiederholte Geräteaktion. |

## Telefon, Display und Bedienung

[Bestätigt](founder-562.md#manuelle-abnahme-durch-kai) sind der Weg von der Übersicht
zum Verlauf auf dem iPhone und die normale OLED-Menüführung. Kritische Bedienhandlungen,
Bedienhilfen und die Leistung auf einem schwächeren Gerät haben eigene Kriterien.

| ID | Prio | Abhängigkeiten | Nächster Schritt | Nachweis für die Abnahme |
| --- | --- | --- | --- | --- |
| TEST-003 | P0 | UI-012, UI-013 | Auf einem echten Telefon Navigation, unterbrochene Verbindung, Wiederkehr und Abbrechen von Änderungen mit Bedienhilfe prüfen. | Modell, Betriebssystem, Browser, Handlung und beobachteter Zustand je Fall. Keine unbeabsichtigte Änderung an der Steuerung. |
| UI-010 | P1 | NET-001, NET-003, PROF-003, SEC-001 | Auf dem Telefon die Ersteinrichtung mit und ohne Profil prüfen. Direktmodus ohne Router nach Neustart nutzen. Fehlgeschlagenen und erfolgreichen WLAN-Wechsel erproben. | Direkter Zugriff auf Verlauf, Geräte und Automationen bleibt bei Fehlschlag möglich. Nach erfolgreicher Übergabe ist der Einrichtungszugang aus. |
| UI-012 | P1 | — | Tastatur, Berührung und Screenreader durch Übersicht, Verlauf, Einstellungen und Bestätigungsdialoge führen. Kontrast und Fokus bei Aktualisierung prüfen. | Je Bedienweg nachvollziehbare Reihenfolge, verständliche Ansagen, lesbare Zustände und erreichbarer Abbruch. |
| OLED-001 | P1 | VS-008, DIAG-001 | Auf einem 128 × 64-Panel lange Namen und fehlende Messwerte in Hoch- und Querformat ansehen. Seitenauswahl nach Neustart prüfen. | Fotos mit Gerätetyp und Orientierung, lesbaren Einheiten und beibehaltener Auswahl. |
| OLED-003 | P1 | CORE-005, CORE-002 | Kritische Aktion am Drehknopf mit sicherer Testlast prüfen. Vor Bestätigung Modus oder Revision wechseln, separat abbrechen und ablaufen lassen. | Nur gültige Bestätigung steuert die richtige Last einmal an. Veraltete, abgebrochene und abgelaufene Prüfungen bleiben ohne Wirkung. |
| OLED-004 | P1 | OLED-003, HIST-006 | Auf SH1107 und unterstützten SSD-Panels Einrichtung, Drehung, Aufwecken bei überlappenden Fehlern und Rückkehr in den Ruhezustand prüfen. | Je Panel Zeiten und Fotos von Warnung und Rückkehr. Ohne Anzeige laufen die übrigen Funktionen weiter. |
| UI-007 | P2 | HIST-002, HIST-003, UI-012 | Auf einem leistungsschwachen Telefon zwei Reihen mit Lücke vergleichen, Zeitfenster ändern und exportieren. | Gemessene Darstellungs- und Bedienzeiten, korrekte Einheiten, sichtbare Lücken und mit der Auswahl übereinstimmender Export. |
| UI-011 | P2 | UI-009, PERF-001 | Deutsche und englische Anzeigen mit Sonderzeichen, langen Bezeichnungen und Warnungen am realen OLED prüfen. | Fotos beider Sprachen. Zeichen, Einheiten und Abstände bleiben eindeutig und vollständig lesbar. |
| OLED-002 | P2 | OLED-001, HIST-006 | Seitenwechsel im Ruhemodus am Panel beobachten. Drehung, Tastendruck und Fehler während des Wechsels auslösen. | Wechselzeiten, Rückkehr zur Bedienung, Warnvorrang und sichtbares Flackern dokumentieren. Die feste Ansicht bleibt unverändert. |

## Netz, Broker und Dienste

Router, Broker, Clients und beteiligte Boards mit Version und Rolle angeben.
Beim Ausfall die Zeitpunkte für die lokale Reaktion und für die externe Zustellung
getrennt erfassen. Der [optionale Webhook](api.md#optional-host-event-webhook)
wird auf dem Host betrieben.

| ID | Prio | Abhängigkeiten | Nächster Schritt | Nachweis für die Abnahme |
| --- | --- | --- | --- | --- |
| SEC-002 | P0 | SEC-001, PERF-002 | Auf dem S3 Einrichtung und reguläre Bedienung unter gleichzeitigen Netzwerkanfragen vergleichen. Gültige und abgewiesene Schreibanforderungen protokollieren. | Antwortzeiten, längster Schleifendurchlauf und abgewiesene Schreibzugriffe fremder Webseiten. Unzulässige Anfragen ändern den Zustand nicht. |
| MQTT-002 | P0 | SEC-001, CORE-002, MQTT-003 | Bei isolierten Lasten den Broker neu starten. Abgelaufene, gespeicherte und bereits verbuchte Befehle mit gültigen Befehlen vergleichen. | Bestätigungen, Journal, Startzähler und unabhängige Ausgangsspur. Nach Wiederverbindung erfolgt keine erneute ungewollte Aktivierung. |
| NET-001 | P1 | CORE-004, SEC-002 | Mit Router und Telefon Einrichtungsportal, DHCP-Ausfall, längeren Verbindungsverlust und Rückkehr prüfen. | Zugang zur Wiederherstellung bleibt zeitlich begrenzt. Bereits eingerichtete lokale Steuerung läuft nach Vorgabe weiter. |
| NET-002 | P1 | NET-001, CFG-001 | Zwei Cores am selben LAN mit wechselnden DHCP-Adressen und Namenskonflikt betreiben. Nach Neustart erneut auflösen. | Geräte-ID, Adresse und angekündigter Name je Gerät. Auch nach einem Konflikt führt jede Aktion zum gewählten Gerät. |
| MQTT-001 | P1 | SENS-001, MQTT-003 | Zwei reale Geräte mit unterschiedlichen Quellen über einen Broker beobachten. Eine Quelle ausfallen lassen und erneut verbinden. | Themen, Kennungen, Aktualität und Verfügbarkeit je Gerät. Bestehende Clients ordnen die Meldungen korrekt zu. |
| MQTT-003 | P1 | PERF-002, SEC-002 | Auf dem S3 TLS-Verbindung, verzögerte Antworten und nicht erreichbaren Broker bei laufender Steuerung beobachten. | Maximale Schleifenzeit, Speicherreserve und begrenzte Warteschlange. Verbindungsfehler blockieren keine Sicherheitsfrist. |
| VS-008 | P1 | VS-001, VS-002, VS-003, MQTT-001 | Messquelle, benannten VPD-Wert und Lüfter an sicherer Last zusammen prüfen. Dashboard, OLED, Regel, Verlauf, MQTT und Home Assistant vergleichen. | Gleiche Kennung, Einheit und Qualität. Bei Verlust und Wiederkehr zeigen Last und Clients das konfigurierte Verhalten. |
| MQTT-005 | P2 | SENS-001, MQTT-003, CORE-006 | Der lokalen Regel einen gebundenen externen Messwert liefern. Den Broker ausfallen lassen und mit neuer Probe wieder betreiben. | Protokoll von Alter, Ausfall, örtlichem Ersatzwert und Rückkehr. Abgelaufene Werte dürfen keine neue Aktion freigeben. |
| API-004 | P2 | SEC-002, HIST-006, MQTT-003 | Benachrichtigungsdienst und Gateway unter echter LAN-Unterbrechung sowie nach Wiederverbindung prüfen. | Zeitfolge von Warnung, Zustellversuchen, Sperrfrist und Erholung. Zustellversuche und doppelte Meldungen bleiben innerhalb der vorgesehenen Grenzen. |

## Mehrere Geräte und Zonen

[Profilübernahme](founder-562.md#profilimport) und [Wiederherstellung des Gerätebereichs](founder-562.md#sicherung-und-wiederherstellung)
auf Board 2 sind belegt. Für mehrere Cores Quelle, Ziel und Boot getrennt erfassen.
Die [Freigabe einer Messung](api.md#share-a-physical-reading-between-two-cores)
überträgt keine Steuerrechte.

| ID | Prio | Abhängigkeiten | Nächster Schritt | Nachweis für die Abnahme |
| --- | --- | --- | --- | --- |
| CFG-002 | P1 | CFG-001, SEC-003, PROF-001 | Sicherung und Wiederherstellung auf einem zweiten kompatiblen Core sowie für die übrigen zulässigen Bereiche in Pause prüfen. | Prüfsummen je Bereich und Vergleich der Belegung nach Neustart. Keine Übernahme fremder Geheimnisse oder nicht ausgewählter Einstellungen. |
| PROF-002 | P1 | SENS-002, CORE-002 | Dasselbe Profil auf einer zweiten physischen Belegung mit anderen Quellanschlüssen in Pause übernehmen. Fehlende Pflichtrolle separat testen. | Geprüfte und gespeicherte Zuordnungen je Layout. Ohne passende Rolle keine Freigabe und keine stillschweigende Neuzuordnung. |
| PROF-006 | P3 | PROF-002, AUTO-009, PERF-001 | Getrennte Zonen mit gleichzeitigem Bedarf, gemeinsamer Sensorquelle und konkurrierender Ausgangswahl prüfen. | Tatsächliche Verkabelung, erlaubte Messwerte und Entscheidung je Zone. Keine fremde oder doppelte Ausgangssteuerung. |
| MESH-001 | P3 | MQTT-003, MQTT-005, SEC-001 | Zwischen zwei physischen Cores genau eine freigegebene Messung übertragen. Verbindung trennen und wiederherstellen. | Quell- und Zielkennung, Zeitfolge der Frische und autonome lokale Reaktion bei Ausfall. |
| MESH-002 | P3 | MESH-001, SENS-001, MQTT-005 | Unterstützte Messgrößen mit realem Sensormodul am Gateway prüfen. Modulwechsel und ausbleibende Meldungen beobachten. | Kennung, Bindung, Einheit und Senderate je Modul. Ein Austausch bleibt erkennbar, bei Ausfall gilt die örtliche Ersatzregel. |
| MESH-003 | P3 | MESH-001, MESH-002, AUTO-009, SENS-006 | Mehrere Cores mit gemeinsam genutzten Messwerten betreiben. Netz trennen und zusammenführen, zyklische Zuordnung separat prüfen. | Entscheidungen und Ausgangszustände je Core vor, während und nach der Trennung. Unzulässige Kreise erzeugen keine widersprüchlichen Aktionen. |

## Feldeinsatz und Bedienrückmeldung

Die [vier Beispielprofile](PROFILE_FORMAT.md#example-profiles) und die
[Regeln für die Vorhersage](founder-decisions.md#13-ai-003) legen den Umfang fest.
Der betreute AI-003-Vergleich ist keine der drei Laufzeitabnahmen von PERF-003.
Rückmeldungen und private Aufzeichnungen nur im vereinbarten Umfang verwenden.

| ID | Prio | Abhängigkeiten | Nächster Schritt | Nachweis für die Abnahme |
| --- | --- | --- | --- | --- |
| PROF-004 | P2 | PROF-003, HUB-001 | Temperaturregelung, Feuchteabfuhr, Lagerung und Gehäusebeobachtung jeweils mit passender realer Belegung prüfen. | Pro Beispiel Eignung, Grenzen, fehlende Komponenten und Ergebnis der örtlichen Prüfung vor einer Empfehlung. |
| AI-002 | P3 | AI-001, INS-009 | Empfehlungen mit unabhängigen Messungen an einer realen Installation und bewusst geringer Datenqualität vergleichen. | Vorab definierte Vergleichsgröße, Fehler, Begründung und ausdrückliche Annahme oder Ablehnung. Keine automatische Änderung. |
| AI-003 | P3 | AI-001, AI-002, CORE-002, CORE-003 | Auf qualifiziertem Aufbau Prognose und Standardregelung in einem betreuten Langzeitvergleich auswerten. Bei schlechter Datenlage den Rückfall beobachten. | Vergleichsfehler, Stabilität und unveränderte Schutzgrenzen. Die prädiktive Ansteuerung bleibt deaktiviert. |
| HUB-006 | P3 | PROF-005, HIST-005, SEC-003 | Im Piloteinsatz eine Beobachtung mit privatem Anhang erfassen und einen unvollständigen Zyklus bewusst exportieren. | Reproduzierbare Zusammenfassung und freigegebene Exportfelder. Private Einträge bleiben ohne Freigabe lokal. |

## Ergebnisse eintragen

Für jede geprüfte ID Datum, Board, Build, Boot oder Messfenster, Last,
Aufbau, Prüfer und den Verweis auf den Beleg festhalten. Messgrenzen und
Unsicherheit vor dem Versuch angeben. Ergebnis, Abweichung und offene
Teilkriterien getrennt benennen. Vertrauliche Originalaufzeichnungen
bleiben beim Prüfverantwortlichen.

Eine Teilmessung ändert den Endstatus erst, wenn alle Kriterien der
Matrix für diesen Punkt erfüllt sind. Dann die Matrix, die Zähler und
diese Liste gemeinsam aktualisieren. Der [Abgleich](../tests/controller/founder_acceptance_test.py)
prüft Vollständigkeit, Prioritäten und Abhängigkeiten über
`python tests/controller/founder_acceptance_test.py`. Er bewertet keine
Messungen und schreibt keine Abnahmen fort.
