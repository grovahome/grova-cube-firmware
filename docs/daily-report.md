# GROVA Tagesbericht und Tankauswertung

Unter **Verlauf → GROVA Tagesbericht** findest du **Heute** und **Gestern**.
Der Bericht entsteht automatisch aus den Messungen, die dieses Dashboard
bei geöffneter, sichtbarer Seite empfängt. Die Uhr und die Zeitzone des
Core müssen stimmen. Die erste Auswertung ist nach zwei Messpunkten
möglich. Ein Strich bedeutet, dass dafür noch Werte fehlen.

## Wasserstand in Litern einrichten

1. Den VL53L0X von oben senkrecht auf die Oberfläche richten. Unter
   **Sensoren → VL53L0X → Einstellungen → Einrichten → Abstand und Füllstand** je einen aktuellen
   Messwert für den leeren und den vollen Tank übernehmen. Der Leerwert
   muss größer sein als der Vollwert.
2. Unter **Tankform, Liter und Warnung** die Form wählen und das reale
   Nutzvolumen zwischen leer und voll in Litern eingeben. Die Warnschwelle
   ist optional. Speichern und bei bekanntem Zwischenstand vergleichen.
3. Im Tagesbericht die geschätzte Wasserentnahme und besondere
   Änderungen prüfen. Im selben Einstelldialog siehst du die Entwicklung
   der letzten 24 Stunden, sobald ausreichend Daten vorhanden sind.

Bei **800 mm leer**, **200 mm voll**, **650 mm Messwert** und **20 L**
Nutzvolumen ergeben sich je nach Form unterschiedliche Mengen.

| Tankform | Anzeige | Grundlage für die Warnung |
| --- | --- | --- |
| Quader oder stehender Zylinder | 25 % und 5 L | Füllhöhe |
| Liegender Zylinder | rund 19,55 % und 3,91 L | Füllvolumen |

Beim liegenden Zylinder muss der ganze Innendurchmesser zwischen leer
und voll liegen. GROVA berechnet die Fläche des gefüllten Kreisabschnitts.
Bei unregelmäßiger Form die Standardeinstellung beibehalten und Liter leer
lassen. So bleibt die Füllhöhe nutzbar. Einstellungen ohne Formangabe
funktionieren unverändert. Eine übertragene Tankkalibrierung enthält auch
die gewählte Form. Messreihen bleiben im jeweiligen Browser.

### Wie die Schätzung entsteht

- GROVA vergleicht aufeinanderfolgende Messungen derselben Quelle mit
  identischer Kalibrierung. Für Wasser zählen nur vollständige Intervalle
  im ausgewählten Zeitraum. Bei geänderter Kalibrierung entfällt die
  Hochrechnung für diesen Zeitraum.
- Die Entnahme entspricht der Nettoabnahme je zusammenhängendem Abschnitt.
  Änderungen unter 0,5 Prozentpunkten entfallen. Dadurch erzeugt schwankendes
  Wasser bei unverändertem Anfangs- und Endstand keinen scheinbaren Verbrauch.
- Ab 5 Prozentpunkten Anstieg seit einem Tiefpunkt zählt GROVA eine
  Nachfüllung. Mehrere steigende Werte gehören zur selben Nachfüllung.
  Ein Rückgang um mindestens 10 Prozentpunkte innerhalb eines Intervalls
  gilt als ungewöhnlicher Verlust. Beide Mengen erscheinen getrennt.
- Bei einem Anstieg ab 5 oder einem Rückgang ab 10 Prozentpunkten in
  einem Schritt wartet GROVA auf eine weitere Messung. Bleibt weniger
  als die Hälfte des Sprungs bestehen, wird der Ausreißer verworfen.
  Tropfen, Reflexionen und bewegte Oberflächen können Sprünge verursachen.
- Die Hochrechnung in Litern pro Tag braucht mindestens sechs Stunden
  Messzeit und 75 % Abdeckung zwischen erster und letzter ausgewerteter
  Messung. Die Restdauer ergibt sich aus dem letzten Füllvolumen geteilt
  durch den Tagesverbrauch. Dafür braucht es einen aktuellen Endwert und
  messbare Entnahme. Bei ungewöhnlichen Verlusten oder einem offenen Sprung
  bleibt die Restdauer leer.

Auch Verdunstung oder eine manuelle Entnahme verändern den Tankstand.
Ein ungewöhnlicher Verlust allein belegt kein Leck. Ein kalibrierter
Abstand liefert keinen unabhängigen Überlauf- oder Trockenlaufschutz.
Der Bericht schaltet keine Ausgänge.

## Klima und Strom verstehen

- **Klima im Zielbereich** zeigt die Zeit, in der Temperatur und relative
  Luftfeuchte gleichzeitig innerhalb ihrer Grenzen lagen. Der Prozentwert
  bezieht sich auf die gemeinsam beobachtete Zeit. Er erscheint ab 30 Minuten
  und mindestens 75 % Abdeckung des bisherigen Tages oder des Vortags.
  Für jede Stunde zeigt ein Balken die Anteile im Zielbereich, außerhalb
  und ohne gültige Messungen. Die noch ausstehenden Stunden bleiben leer.
- Der Zielbereich der jeweiligen Quelle im Verlauf hat Vorrang. Danach
  gelten die für diese Quelle unter **Nach Ziel einrichten** gespeicherten
  Grenzen, anschließend eindeutige automatische Regelgrenzen. Widersprechen sich Regeln, hilft
  eine eigene Verlaufsvorgabe. Ohne Vorgabe oder passendes Regelpaar nutzt
  der Bericht das Core-Ziel mit ±2 °C beziehungsweise ±5 Prozentpunkten.
  Die Auswertung bewahrt die zum Messzeitpunkt geltenden Grenzen.
- **Nachts zu feucht** zählt die beobachtete Zeit über der oberen
  Feuchtegrenze zwischen 0 und 6 Uhr sowie zwischen 22 und 24 Uhr
  am gewählten Kalendertag. Die Temperatur darf dafür fehlen.
- **Stromverbrauch** schätzt die Energie für die genannten Ausgänge aus
  der Laufzeit und der hinterlegten Leistung aktiver Wh-Zähler. Einen
  solchen Zähler unter **Verlauf** einrichten und starten. Zurückgesetzte
  Zähler, geänderte Einstellungen und unplausible Laufzeiten unterbrechen
  die Rechnung. Andere Verbraucher bleiben unberücksichtigt.

## Speicher und Datenlücken

Die Seite speichert pro Core und Fünf-Minuten-Fenster höchstens eine
Beobachtung aus dem vorhandenen Statusabruf. Beim Fortschreiben bleiben
bis zu drei Tage im lokalen Browserspeicher erhalten. Bei gesperrtem oder
fehlerhaftem Speicher bleiben neue Werte nur im Tab. Unter **Daten und
Berechnung → Lokale Berichte löschen** lässt sich der lokale Verlauf für
diesen Core entfernen. Die Tankkalibrierung bleibt erhalten.

Fehlende oder veraltete Messwerte, Quellenwechsel, Neustarts, Zeitsprünge
und Abstände über sechs Minuten unterbrechen die Auswertung. Für die
Klimadauer gilt der erste Wert eines gültigen Messpaares bis zum zweiten.
Das Dashboard zeigt die beobachtete Zeit je Kennzahl. Die Tagesgrenzen
folgen der Zeitzone des Core, einschließlich der Zeitumstellung.
Die Offline-Vorschau kennzeichnet simulierte Beispielwerte und lässt
den lokalen Messverlauf unberührt.
