# Tests

All test sources live under `tests/`. The suites have different execution targets;
they are not duplicate folders and are required by the continuous integration workflow.

| Directory | Purpose | Execution |
| --- | --- | --- |
| `controller/` | Current S3 drivers, sensor source/cache behavior, automation, scheduling, safety, persistence, restart handling, backup, history and web acceptance | PC; deterministic Arduino, bus and storage adapters |
| `host/` | Shared/legacy run lifecycle and Wi-Fi onboarding regressions; common adapters also used by controller tests | PC |
| `embedded/test_pump_safety/` | Real legacy pump driver timer cutoff and failure paths | Compile in CI; execute only on a prepared hardware bench |

## Hardware-free checks

Run `python tests/controller/virtual_core.py` to simulate seven physical
quantities and two analog outputs using the Founder application. The
[example session](../docs/virtual-core.md) includes Pause, stale data and
recovery. The controller suite also runs this fixture automatically.
Use `python tools/generate_physical_signals.py --check` to compare the
firmware and dashboard definitions against the gateway contract.

### Dashboard assembly and history load

The [dashboard index](../src/controller/dashboard/index.json) orders the
UTF-8 fragments. List every HTML, CSS and JavaScript file exactly once.
The generator normalizes line endings to LF and adds no separators.
The result is a single page with one inline script. Both HTTP variants
are generated at build time. `tools/preview_web.py` uses the same source.
To try the sensor assistant, generate an offline HTML file from a
synthetic blank status. The preview includes a simulated VL53L0X and
a distance slider. Select **Tankbeispiel öffnen** to prepare a 20 L
example when no calibration exists. Save, then move the slider to 650 mm
to see the low-level warning. Choose the two-sensor preset and select
**Messausfall des VL53L0X simulieren**. The SHT4x on port 3 still supplies
temperature and humidity. Clear the checkbox to restore the distance.
Try `SHT41 port 3` in the sensor guide. The preview uses the local
driver inventory. It has no controller connection or output control.

```sh
mkdir -p .cache/browser
python tests/controller/run_tests.py --blank-output .cache/browser/blank.json
python tools/preview_web.py --blank-status .cache/browser/blank.json --sensor-demo --output .cache/sensor-demo.html
```

Add `--starter-kit` to launch with climate, light and distance. The
[walkthrough](../docs/sensor-commissioning.md) includes a board worksheet.
The browser suite `sensor_plan` constructs a full inventory from the
installed driver catalogue. It checks filtered selections, live values,
undo and the local layout after reload. The `core_layout` suite uses a
second tab to write a newer layout before an edit. The `ui` suite also
covers conflicting updates during restore and Core synchronization.

Omit both sensor options to open the empty test board instead.
Run `python tests/controller/check_web.py` to compare the Python and Node
loaders and check script syntax. Browser comparisons with `--before` or
`--page` accept the index or an archived `page.h` through .569.

The native controller suite includes a history load test. Save its harness
to a new path to repeat this case on a host with the S3 dependencies installed.

```sh
python tests/controller/run_tests.py --save-app-harness .cache/history-app
.cache/history-app --history-stop-latency
```

Each workload warms up once and then sends 21 requests for 64 series of
120 samples. The test checks response bytes and the largest string reserve.
Host timing varies with CPU load. The stop test injects a 200 ms render
delay and keeps a socket blocked. The next request must stop continuous
loads before the 250 ms idle deadline. A separate case verifies timer
cutoff without an intervening stop. Partial writes, two blocked clients,
clock wrap and retry are covered. A simulated 5760-byte TCP window
refills once per 5 ms. A separate peer accepting a byte every 100 ms
must release its slot after one second. Measure real timing, heap and
output behavior separately on the supervised bench.

After building the standard application, check growth with the real
Arduino String implementation from the build directory.

```sh
python tests/controller/check_wstring_growth.py --generated .pio/build/grova_founder_s3/grova_generated/FounderWString.cpp
```

On the pinned SDK the separate `--stock` reproducer exits with status 1.
The unmodified allocator restores a truncated length after a successful
reallocation at 65536 bytes. The Founder build adapts only a generated
source copy. Source changes require reviewing the pinned version.

### Offline checks and local test commands

List controller Python suites without installing test packages. Use the
short names in the output, once per suite. Multiple suites run in the
order requested.

```sh
python tests/controller/run_offline_python.py --list
python tests/controller/run_offline_python.py --suite history_report
python tests/controller/run_offline_python.py --suite history_report --suite cycle_journal -v
```

The report suite uses only the Python standard library. The journal
suite also needs `jsonschema==4.25.1` for its profile import check.
Omit `--suite` to run every offline suite with the
[full Python dependencies](../docs/software-validation.md#offline-controller-python-tests).
The offline runner always skips Mosquitto setup and startup. The
Home Assistant template check belongs to the native controller runner
with `--check-ha-discovery`.

From Founder .285, `--require-no-output-activity` on an offline soak report
requires two or more paused samples with advancing uptime in the same boot,
stable controller configuration and unchanged on-time and start counters on
all seven ports. An on/off pulse occurring between reads can therefore fail
the check even when both observed duty values are zero. The comparison spans
the first through last status sample. Existing recordings without these
counters can still use the sampled-duty check.

From Founder .282, a soak report can qualify history capacity separately
for `live`, `daily`, `weekly` and `monthly` with
`--require-no-history-omissions TIER` (repeatable). It requires at least
one new capture and no increase in the selected omission counter across
the window. Missing tier storage, older firmware or saturated counters
leave the check unqualified. The live-history response still reports
omissions for the latest capture.

From the repository root, after building the S3 target to install ArduinoJson:

```sh
python tests/controller/run_tests.py
python tests/controller/check_operation_stop.py
python tests/host/run_tests.py
python tests/controller/check_web.py
python tests/controller/http_routes_test.py
```

The stop check links the application with the production fan modules
and observes every simulated PWM and output before the first NVS write.
It also restarts after a temporary journal read failure. Both this check
and the standard controller suite run `--pause-recovery`. They save six
NVS snapshots with an old release still present, load each in a fresh
process and require a verified Pause followed by explicit release before
a scheduled light can turn on. A separate case checks the output at the
moment the fallback Pause byte is written.

Run `python tests/controller/check_sanitizers.py` on Linux with G++,
its ASan and UBSan runtimes, Python with jsonschema and the project
ArduinoJson headers. To install just those headers in a fresh checkout,
use `pio pkg install -e grova_founder_s3 --no-save --library bblanchon/ArduinoJson@7.4.2`.
The separate CI job instruments the native controller and its adapters.
It exercises stop requests, storage recovery, equipment plans, journal
readback and history delivery with simulated I/O. Any sanitizer report
fails the run. The firmware build flags stay unchanged.

For [paired HTTPS](../docs/founder-https.md), build the separate
`grova_founder_s3_access` target with disposable credentials. On Linux
install `libsodium-dev libmbedtls-dev libssl-dev libnss3-tools zlib1g-dev`
and the Node and Playwright dependencies below. Use the same Python
environment as the paired build.

```sh
python tests/controller/founder_https_test.py
python tests/controller/check_paired_access.py --browser
python tests/controller/check_paired_network.py
```

Pass a local Chromium executable after `--browser` to use an installed
browser. Omit the option for the native OpenSSL client alone. The extra
test binds a temporary listener to IPv4 loopback, runs the application
with simulated hardware, and installs a disposable issuer only in the
temporary browser home. No Core address or login is needed.

For the VS-008 discovery check install `Jinja2==3.1.6` in the test
environment and add `--check-ha-discovery` to the controller runner.
It renders the generated Home Assistant templates with packets from
the native fan rule and climate tests. All 14 named quantities are
checked for units, expiry and recovery. The MQTT ACL suite checks the optional
subscription on a temporary loopback broker.

The host runners require a C++17 compiler (`g++` by default). For Zig use
`--compiler /path/to/zig --zig`. The JavaScript check requires Node.js and accepts
`--node /path/to/node`. The runners create temporary executables and do not contact
or control a board. Fake Arduino/sensor/storage headers are test adapters, not firmware.
The controller host runner sends every checked-in example from
`profiles/examples` through the production HTTP bindings preview in
the simulated controller. It checks that Pause, stored configuration
and reported output levels remain intact.

The HTTP route test uses the Python standard library. It compares the
[Founder route table](../docs/api.md#current-founder-esp32-s3-api) with the
explicit `server.on` registrations in the Founder application and shared Wi-Fi
module and reports missing, stale and duplicate method/path pairs.
It also verifies that the bench recorder's status, history and snapshot
paths are distinct documented Founder GET routes.

Run `python tests/controller/check_ota_test.py` for the mocked Founder OTA
status checks. It sends no requests to a controller.
Run `python tests/controller/record_soak_test.py` for the bench recorder's
simulated status and offline report tests. This suite uses the Python standard library.
The recorder uses `soak_metrics.py` for field checks and observation
windows and `soak_report.py` for offline summaries and acceptance limits.
Supply one recording per report. An open log can be inspected during the
run, and duration acceptance requires the completed log.
Use `python tools/compare_soak.py BEFORE.jsonl AFTER.jsonl` to compare
two completed paused captures with the same controller, equipment
revision, sampling interval, sensor inventory and workload routes.
The comparison includes each duration and firmware fingerprint and
reports differences in the sampled memory and client-response peaks. The run
summary includes uptime and history capture counters at the start and end.
Use them to distinguish early startup from a warmed history ring. A history
capture peak delta requires every new capture to be identifiable on both sides.
Memory and HTTP metrics include the number of samples with a value on each side. A delta
requires complete coverage of that metric in both captures.
It rejects a capture if the controller ID, firmware fingerprint, slot,
equipment revision or inventory counts change between its samples.
Use `--mqtt-state connected` or `--mqtt-state disconnected` to pin the
reported broker state in every sample of both runs. Older recorder versions
wrote false when the firmware omitted the connection field. Their offline
samples cannot distinguish missing telemetry from a disconnected broker.
For runs with at least ten samples in one boot, `memory_change_bytes` compares
the median of the first five samples with the median of the last five for each
fully observed free-memory or largest-block metric. The signed change is in bytes.
To apply a preselected limit, add `--max-memory-drop-bytes free_heap BYTES`.
Repeat the option for `largest_free_heap_block`, `free_psram` or
`largest_free_psram_block`. The report fails if a requested median drop exceeds
the limit or the metric lacks evidence. A limit of zero allows stable or rising
medians. Use the separate minimum-memory limits for short-lived dips.
The `http_client_failures` section lists observed 503 responses and failed
reads per route. `failures_without_status` includes earlier status errors
without a recorded HTTP code and transport errors where no code was captured.
The controller's own HTTP counter deltas are reported separately.
Use `--report FILE --interim` to check an open log with the usual limits.
The interim check measures coverage through the last complete JSON line
and reports sample health separately as `interim_status_checks_passed`.
Add `--max-interim-age-s SECONDS` to fail an open capture when the last
complete record is too old or has an unusable timestamp. Leave enough
time for the configured interval and a delayed status or workload read.
The report keeps `complete` and `status_checks_passed` false while the
terminal record is missing. A finished record must have a finite elapsed
time, and any terminal sample, failure or discontinuity totals must
match the records in the file. Omit `--interim` when applying
`--min-recorded-duration-s` for acceptance.
Use `--min-controller-uptime-advance-s SECONDS` to require that the
controller uptime advances by the specified duration across a single
boot with valid evidence in every sample. Combine it with cadence and
recorded-duration checks when qualifying a completed workload.
Use `--require-completed-recording` when an automated final report needs
a failing exit status for an unfinished, unhealthy or incomplete workload.
Use `--require-no-timed-cutoffs` to require an unchanged digital timer
expiry count over the samples of a paused workload. From `.247` the
controller reports a zero baseline before the first expiry. The report
rejects absent, decreasing and saturated counters. Electrical measurements
are recorded separately on the bench.
Use `--require-clean-i2c-root-scans` to require continuous evidence of
the same usable mux state, at least one new completed root scan, and
zero new root-scope or probe transport failures. This checks the root
inventory scanner. Use `--require-sensor-source` to qualify readings
from individual sensors.
This checks the recorded requested duration. Use a separate duration
floor to require an independently chosen time. Ctrl+C during a capture
writes an `operator_interrupt` abort record and the recorder exits with 130.
Use `--require-recorded-pause` on recordings that contain output
evidence. This verifies a true Pause flag and numeric zero for each
of the seven uniquely named outputs in every status sample.
Use `--require-zero-analog-setpoints` in recording or report mode to
require numeric 0 V setpoints for both analog outputs. This is controller
telemetry. Use an electrical measurement for the delivered voltage.
Offline reports can enforce a minimum contiguous PSRAM block with
`--min-largest-psram-block-bytes`.
Use `--min-configured-equipment`, `--min-automatic-rules` and
`--min-valid-sensors` with `--report` to verify those minimums across
every sample. `--max-sample-gap-s` includes the beginning and end of
a completed recording.
Use `--max-wall-clock-gap-s` to check the same edges against the
recorder's timezone-aware timestamps. Missing or backward timestamps
fail this independent check.
`--max-workload-route-gap-s` checks the coverage of each history and
snapshot route separately. Give explicit `--history-route` or
`--snapshot-route` options to require particular routes in the report.
Use `--max-http-peak ROUTE METRIC LIMIT` to cap the controller's since-boot
HTTP response peak. Routes are `status`, `history/ROUTE`,
`snapshot/ROUTE` and `preview/ROUTE`. The metrics are `build_us`,
`send_us` and `bytes`.
Repeat the option for different route and metric pairs. Each check needs
counter evidence in every status sample and an observed counter increase.
A last value above its reported maximum invalidates the measurement.
Only a route explicitly marked as untouched with no timing record can
establish an initial zero count.
History and snapshot checks also require a successful recorded read of
the selected route. These limits include peaks reached before recording.
Use `read_ms` with the same option to cap client-observed request time
during recording. That metric requires a valid timing for every read
of the selected route and does not depend on firmware HTTP counters.
Use `read_bytes` to cap the number of bytes received in every status,
history or snapshot response recorded for the selected route.
Use `--require-no-status-send-failures` to qualify a recording from
Founder `.215` or later with complete status transport counters and
zero new incomplete status sends. It complements
`--require-no-http-unavailable`, which checks HTTP 503 responses.
On Founder `.229` or later, use
`--require-no-route-send-failures history/weekly` or the equivalent
snapshot route to require an observed response and zero new send failures.
From Founder `.235`, include shared layouts in a workload with
`--snapshot-route dashboard_layout` and qualify the corresponding
`snapshot/dashboard_layout` counters.
The optional `--snapshot-route sensor_descriptors` measures the sensor
download without keeping its serial numbers. For memory diagnostics,
use `--snapshot-route memory_blocks`.
From Founder `.230`, use the same check for `preview/ROUTE`. Preview
routes are `automation_saved`, `automation_draft`, `profile_bindings`,
`profile_import`, `climate_score`, `restore`, `sensor_redundancy`,
`history_recipe` and `pid`. Exercise the selected preview
separately during the capture. The recorder
qualifies the resulting controller counters. The client-side metrics
apply to status, history and snapshot reads recorded by the tool.
An explicit untouched-route marker supplies the zero starting count
for a route first used during recording. The first attempted send
must then expose its counter. For older logs without a marker for
that route, the check needs a sampled counter before the workload.
Repeat `--require-sensor-source SOURCE` in either mode to require a
valid signal from every selected physical source.
The board ID, ELF, slot and equipment revision pins also work with
`--report` and require matching evidence in every sample.
Use `--max-loop-stage-us STAGE MICROSECONDS` to cap an individual
since-boot loop stage. Repeat the option with a different stage name
to check several limits. Each selected stage must have a typed value
in every status sample. Choose limits for the qualified workload.
Use `--max-history-capture-us` to cap the measured since-boot history
capture time. The report checks timing in every status sample and
requires an observed increase in the capture counter during the run.
Use `--max-window-history-capture-us` for the maximum duration of captures
after the first status sample. It requires one boot, a valid timing row in
every sample, and evidence for each new capture. A skipped count, saturated
counter, inconsistent peak or a run without a new capture leaves it unknown.
Use `--expect-boot-session` in either mode to require the boot ID
from the qualified run.
For a broker bench report, `--max-mqtt-tcp-connect-ms` and
`--max-mqtt-handshake-ms` cap the reported since-boot peaks.
`--min-mqtt-connect-stack-bytes` requires an observed connection worker
stack low-water mark. `--require-mqtt-connected` requires at least one
status sample with an active MQTT session. Select fixture-specific limits
and pin the controller and boot session for comparison. A configured limit
requires a valid measurement, and a connected sample alone establishes
only that a session was active at that sample. Use `--max-mqtt-status-send-us`
and `--max-mqtt-virtual-send-us` to cap each stream's since-boot send peak
on `.201` or later. Each selected limit requires a successful client send
during the sampled interval and complete counter coverage. The peak includes
failed send attempts. These checks do not measure subscriber delivery.
Use `--require-no-mqtt-publish-failures` to require complete counters
and zero new snapshot build failures, oversize skips or send failures
for either stream. Combine it with the send limits to qualify a run
with observed publications.
Use `--require-no-mqtt-transport-failures` to require zero new transport
write failures, receive-budget disconnects and receive-frame disconnects.
Each counter must be valid in every status sample, with at least two
samples and no counter decrease or saturation. Pair the option with
`--require-mqtt-connected-throughout` for the steady-state broker workload.
From Founder `.237`, use `--require-no-mqtt-reconnects` for a
steady-state workload on one session. It requires a connected session
in every sample and a complete, unchanged nonzero session counter.
This catches a reconnect between samples even if both samples are connected.
For a populated broker bench, add `--require-full-mqtt-status` to require
observed status publishes with zero new compact publishes. It requires
the compact counter from Founder `.210` and valid total/compact counters
throughout the recording. Use it with the MQTT send timing and failure
checks when full status delivery is part of the workload.
Run `python tests/controller/actuation_history_test.py` for the offline
actuator history comparison. Download **Live-Verlauf als JSON** from
Founder `.245` or save a live history response with
`curl --fail --create-dirs --output .cache/live-history.json http://BOARD/api/v1/history`
and analyze one output and one exact signal with
`python tools/compare_actuation_history.py .cache/live-history.json --output OUT12_1 --sensor-source SHT4x@ch3/0x44 --quantity climate.temperature_c`.
The result compares medians around the latest observed change. It needs
complete output evidence, steady levels on the other outputs and at least
75% of the nominal sensor captures in each window.

Run `python tests/controller/package_firmware_test.py` for the offline
Founder first-flash package checks. After the Founder application build,
CI also assembles and verifies a real first-flash package under
`.cache/first-flash`.

Install the pinned browser dependency with `npm ci`, then install Chromium with
`npx playwright install chromium`. Run the browser suites through the shared runner:

```sh
mkdir -p .cache/browser
python tests/controller/run_tests.py --blank-output .cache/browser/blank.json --dashboard-gzip .cache/browser/dashboard.html.gz
npm run test:browser -- --blank .cache/browser/blank.json --dashboard-gzip .cache/browser/dashboard.html.gz
```

CI uses two concurrent suites and generates fixtures under `.cache/browser/`.
Local runs default to one suite at a time. Use `--jobs 1` through
`--jobs 4` to fit the machine. Each suite has a 180-second deadline.
After a failure the runner completes the remaining checks, returns a
nonzero exit code and prints the selection for repeating just the failures.
Use `--list` to show the available checks. Repeat `--suite` with a short
name or the listed filename to select several checks.

```sh
npm run test:browser -- --list
npm run test:browser -- --blank .cache/browser/blank.json --jobs 2 --suite diagnostics_ui --suite fan_ui
npm run test:browser -- --blank .cache/browser/blank.json --suite sensor_names --suite sensor_file
npm run test:browser -- --blank .cache/browser/blank.json --suite rule_sources --suite sensor_assistant
npm run test:browser -- --blank .cache/browser/blank.json --suite distance_monitor --suite gateway_units --suite sensor_health
node --test tests/controller/browser_runner_test.cjs
```

The sensor file suite runs the gateway's offline `describe` command
using Python 3 and its standard library. Set `PYTHON` to the interpreter
path if needed. Both sensor checks use mocked status and require no broker.

The transport check additionally requires `--dashboard-gzip` and the
matching headers file generated by the controller tests.

To isolate UI-007, UI-012 and TEST-003, run
`node tests/controller/check_mobile_history.cjs --blank .cache/browser/blank.json`.
It uses Chromium with a 320-pixel viewport and CPU throttling. The
reported durations include a mocked response and two animation frames.
Use a physical phone for the outstanding device acceptance.

With a compiled Founder application, pass
`--ota-application .pio/build/grova_founder_s3/firmware.bin` to the native
runner. Repeat the option for earlier builds with a Founder version
record. The callback reads an in-memory copy with the first 16 bytes
withheld. The test also checks a second copy with no ELF fingerprint.
No firmware is sent.

To isolate the staged-image checks, run the native Wi-Fi test binary
with `--staged` followed by zero or more standalone Founder application
paths. The fixture keeps bytes 0–15 in RAM and reads the remaining
bytes from the simulated slot. The separate `--reinstall` mode checks
each supplied image against an in-memory copy of the installed image.

The native runner saves the gzip response headers next to the body as
`.cache/browser/dashboard.html.gz.headers`. Regenerate the pair together. The loopback
transport test uses them for top-level and embedded browser navigation.
Keep generated fixture files local. See [contributor setup](../CONTRIBUTING.md).

The `controller/check_*_ui.cjs` scripts exercise the embedded HTML with Playwright
and mocked HTTP responses. They require Playwright and a compatible Chromium browser.
For a populated status fixture add `--status-output .cache/browser/status.json`
to the native command above. Check the individual script for its supported
`--blank`, `--status`, `--playwright` and `--browser` options.

## Embedded pump tests

`platformio.ini` sets `test_dir = tests/embedded`. CI only compiles:

```sh
pio test -e grova_core_v1 -f test_pump_safety --without-uploading --without-testing
```

Do not run a bare `pio test` against a connected controller during routine software
verification. Executing this suite uploads test firmware and exercises a pump output.
It requires explicit hardware-test authorization, the correct legacy board and a
disconnected pump/load. It is not the S3 pump acceptance procedure.

## Output authority regressions

The S3 application host suite exercises a scheduled pump with the production app,
equipment and driver code. It checks setup blocking, manual ownership rejection,
immediate Pause cutoff, same-occurrence replay prevention, immediate OTA inhibit
and rejection of the next due pulse while OTA is latched. The Wi-Fi host suite
invokes the registered OTA start callback and checks driver inhibit, fan force-off
and entry into Rest through test adapters. The existing timer test checks cutoff
independently of the application loop.

The Founder PWM port-test fixture runs the production test service and fan
stack with simulated LEDC, clock and tachometer signals. For both fan ports it
checks exclusive test ownership under competing normal requests and verifies
that the test service writes zero at the cooperative ten-second deadline.
With tachometer pulses withheld, it checks the fault boundary, the fan
device's immediate zero write and rejection of another test on the faulted
channel.

## Why retain these tests?

They guard against regressions such as repeated watering after restart, losing a
saved pause, accepting invalid configuration, selecting the wrong sensor or ignoring
an output cutoff. Passing tests do not replace physical sensor, electrical or load tests.

The backup browser suite also holds a status response that started before a
profile save. After the save reply is lost, this older response must leave the
import outcome pending until a new status request returns.

### Fixed-rate digital usage

Save two full Founder .285 or later `/api/v1/status` responses locally while the
same fixed-rate load remains connected. Supply its measured or rated on-state
power in watts, flow in millilitres per second, or both.

```sh
python tools/estimate_digital_usage.py before.json after.json --output OUT12_1 --watts 4 --ml-per-second 0.5
```

Add `--ledger usage.sqlite` to accumulate observed windows across process and
controller restarts. Each input pair must come from a single boot. The ledger
pins the controller, output, equipment ID, profile, revision and firmware.
Repeating an identical window leaves totals unchanged. Overlaps, conflicting
counters and changes of assignment are rejected. The summary counts only
recorded windows. Gaps and downtime add no runtime or starts. The supplied
fixed rates apply to the entire reported total. Use a new file when replacing
the physical load or changing its calibration.

The JSON result separates the commanded runtime and starts from estimated Wh
and mL. Only assigned digital ports qualify. Firmware identity, boot, equipment
revision and assignment must match. Movement of a physical cable, a blocked
pump, changing flow or power, and standby consumption are outside these
estimates. A local diagnostic download omits the board identity and cannot
serve as either input. Run `python tests/controller/digital_usage_test.py`
for the offline regression suite.

### Pin the equipment configuration for a bench run

Use the revision-inclusive `equipment_sha256` from the OTA checker with
`record_soak.py --snapshot-route equipment_configuration --expect-equipment-sha256 HASH`
alongside the regular capture arguments. The recorder hashes the configuration
in each selected equipment export, including its revision, with the same
canonical JSON rules as the OTA checker. The 16 KiB export limit applies.
The JSONL contains only the hash, response status, size and timing.
Offline replay automatically applies the recorded pin. A report-only pin on
an older capture without digest evidence fails. If either capture in a
comparison was pinned, both need the same verified pin. Existing unpinned
runs retain their original workload and comparison criteria.
