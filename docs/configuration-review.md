# GROVA einrichten und Änderungen prüfen

## Einfache Ansicht

Öffne **System → Bedienung** und wähle **Einfach**. Zusätzliche Werkzeuge
für Anschlüsse, Sensoren, Verläufe und Systemeinstellungen lassen sich
in der jeweiligen Ansicht mit **+** einblenden. Die Suche unter **System**
öffnet auch eingeklappte Einstellungen. Warnungen und Zugriffsrechte bleiben
erhalten. Mit **Erweiterte Ansicht** kehrst du zur bisherigen Darstellung
zurück. Der Browser merkt sich die Auswahl, wenn lokaler Speicher verfügbar ist.

## Vor dem Speichern

GROVA prüft die aktiven Regeln im Entwurf. Betrachte zum Beispiel zwei
Geräte mit demselben Temperaturfühler. Eines soll bei weniger als 25 °C
heizen, das zweite bei mehr als 20 °C kühlen. Bei je 1 °C Hysterese
können beide zwischen 21 und 24 °C Leistung anfordern. Prüfe in diesem
Fall die Zielwerte und den Abstand zwischen den Schaltschwellen.

GROVA weist auch auf doppelte Regeln und widersprüchliche einfache
Vergleiche innerhalb von UND- und ODER-Gruppen hin. Bei einer Warnung
kannst du abbrechen oder die Konfiguration bewusst in Pause speichern.
Zusätzliche Bedingungen, Kennlinien, Zeitverzögerungen und verschiedene
Messquellen können die Wirkung verändern. Kontrolliere dafür die
[Regelvorschau](rule-blocks.md). Die Prüfung deckt nicht jede Kombination ab.

## Wenn die Freigabe gesperrt bleibt

Ab .594 wartet das Dashboard auf einen aktuellen Status, bevor du den
Betrieb freigeben oder einen Ausgang einschalten kannst. Nach neun
Sekunden ohne neue Daten gilt das auch für einen bereits geöffneten
Dialog. Prüfe die Verbindung und warte auf den nächsten Status. Hat der
Core neu gestartet oder die Belegung gewechselt, schließe den Dialog
und prüfe die Freigabe erneut. Stopp und Pause bleiben bei veralteten
Daten bedienbar, solange die Verbindung und deine Berechtigung es zulassen.

## Änderungen rückgängig machen

1. Öffne **Geräte → Änderungsverlauf und Rückgängig**. Der Bereich
   erscheint nach der ersten beobachteten Änderung der Gerätekonfiguration.
   Vergleiche die betroffenen Anschlüsse, Geräte und Betriebsarten.
2. Versetze den Core in **Pause**. Speichere oder verwirf offene Entwürfe.
   Wähle beim gewünschten Stand **Prüfen und wiederherstellen**.
3. Der Core prüft die Belegung, ihre Abhängigkeiten und den Speicherbedarf.
   Bestätige erst nach dem Vergleich mit der tatsächlichen Verkabelung.
   Prüfe danach die Regeln und Zeitpläne vor der manuellen Freigabe.

Die Wiederherstellung setzt die gesamte Gerätebelegung samt Regeln und
Zeitplänen auf diesen Stand zurück. Sie startet keine Ausgänge. Bereits
ausgeführte Aktionen und aufgezeichnete Laufzeiten bleiben erhalten.
Bei einer unklaren Antwort zuerst den aktuellen Stand am Core kontrollieren.

GROVA hält bis zu acht zuvor beobachtete Stände im geöffneten Tab.
Bei einem Rollenwechsel, Core-Wechsel, Neustart oder Neuladen wird die
Liste geleert. Zwischenstände können fehlen, wenn mehrere Änderungen
zwischen zwei Abrufen liegen. Änderungen an Sensorprofilen, virtuellen
Sensoren oder Anzeigekorrekturen können eine Rücknahme sperren.
Für den längerfristigen Erhalt nutze die [Systemsicherung](system-backup.md).

## Selbsttest nach einem Update

Beim ersten Start einer noch unbestätigten OTA-Firmware prüft der Core
die Lesbarkeit der Firmware, Pause, Einstellungen und Ausgangstreiber.
Zusätzlich prüft er, ob die Steuerung für alle fünf Ausgänge und beide
Lüfter Stillstand meldet. Für die Lüfter zählt der genaue PWM-Wert.
Auch ein kleiner Wert, den die Anzeige auf 0 % abrundet, sperrt
die Bestätigung. Der Core schaltet dazu keine Verbraucher ein.
Zum Abschluss muss sich die Bestätigung der Startpartition zurücklesen lassen.

Unter **System → Selbsttest nach Update** siehst du die Ergebnisse dieses
Starts. Bei einem Fehler bleibt die Freigabe gesperrt. Prüfe dann die
Startdiagnose und die gespeicherten Einstellungen. Nach einem normalen
Neustart erscheint der Bericht nicht mehr. Ob an einem Anschluss tatsächlich
Spannung anliegt, lässt sich nur am Gerät prüfen.
