# Soil kalibrieren

Öffne die **Übersicht** oder **Sensoren**. Die Soil-Karte zeigt den
Anschluss und die vier Messzonen. Eine passende Kalibrierung aus dem
Sensor wird automatisch verwendet. Prüfe, ob das angezeigte Substrat
zu deinem Einsatz passt.

## Eigene Referenzen aufnehmen

1. Wähle **Jetzt kalibrieren** oder **Kalibrierung ändern**. Benenne das
   Substrat. Stecke alle vier Zonen in das trockene Substrat und warte
   auf ruhige Werte. Wähle **Trockenwert messen**.
2. Befeuchte dasselbe Substrat gleichmäßig und lass überschüssiges Wasser
   ablaufen. Behalte Tiefe und Position bei. Halte den Anschluss trocken.
   Wähle **Nasswert messen**. Lass das Dashboard für beide Messungen geöffnet.
3. Prüfe die vier Referenzpaare und wähle **Kalibrierung übernehmen**.
   **Schließen** verwirft den Entwurf. Du kannst jederzeit neu messen.

Pro Referenz wertet die Oberfläche fünf unterschiedliche, frische
Messzeitpunkte aus. Für jede Zone zählt der Median. Die Differenz
zwischen trocken und nass muss größer sein als die doppelte größere
Streubreite der beiden Messreihen. Das ist eine Plausibilitätsprüfung.
Die Genauigkeit muss mit dem jeweiligen Substrat geprüft werden.
Bei wechselndem CAPDAC müssen beide Messungen im selben Messbereich
wiederholt werden. Die Werte verschiedener Messbereiche werden nicht vermischt.

## Wo die Kalibrierung bleibt

Das Dashboard speichert ein eigenes Profil in diesem Browser für den
jeweiligen Core. Bei eindeutiger Modul-ID gilt es für diese Seriennummer
und das gelesene Ausgangsprofil. Eine geänderte Profilgeneration beendet
die automatische Zuordnung. **Sensorprofil verwenden** entfernt die
eigene Auswahl. Ohne hinterlegtes Sensorprofil führt **Eigene Kalibrierung
entfernen** zur Rohanzeige zurück.

Ist die ID-Seite leer, kann der Core zwei baugleiche Sensoren nicht
unterscheiden. Nach einem erkannten Wechsel, Verbindungsverlust oder
Neuladen bleibt das zuletzt gespeicherte Profil am Anschluss als Vorschlag
erhalten. Wähle es erst nach Prüfung des Sensors und Substrats erneut aus.
Ein schneller, vom Core unbemerkter Tausch zweier unbeschrifteter Module
ist nicht sicher erkennbar. Auf einem anderen Handy oder nach Löschen
der lokalen Websitedaten ist die eigene Auswahl nicht verfügbar.

Das Sensor-EEPROM bleibt unverändert. Bei fehlerhafter ID, unklarer
Zuordnung oder Lesefehler werden nur Rohwerte angezeigt.

## Prozentwerte einordnen

Die relative Feuchte ist je Zone `100 × (pF − trocken) / (nass − trocken)`.
Die Anzeige begrenzt Werte auf 0 bis 100 % und markiert Überschreitungen
der Referenzen. Ein Mittelwert erscheint nur für vier passende Zonen.
Diese Skala gilt für das gewählte Substrat und die Einbausituation.
Sie ist kein validierter volumetrischer Wassergehalt. Die Werte steuern
keine Bewässerung.
