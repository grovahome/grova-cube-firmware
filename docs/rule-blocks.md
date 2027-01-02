# Automationen mit Bausteinen

Unter **Geräte** einen Lüfter, eine Leuchte mit geeigneter Ansteuerung oder
einen Schaltausgang auswählen. **Sensorgesteuert** und anschließend
**Regel aus Bausteinen** öffnen. Bei einer gespeicherten Bausteinregel
öffnet sich diese Ansicht bereits mit den bisherigen Werten.

## Beispiel für eine Abluftregel

1. Temperatur am gewünschten Sensor wählen. Den Vergleich auf **>** und
   die Schwelle auf **26 °C** stellen.
2. **+ Bedingung** wählen. Die Luftfeuchtigkeit desselben Sensors oder
   eines anderen Sensors auf **> 70 %** stellen. **UND** auswählen.
3. **Dann** auf 80 %, **Sonst** auf 30 % stellen. Für **Bei Sensorausfall**
   einen zum Gerät und zur Anlage passenden Wert wählen.
4. Zum Test 27 °C und 72 % eingeben. Die Vorschau zeigt **Dann · 80 %**.
   Bei 25 °C zeigt sie **Sonst · 30 %**. Mit **ODER** genügen die 72 %
   Luftfeuchtigkeit für **Dann**. **Live-Werte verwenden** entfernt alle
   Testwerte.
5. Die Zuordnung, Lüfterfunktion und Prozentwerte in der Übersicht prüfen.
   **Entwurf simulieren** berechnet die Anforderung auf dem Controller.
   **Pausiert speichern** übernimmt die Regel in die Gerätekonfiguration.
   Die Freigabe des Betriebs bleibt ein eigener Schritt.

Die Vorschau im Editor arbeitet lokal. Sie schaltet keinen Ausgang und
speichert keine Testwerte. Der Controller verwendet bei der separaten
Simulation in der Übersicht seine eigenen aktuellen Messwerte oder die dort
angegebenen Testwerte. Ein Prozentwert bezeichnet eine Anforderung.
Anlaufschutz, Pause, Eingriffe am Gerät und weitere Sperren können die
tatsächliche Ausgabe ändern.

## Bedingungen und Konflikte

Jede Regel steuert genau einen Ausgang. Bis zu sechs Bausteine lesen jeweils
eine konkrete Sensorquelle und Messgröße. Ziehen am Griff, die Schaltflächen
mit Pfeilen und die Pfeiltasten am fokussierten Griff ändern die Reihenfolge.
Die Schwelle und der Vergleich wandern zusammen mit der Quelle.

**UND** verlangt alle Bedingungen, **ODER** mindestens eine. Fehlt ein
Messwert oder ist er veraltet, hat **Bei Sensorausfall** Vorrang, auch
wenn eine andere Bedingung bei **ODER** bereits zutrifft. Die
Controller-Vergleiche berücksichtigen die übliche Rundungstoleranz.
Für denselben Sensor und dieselbe Messgröße gilt in allen Bausteinen
derselbe Testwert.

Der Editor meldet doppelte Bedingungen, unerreichbare Zweige, gleiche
Aktionen für **Dann** und **Sonst** sowie Werte außerhalb des Messbereichs.
Bei einem VL53L0X sind beispielsweise 30 bis 2000 mm zulässig.
Ein Schaltausgang bietet **Ein** und **Aus**. Für Pumpen und Impulsventile
bleiben die gesonderten Regeln mit Laufzeit und Mindestpause verfügbar.

Für verzögerte Regelung, Hysterese, Kennlinien, Ersatzquellen oder
zusätzliche Zeitbedingungen gibt es **Einzelregeln und Kennlinien**.
Beim Speichern einer Bausteinregel ersetzt diese die vorherigen Regeln
dieses Geräts. **Abbrechen** verwirft den Entwurf.

## Kompatibilität

Gespeicherte Bausteinregeln benötigen Geräteschema 10. Bei vorhandenen
Bausteinregeln gilt das auch für Sicherungen mit Zonen. Vor einem
Firmwarewechsel eine kompatible Sicherung aufbewahren. Ältere Firmware
kann dieses Schema ablehnen und die Freigabe sperren. Normale
Gerätekonfigurationen nutzen weiterhin ihr bisheriges Schema.
Details zu den [API-Feldern und Prüfungen](api.md#block-actions) stehen in
der API-Dokumentation.
