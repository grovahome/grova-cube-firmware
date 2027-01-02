# Bestätigte Architekturentscheidungen für GROVA Founder

Am 18. Dezember 2026 hat der Projekteigner alle 13 Beschlüsse bestätigt.
Sie legen fest, wie sich GROVA entwickeln soll.
Die [Master-Roadmap](MASTER_ROADMAP.md#feature-matrix) führt Umsetzung,
Tests und Hardwareabnahme getrennt. Bezugsstand ist Founder .541 im
Repository bei `0592dc9`. LED-001 bleibt Teil der 117 Punkte. Die
[Langzeitläufe](MASTER_ROADMAP.md#action-after-development) beginnen
erst in «Action» nach 117 von 117 Entwicklungspunkten.

## P0 · Sicherheit und Wiederherstellung

### 1. SEC-001

**Lokale Benutzerrechte.** Founder-Entwicklungsgeräte behalten vorerst
den bisherigen LAN-Zugriff. Spätere Geräte erhalten eine individuelle
lokale Zugangsberechtigung. Betrachter sehen Messwerte und Historie.
Bediener dürfen zusätzlich konfigurierte Geräte bedienen, pausieren und
den Betrieb fortsetzen. Nur Administratoren dürfen Automationen,
Sicherheitsgrenzen, Netzwerk und Firmware verwalten.

Der Zugang muss sich mit physischem Gerätezugriff offline wiederherstellen
lassen. Cloud und Registrierung bleiben optional. Die
[Rechtematrix](founder-access.md#approved-local-roles) beschreibt das
Ziel. Pairing und individuelle Rollenkontrollen bleiben zurückgestellt.

### 2. SEC-004

**GROVA gibt die Firmware heraus.** Entwicklungsgeräte bleiben frei
flashbar. Produktionsgeräte dürfen nur autorisierte Firmware annehmen.
Entwicklungs- und Produktionsschlüssel bleiben getrennt. Private
Produktionsschlüssel liegen geschützt ausserhalb des Repositorys,
vorzugsweise in einem Hardware-Sicherheitsmodul.

Vor der Serienfreigabe müssen die Verantwortlichen Schlüsselwechsel,
Sperrung und Wiederherstellung erproben. Die optionale
[Ed25519-Prüfung](architecture.md#signed-founder-qualification-profile)
für Updates bleibt von Secure Boot und Flash-Verschlüsselung getrennt.
Letztere werden nur auf dafür vorgesehenen Testgeräten qualifiziert.
Produktionssignierung und irreversible Änderungen bleiben zurückgestellt.

### 3. OTA-001

**Automatischer Rollback mit manueller Betriebsfreigabe.** Während des
Updates und der [Startprüfung](architecture.md#founder-ota-boot-acceptance)
bleiben die Ausgänge gesperrt. Tritt beim ersten Start der neuen Firmware
ein kritischer Fehler auf, soll das Gerät selbstständig die letzte nachweislich
funktionierende, kompatible Firmware starten. Die Konfiguration muss
lesbar bleiben. Das Gerät zeigt den Fehler an und bleibt bis zur
ausdrücklichen Freigabe in Pause. Steht keine geprüfte, kompatible
Vorgängerversion bereit, bleibt das Gerät mit gesperrten Ausgängen im
Wartungszustand.

Die physische Rückkehr nach einem Fehlstart und das Verhalten bei
unterbrochener Übertragung bleiben getrennt nachzuweisen.

### 4. CORE-003

**Schutz je Geräteprofil.** Für kritische Anwendungen sind unabhängige
Schutzmassnahmen nach Last und Risiko vorzusehen. Für den jeweiligen
Einsatz gelten folgende Ziele.

| Verbraucher | Schutz im Geräteprofil |
| --- | --- |
| Pumpe | Maximale Laufzeit, Tageslimit und Mindestpause. Trockenlauf- und Leckageschutz je nach Ausstattung und Risiko. |
| Lüfter | Drehzahlüberwachung, Blockadeerkennung und festgelegtes Verhalten bei Sensorausfall. |
| Beleuchtung | Laufzeitbegrenzung, Temperaturschutz und definierter Abschaltzustand. |
| Heizung | Temperaturgrenzen und unabhängiger Übertemperaturschutz. |
| Luftbefeuchter | Feuchtigkeitsgrenze, Laufzeitlimit und Wasserstandsschutz. |
| Unbekannte Last | Konservative Vorgaben und ausdrückliche Konfiguration. |

Die [sieben bestandenen Ausgangs-Grundtests](board-bringup.md#founder-funktionstest-je-ausgang)
bleiben anerkannt. Die Schutzfunktionen haben eigene Abnahmen.

## P1 · Sensoren und Automationen

### 5. SENS-003

**Sensortausch bestätigen.** Für die Identität zählen Anschluss, Typ,
Messgrösse und, falls verfügbar, die Hersteller-Seriennummer. Erkennt
GROVA einen Austausch, muss der Benutzer die Verknüpfung mit betroffenen
Automationen bestätigen. Kalibrierwerte dürfen erst nach Prüfung
übernommen werden. Standardsensoren bleiben ohne Modul-EEPROM nutzbar.
EEPROM bleibt eine spätere Option.

### 6. VS-003

**Höchstens drei Berechnungsebenen.** Virtuelle Sensoren dürfen aufeinander
aufbauen. Zyklen und tiefere Abhängigkeiten werden abgewiesen. Ungültige
oder veraltete Eingänge machen die abhängigen Ergebnisse ungültig. Die
betroffenen Regeln verwenden das vorgesehene Ersatzverhalten.

### 7. VS-008

**Eine Berechnung je virtuellem Sensor.** Dieselbe dauerhafte ID, Einheit,
Qualität und Berechnung gelten für Dashboard, Historie, Automationen,
OLED, MQTT, Home Assistant und Profile. Gemessene, berechnete und
geschätzte Werte müssen unterscheidbar bleiben.

### 8. AUTO-005

**Selektiver Weiterbetrieb bei Uhrausfall.** Nur ausdrücklich aktivierte
kontinuierliche Sensorregeln ohne Kalenderbezug dürfen weiterlaufen,
wenn die Uhr seit der letzten Betriebsfreigabe bereits gültig war.
Für Lüfter gilt das konfigurierte Ersatzverhalten. Zeitpläne, Kalender-
und Wochenprogramme bleiben gesperrt. Keine neue Bewässerung starten.
Die Abschaltung laufender Impulse richtet sich weiter nach der
verstrichenen Zeit. Sobald die Uhrzeit wieder stimmt, dürfen bereits
ausgeführte Aktionen nicht erneut starten. Die [Option](automation.md#continuous-sensor-control-during-clock-loss)
ist standardmässig ausgeschaltet.

## P2 · Verbrauch, Regelung und Profile

### 9. VS-006

**Schätzwerte getrennt ausweisen.** Verbrauchsschätzungen dürfen in
Statistiken, Kosten, Warnungen und Prognosen einfliessen. Nach
Qualifikation dürfen sie den Betrieb zusätzlich begrenzen. Sie dürfen
keine Bewässerung freigeben und keine Schutzgrenze aufheben. Präzise
Verbrauchssteuerung setzt geeignete Durchfluss- oder Energiemessgeräte
voraus.

### 10. AUTO-007

**PID bleibt eine Expertenoption.** Einfache Regeln, Hysterese und
Kennlinien bleiben Standard. Für PWM- und 0–10-V-Lüfter sowie regelbare
Klimageräte setzt PID eine gerätebezogene Prüfung von Stabilität,
Leistungsgrenzen und Rückfallverhalten voraus. Beleuchtung nutzt zunächst
Kennlinien. Für Ein/Aus-Relais und Bewässerungspumpen ist im Founder kein
PID-Betrieb vorgesehen.

### 11. PROF-003

**Profil in Pause übernehmen.** Nach der Profilauswahl prüft GROVA die
Kompatibilität. Der Benutzer ordnet Sensoren und Verbraucher zu und
prüft Änderungen und Grenzen. Vor der Übernahme wird die bisherige
Konfiguration gesichert. Das Gerät bleibt nach dem Speichern in Pause,
bis der Benutzer den Betrieb ausdrücklich freigibt. Fehlende
Pflichtkomponenten blockieren die Aktivierung. Profile dürfen keine
Schutzgrenzen umgehen.

### 12. LED-001

**Ergänzung von Kai am 19. Dezember 2026.** LED-001 darf bereits vor
dem Founder-Abschluss umgesetzt werden. Über die Freigabe je Ausgang
entscheiden die Ergebnisse der elektrischen und thermischen Prüfung
an der bestückten Revision mit ausdrücklich PWM-tauglicher 12-V-LED-Last.
Bei fehlendem oder negativem Nachweis bleibt PWM gesperrt.

`OUT12_1` und `OUT12_2` behalten ihre Schaltprofile. Das separate,
standardmässig deaktivierte LED-Profil erlaubt sanfte Sollwertwechsel.
0 %, Pause, Neustart, OTA und Fehler brechen den Übergang sofort ab.
Erst ein neuer Befehl nach Freigabe darf wieder Licht anfordern.
Pumpen und die 0–10-V-Dimmung bleiben unabhängig. LED-001 zählt einmal
unter den 117 Punkten. Die [Langzeitläufe](MASTER_ROADMAP.md#action-after-development)
beginnen weiterhin erst in «Action» nach 117 von 117 Entwicklungspunkten.

## P3 · Prädiktive Steuerung

### 13. AI-003

**Auswerten, vorhersagen, empfehlen und simulieren.** Diese vier Stufen
sind als Entwicklungsumfang bestätigt. Die aktive prädiktive Steuerung
bleibt deaktiviert. Die [Simulation auf .537](software-validation.md#founder-537-temperature-feedback-and-delayed-limits)
zeigte keinen Vorteil beim Einregeln. Ein späterer aktiver Einsatz
setzt einen messbaren Vorteil gegenüber der normalen Regelung,
ausdrückliche Zustimmung, unveränderbare Schutzgrenzen und einen
zuverlässigen Rückfall auf die normale Automation voraus.
