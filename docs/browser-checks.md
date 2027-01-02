# Dashboard ohne Controller prüfen

Die Tests verwenden das zusammengesetzte Founder-Dashboard und simulierte
Statusantworten. Eine vorhandene Testdatei aus dem nativen Lauf lässt sich
erneut verwenden. Für einen frischen Lauf im eingerichteten Checkout mit
Node.js 22 oder neuer genügen diese Befehle.

```sh
npm ci
npx playwright install --with-deps chromium firefox webkit
mkdir -p .cache/browser
python tests/controller/run_tests.py --blank-output .cache/browser/blank.json \
  --dashboard-gzip .cache/browser/dashboard.html.gz
npm run test:browser -- --jobs 2 --blank .cache/browser/blank.json \
  --dashboard-gzip .cache/browser/dashboard.html.gz
```

Die vollständige Testsammlung verwendet Chromium. Die CI prüft die
Übersicht zusätzlich mit Firefox und WebKit. Für einen einzelnen
Layouttest ist kein komprimiertes Dashboard erforderlich.

```sh
npm run test:browser -- --blank .cache/browser/blank.json --suite core_layout --engine firefox
npm run test:browser -- --blank .cache/browser/blank.json --suite core_layout --engine webkit
```

## Einstellungen und Übersicht

`access_ui` prüft die Suche auf Deutsch und Englisch, Rollenwechsel,
Tastaturbedienung und den Erhalt ungespeicherter Eingaben. Die Suche
verwendet Abschnittstitel und feste Suchbegriffe. `core_layout` prüft in
allen drei Browsern, dass bei einem neuen Messwert Fokus und Trendgrafik
erhalten bleiben und sich der Zielvergleich aktualisiert.

GitHub Actions erzeugt die Statusdatei und das komprimierte Dashboard
im Job `build`. Parallel zum S3-Build lädt der Job die Chromium Headless
Shell und das offizielle Containerabbild zur installierten Playwright-Version.
Firefox und WebKit laufen darin ohne Netzwerkzugriff mit schreibgeschütztem
Projektverzeichnis. Damit entfällt die Installation ihrer Systempakete auf
dem Runner. Der Job prüft beide Browser auch dann, wenn eine andere
Browser-Suite fehlschlägt. Die Jobs `offline-tools` und `firmware-profiles`
laufen davon unabhängig.

## Sensoren

```sh
npm run test:browser -- --blank .cache/browser/blank.json --suite sensor_assistant --suite distance_monitor
npm run test:browser -- --blank .cache/browser/blank.json --suite sensor_names --suite sensor_file --suite setup_ui
npm run test:browser -- --blank .cache/browser/blank.json --suite sensor_guide --suite sensor_ports
npm run test:browser -- --blank .cache/browser/blank.json --suite sensor_name_backup --suite mqtt_guidance
```

Die Tests prüfen die Treibersuche, die acht I²C-Anschlüsse, die Übertragung
lokaler Namen, die Hinweise zum VL53L0X und die MQTT-Einrichtung in
beiden Sprachen. Für die sieben Dateibeispiele ruft
`sensor_file` lokal das Python-Werkzeug mit `describe` auf. Dafür genügen
Python und die Standardbibliothek. Ein Broker ist nicht erforderlich.

## Kleine Bildschirme

Die Übersicht zeigt bei 600 bis 990 Pixel Breite und höchstens 480 Pixel
Höhe vier Messkarten nebeneinander. Im Hochformat bleiben es bei
kleinen Breiten zwei Spalten. Die Sicherheitsanzeige bleibt sichtbar.
Im Querformat berücksichtigt das Layout seitliche Aussparungen.

Mit vier Beispielmessungen und pausierten Ausgängen prüft der Test in
Deutsch und Englisch die Messkarten, die nächste Aktion und den
Freigabeknopf. Die fünf Navigationsziele und der Knopf müssen jeweils
mindestens 44 × 44 CSS-Pixel groß sein.

| Testfall | Breite × Höhe in CSS-Pixeln |
|---|---|
| Kurzes Hochformat | 320 × 568, 360 × 640 |
| Querformat mit unterer Navigation | 640 × 360, 740 × 360 |
| Querformat mit seitlicher Navigation | 741 × 320, 844 × 390 |

Firefox verwendet schmale Fenster mit Touch-Eingabe. Chromium und WebKit
simulieren zusätzlich den mobilen Viewport. Echte Aussparungen, die
Bedienung am Smartphone und Screenreader bleiben praktische Prüfungen.

## Sprachprüfung

```sh
node --test tests/controller/dashboard_translations_test.cjs tests/controller/browser_runner_test.cjs
npm run test:browser -- --blank .cache/browser/blank.json --suite accessibility_ui
```

Der erste Befehl benötigt nur die installierten Node-Testabhängigkeiten.
Acorn analysiert den Quelltext vor der Ausführung. Dadurch fallen auch
doppelte Einträge auf, die JavaScript beim Laden überschreiben würde.
Die Prüfung erfasst die zwölf Sprachkataloge, ihre Platzhalter und die
statisch erkennbaren Schlüssel in HTML und JavaScript. Der Browser prüft
zusätzlich den Sprachwechsel für direkt im HTML gespeicherte Beschriftungen
von Diagrammen, Zeiträumen und Ereignissen. Für das Ereignisprotokoll
vergleicht er außerdem die getrennten Wörterbücher. Sowohl `VALID` als
auch `OK` erhalten eine deutsche und englische Bezeichnung.
Zusammengesetzte Schlüssel brauchen weiterhin einen Test des jeweiligen
Bedienablaufs.
