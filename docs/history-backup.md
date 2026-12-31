# RAM measurement history and equipment backup

## Shared dashboard layout

Under **Messwertkarten auswählen**, use **Layout auf dem Core speichern**
to share the current card selection, order, widths and sensor bindings
with another browser. On that browser, select **Layout vom Core laden**.
Local changes and the default-view reset stay local until you save again.
Use **Layout-Sicherung** to download the current browser layout as a
separate JSON file. Select it in another browser, review the preview,
then choose **Layout im Browser übernehmen**. To share the result on
the controller, save it explicitly on the Core.
**Core-Layout zurücksetzen** asks for confirmation and restores the
shared defaults. Use **Layout vom Core laden** to apply those defaults
in the current browser.

Founder .380 reads existing shared layouts without changing storage. The
next explicit save or reset writes the revision and layout with a checksum
in the same NVS record. A failed check makes the shared layout unavailable
and blocks overwriting it. Browser files and the HTTP format are unchanged.
Before a downgrade, export a browser copy. Older firmware cannot read or
replace a checked shared record. Use the local browser copy until you
return to .380 or later.

From .589 the move buttons swap adjacent search results, preserving the
positions of hidden and temporarily disconnected cards. If you edit
the layout while a request for the Core layout is pending, the current
view takes precedence even when browser storage is full.

## Local I²C sensor profile backups

Save the [profile backup](sensor-profiles.md#alle-sensorprofile-sichern-und-wieder-einrichten)
separately from equipment, dashboard and browser name backups. Verify each
sensor and its port before reconnecting dependent rules.

## Measurement history

Opening a series from a dashboard card clears the previous sensor’s
selected point and PID preview. A change to the Core timezone or clock
sync status refreshes time labels and invalidates pending calendar
requests. Weekly and monthly intervals use the current Core calendar.

Use **Messreihe glätten** in the live chart to overlay a trailing median
of three or five measurements on the selected series. The dotted line
resumes after a full window of contiguous valid measurements. The
underlying values remain available in the chart, point inspection and
CSV export.

Founder .317 can return the latest trailing median in the summary response.
Selecting smoothing in History requests the same width from the controller.
The summary shows its latest raw capture alongside the three- or five-capture
median. The filter uses consecutive captures from the retained series. A gap
over 45 seconds or a missing value withholds the median. A stale latest capture
withholds both values. Founder .318 computes the plotted median using earlier
retained captures even when they lie to the left of the visible chart. The
one-minute view can therefore display a five-point median. Point inspection
shows the original reading and the selected median. The setting affects
history presentation only.

Open **Verlauf** and choose **1 h**, **24 h**, **7 Tage** or **30 Tage**.
The first uses GET /api/v1/history. Longer ranges use the existing
five-minute, half-hour and hourly summaries. The selection keeps both
source and signal when switching ranges. Unavailable series are labelled.
The header shows the timestamp of the last valid value or bucket mean
and the extremes of the underlying readings. Live duration spans the
first and last captures. Aggregate coverage counts captured 30-second
samples. Gaps and valid counts identify incomplete data.

The chart
selects a concrete sensor source/measurement or one of the seven physical output
actuation series. It never silently merges same-address sensors on different mux
channels. Invalid/missing measurements are null gaps, not zero values or lines
bridging those gaps. Y axes use one unit per selection; 0..100% bounds apply to
normal percentage series. Offline/failed refreshes are labelled last loaded.

From Founder .500 the live chart accepts the 120-sample, 64-series
response only when every sample has a forward uptime (including wrap),
each source and signal pair is unique and every series has one finite
reading or null per sample. Output readings must identify one of the
seven ports and lie within 0–100%. Malformed refreshes retain the last
valid view with a stale label. The normal response excludes controller
identity. A separately requested identified download checks its response
fields, controller and boot before writing the file. A selected sensor
also needs the requested unit and aligned measurement ages.

Use **+ Vergleich** to choose a second sensor. The same signal and unit
share the axes, with a dashed line for the comparison. Other measurements
use a separate labelled scale on the same time axis. **+ Ausgang einblenden**
plots only recorded output commands or their bucket means at matching
uptimes. A command does not verify physical activity. Short pulses between
captures can be missed. The existing output change analysis is available
under **Analyse** for the live hour.

Open **Details & CSV** for the table, point inspection and downloads.
**Live-Verlauf als CSV** downloads the displayed raw samples for the selected
series. Column headers identify the source, signal and unit. Missing values
and unknown UTC timestamps stay empty. Uptime is relative to controller boot.
For the 24-hour, seven-day and 30-day chart ranges, **Mittelwerte als CSV**
downloads the plotted bucket means for the selected series. Comparison
values align by bucket uptime, and missing values or inconsistent bucket
timestamps produce empty cells.

Open **Ereignisse** to show dotted markers for up to 64 retained controller
events inside the plotted window. Events align by monotonic uptime, even if
the clock was unset or adjusted. The list gives the recorded local time where
available and otherwise shows the offset from the left edge of the chart.
The sequence number matches the entry in the event log and its JSON
export. The open timeline refreshes when a status response contains
new events. Markers reflect the bounded event log and can overlap.

Open **Einzelne Messpunkte** and move the slider by touch or keyboard to
inspect one capture. It shows the timestamp and the recorded value or gap
for each plotted series. It starts at the newest capture.

The fixed RAM ring has 120 captures, at most one per 30 seconds, about one hour.
There is no synthetic backfill. Timestamps retain UTC only when valid; plotting
uses monotonic capture order and handles millis wrap. At most 64 series, including
seven reserved output series, are retained. Series with no valid values left in
the window are pruned using a per-series count updated as captures are
written and overwritten. The omitted series count is visible. Output values are driver
actuation setpoints, not measured voltage/light/flow. Short pump impulses can fall
between captures; the durable watering journal remains the evidence for those runs.

The live history refreshes every 30 s while in use. History is not added to
the frequent status response. Serialization is bounded and writes directly into
a reserved response String, avoiding a full 64x120 ArduinoJson DOM. Automatic
capture makes no flash writes. The ring resets on reboot or OTA. A manual
[USB checkpoint](#manual-sensor-checkpoint) can retain one selected series.

The small chart in a measurement card uses eleven valid, consecutive
captures spanning about five minutes. During the initial capture window
the card shows the count of valid samples for its source.

The live JSON response is limited to 384 KiB and each aggregate response
to 192 KiB. Serialization grows the buffer in bounded steps for unusually
wide numeric values. These are response limits. Runtime heap measurements
under load are tracked separately.

The status API reports the JSON generation duration, HTTP send call duration
and body size by history route. Each has a latest value and a peak since boot.
See [diagnostic fields](api.md#reset-and-memory-diagnostics).

Under **Analyse**, use **Auswertungszeitraum** for a 1-, 5-, 15-, 30- or 60-minute
summary of the selected series. **Kürzerer Zeitraum** under **Details & CSV** independently selects the most recent 1, 5, 15, 30 or 60 minutes ending at the latest retained capture. The chart, event markers and live CSV use that selection.
GROVA displays the mean, minimum, maximum, median, standard deviation,
signed change, change per minute and the number of valid samples. **Linearer
Trend** shows the fitted rate across all valid points in the selected window.
It requires at least three valid points and the same coverage and freshness as
the endpoint change. Incomplete or stale windows show an unavailable trend
with the valid point count. See the
[history summary API](api.md#history-window-summary) for the validity rules.

For the five-minute air temperature window, the analysis can show a
**Schätzung** for five minutes after the last measurement. It requires
consistent recent measurements. Stale data, gaps, abrupt changes and fast
trends can make the estimate unavailable. The estimate is for display only.

Enter both bounds under **Zeit im Zielbereich** and select **Zielbereich
auswerten**. The results show the estimated time inside and outside the range
in the selected window. Time without adjacent measurements is shown separately
as **unbekannt**. Each browser range belongs to its selected series.
From .588 other tabs on the same origin update the analysis when a saved
range changes. Edits to a different series survive a later save. If you
are editing the same range, the page keeps your draft and asks before
replacing a newer value.
**Analysebereich entfernen** removes that saved range. The live chart shades the visible part of
the primary series target band. Targets entirely outside the current scale
are named under the chart. The scale remains based on plotted measurements.

Only adjacent valid captures at most 45 seconds apart contribute to the
inside and outside times. Those durations and the unknown time add up to
the selected window. See the [acceptance checks](software-validation.md#history-aggregate-and-target-range-acceptance).

With no saved browser range, the analysis uses **Warngrenzen aus der Automatik**
when saved rules in sensor-controlled devices provide a matching pair of
minimum and maximum warning limits. Source and measurement must both match
the selected series. Each rule must supply both bounds. Identical pairs may
be shared by multiple rules. Different pairs prompt you to enter your own
range. The automatic range follows the controller configuration when online,
including in Pause. A browser range takes precedence until removed. These
warning limits are used for read-only history analysis.

For a light series, the short-window summary also displays illuminance
exposure in lx·h, alongside observed and unknown time. It requires adjacent
valid measurements for at least half the selected window. Missing intervals
are excluded from the total.

In **Zeit nach Helligkeit**, enter a lux threshold and select **Lichtschwelle
auswerten**. The result lists the durations at or above the threshold, below
it, and without usable data. Clear the field and submit to remove it. Changing
the selected series clears the threshold.

For sensor series, open **Auffällige Einzelwerte**, enter a positive
**Mindestabweichung** in the series unit and select **Einzelwerte prüfen**.
The history reports how many points it could check and shows the most
recent suspect value with its interpolated baseline. Four nearby valid
captures are needed to distinguish an isolated departure from a step or
trend. Stale data and gaps limit the check. The result is a read-only
observation from retained data. It triggers no equipment action or event.
Switching series clears the threshold.

### Manual sensor checkpoint

Founder .461 can keep a copy of one exact sensor series in a numbered
file. Use a prepared, backed-up SPIFFS filesystem on the existing
`spiffs` partition. A blank or unavailable volume cannot accept a save.
The firmware never formats it. Nothing mounts during boot or sampling.
Checkpoints are local and contain controller, boot and sensor identities.
Keep the files private.

In saved Pause with no active output test, use the physical USB console.
Replace the placeholders with a slot from 1 to 8 and the exact source and
signal from live history.

~~~text
history save N SOURCE SIGNAL
history read N
~~~

A save requires at least 64 KiB free and at most half the filesystem in
use. Each slot accepts one file. There is no erase or automatic retry.
An interrupted write can consume a slot. After an uncertain save, read the
slot before deciding whether to use another one. A successful save means
that the file closed and its contents matched on immediate readback.

Each file has a 12-byte versioned header and at most 12 KiB of JSON.
The eight payloads plus headers occupy at most 98,400 bytes before
filesystem overhead. The length and checksum detect accidental damage.
USB read returns the original live export from this Core, including the
original boot, sample ages and gaps. Its `volatile` flag describes the
source ring. Import the JSON with the [SQLite tool](#local-history-retention)
for dated points. No stored sample can populate the live ring or feed
automation. Continuous archival remains a host operation.

## Forecast comparison

### Check a saved forecast offline

Use a five-minute temperature summary, the selected source history from
the same capture, and that history again after the five-minute horizon.
Include controller and boot identity on all three and sample ages on
the histories. Keep those files local.

```sh
python tools/check_temperature_estimate.py summary.json original.json later.json --require-summary-identity --require-fit
```

The checker fits a line against the actual capture times and reports
`replayed_estimate_c`. It allows for the three decimal places in each
exported temperature when checking the forecast, trend and firmware
limits. It also checks any reported minimum, maximum, mean, median,
population standard deviation, change, span and rate over the same
samples. The endpoint difference allows for rounding at both ends.
The comparison to the
later reading still scores the original prediction. Each additional
`--also` triple uses the same checks. Without `--require-fit` older
summaries with no coverage fields remain usable and report null for
the replayed estimate. Both histories must contain a unique origin tick.
The later history must supply exactly one measurement within five seconds
of the target after subtracting the reported sample age. Ambiguous
observations cannot contribute to the error statistics.
Adjacent windows from the same boot can use the same stored capture as
the first window's endpoint and the next window's origin. In that case
the temperature, sample age and recorded wall time must agree, including
whether wall time was available. The check uses the capture tick even
when measurement age places the reading slightly before the target.

### Compare a draft in the browser

In a fixed fan draft with one linear air-temperature rule, choose
**Verlauf** and enable **Fünf-Minuten-Prognose vergleichen**. Leave
conditions and source policies off. This opt-in comparison runs only
inside that simulation. The review journal cannot activate it.

Each point uses up to ten minutes of retained history, including points
before the visible interval. It requires 20 consecutive captures with
known physical ages below 10 s, 25–35 s measurement spacing and values
from −40 to 85 °C. The earlier five-minute linear fit must predict the
current reading within 0.25 °C over a 300 ± 5 s horizon and perform at
least as well as retaining its last observation. Both fits retain the
existing residual and 1.5 °C extrapolation limits. From .490 the
measurement must be within five seconds of the forecast target anchored
to the earlier capture as well as meeting the physical spacing check.

The ordinary controller evaluates the new estimate on a copy of its
state. Only an existing positive demand can increase, by up to five
percentage points. Current and projected limit actions take precedence.
From .537 the comparison also keeps ordinary demand while a measured
or projected crossing is waiting for its configured delay.
Any loss of forecast quality after the first qualified comparison
disables comparison for the rest of that replay. Starting another
simulation evaluates the evidence again. The recorded temperature
cannot show how a different fan demand would affect the plant.

Founder .483 explains why a comparison stopped or never became available.
For a missing or stale reading, check the selected source and wait for
20 consecutive fresh samples. For a timing gap, check measurement spacing
and the five-minute horizon. For a poor fit or a prediction that missed
the measured temperature, keep the ordinary rule and review a later
window. The browser rejects a result that resumes prediction after a gap
or assigns the rollback to a different frame.

## PID preview

Select a sensor and a live interval, then open **Analyse** → **PID-Vorschau** to replay
the last 1–60 minutes ending at the newest retained point. The preview
uses the actual sensor trace as a fixed input. It cannot predict the
response of a plant, tune an actuator or enable a controller.

The first valid point of each segment tracks the chosen initial output.
Later steps use the elapsed measurement time. Proportional action uses
signed error. The filtered derivative uses the measured change to avoid
a kick on a target change. Integration stops at the reachable output
bound, including the rate limit, and can unwind towards the allowed range.
Missing measurements, values outside the supported range, samples older
than 30 seconds, repeated or reversed measurement times and intervals
over 45 seconds break a segment. A gap clears the integrator and filter.
The next valid segment starts from the chosen initial output.

## Climate score

Open **Klimabewertung** under **Analyse**. Choose a recent window
and add up to three distinct climate series. Enter an inclusive target
range in each series' unit and an integer weight from 1 to 100.
**Klimabewertung berechnen** shows the score from 0 to 100 and each
series' coverage, normalized weight, observed time in range as a
percentage, and contribution in points. Editing the analysis clears
the previous result. The selections are used for this browser session.

The [preview](api.md#current-founder-esp32-s3-api) uses the most recent
capture as its window end. It estimates time in range between valid
adjacent captures and excludes data gaps. Every chosen series needs
at least 75% observed coverage. Missing or stale data suppress the
score, and the interface shows the reason. The calculation does not
change equipment configuration or control outputs.

## Daily and weekly history

In **Verlauf**, choose **24 h** for up to 288 five-minute intervals,
**7 Tage** for 336 thirty-minute intervals or **30 Tage** for 720 hourly
intervals. Expand **Details & CSV** for the selected series' mean, minimum,
maximum and valid captures per interval. The current interval is labelled
**Läuft**. The interval table and its full CSV become available after a
successful load and clear when changing the selection or losing connection.

Use the dashboard language selector. Individual chart and event log
language preferences are available under **Einstellungen**. Switching
languages preserves the selection, active point, load time and any offline
notice. Dates use the controller's configured time zone. Axis labels and
point inspection use the selected locale. CSV headers, numeric values and
timestamps keep their original format. Output changes are expressed in
percentage points.

From .502 the same preference covers the live statistical summary,
temperature estimate, target range, outlier review, light threshold
and light reference. Switching languages reuses the current analysis
and keeps edited limits. It preserves the expiry and acknowledgment
of a reference-check hint. Percentage changes, slopes and deviations
use percentage points. Custom calculations and the configuration
editors retain their existing labels.

From .503 an analysis must match the requested source, signal, unit,
window, filter width and thresholds. The reported target durations must
add up to the selected period. Light exposure must account for that
period and split the observed time at the requested threshold. Only
the five-minute temperature window can carry a five-minute estimate.
An inconsistent response clears the analysis and reference-check hint
while the live chart retains its separately validated readings.

Above the table, the selected series shows coverage, mean, minimum and maximum
for the latest completed sliding window. The daily, weekly and monthly views
use 6 hours, 24 hours and 7 days respectively. While the window fills, a counter
shows the completed intervals. Once the window is full, the summary shows how
many captures contributed valid readings. Statistics require at least half
of the expected 30-second readings.

In **Bis zu 7 Tage**, **Gestern** summarizes the last completed local
calendar day for the selected series. Coverage is based on the actual length
of that day. Half-hour segments with inconsistent timestamps or segments
crossing midnight are excluded. Mean, minimum and maximum require at least
half of the expected valid readings. With an unavailable controller clock,
the rolling history can still be read.

**Vorgestern** shows the preceding completed calendar day with its own
data coverage. The change in mean is shown only when both days meet the
minimum coverage. For percentage series, the change is in percentage points.

Select an illuminance series to see **Belichtung aus Messpunkten** in
lux-hours for the two completed days. The estimate uses only valid
30-second captures and requires 75% of the day's expected readings.

The short-window **Lichtschwelle** analysis can show the last sustained
change in measured illuminance. It requires two consecutive readings
on each side of the threshold, at least 5% away, without a capture gap.
The display shows the direction and the readings around the change.

In **Bis zu 30 Tage**, **Letzte Kalenderwoche** summarizes the previous
completed local Monday-to-Monday week. Its coverage includes the full
calendar week, including an hour gained or lost at a daylight-saving
transition. The report uses eligible completed hourly buckets and shows
minimum, maximum and mean once at least half of the expected data is valid.

**Letzter Kalendermonat** shows the last completed local month, the number
of complete hourly intervals still in the ring and how many of those can
be used for the report. The 30-day ring may retain only part of a month.
The valid-sample count is compared with the full calendar month, and
statistics require at least 50% valid sample coverage.

Each tier stores up to 64 series and reads the same 30-second captures.
The API indicates whether all captures in a bucket agree on its calendar
timestamp. Rolling summaries use uptime and retain valid measurements
through clock changes.
The three fixed PSRAM allocations total at most 1384 KiB. The web interface
fetches one series at a time and only while the section is open. All tiers
reset at reboot and require no flash writes. See the
[history API](api.md#daily-and-weekly-history).

Open **Speicherdauer auf dem Core** under **Einstellungen** to limit aggregate storage in saved Pause. The original maximum
is 30 days. A shorter limit drops the longer tiers immediately, including
their CSV selection. Export any needed series first. Increasing the limit
starts empty tiers where memory permits. The dashboard lists available
tiers separately from the saved choice. The live hour and still-enabled
tiers keep their data. A reboot retains the choice and clears the samples.
The separate host archive has its own retention period.

## CSV export

Choose a period and series, then select **Messreihe als CSV herunterladen**.
The browser exports the loaded buckets in chronological order, including the
current partial bucket. The columns are uptime in milliseconds, Unix time in
seconds, total captures, valid captures, minimum, maximum and mean. Values use
the selected series unit and a decimal point. Unknown timestamps and missing
measurements are empty fields. The filename identifies the selected period.

## Equipment backup

GET /api/v1/configuration exports JSON format grova-core-equipment, version 1,
hardware_profile and an equipment configuration using the schema required by its settings (1 through 10).
[Block actions](api.md#block-actions) including their fallback require schema 10.
Device/port assignment,
mode, fan function, plans, sensor rules and device protection settings are included.
WLAN/MQTT credentials, instantaneous output/manual demand, operation intent, time
history, event history and watering/command journals are excluded. Pulse creation
baseline tokens are not transported; the target board establishes safe baselines.
This is a device/rule backup, not a full flash image or hardware calibration dump.

The browser downloads the file to the phone/PC without writing ESP flash. Import
has a file-size/format/hardware preview and device mapping summary; malformed or
superseded asynchronous selections are rejected. The Restore button is explicit
and guarded by the current equipment revision. The request is local-only through
the existing protected control route (restore_equipment); setup/OTA and remote
MQTT control restrictions remain in place. The controller accepts a
16 KiB request. The canonical stored configuration remains bounded to
12 KiB. From Founder .550 the browser downloads compact equipment and
virtual sensor files. To support older indented downloads it reads files
up to 64 KiB and checks the actual compact UTF-8 restore request, including
the command, boot session and both revisions, before enabling the controls.

The backend first dry-validates the complete configuration using the production
profile/voltage/assignment/plan/rule/protection parser, without NVS writes or output
changes. The backup format and hardware profile must match in full. From Founder .336, unknown fields at the file or configuration root fail validation. The existing restore path still ignores a legacy `start_plans` hint and stays paused after a successful restore. Optional firmware and creation-time metadata may be absent. A declared source revision must be an unsigned 32-bit integer. Equipment
identifiers and names containing embedded zero bytes are rejected during
validation. It then durably pauses through the existing operation contract and saves
the configuration. Imported start_plans or operation fields cannot release outputs.
After success, and after reboot, operation stays paused until explicitly resumed.
Configuration write failure retains the previous assignment and Pause; inability
to persist Pause prevents the restore. Stale revision or malformed/unsafe input is
rejected before pausing. Lost acknowledgements are reconciled by revision/status,
never automatic command replay. An explicit restore necessarily writes NVS; normal
plotting, downloads and event recording do not. Durable watering protection remains.

## Virtual climate sensor backup

In **System → Virtuelle Klimasensoren sichern** download the definitions for
this controller. Save that file alongside the existing device and rule backup.
For recovery, restore virtual sensors first and devices and rules second.
The sensor file preserves names, exact physical inputs and stable source keys.
It excludes measurements, output configuration and credentials.

Choosing another sensor's vapor pressure for leaf VPD requires Founder
.549 or later. Such a registry uses backup version 7 and storage version 8.
Earlier firmware cannot read that record. Without these links the next
save writes storage version 7 and exports the existing backup version for
the configured features. Preserve a compatible backup before downgrading.

The version 8 writer always stores at least one named air reference.
Founder .554 rejects a version 8 record with an empty reference table
on load. The same leaf rule could otherwise start using local air.
If this check fails, operation stays paused. Review the sensor backup
before restoring any settings.

The sensor restore validates the file, controller identifier and current
revision before durably pausing. It replaces the named sensor definitions
as one settings record. A definition used by an existing fan rule must keep
its key and input assignments. A failed write leaves the prior definitions
in place and operation paused. A valid backup can also replace an unreadable
sensor settings record.

New definitions have independent random source identities, so reusing a
numeric display ID after a full erase does not bind an older fan rule to the
new sensor. Existing installations retain their earlier keys during migration.
Both backup files are needed to restore a fan rule with a named VPD source
after a full erase. These backups have separate restore steps. Firmware older
than the identity migration cannot read the new sensor record after it is saved.

## Verification

Pure history tests cover sample timing, source isolation, gaps, overwrite/prune,
series cap, restart and millis wrap. Host API tests cover secret-free export,
validation before pause/write, wrong board/voltage/revision, remote denial, paused
restore and fresh-process restart, failed write and RAM-only sampling. Browser
suites check canvas gap handling, source retention, stale/offline/reboot display,
JSON download, detailed file preview, malformed selections, explicit restore,
revision conflicts, failed writes, lost ACK without replay and mobile layout.
No backup is restored on the user's live board during acceptance; new live GET
endpoints and plotting/export are checked read-only. Hardware response still
requires physical sensor/load acceptance.

### Three-scope configuration backup

Run the OTA checker against a paused Founder using its expected board ID
and current equipment revision. The optional archive contains the normal
equipment and named-sensor JSON exports. For a saved shared layout it also
contains the browser-compatible dashboard file. A shared layout that has
never been saved has revision zero in the manifest and no layout file.
Offline verification applies the firmware's 8 KiB limit to the compact saved
layout record, including its version and revision.
Browser-local dashboard preferences stay on the originating browser.

```sh
python tools/check_ota.py http://CONTROLLER --board-id BOARD_ID --revision REVISION --configuration-backup founder-configuration.zip
python tools/configuration_backup.py founder-configuration.zip
```

Capture checks the controller before and after the reads. The manifest pins
the controller, boot session, firmware build, equipment revision, named-sensor
revision and shared layout revision together with three scope digests. The
writer verifies a temporary archive before replacing the destination. Offline
verification reads bounded JSON members and rejects missing, duplicate or
unexpected files, inconsistent revisions and digest mismatches. The hashes
support consistency checks. Keep the archive private if equipment or sensor
labels identify the installation.

Add `--schedule-timezone` to the capture command to include the active
schedule timezone. This creates a version 2 manifest with the zone identifier
and its digest. The capture checks the zone before and after reading the
exports. The default capture retains version 1 for older tools. The current
offline verifier reads versions 1 through 8. With a version 2 backup, the preview
command below compares the archived zone with the current setting and the
target's available choices. To restore a different supported zone, use the
existing timezone selector in System while paused. Include `--schedule-timezone`
in any subsequent status receipt used for comparison with that backup.

Equipment capture and archive verification check the nested fields and list limits for fan ports, devices, plans, intervals, slots, rules, conditions and curves. Each rule needs a nonempty source and signal without ASCII control bytes below 32. The source must fit in 39 UTF-8 bytes. The controller preview then checks the actual assignments, references and operating limits for its hardware.

The archive verifier expects a Founder cube ID with twelve hexadecimal digits. Equipment exports may omit their creation timestamp or use null when the clock is unavailable. A present timestamp must be an unsigned 32-bit integer. When a configuration declares a schema, the verifier accepts firmware schema versions 1 through 8.

Capture and offline verification check the named virtual sensor export against the fields for its format version (1 through 6). Unknown fields in the export, sensor rows or nested options stop the operation. A rejected capture preserves the previous ZIP.

To retain climate targets, add `--climate-targets` to the capture. Archive
format 3 stores the two active values (°C and % RH) and their digest. The
timezone remains optional. Both status reads must report valid target settings
and the same values. The offline archive verifier checks names, ranges and
digest. The preview reports the archived and target values and whether they
match. It leaves the target settings untouched. For an update comparison,
include `--climate-targets` in the later receipt as well.

Add `--climate-inputs` to capture the climate input selection in archive
format 4. Automatic selection records only the mode. Fixed selection also
records the assigned temperature and humidity source IDs, even if a sensor is
currently offline. The target and timezone flags remain independently optional.
The ZIP preview compares the archived selection with the current selection
on the original Core. Add the same flag to the post-update receipt to check
that the assignments survived an update. This comparison does not measure sensor health.

Add `--history-limit` to both receipts on .457 or later to compare the
saved limit. Version 9 archives include `history_limit` and its digest.
They exclude measurements, memory availability and temporary allocation
failures. Capture and preview require a confirmed, consistent setting on
both reads. Review it last in the restore plan since reducing the limit
can discard series. Earlier formats remain available without this option.

Add `--display-geometry` to both receipts to compare the active panel
configuration. This option creates a version 8 manifest. It saves only
`controller`, `rotation` and `offset` under `display_geometry`, with a digest.
The four supported rotations are 0 through 3. Offsets start at 0 and end
at 95 for SSD1317, 127 for SH1107 and 63 for SSD1306 and SSD1312.
The ZIP preview reports differences without applying them. The update
comparison requires the values to match. Capture and preview reject
changes between their two status reads. Firmware can report defaults
when a saved preference is unreadable. The active geometry cannot prove
persistence, physical presence, brightness or the standby page selection.
Earlier formats remain unchanged when the flag is absent.

Add `--hostname-setting` to both receipts to compare the saved OTA hostname
prefix, including the empty factory prefix. Version 7 archives record the
setting for the next boot. A prefix change waiting for restart is visible even
while the active OTA hostname still carries its previous prefix. The option
can be combined with the earlier scopes.

Add `--rtc-setting` to both receipts to include the configured RTC calendar enable flag.
The version 6 archive accepts either boolean value and can include the earlier optional
scopes. Capture and preview require healthy clock settings. Preview compares the saved
flag with the current one, and postflight requires a matching flag. RTC time, read
success and battery status are runtime observations outside this scope.
Founder .377 reads the legacy flag until an explicit save creates the checked
RTC policy. A damaged checked record disables calendar access and requires a
successful explicit save. From Founder .396, invalid clock storage cancels
a pending schedule release. Repair requires a confirmed Pause. Review and
explicitly release the plans after repair. Waiting for time synchronization
alone does not revoke a release. Firmware predating .377 reads the legacy flag or its
original default. Recheck the active RTC setting after a downgrade.

Add `--mqtt-inputs` to both receipts to compare external MQTT sensor assignments
in archive format 5. Each binding contains its ID and signal. Reading quality,
sample values and broker settings are excluded. The preview reports current
and archived assignments, including an empty binding list. The other optional
scopes may be selected independently.

To recover just the saved input bindings from a verified v5 archive, run
`python tools/configuration_backup.py before.zip --mqtt-inputs-only > mqtt-inputs.json`.
Add `--capture-receipt before.json` to match the original capture. In System →
Externe MQTT-Messwerte, select the file and review the old and proposed signal
assignments. Applying it requires Pause and the same Core. A reboot or a changed
binding invalidates the preview. An empty list removes the current bindings.
The same panel can export this scoped file directly.

The archive preview lists MQTT dependencies of equipment and fan rules, including
each ordered reserve. For every referenced ID it shows the required signal, slot,
priority and source order. A null current or archived signal means the binding
is absent. An omitted signal means that scope had no usable evidence. Controller
preview compatibility describes whether the firmware accepts the draft; the
dependency list describes the configured inputs needed for use.

The loopback regression runs the capture, verification and preview CLIs
as separate processes. The simulated source reports Asia/Tokyo. A second
endpoint represents the same Core with UTC and a newer equipment revision.
The test checks the requests received at both endpoints, including the revision
in each read-only preview. Run it with
`python -m unittest discover -s tests/controller -p check_ota_test.py -k timezone_archive_cli`.

Unpack the ZIP locally to use the existing scope-specific restore controls.
Restore named sensors on their originating controller before equipment that
references them. The pump reservations, plan execution ledger, operating
release and WLAN/MQTT settings are outside the three exported scopes.

### Check an OTA transition offline

With saved files, use the actual board ID and the expected destination slot.

```sh
python tools/verify_soak_update.py before.zip after.json firmware.bin --board-id BOARD_ID --expect-slot ota_1 --capture-receipt before.json --require-slot-change
```

Capture and postflight receipts accept up to 16 KiB each, including an
optional UTF-8 byte order mark. This matches the installed receipt limit
in the release selector. An oversized capture stops the configuration
preview before the first controller request.

The optional capture receipt must match the ZIP identity, revisions and
configuration digests. New OTA receipts preserve the observed
`firmware_build_env`. Both saved receipts require the Founder S3 hardware
profile. Older files may omit the build environment. When present, it
must be `grova_founder_s3`, including before release selection.
A supplied `application_sha256` must be a nonzero
64-digit hexadecimal digest even after a restart. Within one boot the
selected file must still match that digest. If either health flag was captured, both `healthy`
and `settings_ok` must be true. A supplied `analog_setpoints_v` object
must identify both outputs and report numeric zeros. Successful optional
checks produce `preflight_health_checked` and `preflight_analog_zero_checked`.
Omitted observations remain absent. A zero setpoint cannot establish the
voltage at a terminal. A recorded preflight chip revision must match the
image-checked postflight observation. Add `--require-chip-revision` to
require both observations when supplying a capture receipt. Older files
may lack them. The ZIP alone contains no running slot. With a capture
receipt, `--require-slot-change` requires a different boot and the other
slot. Use `--require-new-boot` for a restart that may keep the same slot.
Within one boot, a captured `ota_failure_count` must still be present
and cannot decrease. While that count stays unchanged below saturation,
the error phase and any recorded transfer byte counts must also agree.
At saturation a later failure can replace those details. A new boot
starts an independent history. Keep the sender log to identify a
particular interruption.
These are consistency checks on saved evidence and do not establish
current controller state or a workload verdict.

### Check a backup against the controller

With the original JSON receipt from `check_ota.py --configuration-backup`,
run `python tools/configuration_backup.py backup.zip --capture-receipt preflight.json`
to compare the archived Core, boot, firmware, revisions, scope digests and
optional settings offline. The same option on `preview_configuration.py`
checks the capture before its first controller request. The subsequent preview
uses the target's current boot and revisions.

After selecting an equipment or named-sensor file, choose **Gerätesicherung
auf diesem Core prüfen** or **Klimasicherung auf diesem Core prüfen**. The
controller runs its restore validator with the expected revision, including
the current bindings, equipment limits and sensor registry. This check works
during operation. It leaves outputs, settings and the operating mode unchanged.
The separate restore action performs the same validation again before saving.
Starting with Founder .337 the browser clears the check result when it loses
the connection, sees another Core or boot session, or observes a change to
either the equipment or virtual-sensor revision. Run the check again to see
whether the selected backup fits the current configuration.

From Founder .454, reselect the file after a boot, Core or configuration
revision change. The dashboard binds a file to both registry revisions
before reading it and includes those revisions and the boot in the restore
request. The Core rejects stale context before changing the operating mode.

`POST /api/v1/configuration/restore/preview` accepts a JSON object containing
`expected_revision` and the native `backup` object. HTTP 200 includes
`valid: true`, `scope`, `expected_revision` and `boot_session_id`. Invalid
backups and stale revisions return HTTP 400. The request limit is 16 KiB.

A selected dashboard can also be checked using **Layout auf dem Core prüfen**.
The check reads the shared revision and validates the proposed serialized layout
against the 8 KiB storage ceiling. Browser-local import remains available.

From .523, after an equipment or virtual sensor preview fails, the selected
draft stays blocked until a successful check. A retry without a reply
cannot clear the block. If the Core previously provided storage evidence
for this draft, the next response must include it too. The browser still
supports older Cores that only check the document. Replacing the file
starts a separate review. The Core validates actual writes independently.

To check the controller-managed imports directly from a saved ZIP:

```text
python tools/preview_configuration.py founder-configuration.zip http://CONTROLLER
```

The tool verifies the whole archive locally, checks the target board ID, previews
the sensor and equipment files using their **current** revisions, and rechecks
both revisions and the boot session. A zero ELF fingerprint invalidates
the archive before any target request. Both target readings must agree
on any reported firmware version, ELF fingerprint, build environment,
chip revision and running slot. The archive can come from an earlier
firmware version. On .293 a saved dashboard file is also
checked using its current controller revision. A second layout read detects
changes during the checks. An archive marked unset requests no layout change. This also works while the controller is
operating. Each preview sees the currently installed configuration. A successful
report lists the revisions of the scopes checked on the controller. Applying the files remains a separate action.

For equipment or fan rules bound to a named virtual sensor, the ZIP preview
reads the installed sensor definitions and compares source IDs. If a referenced
sensor is missing, the report shows `archive_valid: true`, `compatible: false`
and the missing source ID with its archived name when available. The CLI exits
with status 1. Restore the virtual sensors first, then rerun the ZIP preview
before restoring devices and rules. If the ZIP lacks a referenced definition,
the next step lists the source IDs that need another same-Core sensor backup.
The sensor backup used for recovery must cover all required sources.

For a source present on both sides, the preview also checks its temperature
and humidity inputs and the options used by each rule signal. For example,
a dew point margin uses both the surface input and the referenced sensor.
A changed input blocks the equipment preview and appears under
`changed_virtual_sensors` with the archived name, source ID and signal.
Review those definitions before restoring anything. Renaming a sensor or
changing an unrelated option is allowed. If only the controller has a
definition, the firmware can validate the signal but the ZIP cannot establish
whether its inputs match the original. A report describes only the boot
session and revisions it records. Run the preview again after a restart or
configuration change.

The native equipment-file preview also checks the rules on both fans and
all configured devices. If one rule requests an unavailable quantity and
another references an absent virtual sensor, the preview identifies the
absent sensor first. After restoring the sensor definitions, repeat the
preview to check the quantities against the installed definitions.

### Review a restore in Pause

Run the optional planner against the original Core. Include the capture
receipt when available.

~~~sh
python tools/preview_configuration.py before.zip http://CONTROLLER --capture-receipt before.json --restore-plan
~~~

The planner checks saved Pause, seven zero output duties, both zero analog
setpoints and readable sensor and equipment settings at the beginning and
end. It reads the installed exports and uses the same firmware preview
routes as the ordinary check. It sends no control commands. An older build
that lacks the required status fields can still use the ordinary preview.

If either status includes output usage, the planner also requires complete
unchanged counters for all seven ports and the digital timer. If pump
records appear, their verified journal and budget pairs must agree on
both reads. Missing or changed evidence blocks staging before a file is
created. Look for `restore_plan.idle_counters_unchanged` and
`restore_plan.pump_records_unchanged`. Older builds omitting a group on
both reads receive no confirmation for it. These checks cover only the
preview interval and cannot verify electrical levels.

Read `restore_plan.status` before making any change.

When the proposed settings use MQTT v1 for climate calculations, check
`restore_plan.mqtt_climate_timing`. Each entry in `inputs` identifies
the source, signal and affected named sensors or fixed `climate_inputs`.
MQTT v1 provides whole seconds. Paired calculations require precise sample
times. Select local sources for these calculations. This advisory leaves
the compatibility check and the scope order unchanged.

- `blocked` lists a missing virtual definition, a required signal absent
  from the archived definition or a missing or incompatible MQTT assignment.
  For example, a measured leaf VPD rule requires the measured quantity,
  even if the estimated quantity uses the same source ID. The report pairs
  `missing_virtual_signal` with `required_signal`. Resolve those dependencies
  before restoring. The planner checks archived MQTT assignments when present
  and current assignments otherwise. This includes reserve inputs, fixed
  climate inputs and physical quantities used by named virtual sensors.
  When the ZIP supplies MQTT assignments but omits the climate selection,
  both status checks must confirm the retained selection. The proposed
  assignments must still supply its fixed inputs.
- `review` lists the differing scopes in order. Review only the file or
  setting named in `review_next`. A file can replace an entire registry,
  including entries used only on the target. Keep a current backup. Use the
  existing dashboard controls for the chosen change and rerun the plan.
  To prepare one file for that review, use the optional step below.
- `matches` means the compared values already agree. A newer equipment
  revision, a larger next sensor ID or a newer layout revision alone needs
  no action. A layout marked unset in the archive leaves the current one
  alone. This result says nothing about live sensor quality or permission
  to run equipment.

The CLI exits with code 1 for a blocked plan, an incompatible current
preview or a failed check. For example, a missing installed sensor can
yield a valid review step while equipment preview is still blocked.
Conversely, the firmware can accept the individual drafts while the plan
warns that a replacement would remove a required input. Check both fields.
All steps remain manual. Pause and output reports are snapshots.

### First budget on the target

From .479 the [space check](api.md#restore-preview-storage-evidence)
includes six entries when an equipment restore must initialize the
target's daily pump budget and its presence marker. The archive does
not transfer any runtime allowance. An existing local budget remains
in force. The preview is a lower bound. Recheck storage after each
write and verify the stored settings before release.

### Backup coverage

The optional `check_ota.py --all-backup-scopes` switch reads equipment,
virtual sensors, dashboard layout and all of `--schedule-timezone`,
`--climate-targets`, `--climate-inputs`, `--mqtt-inputs`, `--rtc-setting`,
`--hostname-setting`, `--display-geometry` and `--history-limit`. It
checks status again after the exports. Add `--configuration-backup FILE.zip`
to save the archive. Use individual switches for older sources.

The [handoff and recovery checks](board-bringup.md#board-1-ota-handoff-from-founder-451)
report matched and omitted backup scopes by name. A value that appears
only after reboot has no comparison point. `--require-all-backup-scopes`
requires all eleven comparisons. The separate `--require-local-settings`
check covers the non-restorable records, progress and OLED language.

### Stage a single restore step

~~~sh
python tools/preview_configuration.py before.zip http://CONTROLLER --restore-plan --stage-next step-01.json
~~~

The tool repeats the same-Core preview. It writes a new local file only
for the first unblocked difference. The destination directory must support
hard links. The tool reads the closed temporary file back and compares
its bytes with the reviewed payload before creating the destination.
Existing names, mismatched bytes, failed writes and invalid previews of
that scope stop publication. A blocked or matching plan reports `staged: null`.
Inspect the plan even when the current equipment preview is incompatible.
An earlier sensor assignment may be the next step.

For MQTT assignments, virtual sensors, equipment and layout, use their
existing import controls. These files keep their usual format and import
rules. Verify the Core and wiring again before using a portable file.
For the seven system settings use **Einzelne Systemeinstellung
wiederherstellen** on Founder .459 or later. Compare the values before
confirming. Reducing history retention discards the excluded tiers.
Leave Pause active and repeat the preview with a new filename after every
change or lost reply. No step grants permission to resume operation.

Archives through version 9 exclude credentials, diagnostic logs and
serial-bound display offsets. Keep diagnostic exports separate. Check
offsets against the physical sensors before applying them independently.

### Export selected live series for InfluxDB

Save **Live-Verlauf als JSON** and choose the source and signal to export.
The controller tag identifies this snapshot in a multi-board database.
Repeat `--series` for additional channels.

To include the recorded controller and boot IDs as string fields on every
point, use an identified snapshot and add `--include-identity`.
`--expect-cube-id` and `--expect-boot` can check the input independently
of whether the output includes those IDs. The default exports the chosen
controller label only.

```text
python tools/export_history_influx.py grova-verlauf-live.json founder.lp --controller board1 --series OUT12_1 actuation.percent
```

The local file uses nanosecond timestamps derived from the observed UTC
seconds. Each numeric point includes the original uptime in milliseconds.
The converter counts samples without wall time and missing values at dated
samples. It refuses timestamp collisions and preserves the previous output
file on failure. Room names, display labels and unselected series are omitted.
[InfluxDB line protocol](https://docs.influxdata.com/influxdb/v2/reference/syntax/line-protocol/)

### Pull identified history into SQLite

For a live archive use the board ID as the controller label. Each explicit
pull fetches one identified bulk snapshot (up to 384 KiB), verifies its board,
and imports only the selected series in one transaction. Pass the optional
`--expect-boot` to constrain a bench run to a single boot. Repeating a pull
deduplicates overlapping captures. The host must poll often enough to collect
points before they leave the one-hour RAM history.

```sh
python tools/archive_history.py configure board.sqlite --controller grova-core-001122334455 --days 7
python tools/archive_history.py pull board.sqlite http://cube.local --cube-id grova-core-001122334455 --series OUT12_1 actuation.percent
```

Use `pull --sample-ages` with repeated `--series SOURCE SIGNAL` arguments for up
to 64 distinct sensor series. Each exact series uses one request limited to 24 KiB.
All responses must match the same cube and boot. Each series keeps its own
sample window and ages. Each shared uptime tick must agree on its observed epoch.
When two windows include the preceding or following capture of a shared
tick, they must agree on that neighbour's uptime too. A shifted window
may omit a neighbour at its boundary. A conflicting sequence stops the
pull before any rows expire or enter the archive.
A wall-clock rollback that assigns one epoch to two distinct ticks aborts the
transaction. For identified imports this also checks retained rows from
earlier pulls of other sources or signals in the same controller boot.
Anonymous rows and other boots cannot establish that shared timeline.
A subsequent pull can add
ages to existing points originally imported from bulk history. Unavailable ages
stay null. Example for the Board 1 temperature port:

```sh
python tools/archive_history.py pull board.sqlite http://cube.local --cube-id grova-core-7C4FADB7F060 --sample-ages --series SHT4x@ch2/0x44 climate.temperature_c
```

### Local history retention

```text
python tools/archive_history.py configure board1.sqlite --controller board1 --days 30
python tools/archive_history.py ingest board1.sqlite grova-verlauf-live.json --controller board1 --series OUT12_1 actuation.percent
python tools/archive_history.py prune board1.sqlite
```

The SQLite file retains the controller label and a 1–366 day window across
process restarts. Each import checks the supplied label, selects only the
requested series and prunes against the host's UTC clock. Archived points
include the source, signal, unit, kind, observed epoch, uptime and nullable
numeric value. Undated samples are counted separately. Replaying overlapping
snapshots is idempotent. Conflicts roll back the entire import and its expiry.
The archive stores measurements as SQLite `REAL`. If an incoming JSON
integer would round in that column, the import rolls back. Exactly
representable integers within the live measurement range can be replayed
even when they exceed the signed 64-bit integer range.
Export checks the numeric range of stored measurements, capture timestamps
and sensor ages before publishing the result. Missing measurements still
require a valid capture uptime.
Stored provenance must either contain both valid IDs or have both absent,
as in older anonymous rows. A partial or malformed pair stops a selected
export or an overlapping import, including for a missing sensor value.
A smaller configured window takes effect immediately. Expired rows free pages
for reuse inside the SQLite file. A standalone prune applies expiry during
periods without imports. Each reader and writer checks that the stored retention
is an integer between 1 and 366 days. An invalid setting stops import, prune
and export before any samples change or leave the archive. Use `configure`
with the original controller label and the intended retention to repair it.
Recording and retention use host storage.

#### Inspect a local archive

To compare measurements across days, weeks or journal phases, see
[offline reports](history-reports.md). The examples run without a board.

```sh
python tools/archive_history.py inspect board1.sqlite
```

Use the `series` list to find exact source and signal names before exporting.
Each entry covers one source, signal, kind and unit within the saved
retention window. It gives the first and last UTC capture seconds and
counts measured values, stored gaps, points with recorded identity and
points with a measured age. Zero is a measurement. A missing value is
a stored gap. An absent row contributes to neither count.

`interruptions` counts intervals of at least five minutes without a new
numeric reading and lists the longest interval per series. Use
`inspect board1.sqlite --gap-seconds 120` to change the threshold.
The interval runs from a numeric reading to the next one, including
any intervening nulls or absent rows. A leading or trailing run of
nulls stops at the stored boundaries. The tool never assumes recording
continued beyond the last point. Each board has a separate clock across
boots. Rows without identity share a separate timeline. An interruption
can also reflect a stopped recorder or a clock change.

The command reads formats 1–4 in one SQLite snapshot. It validates every
point and counts expired and future rows separately without removing them.
It prints the archive label and series names. It omits individual values
and per-point controller and boot IDs.

`storage.database_bytes` is the logical database size. `reusable_pages`
counts pages already allocated that SQLite can reuse. `growth_pages`
counts additional pages up to the configured size limit, or is `null`
without a limit. Multiply either count by `page_bytes` for bytes. Check
free disk space and SQLite sidecar files separately.

#### Limit and back up a local archive

To bound the main SQLite file to 16 MiB, run `python tools/archive_history.py configure board1.sqlite --controller board1 --days 30 --max-kib 16384`. The tool saves the limit in archive format 4 and reapplies it under the write lock on every import, prune and configuration change. Older tools that support only formats 1–3 refuse this archive. Omitting the option preserves a saved limit. Passing `0` clears it. A limit smaller than the current file is rejected. A full database rolls back the import and its expiry. Increase the limit or prune expired points before retrying. SQLite journal files and exported files need separate disk space.

Create a standalone history archive from a recording host with
`python tools/archive_history.py backup board1.sqlite board1-snapshot.sqlite`.
Choose a new destination. SQLite copies committed data, including a live WAL.
The tool closes the source, applies its saved retention to the private copy,
compacts free pages and checks SQLite integrity before publishing the file. Backup checks the saved size limit before copying pages and holds that source snapshot through the copy.
The source keeps its current contents. The resulting archive preserves its
format, controller label and configured size limit. It can be opened directly
by the existing export, ingest and prune commands. Provide temporary space
for the copy and compaction on the destination volume.

#### Export a time window

The default format is JSON Lines. All formats read one SQLite snapshot.

```text
python tools/archive_history.py export board1.sqlite --series OUT12_1 actuation.percent --from-epoch 1796491274 --until-epoch 1796491304
```

To open selected series in a spreadsheet, export UTF-8 CSV with a comma
separator and a decimal point. Request more than one series by repeating
`--series`.

```sh
python tools/archive_history.py export board1.sqlite --format csv --output readings.csv \
  --series SHT4x@ch2/0x44 climate.temperature_c --series OUT12_1 actuation.percent
```

One header covers all series. Each row gives the controller label, source,
signal, kind, unit, UTC epoch seconds, uptime in milliseconds, value,
controller ID, boot session ID, sensor age and original sensor tick.
Missing values and unknown optional fields are empty. Zero stays numeric.
Import boot IDs as text to keep leading zeros. Text labels starting with
`=`, `+`, `-` or `@` after optional whitespace receive a leading apostrophe
in CSV. This does not change numeric measurements or the archive.

Use `--output` to replace an existing local export only
after the new file has been written, flushed and closed.
A successful empty selection publishes an empty
file. A process killed before publication can leave a `.grova-export-*`
temporary file in the destination directory. A retry uses a new temporary
file. Standard output remains available for pipes.

Use `--max-bytes 16777216` on `export` to limit the staged file or pipe
buffer to 16 MiB. All formats count UTF-8 bytes including the CSV header
and each LF. A line over budget aborts the entire export, preserving
the previous file and sending no data to a pipe. Zero permits only empty
exports. Omitting this option retains the previous unlimited behavior.
This cap excludes SQLite scratch space, filesystem overhead and any
encoding or newline conversion by the receiving stream.

Add `--cube-id grova-core-7C4FADB7F060` to select points with that recorded controller identity. Add `--boot a00ed3fb7a3bfa4c` to restrict the export to one of its boots. An identity-filtered export produces zero rows for an unknown boot or an archive predating provenance. The archive label alone does not establish provenance.

To share a selection without its original controller label or recorded
board and boot IDs, choose a neutral label for this export.

```sh
python tools/archive_history.py export board1.sqlite --format csv --output readings.csv \
  --controller-alias "Shelf 2" --series SHT4x@ch2/0x44 climate.temperature_c
```

`--controller-alias` replaces the controller label in all three formats.
JSON Lines and Influx omit both identity fields. CSV keeps those columns
empty. The alias must be printable, nonblank and at most 128 UTF-8 bytes.
Selection and validation still use the recorded identities. The archive
stays unchanged. Review source names, sensor identifiers and timestamps
before sharing. They remain visible and may identify a setup.

On 26 December 2026 the native controller simulation restored 120
captures in a fresh process. Importing the same captures twice left
120 points. Inspection of the archive and its backup found 119 readings
and one stored gap. Filtering the backup by board and boot with an alias
preserved all 120 rows in CSV and JSON Lines. Influx produced 119 lines.
All three outputs omitted the original board and boot IDs.

Add `--format influx` to write local InfluxDB line protocol for the same
series, UTC window and saved retention period. Each numeric point uses the
`grova_history` measurement with the snapshot export's controller, source,
signal and unit tags. Timestamps use nanoseconds. By default, recorded
controller and boot IDs appear as string fields on identified points.
Measured ages and original
sample ticks are included when available. Missing values produce no line.
An offline replay of the identified Board 1 SHT4x archive matched all 120
values, timestamps, measurement ages and identities against its JSON Lines export.

On 10 December 2026 a disposable InfluxDB 1.8.10 instance bound to loopback
accepted the same export twice via `/write?db=grova&precision=ns`. Both writes
returned HTTP 204. Querying `SELECT * FROM grova_history ORDER BY time` with
`epoch=ns` returned exactly 120 points. Every timestamp, value, tag, uptime,
sample age, sample tick, controller ID and boot ID matched the SQLite JSON
Lines export for boot `a00ed3fb7a3bfa4c`. This check used the saved archive.

The exporter stages one consistent result before writing to standard output. Results larger than 64 KiB spill to a temporary file on the host. The SQLite read lock is released before delivery, so a slow pipe or disconnected consumer cannot hold up subsequent archive writes. Allow temporary space for the selected export.

Multi-series export scans the selected time window once. SQLite uses a
temporary selection table and sorts matching points by requested series
order and then timestamp. Allow temporary space for that sort as well.
The start is inclusive and the end exclusive. Export enforces the saved
retention window at read time even if no prune has run. An interrupted import
or full database rolls back the complete transaction, including its expiry.
Changing retention and setting the first size ceiling also use one transaction.
A host test stopped the process after it migrated a version 3 archive and
expired an old point. Reopening recovered the original schema, retention
and all 11 points. Retrying the change kept the ten points within retention.

Archive format 3 saves the controller ID and boot session with every new point
from an identified snapshot. By default, JSON Lines exports include both
fields for those points. Importing an overlapping point attributed to another board or boot
aborts the transaction. A previously unidentified point keeps its unknown origin.
Version 1 and 2 archives remain readable and upgrade on the next successful import.
On 8 December Board 1 supplied 120 identified SHT4x temperature points with
measured sensor ages. A second pull recognized all 120 as existing.

### Estimated use of a fixed-rate digital load

Founder .464 also offers **Verbrauch schätzen** in History. Select a
configured switched load. Enter its fixed power in W or, for a pump,
fixed flow in ml/s. Enter the desired warning threshold in Wh or ml.
Use values measured for the actual load. Confirm the start in saved
Pause. No counter is created by simply opening the view.

The warning rule compares the estimate to the threshold. It never
controls a load. Stop and save in Pause before a planned restart.
After reboot the display shows the saved total until the operator
resumes counting. Operation before that confirmation and unsaved time
lost on reset are outside the estimate. A changed equipment revision
invalidates the association. After a physical load replacement, remove
the old counter and enter the new rate even if the wiring label is the
same. The [local API](api.md#fixed-rate-usage-meters) describes the
units, limits and persistence.

For an independent calculation on the host, use the following workflow.

Use two saved status captures from the same boot and an unchanged output assignment.

```sh
python tools/estimate_digital_usage.py before.json after.json --output OUT12_1 --watts 4 --ledger usage.sqlite
```

The ledger sums recorded command durations. `gap_uptime_s` counts uncovered
seconds between the first and last recorded windows within each boot. A later
import can fill a gap. Replaying a window keeps the totals unchanged.
Both status captures must contain unique JSON fields and finite numbers.
The estimator checks the files before opening the ledger. The selected
port must be the only output of a direct digital profile at both ends.
A second output claiming the same slot or another device claiming the
port as its switched supply makes the attribution ambiguous.
The ELF fingerprint must be nonzero. Both ends of a window must agree
on any reported version, hardware profile, build environment, chip
revision, running image and OTA slot. The ledger stores a digest of that
context per boot. It rejects later windows with missing or changed
evidence in that boot, including retries. For an older ledger this check
starts at the first successful import per boot with the updated tool.
Earlier windows cannot be checked retrospectively without their captures.
Before committing an import, the estimator scans all recorded windows in
boot and uptime order. A malformed historical counter, overlap or ambiguous
shared endpoint aborts the import. The one-second uptime tolerance applies
between any two measurements within a boot. It cannot accumulate across
adjacent windows. Gaps still contribute no estimated consumption.
Any positive cumulative on-time needs at least one start since boot.
A short pulse can count as a start before a full millisecond accrues,
and an already active output can gain time without another start.
This consistency check also applies to paused workload comparisons
and OTA or restore evidence containing usage counters.
The report cannot measure downtime between boots or periods before the first
and after the last observation.

### Estimated use of a variable load

For an installed fan or 0–10 V load, supply the rate measured at each command
percentage. Save a JSON curve with `port`, `rate_unit` (`W` or `mL/s`) and
`points` containing increasing `[percent, rate]` pairs. Use the correct load
and board since legacy snapshots identify the port without a controller ID.
Run `python tools/estimate_variable_usage.py grova-verlauf-live.json curve.json`.

The estimate linearly interpolates the command between successive samples,
integrates across every crossed calibration segment and reports Wh or mL.
Two output captures less than 30 seconds apart contradict the firmware's
minimum recording interval. Estimation, calibration and holdout comparison
reject such a history, including across uptime rollover.
Null endpoints, spans over 45 seconds and commands outside the calibrated range
have separate uncovered durations. An entirely uncovered series yields a null
estimate. Short changes between captures cannot be reconstructed from history.
For fixed-rate switched loads, use the command-counter method above.

#### Compare with cumulative meter readings

Pass `--meter meter.json` with an identified snapshot when an independent
meter measured the selected load throughout that capture period. Record both
cumulative readings at the first and last capture. Use Wh with a W curve or
mL with an mL/s curve. For example, this fixture spans an uptime rollover:

```json
{"cube_id":"grova-core-001122AABBCC","boot_session_id":"abababababababab","port":"FAN1","unit":"Wh",
 "start_uptime_ms":4294947296,"end_uptime_ms":40000,"start_reading":10,"end_reading":10.5}
```

The output identifies the measured difference separately. With complete
command and calibration coverage it also reports the signed estimate minus
the measurement in the same unit. Uncovered intervals suppress that difference.
A different board, boot, port, unit or endpoint, or a decreasing meter reading,
fails the comparison. Physical synchronization and load isolation are bench
prerequisites.

#### Review an estimate against a meter

Choose an absolute tolerance in the meter's units (Wh or mL). Use an
independent observation of the installed load. For example:

```sh
python tools/estimate_variable_usage.py history.json curve.json --meter meter.json --review-tolerance 0.05
```

The report shows the measured amount, estimate and signed difference.
With complete coverage, an absolute difference above tolerance produces
a suggestion to check the meter interval, installed load and curve.
The comparison subtracts the cumulative readings as decimal numbers
before converting the interval delta for integration and review. Its
rounding allowance at the boundary depends on the interval amounts
and tolerance. A high lifetime total cannot increase that allowance.
The file reader rejects a meter value if converting the JSON number
would lose supplied digits. Use the instrument's actual resolution.
Incomplete coverage produces a status without a suggestion.

After reviewing the evidence, repeat the command with
`--acknowledge ID`, using the ID from `meter_review`. The resulting report
records the acknowledgement for that Core, boot, port and observation
window. Changed readings, commands, curve or tolerance require a new
review. Save the JSON output to retain the acknowledgement. All input
files are opened for reading and the workflow runs offline.

#### Calibrate a curve from meter observations

For each calibration window, keep the same installed load at one settled
command percentage. Capture the identified live output history and record
the isolated load's cumulative meter readings at its endpoints using the
format above. Select at least two different percentages. Include a zero
command window if the estimate should cover standby consumption.

```sh
python tools/calibrate_variable_usage.py --port FAN1 --unit Wh --window low-history.json low-meter.json --window high-history.json high-meter.json > fan-curve.json
python tools/estimate_variable_usage.py check-history.json fan-curve.json --meter check-meter.json
```

Use a separate observation for the second command. Calibration converts
Wh to W or mL to mL/s and pools repeated observations of a percentage by
total measured consumption divided by total duration. It checks Core,
boot, port, units and endpoints, rejects overlapping windows within a
boot and requires continuous coverage under the estimator's 45-second
gap limit. The output curve is pinned to the Core and port. A change
between samples is invisible in recorded history. Verify the load and
steady operating state during collection and recalibrate after replacement.

For a checked comparison in the same invocation, append
`--holdout check-history.json check-meter.json` to the calibration command.
The resulting JSON has a `curve` object and a separate `holdout` report
with the estimated amount, meter delta and signed difference in Wh or mL.
Its `calibration` section gives the number of training windows, their total
duration and measured amount for each command percentage. The minimum and
maximum window rates show how far repeated observations differed at that
setting. Rates are in W or mL/s.
The tool fits the curve solely from the `--window` inputs. The holdout
must cover the same Core and port, stay within the calibrated range and
have a complete command history. Overlap with any calibration interval in
the same boot is rejected, including across uptime rollover. Adjacent windows
may share an endpoint. Use the physical meter and installed load recorded
for the calibration when interpreting the difference.

### Identify the source of a live snapshot

Founder .296 can include its controller and boot IDs in a fresh live-history
download. Select **Controller- und Neustartkennung ins JSON aufnehmen**, then
download JSON. The browser checks both IDs against its current connection.
The existing cached download stays available with the checkbox cleared.
Direct GET clients can request `/api/v1/history?identity=1`.

The archive import and Influx converter accept `--expect-cube-id` and
`--expect-boot`. These verify the embedded capture before writing. The output
controller tag can still be a local alias. A variable-load calibration curve
may declare `cube_id`; applying that curve requires a matching identified
snapshot. Legacy JSON remains usable without a source pin.

### Exact sensor sample times

On Founder .309 select a sensor series in the live history and choose
**Sensorreihe mit Messalter als JSON**. This downloads the full retained
window for that source and quantity. The existing identity checkbox controls
whether the downloaded file includes the controller and boot IDs.

Direct clients request `GET /api/v1/history?sample_ages=1&source=SHT4x%40ch1%2F0x44&signal=climate.temperature_c`.
Add `identity=1` for an identified response. The series has parallel
`values` and `sample_age_ms` arrays aligned with `samples`. Subtract the age
from the capture uptime modulo 2³² to recover the sensor sample uptime.
A null age denotes unavailable timing, including missing readings. Capture
epochs are recorded at whole-second precision. The exact selection is
limited to 24 KiB and rejects an unknown sensor source/quantity with 404.

Both offline exporters validate optional measured ages before writing.
Influx points keep the observed capture epoch as their timestamp and add
`sample_age_ms` and wrap-safe `sampled_at_ms` fields when available. SQLite
archive version 2 retains the same fields on JSON Lines export. A version 1
archive can still be exported read-only. Its next successful import migrates
the schema in the same transaction as the new points. A later exact-series
import can add timing to an otherwise identical point. Importing a bulk
snapshot preserves previously known ages. Conflicting known ages or values
roll back the entire import.

### Light history with a local photon reference

Select a `light.lux` series and enter simultaneous readings from the
installed lux sensor and a PPFD reference meter under the same spectrum.
The browser stores that pair for the selected controller and source.
Changing or removing the reference in another tab updates open estimates
and the daily report. An unsaved draft stays in the input fields.
Browser-only settings may last just for the current page if storage is blocked.
From Founder .323 the window summary also shows the last measured lux and
its estimated PPFD in µmol/m²/s. For example, a paired reference of 1000 lx
and 25 µmol/m²/s gives 6 µmol/m²/s at a measured 240 lx. A valid zero
indicates darkness. An unavailable last reading suppresses this estimate.
Estimated photon dose in mol/m² is lux-hours × (reference PPFD / reference lux)
× 0.0036. A partial local day shows dose for the valid measurements only.
The completed-day view labels the estimate as DLI only when every expected
sample is valid. Insufficient coverage suppresses the integrated dose. Remove or
remeasure the reference after changing the light spectrum or sensor position.
[Light integral units and conversion](https://yardandgarden.extension.iastate.edu/how-to/how-determine-how-much-supplemental-light-provide-indoor-plants)

### Review an isolated sensor reading

When the operator checks for isolated readings in the live History view, Founder
.314 can suggest checking the selected source against a reference measurement.
The finding must come from a current summary, be less than five minutes before
the latest capture and meet the chosen deviation threshold. The panel identifies
the source and shows the measured departure and threshold in the source unit.
Marking the hint as read dismisses the latest acknowledged finding in this page
session. Switching boards or rebooting gives new findings a separate identity.
Offline, expired and insufficient evidence suppress the hint. Reviewing a finding
does not change calibration, automation or output settings.

### Compare a reading across an output change

In History select a live sensor series, open **Messwerte vor und nach einer
Ausgangsänderung**, and choose a physical port. The panel uses the displayed
live chart range and the latest observed change of at least ten percentage
points on that port. The two medians use two minutes on each side of the
changed capture. Each side needs at least three usable sensor values. Missing
output evidence, gaps over 60 seconds and other output changes in the window
suppress the difference. The result describes an observation in retained RAM
history. Physical cause and effect requires a controlled measurement.

### Temperature reference for the same UTC half-hour

Run `python tools/temperature_baseline.py board.sqlite --cube-id grova-core-001122334455 --source SHT4x@ch2/0x44`
on a format 3 or 4 history archive. Optionally select a historical evaluation time
with `--at-epoch`. The tool reads the preceding seven UTC days at the same
half-hour of day. The current day's data is excluded. The archive's current
retention limit applies even when replaying an earlier evaluation.

Only dated temperature measurements with controller, boot, physical source and
sensor-age evidence count. Capture epochs must be positive whole seconds
and controller uptimes must be whole milliseconds. Both must fit an
unsigned 32-bit counter. Invalid points leave gaps in the reference.
The sensor age places each reading into its original
30-second slot. Each of six five-minute bins needs at least eight distinct
slots. Each slot, bin and qualifying day receives equal weight at its level.
The reference is the mean of at least three qualifying daily blocks. The
report includes their range and a coverage score (qualified days divided by
seven). With insufficient history it returns a null reference and the
individual day counts. The range describes observed variation across days.
The score measures data coverage. Neither is a prediction interval.

#### Replay a weekly response from a controller

Save the JSON returned by `GET /api/v1/history/weekly` with the exact
`source` and `signal=climate.temperature_c`. Pin the same source when
checking it locally.

```sh
python tools/replay_weekly_reference.py week.json --source SHT4x@ch2/0x44
```

The tool checks the current reported interval and its six possible
prior days using the [controller rules](api.md#daily-and-weekly-history). It requires
a clock-confirmed report and a consecutive weekly ring without reported
omissions. A reference may be absent because too few days qualify.
The tool cannot authenticate the board, detect sensor replacement or
reconstruct a historical clock setting from the series alone.

For replay, only completed targets with a consistent timestamp and at
least 48 valid readings are scored. Each reference uses earlier retained
buckets only. The paired results compare both methods on the same targets
with an eligible preceding day. Bias is estimate minus observed mean.
MAE is mean absolute error. Both are in °C. Results use rounded bucket
values and describe this recorded series. The [archive calculation](#temperature-reference-for-the-same-utc-half-hour)
uses a separate, stricter measurement-age and five-minute coverage test.
Weekly JSON cannot supply that evidence for an advice receipt.

#### Evaluate daily temperature references

Each scored block lists the UTC start times of the training blocks that supplied its reference.
The report also compares that reference with carrying forward the preceding day's measured
mean for the same UTC half-hour. Both mean absolute errors in `paired_comparison` use only
days for which the target and both references have sufficient observations.

Add `--evaluate-days 7` to the temperature baseline command to score seven
completed daily blocks at the same UTC half-hour. Use `--at-epoch` to
select the last block, or omit it for the most recently completed half-hour.
Each reference uses only the preceding seven days. The target day's measured
mean must independently pass the same slot and bin coverage requirements.
The report includes both means, signed error (reference minus observation)
and the number of days with paired evidence. Mean bias, mean absolute error
and maximum absolute error are null when no pairs qualify. The maximum
evaluation span is 31 days. The archive's present retention still applies.

On the saved one-day Founder archive from 8 December, the 09:30 UTC target
had all 60 slots but no eligible preceding days, so zero of seven comparisons
could be scored. In a synthetic warming series, two eligible held-out blocks
had errors of −4 °C and −7 °C. A third, incomplete block was excluded.

#### Review a proposed temperature reference

The host can propose a Celsius reference for **retrospective comparison**
of one sensor's mean in the current UTC half-hour. Choose the largest
acceptable spread between prior daily means for that installation. This
example allows 1 °C. The proposal requires five qualifying days out of
seven, including yesterday. A wider spread or missing coverage returns a
reason without a proposal ID. Today's measurements are excluded.

```sh
python tools/review_temperature_reference.py preview --archive board.sqlite --cube-id grova-core-001122334455 --source SHT4x@ch2/0x44 --max-spread-c 1 --reviews reviews.sqlite
```

Review the proposed value, the daily means and their coverage. To accept or
reject it, rerun that command using `accept` or `reject` in place of
`preview` and append `--id` followed by the displayed digest. The tool
recomputes the proposal. A changed evidence summary or expired half-hour
invalidates the old ID. The first explicit decision for the Core, source
and UTC block is final in that journal. Repeating it returns the original
receipt. The journal is created beside the chosen path's temporary staging
directory using a hard link; use a local filesystem supporting hard links.

A later preview reports `already_reviewed` when the proposal ID still
matches the receipt. If new measurements change the proposal or retention
removes its supporting days, `prior_review_differs` shows the current status
and the earlier decision with its original value, time and ID.

History, preview and repeated decisions check the stored proposal ID
against its evidence. They also check the controller, source, UTC block,
decision and review time. A mismatch stops the lookup and preserves
the row. The digest checks proposal consistency. It does not authenticate
the reviewer or protect against deliberate journal replacement.

```sh
python tools/review_temperature_reference.py history --reviews reviews.sqlite --cube-id grova-core-001122334455 --source SHT4x@ch2/0x44
```

For a later comparison, use the accepted receipt's `proposed_value_c` with
the measured mean for that same UTC block. The tool reads the archive
locally and writes decisions only to the separate journal. The controlled
replay proposed 20 °C and the held-out block averaged 20.25 °C. Reference
suitability at an actual installation still requires observation.
