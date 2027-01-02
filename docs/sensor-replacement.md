# Einen Sensor wechseln

## Neuer Sensor am gleichen Anschluss

Wenn ein SHT4x oder SCD4x am bisherigen Anschluss eine andere Seriennummer
meldet, hält der Core die Messwerte bis zur Bestätigung zurück.

1. Tippe bei **Neuer Sensor gefunden** auf **Sensor übernehmen**.
   Ist der Hinweis bereits geschlossen, öffne **Sensoren** und tippe
   auf der betreffenden Karte auf **Sensorzuordnung prüfen**.
2. Prüfe Anschluss, Seriennummern und betroffene Regeln. Wähle die
   **Hauptmesswerte** für die Übersicht und tippe auf **Wechsel bestätigen**.
   Läuft der Core noch, fordert er dich vorher zum Pausieren der Ausgänge auf.

Die Bestätigung gilt für alle Messgrößen und bestehenden Regeln an diesem
Anschluss. Du brauchst Konfigurationsrechte. Die Ausgänge bleiben pausiert.
Prüfe die neuen Messwerte, bevor du den Betrieb wieder freigibst.

## Nur die Übersicht ändern

Öffne auf der Sensorkarte **Hauptmesswerte**. Du kannst beispielsweise
Temperatur von einem Sensor und Luftfeuchtigkeit von einem anderen anzeigen.
Unter jeder Auswahl steht, was ohne Häkchen angezeigt wird. Die Auswahl
gilt pro Core in diesem Browser. Regeln und Klimaquellen bleiben gleich.
Weitere Optionen wie die Namensvergabe findest du unter **Einstellungen**
auf der jeweiligen Karte.

## Wechsel an einen anderen Anschluss

Wenn ein Sensor ausfällt oder an einen anderen Anschluss umzieht, kannst
du die vorhandenen Regeln auf eine andere Messquelle umstellen. Der alte
Sensor darf bereits abgezogen sein. Das funktioniert mit eingebauten
Treibern wie dem VL53L0X und mit [eigenen Profilen](sensor-profiles.md).

In der Offline-Demo mit Sensormodulen kannst du den Ablauf ausprobieren.
Wähle unter **Ansicht** die Option **Sensorwechsel · Abluft mit zwei SHT4x**
und tippe auf **Sensor wechseln**. Die simulierte Lüfterregel wechselt
von Anschluss 3 auf Anschluss 0. Der Core wird dabei nicht angesprochen.

### In drei Schritten zum Ersatz

1. **Ersatz anschließen.** Richte bei Bedarf zuerst das neue Profil ein.
   Warte auf einen gültigen Messwert. Versetze den Core in **Pause**.
   Für den Wechsel brauchst du Konfigurationsrechte.
2. **Sensoren → bisheriger Sensor → Einstellungen → Sensor wechseln.** GROVA zeigt dir
   betroffene Geräte, Reservequellen und Verknüpfungen mit Klima und
   virtuellen Sensoren. Wähle den Ersatz und tippe auf **Messung prüfen**.
   Vergleiche die Werte links und rechts vom Pfeil. Ein Strich bedeutet,
   dass vom bisherigen Sensor kein gültiger Wert vorliegt. Prüfe die
   Kalibrierung des Ersatzsensors separat.
3. **Regelwechsel bestätigen und speichern.** Erst diese Bestätigung
   schreibt die aufgeführten Geräteregeln auf den Core. Die Reihenfolge
   der Quellen und die übrigen Einstellungen bleiben erhalten. Kontrolliere
   anschließend die Messwerte und die Zuordnung. Der Core bleibt in Pause,
   bis du den Betrieb ausdrücklich freigibst.

Für **feste Klimaquellen** und **virtuelle Sensoren** öffnest du mit
**Im Editor prüfen** jeweils die betreffende Einstellung. Kontrolliere
die Auswahl und speichere sie dort separat. Gesperrte Eingänge bleiben
unverändert. Prüfe in diesem Fall zunächst die angezeigten abhängigen
Regeln und Verknüpfungen im jeweiligen Editor.

## Wenn kein passender Ersatz erscheint

Öffne **Warum fehlt ein Sensor?** bei der betroffenen Regel oder
Klimaquelle. Wenn keine der anderen erkannten Quellen passt, öffnet
sich die Liste von selbst. Zu jedem ungeeigneten Sensor siehst du den
Grund und den nächsten Schritt. **Sensor ansehen** führt direkt zur
Sensorkarte und schließt den Assistenten ohne Speichern. Ist noch kein
geeigneter Sensor vorhanden, öffne mit **Neuen Sensor einrichten** den
Profilassistenten. Starte den Wechsel danach erneut.

- Der neue Sensor muss alle für die jeweilige Auswahl benötigten
  Messgrößen in derselben Einheit liefern. Ein zweiter Abstandssensor
  mit einem frischen Messwert in Millimetern eignet sich beispielsweise
  für die Abstandsregel. Ein Lichtsensor scheidet aus.
- Bei veralteten Werten warte auf die nächste Messung. GROVA prüft die
  Auswahl bei jedem neuen Status. Eine abgelaufene Messung muss vor
  dem Speichern erneut geprüft werden.
- Dieselbe Quelle kann innerhalb einer Regel mit mehreren Sensoren
  nur einmal vorkommen. Die Reserve muss also ein anderer Sensor sein.
  Bei unterschiedlichen Anforderungen kannst du die Geräte einzeln
  im Geräteeditor prüfen.
- Ein noch ausstehender Seriennummernabgleich am selben Anschluss hat
  einen eigenen Prüfweg. Nutze dafür die angezeigte Bestätigung auf der
  Sensorkarte. Der Wechselassistent bestätigt keine Seriennummer.
- Bei Neustart, Rollenwechsel, Verlust der Verbindung oder zwischenzeitlich
  geänderter Konfiguration öffne den Wechsel erneut. Ein abgelaufener
  Messwert erfordert eine neue Prüfung.

## Ein eigenes Profil entfernen

Unter **Meine Sensoren → Entfernen** siehst du die Verknüpfungen, die
du zuerst ändern musst. Auch eine Reserve und eine im Handbetrieb
gespeicherte Regel können ein Profil weiterhin benötigen. Die
Löschschaltfläche erscheint erst, wenn der Sensor frei ist. Einen
Profilwechsel und das Löschen des alten Profils bestätigst du getrennt.

Die Zuordnung der Messquellen ändert keine Kalibrierdaten, Namen,
persönlichen Vorlagen oder bereits aufgezeichneten Verläufe.
