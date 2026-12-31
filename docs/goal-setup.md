# Vom Ziel zur geprüften Belegung

**Übersicht → Nach Ziel einrichten** oder **Geräte → Nach Ziel einrichten**
öffnet den Assistenten. Du kannst direkt mit einem Beispiel starten.

## Temperatur und Wassertank

1. Gib „Ich möchte die Temperatur zwischen 22 und 26 °C halten und meinen
   Wassertank überwachen“ ein. Die Erkennung läuft lokal im Browser.
   Sie versteht Schlüsselwörter und Zahlenbereiche auf Deutsch oder Englisch.
   Für Feuchte eignet sich z. B. „45–65 % Luftfeuchtigkeit“.
2. Prüfe für jede Messgröße Modell, Anschluss und Adresse. Bei mehreren
   passenden Quellen wählst du selbst. Fehlt ein aktueller Messwert,
   kannst du die [Sensorbibliothek](sensor-library.md) unter **Sensoren**
   öffnen, deine Hardware einrichten und erneut beginnen.
3. Wähle beim VL53L0X **Tank einmessen**. Übernimm den Abstand für leer
   und voll. Prüfe Tankform, Nutzvolumen und Warngrenze und speichere die
   Kalibrierung im Dialog. Diese Änderung gilt separat im Browser.
4. **Nur beobachten** lässt die Belegung unverändert. Für die Abluft
   kannst du einen freien PWM-Anschluss wählen. Bei einer passenden
   Gleichstrompumpe steht ein freier Ausgang mit Spannungsangabe zur Wahl.
   Diese Auswahl erfolgt immer von Hand.
5. Mit **Entwurf simulieren** prüfst du die Anforderung für die Anlage
   samt bereits vorhandenen Geräten. Die [Simulation](#digitaler-zwilling)
   bewegt keine Hardware. Zurück im Entwurf kannst du alle Werte ändern.
6. Übernimm die Karten und Hinweise lokal. Bei einem Geräteentwurf musst
   du vorher die Verkabelung, Spannung und Schutzmaßnahmen bestätigen.
   Erst im Geräteeditor speicherst du die Belegung in Pause. Die
   Betriebsfreigabe bleibt ein eigener Schritt.

Die Eingabe von Einzelwerten erzeugt Vorschläge für einen Bereich.
Bei 24 °C sind das 22–26 °C, bei 60 % Luftfeuchte 50–70 %. Insbesondere
bei gemischten Angaben sind die angezeigten Bereiche und Quellen vor
der Übernahme entscheidend. Für freie Regelkombinationen gibt es den
[Bausteineditor](rule-blocks.md).

### Wie die Ausgänge reagieren

Die Abluftanforderung steigt oberhalb der Bereichsmitte mit einer kleinen
Hysterese an und erreicht am oberen Wert 100 %. Grenzwerte und Bedarf
wechseln mit fünf Sekunden Verzögerung. Bei mehreren Regeln gilt der
höchste Bedarf. Fällt eine benötigte Messung aus, beträgt der Vorschlag
0 %. Überprüfe diesen Wert für deine Anlage. Abluft braucht geeignete
Zuluft und kann keine Untertemperatur beheben.

Die Pumpe startet im Handbetrieb mit einem Limit von einer Sekunde je
Impuls und zehn Sekunden am Tag. Die lokale Tankwarnung bietet keinen
Schutz gegen Trockenlauf. Vor dem Betrieb die Schutzmaßnahmen und den
zulässigen Strom für die tatsächliche Last prüfen.

### Hinweise und Bericht

Die Übersicht zeigt Abweichungen für die ausgewählten Quellen und
fehlende Messungen. Neue Ziele ersetzen die bisherige Auswahl pro Core
in diesem Browser. **Hinweise entfernen** lässt die Karten, Kalibrierung
und gespeicherten Geräteeinstellungen bestehen. Die Hinweise erscheinen
bei geöffneter Übersicht. Es gibt keinen externen Benachrichtigungsdienst.

Der [Tagesbericht](daily-report.md) kann die Bereiche der gleichen
Klimamessquelle übernehmen. Ausdrücklich im Verlauf gesetzte Grenzen
haben Vorrang.

## Digitaler Zwilling

Öffne **24 h simulieren** in der Übersicht oder unter Geräte. Ohne
eingerichtete Geräte startet die Beispielanlage. Wähle **Meine Anlage**
für eine lokale Momentaufnahme. Änderungen am Core danach erscheinen
erst beim erneuten Öffnen. **Mein Entwurf** übernimmt beim Start aus
dem Zielassistenten die geplante Belegung.

- Wähle einen normalen Tag, einen Temperatur- oder Feuchteanstieg, einen
  leer laufenden kalibrierten Tank, einen Sensorausfall oder Stromausfall.
  Die Auswahl richtet sich nach den Messquellen. Beim Sensorausfall
  fehlen alle Messgrößen dieser Quelle zwei Stunden lang.
- Bei Stromausfall schalten die virtuellen Ausgänge ab. Nach 15 Minuten
  kehrt die Versorgung zurück. Du kannst den virtuellen Betrieb pausiert
  lassen oder nach weiteren 15 Minuten freigeben.
- Passe Startwerte an, starte die Wiedergabe oder ziehe den Zeitregler.
  Ein Klick auf eine Kurve oder ein Ereignis springt zur betreffenden
  Minute. Die Liste zeigt Gründe für Schaltvorgänge, Alarmwechsel und
  Impulse. Laufzeiten beziehen sich auf den ganzen Modelltag.

### Aussagekraft

Der Modelltag beginnt um Mitternacht im freigegebenen Betrieb. Manuelle
Ausgänge bleiben aus. Temperaturen schwanken sinusförmig um ±2 °C,
Luftfeuchte um ±4 Prozentpunkte. Ein Anstieg führt binnen einer Stunde
zu zusätzlich 9 °C oder 30 Prozentpunkten. Ein simulierter Wasserverlust
endet nach einer Stunde bei der eingemessenen Leermarke.

Ausgänge reagieren auf vorgegebene Messkurven. Eine echte thermische
Rückwirkung hängt von Raum, Pflanzen, Zuluft und Geräten ab. Der Browser
kennt diese Größen nicht. Er schätzt die Anforderungen in Minutenschritten.
Zeitfenster, Intervalle, einfache Bedingungen, Bausteine, Kennlinien und
typische Grenzaktionen sind enthalten. Quellenverbünde und nicht auflösbare
Kalender- oder Verlaufsbedingungen werden als nicht modelliert ausgewiesen.

Die Schätzung berücksichtigt keine bereits verbrauchten Tagesbudgets,
manuellen Eingriffe, echten Sperren oder Lüfterrückmeldungen. Kurze Impulse,
Sperrzeiten und Verzögerungen können in der Zeitrafferdarstellung abweichen.
Vor einer Betriebsfreigabe immer die echte Belegung und die Schutzfunktionen
am Prüfstand kontrollieren.
