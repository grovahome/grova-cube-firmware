# Software validation

## Founder .596 module memory

2 January 2027 · Standard S3 build. Static RAM is 143,148 bytes, flash
sections occupy 1,879,185 bytes and the application is 1,879,552 bytes.
The page is 1,188,397 bytes, or 360,490 bytes with gzip. The packer
removes standalone JavaScript comments in simple fragments while
preserving newlines. The browser fixtures use the same transformation.

- [Offline codec tests](../tests/controller/module_eeprom_test.cpp) and
  [bus fixtures](../tests/controller/devices_test.cpp) exercise known
  profiles, read length, page addressing, repeat START, duplicate IDs,
  CRC failures, blocked upstream addresses, a damaged secondary slot,
  I/O recovery and isolated ports. The mock rejects EEPROM payload writes.
- [Browser fixtures](../tests/controller/check_sensor_ports.cjs) cover
  the two Soil entry points, profile preference, five distinct sample
  times per reference, measurement range changes, inconsistent pairs,
  late responses, local editing, resets and explicit reselection for a
  blank ID. Tests with valid calibration records are simulated.
- [Storage format](module-eeprom.md) and [guided calibration](soil-calibration.md).
  A profile in browser storage is local. Core backups do not carry it.

All 41 Chromium suites, the targeted WebKit sensor tests, native tests and
resource checks passed. Both boards accepted the .596 application via OTA.
The image, delivered page, settings, pump journals, profiles and idle
counters passed post-boot checks. Both controllers stayed paused.

**Hardware evidence.** On Board 1, twelve observations at distinct sweep
times reported four fresh zones, a blank ID page and two blank headers
on Soil port 1. Climate port 2 also reported a blank ID page and blank
headers. Only the ID and headers were checked on these blank modules.
The dashboard opened the guided calibration without recording a reference.
Board 2 reported no matching module memory. Its three sensor sources
remained available. No module EEPROM was written. Actual substrate
references and automatic use of a populated factory profile still require
bench verification.

## Founder .595 sensors

2 January 2027 · Local standard S3 build. Static RAM is 138,772 bytes
and flash sections occupy 1,878,485 bytes. The application is 1,878,848
bytes. The dashboard is 1,193,966 bytes, or 366,330 bytes with gzip.
The HTTP test response matches the dashboard sources and is embedded
exactly once in the binary. The gzip budget has 2,310 bytes left.
The [quality checks](../tools/check_founder_quality.py) passed. Simulated
load included 32 dashboard transfers and 128 status requests with no extra
retained PSRAM blocks after a cycle. This does not measure ESP32 timing.

- The [native driver fixture](../tests/controller/fdc1004_cases.h)
  exercises simulated FDC1004 registers, the four channel assignments,
  signed conversion, CAPDAC adjustments, median filtering, timing,
  rollover and recovery. [Port tests](../tests/controller/devices_test.cpp)
  cover eight Soil candidates, isolation, rejected identities, stale
  readings and removal alongside existing sensors.
- The [profile fixture](../tests/controller/sensor_profile_devices_test.cpp)
  checks the EEPROM address pair during scans, trials and active sampling.
  A standalone BH1750 remains available.
- The [browser fixture](../tests/controller/check_sensor_ports.cjs) exercises
  the replacement banner, cancellation, permission changes, Pause,
  descriptor validation, selection of individual overview sources,
  local persistence and four Soil zones. It distinguishes zero, missing
  and expired values. All 41 Chromium suites passed. Separate WebKit
  runs passed the responsive layout and sensor port scenarios, including
  the German and English mobile flows. All browser responses were simulated.

**Bench evidence, 2 January 2027.** Both boards accepted .595 via OTA
from .594. The active image matched the build and the served dashboard
matched its compressed and decoded sources. Both retained Pause, equipment
revisions (31 and 5), local settings, sensor profiles and pump journals.
Output counters stayed at zero. No active faults appeared in the checks.

Board 1 detected the FDC1004 on isolated port 1. In two polling runs
(18 and 42 samples spanning 91 seconds overall), every response contained
four valid raw capacitances. The oldest sample was 1,641 ms old. Z01
measured 5.102–5.163 pF, Z02 5.134–5.281 pF, Z03 4.614–4.658 pF and
Z04 3.878–3.908 pF. The overview and sensor cards showed the live data.
The SHT4x on port 2 and SCD41 on port 3 continued to provide valid readings.
Board 2 retained its VEML7700, SCD41 and SHT4x measurements.

Physical zone assignment, CAPDAC response across media, loss and recovery,
the new replacement dialog on real hardware, electrical hot-plug behavior,
EEPROM identity and moisture calibration still require separate validation.
Keep raw Soil values outside automation.

## Founder .594 maintenance

1 January 2027 · Standard Founder S3, unchanged partition table and settings
format. Static RAM remains at 137,252 bytes. Flash sections occupy 1,868,585
bytes. The application is 1,868,944 bytes, up 736 bytes from .593. The
dashboard measures 1,175,609 bytes or 361,364 bytes with gzip.

- [Dashboard controls](../tests/controller/check_access_ui.cjs) reject
  stale start and release clicks even before the expiry timer runs.
  The same test checks boot identity for a positive output test, explicit
  Stop and Pause controls, and the shared voltage button at 0 V.
- [Rule tests](../tests/controller/automation_runtime_cases.h) require
  complete policy, signal, direction and condition names.
  [Output tests](../tests/controller/app_test.cpp) check that a stable
  positive 0–10 V demand skips duplicate PWM and power writes, that
  a stopped power output is reapplied, and that Pause still cuts both.
- [I²C tests](../tests/controller/test.cpp) reject an unqueued multiplexer
  mask even when transmission reports success. In the [BH1750 fixture](../tests/controller/sensor_profile_devices_test.cpp)
  the wizard and regular polling make no extra port selections during
  the first 175 ms of a 180 ms conversion. Both still read 640 lx.
- The [monitor test](../tests/controller/check_system_monitor.cjs) matches
  288 points and the incident samples with 2,152 timestamp reads, down
  from 43,892. It checks the inclusive 12-second tolerance and preserves
  a measured zero separately from missing network timings.

These are software checks. Measure actual shutdown timing, bus activity,
voltage levels and processor load on the bench. The last documented
two-board test remains [.562](founder-562.md).

## Founder .593 configuration and monitoring

31 December 2026 · The standard S3 build uses 137,252 bytes of static
RAM and 1,867,837 bytes of flash. The application is 1,868,208 bytes.
The dashboard measures 1,174,626 bytes, or 360,989 bytes with gzip.
The [resource limits](../tools/check_founder_quality.py) remain unchanged.

- The [monitor fixture](../tests/controller/system_monitor_test.cpp)
  simulates a day without a browser. It checks retention, gaps, incident
  capture and allocation failure. The fixed-size log uses less than 5 KiB
  of PSRAM. The soak recorder accepts `--history-route system`.
- The [startup fixture](../tests/controller/ota_cases.h) exercises 19
  pending-image and invalid-slot scenarios and verifies the persisted
  Pause on the next boot. The [fan integration test](../tests/controller/check_operation_stop.py)
  repeats the nonzero output case with the production fan driver on the
  host. A duty of 1/255 displays as 0% but must block slot confirmation
  and return the simulated PWM pin to zero.
- [Browser checks](../tests/controller/check_equipment_history.cjs) cover
  the simple view, update evidence, conflicting rules, cancellation,
  stale previews, permission changes and restoring a scheduled fan.
  [System backup tests](../tests/controller/check_system_backup.cjs)
  include different Cores, newer virtual sensor IDs, concurrent edits,
  incompatible files, serial mismatches and lost acknowledgements.
- The [offline demo](../tools/preview_web.py) includes simulated examples
  at `#sensorwechsel`, `#verlauf`, `#selbsttest` and `#sicherung`.
  Generate it with `--starter-kit` using the host blank fixture.

Hardware acceptance remains open. Verify actual driver levels and fan
behavior at startup, PSRAM use and stop latency during concurrent HTTP
requests, 24-hour sampling, physical sensor identity and reconnection on
the target Core.

## Founder .592 dashboard and sensors

31 December 2026 · Local standard Founder S3 build and software checks.

| Measurement in bytes | .591 | .592 | CI ceiling |
| --- | ---: | ---: | ---: |
| Flash sections | 2,902,273 | 1,845,377 | 2,097,152 |
| Application file | 2,902,640 | 1,845,744 | 2,097,152 |
| Static RAM | 137,172 | 137,188 | 147,456 |
| Dashboard HTML | 1,081,700 | 1,117,382 | 1,228,800 |
| Dashboard gzip | 317,423 | 341,900 | 368,640 |

- The [quality check](../tools/check_founder_quality.py) reads ELF
  sections and checks the application for exactly one copy of the served
  gzip member and no plain page. Decompression must match the assembled
  dashboard. Each identity reader reserves up to 32 KiB of PSRAM at runtime.
- The [HTTP fixture](../tests/controller/http_delivery_cases.h) paired
  32 identity downloads with 128 status reads, partial writes and retry
  conditions. Maximum modeled wait was 5 ms with 5 ms turns and a 15 ms
  limit. No additional tracked external allocations remained after any
  cycle. Wall-clock host p95 is reported separately. Linux host tests
  use zlib in place of the S3 ROM decoder.
- The [profile store test](../tests/controller/sensor_profile_store_test.cpp)
  reads a saved .591 table containing BH1750, LM75B, MCP9808 and TMP102,
  verifies measurement definitions and calibration, and checks that
  the stored bytes remain unchanged.
  Settings migration and return after failed boot passed against .591
  and the pinned .572 reference.
- Browser tests cover [rule reassignment](../tests/controller/check_sensor_replacement.cjs),
  [template imports](../tests/controller/check_sensor_library.cjs) and
  [monitor history](../tests/controller/check_system_monitor.cjs), including
  stale readings, name conflicts, gaps, restarts and report contents.

Physical checks remain open for ROM decoding, concurrent downloads over
Wi-Fi, free PSRAM and stop latency under load, sensor replacement on a
paused Core and monitor readings across real firmware changes.

## Founder .591 system monitor

31 December 2026 · The standard Founder S3 build uses 137,172 bytes of
static RAM and 2,902,273 bytes of flash. The application file is 2,902,640
bytes. Changes from .590 are +96 bytes of static RAM and +19,168 bytes of
flash. The temperature task requests another 3,072 bytes of stack at
runtime, plus task management overhead. The local dashboard measures
1,081,700 bytes and 317,423 bytes with gzip. The gzip response is present
in the application image and expands to the assembled source.

- [Sampler tests](../tests/controller/system_monitor_test.cpp) exercise
  both cores, zero and full load, counter rollover, sparse sampling,
  failed peripheral setup, missing temperature and stale windows. ELF
  inspection confirms that the sampler and its task-handle lookup are
  in IRAM and both counter arrays are in internal DRAM.
- The [application tests](../tests/controller/app_test.cpp) check
  unavailable and invalid image lengths, one-time metadata lookup,
  OTA boot outcomes and unchanged full and compact MQTT fields.
  Settings upgrade and return after a failed boot passed against
  .590 and the pinned .572 reference.
- [Monitor browser tests](../tests/controller/check_system_monitor.cjs)
  cover the regular status path, viewer and admin roles, German and
  English, memory and timing thresholds, duplicate samples, recovery,
  32-bit wrap and controller identity changes in Chromium, Firefox
  and WebKit. The [offline preview](../tools/preview_web.py) supports
  switching between normal and sustained load without a device.

Software checks only. On the bench, compare each core under known loads,
check chip readings, temperature task stack headroom and the impact on
the timed output cutoff under load. The [dashboard notices](system-monitor.md)
are advisory. Existing hardware acceptance criteria still apply.

## Founder .590 local setup and automation

31 December 2026 · Standard Founder S3 uses 137,076 bytes of static RAM
and 2,883,105 bytes of flash. The application file is 2,883,472 bytes.
Static RAM is unchanged from .589. Flash use increased by 215,928 bytes.
The dashboard served by the native HTTP route is 1,070,246 bytes or
313,902 bytes with gzip. The compressed response matches the application
image and expands to the assembled source.

- [Sensor library tests](../tests/controller/check_sensor_library.cjs)
  cover search, details, local templates, profile import and QR exchange.
- [Goal and simulation tests](../tests/controller/check_studio.cjs)
  exercise unit and range parsing, source selection, an expired reading,
  storage failure, a changed revision, manual pump limits, explicit
  paused save and a full model day. Tests count writes to the simulated
  Core and check missing sensors, outage, restart and virtual release.
- [History layout tests](../tests/controller/check_history_view.cjs)
  keep the closed report next to the heading and check the visible
  chart and touch target on narrow screens in both languages.
- [Daily report tests](../tests/controller/check_daily_report.cjs)
  cover tank geometry, consumption and refill events, climate goals,
  meter estimates and gaps in browser observations.
- [Block editor tests](../tests/controller/check_rule_blocks.cjs) exercise
  editing, simulation and conflicts. The
  [native controller](../tests/controller/automation_runtime_cases.h)
  checks both actions, sensor loss, pause, persistence and restore. Branch
  configurations require schema 10. Legacy equipment remains on the
  lowest compatible schema. Keep a backup for the earlier reader.

Software checks only. The last documented board test remains .562.
Confirm QR capture, tank calibration, fan response, interlocks and a real
power cycle with suitable protected loads before commissioning. Browser
simulations cannot establish the safety or performance of the installation.


## Founder .589 sensor profile backups

31 December 2026 · Standard Founder S3 uses 137,076 bytes of static RAM
and 2,667,177 bytes of flash. The application file is 2,667,536 bytes.
Static RAM is unchanged from .588. Flash use increased by 11,560 bytes.

- [Wizard tests](../tests/controller/check_sensor_profiles.cjs) cover a
  four-profile export and restore, no writes on file selection, independent
  test and save actions, changed revisions, duplicate entries and occupied
  ports. Scan results survive a successful save while there are free slots.
- [Storage tests](../tests/controller/sensor_profile_store_test.cpp) check
  register calibration through restart and descriptor serialization.
  [Device tests](../tests/controller/sensor_profile_devices_test.cpp)
  cover startup under an unrelated address timeout and isolation when a
  real address conflict or multiplexer failure occurs.
- [Layout tests](../tests/controller/check_core_layout.cjs) exercise
  reordering filtered results. [Dashboard tests](../tests/controller/check_ui.cjs)
  check slow responses with unavailable browser storage.
  [History tests](../tests/controller/check_history_ui.cjs) switch series
  from a measurement card and change the clock during a calendar request.

Software checks only. The last documented board test remains .562.
Confirm startup isolation, restored port assignments and real measurement
accuracy on the bench before using restored sensors for automation.

## Founder .588 sensor and history reliability

30 December 2026 · Standard Founder S3 uses 137,076 bytes of static RAM
and 2,655,617 bytes of flash. The application file is 2,655,984 bytes.
Static RAM is unchanged from .587. Flash use increased by 12,136 bytes.

- [Sensor scheduling](../tests/controller/sensor_profile_devices_test.cpp)
  preserves pending measurements and sample ages in unaffected slots.
  A failed built-in probe no longer suppresses the next isolation check
  for an installed profile. The simulated bus covers both a new conflict
  and recovery after it clears.
- [Application checks](../tests/controller/app_test.cpp) corrupt a saved
  table, reject release without writes and recover in confirmed Pause.
  [Update comparisons](../tests/controller/soak_update_test.py) check
  profile revisions and checksums and allow the first legacy upgrade
  without claiming that the old image verified a profile. In a separate
  native check, .587 and .588 read each other’s full four-profile tables
  with identical descriptors and no startup writes.
- [Wizard tests](../tests/controller/check_sensor_profiles.cjs) cover
  keyboard selection, a shared address, profile reuse and the direct
  recovery link. [History tests](../tests/controller/check_history_ui.cjs)
  open two tabs, change ranges and light references, protect drafts and
  exercise blocked browser storage. Exactly simultaneous writes across
  processes cannot be made atomic with browser local storage alone.

These are software checks. The last documented board run remains .562.
Verify port wiring, bus faults, reference readings and profile retention
through a real update on the bench.

## Founder .587 runtime sensor profiles

30 December 2026 · Standard Founder S3 uses 137,076 bytes of static RAM
and 2,643,481 bytes of flash. The application file is 2,643,840 bytes.
Compared with .586 this adds 1,320 bytes of RAM and 52,932 bytes of flash.

- The [protocol tests](../tests/controller/sensor_profile_test.cpp) load
  all four example files, exercise timed conversions, identity checks,
  sign extension, scaling and transport faults on a scripted bus.
- The [device tests](../tests/controller/sensor_profile_devices_test.cpp)
  exercise the production scheduler, same-address modules on separate
  ports, history enumeration, outages, root bus failures, reboot and
  removal. The [storage tests](../tests/controller/sensor_profile_store_test.cpp)
  cover stale changes, test expiry, capacity, corrupted records, uncertain
  commits and confirmed recovery.
- The command harness checks local Pause and boot gates. The
  [browser suite](../tests/controller/check_sensor_profiles.cjs) exercises
  the German and English UI, trial values, imports, dashboard setup,
  stale responses, permissions and the [offline demo](sensor-commissioning.md).

No new board result. Before commissioning, check supply voltage, actual
addresses, measurement accuracy, bus timing and reconnect behaviour with
the intended modules. The last documented board test remains .562.

## Founder .586 custom sensor wizard

30 December 2026 · The standard S3 build uses 135,756 bytes of static RAM
and 2,590,549 bytes of flash. The application file is 2,590,912 bytes.
Flash use increased by 33,104 bytes since .585. Static RAM is unchanged.

- The [wizard test](../tests/controller/check_driver_wizard.cjs) checks
  German and English at 320, 390 and 1,280 pixels. It covers a recognised
  SHT41, removal of a connected sensor, address conflicts, example edits,
  a different boot session and download after review. The wizard sends
  no commands to the controller.
- The [driver kit tests](../tests/controller/new_sensor_test.py) compare
  the dashboard and terminal patches byte for byte across all seven
  physical measurements. The generated template must match the current
  source files and catalogues.
- The [offline preview test](../tests/controller/check_sensor_assistant.cjs)
  opens the example from `#eigener-sensor` with the simulated starter kit.

[Try the example](sensor-commissioning.md#eigenen-sensor-ausprobieren) ·
A draft still needs the chip protocol and hardware validation.
The last documented board test remains .562.

## Founder .585 reading selection and local layouts

30 December 2026 · The standard S3 build uses 135,756 bytes of static RAM
and 2,557,445 bytes of flash. The application file is 2,557,808 bytes.
Flash use increased by 9,328 bytes since .584. Static RAM is unchanged.

- The [sensor plan test](../tests/controller/check_sensor_plan.cjs) checks
  live values, filtering by chip, port and measurement, selection across
  refreshes, and undo with an existing layout. Hidden selections require
  review. The simulated inventory includes 144 readings on eight ports.
- The [layout test](../tests/controller/check_core_layout.cjs) writes from
  another tab before pinning, reordering or resetting. The
  [dashboard test](../tests/controller/check_ui.cjs) covers changes while
  reviewing a backup or fetching the shared layout revision. These tests
  exercise a second write completed before the first tab saves.
- The [distance test](../tests/controller/check_distance_monitor.cjs)
  checks field-specific errors and their removal after correction or loss
  of the sensor. The [driver tests](../tests/controller/new_sensor_test.py)
  cover the guided setup, cancellation and refusal to overwrite files.

[Offline walkthrough](sensor-commissioning.md) · There is no new hardware
result. The last documented board test remains .562.

## Founder .584 multi-sensor setup

30 December 2026 · The standard Founder S3 build uses 135,756 bytes of static
RAM and 2,548,117 bytes of flash. The application file is 2,548,480 bytes.
Static RAM is unchanged from .583. Flash use increased by 22,288 bytes.

- The [setup test](../tests/controller/check_sensor_plan.cjs) uses the
  production dashboard and simulated responses. It checks multi-sensor
  selection, source reordering, stale readings during confirmation, a
  pending replacement, a reboot, role changes and competing browser tabs.
  No device command is expected. A shared address uses the driver with the
  most readings for the full inventory. The standard catalogue supplied
  72 devices and 144 readings over eight ports. All 144 selected cards
  persisted across a reload.
- A Chromium comparison against .583 rendered the same inventory with 0,
  3 and 24 pinned measurements. After five warm-ups, 32 updates with the
  editor closed and three pins called `physicalCardLabel` three times per
  update, down from 144. Before first open, the selection container had
  zero descendants, down from 1,222. Opening it produced the same 151 rows
  and source choices in both versions. These counts describe browser work.
- Sensor cards and setup share eligibility checks. A matching chip at
  another port prompts a wiring check. No rule or source is reassigned.

[Trial and bench worksheet](sensor-commissioning.md) · The last board run
remains .562. Bus timing, real output states, heap headroom and sensor
accuracy still require a physical setup.

## Founder .583 sensor settings and overview

29 December 2026 · Hardware-free validation. PlatformIO reports
135,756 bytes of static RAM and 2,525,829 bytes of flash for the standard
Founder S3 application. The application file is 2,526,192 bytes.

- Browser fixtures check that a pinned and an automatic card for the same
  reading share one history link. Switching the automatic source to another
  port restores both cards, even when their numeric values are identical.
- The guide combines a local name, model, measurement, address and port.
  Two identical chips on different ports remain separate results. The
  command-line catalogue also includes locally added drivers.
- Browser transfer tests use separate sender and receiver storage. The
  receiver checks the Core identity, exact source, live reading, sensor
  bounds and selected entries. Tests cover duplicate keys, a changed
  MQTT measurement, another tab saving a newer configuration, stale
  samples and a pending sensor replacement. The original name-only
  format remains readable.
- The offline example fills an empty calibration form. Only Save changes
  storage. Simulated distance loss hides the estimate and leaves climate
  readings available. Restoring the sample restores the estimate.

The last board test remains .562. Real sensor placement, bus recovery,
memory reserves under load and physical protection still require bench work.

## Founder .582 live sensor selection

29 December 2026 · Hardware-free checks. The standard ESP32-S3 build
uses 135,756 bytes of static RAM and 2,519,109 bytes of flash. The
application file contains 2,519,472 bytes. Compared with .581, static
RAM is unchanged and flash use increases by 8,272 bytes.

- Driver lookup checks the chip, port and address against current status.
  Browser fixtures cover two Bosch models sharing one address, multiple
  identical local names, addresses `0x08` and `0x0A`, a 28-character
  model name and a role change during setup.
- Browser checks let one reading expire before the next poll. The overview,
  physical ports, gateway settings and sensor assistant use the reported
  sample age plus elapsed browser time. They retain fresh neighbours and
  pending inputs. This does not measure transport latency.
- The local distance monitor checks the low-level threshold at and
  around the boundary. An empty distance of 800 mm, full distance of
  200 mm and a usable volume of 12.5 L give 6.25 L at 500 mm in a tank
  of constant cross-section. Expired readings and out-of-range samples
  cannot supply a volume estimate. No actuator receives a command.
- The driver kit stages the generated test header separately from installed
  drivers. Its test profile chooses an unoccupied address starting at
  `0x08`. A catalogue check cannot establish actual bus availability.

The last physical run remains .562. Confirm sensor placement, real
accuracy and independent overflow and dry-run protection at the bench.

## Founder .581 sensor setup and capacity

29 December 2026 · Hardware-free checks on the Founder development branch.
PlatformIO reports **135,756 bytes of static RAM** and 2,510,837 bytes of
flash for the standard S3 application. The verified application file is
2,511,200 bytes. Compared with .580 this saves 2,912 bytes of static RAM
and uses 15,120 additional bytes of flash.

- The 81 sensor slots now occupy 7,776 bytes in the S3 ELF, down from
  10,692. Each slot shares one tick between mutually exclusive protocols
  and keeps the sample time separately. The [source ID buffer](../src/controller/sensor_source.h)
  follows the longest registered name. Stored references still use 40 bytes.
- The [inventory test](../tests/controller/full_inventory.cpp) exercises all
  eight mux ports. The stock 72 devices and 144 readings require 37,639
  bytes on `/api/v1/signals`. The isolated [TestLux profile](sensor-driver-kit.md)
  with 80 devices and 152 readings requires 39,903 bytes. That leaves
  9,249 bytes in the 48 KiB response budget. These are serialized sizes.
- With eight SHT4x and eight VL53L0X fixtures, desktop Chromium created
  27 elements per overview update, down from 58 in .580. The comparison
  counts calls to `document.createElement` over 32 refreshes after five
  warm-ups. Browser checks cover keyboard focus, trend canvas reuse,
  role changes, stale readings and local card selection.
- Run `python tests/controller/virtual_core.py --check` to replay the
  [19-step scenario](virtual-core.md). The simulation injects samples
  after acquisition. Real bus timing, sensor accuracy, electrical outputs
  and runtime heap margin still need board measurements. The latest
  documented physical run remains .562.

## Founder .580 control and sensor regressions

28 December 2026 · Software checkpoint on the Founder development branch.
The standard ESP32-S3 application uses 138,668 bytes of static RAM and
2,495,717 bytes of flash according to PlatformIO. The generated application
file is 2,496,080 bytes. Runtime heap headroom still requires a board test.

- [Control scenarios](../tests/controller/automation_runtime_cases.h) cover
  a missing reading during Pause, recovery delays, achievable quorums and
  changes to the pump window. The interval comparison covers 129,600
  combinations of date, anchor, period and time of day.
- [Sensor tests](../tests/controller/devices_test.cpp) use simulated I²C
  responses. A local comparison with the Adafruit BME280 implementation
  used one calibration set and 321,516 synthetic input combinations. Largest
  differences were below 0.014 °C, 0.004 hPa and 0.008 percentage points RH.
- In a desktop Chromium simulation with 16 sensors, 32 overview updates
  after warm-up created 58 elements per update, down from 338 in .579.
  The hidden list contributed zero, down from 280. These counts describe
  the fixture and browser. ESP32 timing requires board measurements.
- The [replay tests](../tests/controller/record_soak_test.py) cover absent,
  contradictory and complete measurement evidence. Old recordings without
  evidence cannot certify a successful sensor series read.

Before physical acceptance, retest actual PWM and 0–10 V recovery in Pause,
verify Bosch startup and reconnection alongside other mux clients, and
measure worst-case loop time and free heap under load. The last documented
board run remains .562.

## Founder .579 sensor setup and measurements

28 December 2026 · Local builds, browser tests and simulated sensors.
The last documented physical firmware remains .562.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 139052 | 2491632 |
| `grova_founder_s3_access` | 137720 | 2591984 |
| `grova_founder_s3_signed` | 139240 | 2605776 |

All three applications contained the same 221,076-byte gzip dashboard.
The standard first-flash package matched the verified application.
The standard and signed-receiver versions were `founder-dev.20261228.579`.
The verifier rejected the private HTTPS lab image for distribution.
The temporary lab builds and credentials were removed.

The native suite and 875 Python tests passed. The [virtual Core](virtual-core.md)
ran the actual Founder application with simulated time, measurements,
storage and outputs. A missing distance reading dropped the simulated
light demand from 75% to 0%. A new 325 mm sample restored it to 25%.
The native configuration check covered both VL53L0X boundaries, an
invalid target, invalid limits, curve inputs and the broader MQTT range.
The [gateway tests](../tests/controller/mqtt_acl_test.py) covered explicit
conversions and incompatible units on a loopback broker.

The .579 host executable exchanged 14 synthetic settings snapshots with
each of .572, .577 and .578 in both directions. All 16 read cases per
direction and three failed boots per pair passed. These checks cover
bound sensors, automatic devices, fans, backups, interrupted restores,
plans and manual journals. The .572 reference came from the pinned
commit in the [settings comparison](founder-settings.md#automated-comparison-with-founder-572).

All 30 Chromium suites passed, including delivery of the compiled dashboard.
The layout checks also passed in Firefox and WebKit. The separate paired
HTTPS check covered concurrent sessions and mobile command permissions.
The [sensor setup suite](../tests/controller/check_sensor_assistant.cjs)
exercised the German and English interface, existing and new devices,
review without saving, source loss, replacement holds and a role change.
It also loaded generated preview HTML in an offline Chromium context and
checked that an 800–200 mm calibration displayed 50% at 500 mm and 75%
at 350 mm. The preview exercises the browser UI with simulated data.

Real optical range, electrical compatibility, physical port mapping,
replacement of serial-numbered modules and output behaviour during
sensor loss still need bench verification.

## Founder .578 sensor discovery and diagnostics

28 December 2026 · Simulated hardware, browser fixtures and local builds.
The last documented physical firmware remains .562.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 139052 | 2443136 |
| `grova_founder_s3_access` | 137720 | 2543456 |
| `grova_founder_s3_signed` | 139240 | 2557280 |

PlatformIO Core 6.1.19 built all three targets. Static RAM use stayed
unchanged from .577. All three applications contained the same 210,051-byte
gzip dashboard. The standard first-flash package matched the verified
application. The standard and signed-receiver versions were
`founder-dev.20261228.578`. The verifier excluded the private HTTPS lab
build. Temporary lab images and credentials were removed.

The [native device checks](../tests/controller/devices_test.cpp) compared
each advertised signal against exact source validation and rejected a
truncated descriptor. A separate local capture fed the native driver
list and simulated devices into the compiled dashboard. It grouped
11 model and address combinations into eight models. Searching for
`0x29` found the VL53L0X. The port grid distinguished 384 mm on port 6
from 648 mm on port 7. Selecting the second port focused the right card
without sending any control commands.

The native suite and 868 Python tests passed. The .578 host executable
loaded .577 sensor bindings, automation, fan, backup and restart fixtures.
Plan and journal fixtures passed in both directions. Three simulated failed
boots returned to the previous reader. The local paired test covered
simultaneous HTTPS sessions and control permissions in mobile Chromium.

All 25 Chromium suites passed. Firefox and WebKit also passed the
overview layout checks. The [sensor guide](../tests/controller/check_sensor_guide.cjs) and
[port overview](../tests/controller/check_sensor_ports.cjs) checks cover
shared addresses, blocked sensors, changed sessions, stale status and
keyboard navigation. The [name transfer test](../tests/controller/check_sensor_name_backup.cjs)
uses separate browser contexts and checks explicit replacement, concurrent
changes, storage failures and invalid files. The [MQTT checks](../tests/controller/check_mqtt_guidance.cjs)
cover a valid zero, disconnected broker, invalid clock, expired data,
reassigned inputs and preservation of an unsaved draft.

Check physical port numbering, real ranging targets, electrical compatibility
and gateway recovery on the board before relying on these readings. The
driver guide cannot determine a third-party module's wiring or voltage.

## Founder .577 sensor setup

28 December 2026 · Local builds, simulated sensors and loopback tests.
The last documented board measurement remains on .562.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 139052 | 2417264 |
| `grova_founder_s3_access` | 137720 | 2517600 |
| `grova_founder_s3_signed` | 139240 | 2531424 |

PlatformIO Core 6.1.19 built all three environments with unchanged
static RAM use from .576. The standard and signed-receiver images
reported `founder-dev.20261228.577`. The verifier excluded the private
HTTPS lab image. Temporary test credentials and lab images were removed.
The local first-flash package verified against the standard application
digest and included the VL53L0X notices.

The [driver](../tests/controller/vl53l0x_test.cpp) and [inventory](../tests/controller/devices_test.cpp)
tests distinguish rejected shots from a completed measurement outside
30–2000 mm. Both clear the previous reading. A second VL53L0X on another
port kept measuring. Recovery and disconnection cleared the diagnostic.
The [application test](../tests/controller/app_test.cpp) checked a 456 mm
local distance and a 3000 mm external distance as separate history
series, alongside a UV index of 3.5 and a valid zero humidity reading.
The next capture after expiry showed gaps for the external readings.

All 868 Python tests passed. The native controller suite covered MQTT
limits, units, expiry and reloading a full input bank. The .577 host
executable loaded .576 sensor bindings, automation, fan, backup and
restart fixtures. Plan and journal fixtures passed in both directions.
Three simulated failed starts allowed a return to the previous reader.

All 21 Chromium suites passed, including the compiled 204,593-byte gzip
dashboard. The layout suite also passed in Firefox and WebKit.
[Local name checks](../tests/controller/check_sensor_names.cjs)
covered separate Cores, changes to the physical model or MQTT measurement,
reloads, storage errors and clearing the name. The [file checks](../tests/controller/check_sensor_file.cjs)
used all seven descriptions from `python -S` in German at 320 pixels and
English at 390 pixels. They checked a different Core, malformed files,
competing reads, edits, restart and occupied IDs. Only explicit confirmation
sent the expected configuration command. A separate paired HTTPS test
passed with two concurrent local sessions and mobile Chromium.

Hardware checks remain open for optical range, target loss, port isolation
and recovery. Verify the actual gateway, broker and clocks with the Core
before relying on external readings for automation.

## Founder .576 distance and external sensors

27 December 2026 · Local builds and simulated sensors. No board was
flashed. The last documented physical firmware remains .562.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 139052 | 2400960 |
| `grova_founder_s3_access` | 137720 | 2501296 |
| `grova_founder_s3_signed` | 139240 | 2515104 |

PlatformIO Core 6.1.19 built all three targets. Each used 1392 additional
bytes of static RAM compared with .575. The image verifier identified
both standard and signed-receiver builds as `founder-dev.20261227.576`
and excluded the private HTTPS lab image. Temporary qualification builds
and credentials were removed. The standard first-flash package matched
the application digest and included the [driver notices](third-party/VL53L0X.txt).

The [VL53L0X tests](../tests/controller/vl53l0x_test.cpp) check all
three identification bytes before configuration, reference detector
selection, both calibrations, every range status, boundary values,
timeout and timer wrap. Injecting a failure at each transfer in turn
required a new successful initialization before publishing. The driver
also passed the address and undefined behavior sanitizers. A separate
comparison against Pololu 1.3.1 on the same simulated module matched
119 ordered register writes through the first measurement, excluding
page selection between steps.

The [device integration test](../tests/controller/devices_test.cpp)
put two VL53L0X modules at address `0x29` on ports 6 and 7 alongside a
climate sensor. An unknown chip received no configuration writes.
A rejected result retired the prior distance. A stuck conversion left
the other port and climate sensor available. The test then restored the
sensor and checked that a direct-bus device masks that address on the mux.
The [recovery checker](../tools/check_sensor_recovery.py) rejects zero,
fractional millimetres and out-of-range values as recovery evidence.

The [exact signal test](../tests/controller/app_test.cpp) checked the
selected status field, exact port, missing and stale readings, a rule
with primary and reserve sources and a history gap. The external MQTT
input contract remains limited to its five existing quantities.
The complete native controller suite passed. In a separate upgrade
check the .575 host executable saved the `bound-sensor`, `auto`, `fan`,
`backup` and `reboot` fixtures. The .576 executable loaded all five
in fresh processes.

The [inventory fixture](../tests/controller/full_inventory.cpp) covered
all nine addresses on each of eight mux channels. It produced 72 sources
and 144 readings with BME280 or 128 readings with BMP280. The combined
fixture used 90,004 bytes for status and 38,071 bytes for the signals
snapshot. Under contention, 16 simulated failures and 16 recoveries
kept the peak local response at 90,203 bytes with 40,869 bytes to spare.
The host test measures serialized capacity, not physical bus loading.

The [browser setup checks](../tests/controller/check_setup_ui.cjs)
exercised the VL53L0X card, source selection and history in German and
English at 320, 390 and 1440 pixels. MQTT coverage included the five unit
examples, clock and broker readiness, a valid zero, pinned readings,
changed bindings, stale data and connection loss. Paired mode hid the
input setup for all roles. Previewing a message sent no commands.
The standard binary contained the tested 201,091-byte gzip dashboard.
The [layout test](../tests/controller/check_core_layout.cjs) disables
automatic polling. It now refreshes status at each viewport so a slow run
cannot silently switch a live layout check into the offline state. Live,
stale and offline checks passed in Chromium, Firefox and WebKit.

The full Python run passed 865 tests. A follow-up run including the
new VL53L0X recovery case passed 24 recovery and dashboard source tests.

These are software checks. Verify reference distances, target loss,
optical interference, bus timing and recovery with the physical modules
before relying on a distance rule. See [sensor setup](i2c-discovery.md#founder-esp32-s3).

## Founder .575 automatic sensor discovery

27 December 2026 · Local builds and simulated sensors. No board was
flashed. The last documented physical firmware remains .562.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 137660 | 2389120 |
| `grova_founder_s3_access` | 136328 | 2489552 |
| `grova_founder_s3_signed` | 137848 | 2503264 |

PlatformIO Core 6.1.19 built all three targets. Static RAM stayed
unchanged from .574. Standard and signed-receiver images reported
`founder-dev.20261227.575`. The image verifier excluded the private
lab application. Temporary qualification builds and their disposable
credentials were removed.

The [native device tests](../tests/controller/devices_test.cpp) exercise
two sensors at the same address on separate ports, the last port, loss,
recovery and selection of SHT4x, AHT20, SCD41 and BME280 in priority
order. Returning the same SHT4x to port 7 required no new binding write.
On a detected serial change the original rule still uses its missing
input policy until confirmation and a fresh sample.

The [full inventory fixture](../tests/controller/full_inventory.cpp)
exercised eight addresses on each of eight mux channels twice. The
[recovery checker](../tests/controller/sensor_recovery_test.py) matched
the models, addresses, quantities and units in both passes. The BME280
pass had 136 readings. Replacing both Bosch positions on each channel
with BMP280 reduced this to 120 because BMP280 lacks humidity. This
fixture checks software capacity. It makes no claim about bus loading.

In the [setup test](../tests/controller/check_setup_ui.cjs), the second
SHT4x shared the first sensor's model and address. The browser ignored
an address response without an identified source, showed the wait for
the first value, then focused the exact sensor. Loss, return, a blocked
replacement without an observed disconnect, simultaneous changes and
controller restart left both the layout and command log unchanged.
Chromium used 320, 390 and 1440 pixel widths in German and English.
The [compact overview checks](browser-checks.md#kleine-bildschirme)
passed in Chromium, Firefox and WebKit.

Two concurrent Chromium sessions received the embedded dashboard
(199002 bytes compressed, 699983 bytes decoded). The native host
suite accepted the standard application image. The previous and
current harnesses exchanged saved plans and manual journals in both
directions. The failed-boot checks returned all three simulated
snapshots to the previous reader.

Electrical hot-plugging, physical replacement and recovery times still
require hardware tests. See [supported sensors](i2c-discovery.md#founder-esp32-s3).

## Founder .574 local reports and dashboard checks

27 December 2026 · All new checks used local files, simulated input
or a host browser. The last documented board firmware remains .562.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 137660 | 2380208 |
| `grova_founder_s3_access` | 136328 | 2480656 |
| `grova_founder_s3_signed` | 137848 | 2494352 |

PlatformIO Core 6.1.19 built all three targets locally. The standard
application and the receiver with a disposable publisher pin reported
`founder-dev.20261227.574`. The image verifier excluded the private lab
application from distribution. The temporary builds and test credentials
were removed. No application was flashed. The full controller Python
suite passed all 853 cases including the loopback Mosquitto checks.

### Measurement reports and journals

The [native checkpoint test](../tests/controller/history_archive_cases.py)
restored 120 records in a fresh process. Importing the data twice left
120 records. Inspection of the backup found 119 measurements and one
stored gap. At a 60-second threshold the tool reported one interruption
between the readings next to the gap. CSV and JSON Lines preserved all
120 records. Influx output contained the 119 numeric readings. None of
the three filtered exports contained the original board or boot ID.

The [report tests](../tests/controller/history_report_test.py) cover UTC
week boundaries, missing readings, retention, mixed units and phase
changes during a cycle. The offline Chromium check exercises pagination,
metric selection and phase comparison. The [examples](history-reports.md)
use synthetic temperature, humidity and watering events. A separate
journal test restored committed SQLite WAL data, ignored an uncommitted
edit and preserved observation IDs across a retry.

### Browser coverage

The [dashboard checks](browser-checks.md) cover six short viewports
in both languages across Chromium, Firefox and WebKit. All 19 Chromium
suites passed, including individual repeats of setup after a timeout
and equipment backup after separating fresh and overlapping status reads.
The language check inspected 1,683 translation pairs in twelve catalogs
and 1,426 statically identifiable references. The dashboard now translates
the older `VALID` quality label in German as well as the current `OK`.
The locally served page contained 692,961 bytes, or 197,077 bytes with gzip.

### Bench readiness

The [board overview](founder-bench-qualification.md#offene-abnahmen-pro-board)
matched all 75 open checklist entries to the 117-row matrix. The
[diagnostic mode](founder-bench-qualification.md#mehrere-fehler-im-selben-archiv-finden)
reports issues per stage without granting physical acceptance.
The 72-hour, seven-day and 30-day stages together require 40 recording
days. The [offline plan](founder-bench-qualification.md#zeit-und-speicherplatz-vorab-planen)
projects 128,003 status attempts and 128,000 rotating requests.
SEC-004 and TEST-004 still block the long workload gate.

## Founder .573 stop commands and Pause diagnostics

25 December 2026 · Local builds and simulated I/O. The last documented
board version remains .562. [Physical acceptance](founder-acceptance.md)
and the long workload gate are unchanged.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 137660 | 2378720 |
| `grova_founder_s3_access` | 136328 | 2479168 |
| `grova_founder_s3_signed` | 137848 | 2492864 for each of two temporary pins |

Each simulated signed receiver accepted its own transfer and refused the
other. The image checker excluded the private HTTPS build from distribution.
The access build and its disposable device credentials were removed.

### Stop requests and recovery

The [command checks](../tests/controller/stop_cases.h) exercised eight
invalid targets on each of the local and remote command paths. Output,
operation generation and stored bytes stayed unchanged. A valid stop
with the same command ID then paused the scheduled light.

Explicit Pause, global stop, scheduled device stop and zero demand on a
scheduled fan all stopped the simulated outputs and reported
`SETTINGS_STORAGE` when the save failed. A successful second write on
global stop cleared the status warning while the reply retained the
first failure. The [six diagnostic codes](api.md#request-handling) distinguish a verified
restart block from uncertain storage. If all writes fail, a reset can
still restore a previous release.

### Equipment and settings compatibility

The split of equipment configuration and journal handling was compared
against `b3915c2` before adding the new status field. Each build ran
1,250 native processes covering 286 command switches. Exit codes, output
after normalizing host timings and temporary paths, and all 393 files
matched, including settings snapshots and dashboard assets.

The [settings comparison](founder-settings.md#automated-comparison-with-founder-572)
passed six snapshots in each direction and three returns to the previous
reader after a failed boot. It uses a fixed local .572 source revision.
This exercise does not qualify a downgrade on a board.

### Local regression checks

- All 810 offline controller Python tests passed. The host suite passed
  25 firmware lifecycle and 23 Wi-Fi setup scenarios. Sixteen simulated
  update cancellations left zero outstanding allocations.
- The [sanitizer job](../tests/controller/check_sanitizers.py) ran 36
  native controller invocations with ASan and UBSan. The first run
  identified mismatched allocation and release in the host test adapter.
  Routing both forms of scalar allocation through the test allocator
  preserved fault simulation. The repeat passed with diagnostics enabled.
- The fan modules stopped simulated PWM before journal writes. In six
  restarts the scheduled light stayed off. A queued stop during a stalled
  history response was served after 200 ms of simulated time.
- Local HTTPS checks passed in mobile Chromium and with two concurrent
  clients. The compiled dashboard carried 691,747 bytes as 196,801 gzip
  bytes. The delivery check now counts 16 KiB chunks from the actual body
  length and checks progress on alternate turns with a stalled reader.
- All 19 Chromium suites passed across runs. With concurrent builds the
  setup suite reached the 180-second deadline after five combinations.
  The selected rerun passed all six with the same deadline. A second
  parallel run exposed an early assertion in the equipment editor test.
  The corrected test passed after waiting for the saved revision. Holding
  a pre-save status response separately confirmed that the button stays
  disabled until a fresh read confirms the change, with exactly one POST.
  The five browser runner unit tests also passed.

## Founder .572 pause recovery and bench checks

25 December 2026 · Native fault injection, loopback services, Chromium
and ESP32-S3 builds. No board was flashed. The last documented hardware
version is .562. [Physical acceptance](founder-acceptance.md) is unchanged.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 137652 | 2374640 |
| `grova_founder_s3_access` | 136320 | 2475056 |
| `grova_founder_s3_signed` | 137840 | 2488784 for each of two temporary pins |

Each signed receiver accepted its own transfer and rejected the other
publisher. The image checker rejected the private HTTPS application
for distribution. The disposable device keys and access build were
removed after the test. These results confer no production approval.

### Reboot with a scheduled load

The [recovery test](../tests/controller/pause_recovery_cases.h) starts
a light at 08:10 inside its 08:00–09:00 schedule. Each case leaves the
stored Rest byte at zero and the 40-byte Run record in place. A fresh
process loads the resulting storage image with the faults removed.

| Fault injected before power-up | .571 light | .572 light |
| --- | ---: | ---: |
| Pause, both primary writes rejected | 100% | 0% |
| Global stop, both primary writes rejected | 100% | 0% |
| Global stop, first recovery marker lost as well | 100% | 0% |
| Release byte landed, readback failed and Run could not be revoked | 100% | 0% |
| Release byte landed, acknowledgement failed and Run could not be revoked | 100% | 0% |
| Release requested while running, both primary writes rejected | 100% | 0% |

On .572 the independent block prevented automatic operation in all six
cases. Attempts to release during the block or after an unsuccessful
clear failed. An ordinary configuration save could not clear the
inherited block after that failure and left all stored bytes intact.
A verified Pause kept the output at zero. Only a separate
release restored the scheduled 100%. The same checks ran with production
fan modules and simulated I/O. A separate write hook observed the light
already off when the fallback Pause byte was written.

The tests also checked rejection of an older HTTP release after a fan
policy repair, explicit Pause after a fan stop save failed and a paused
equipment repair after storage recovered. Combining that retry with a
plan start left the existing configuration untouched.

The marker uses the same storage partition as the two primary records.
If no write succeeds, only the running session is guaranteed to remain
paused. The simulation does not establish physical cutoff timing or
power-loss behavior of flash. Keep loads isolated through recovery.
See [schedule recovery](api.md#schedule-recovery-after-a-storage-fault).

### Bench records and test organization

The [recorder](../tools/record_soak.py) delegates measurement checks to
[soak_metrics](../tools/soak_metrics.py) and offline summaries to
[soak_report](../tools/soak_report.py). Tests reproduced three false
passes of `--max-http-peak` for status, history and snapshot responses.
A last value above its reported maximum now invalidates that sample.
A malformed timing record cannot establish an initial zero count.
The comparison of 583 previous report fixtures produced byte-identical
JSON. The command-line help was unchanged.

The native tests for HTTP, journals, OTA and Pause now live in seven
separate headers. With unchanged .571 firmware, 1241 calls per variant
returned matching exit codes and output after excluding volatile host
timings and temporary path names. All 387 compared files were identical.
The comparison isolates the test split from the subsequent safety changes.

### Regression results

The native controller suite passed with the compiled standard application,
including the OTA callbacks and Home Assistant discovery. All 810 Python
tests, 25 lifecycle cases and 23 Wi-Fi setup cases passed. The paired
HTTPS tests covered two concurrent sessions and mobile control permissions.

All 19 browser suites passed across multiple invocations. In the first
run, the desktop setup check observed fresh climate values after forcing
expiry. A controlled status poll between the two browser calls reproduced
the change. The test now checks the hidden property and rendered
visibility in the same browser turn as expiry. The repeat passed in
English and German at 320, 390 and 1440 pixels. The shipped dashboard
was unchanged.

## Founder .571 history delivery and bench records

25 December 2026 · Native tests, Chromium, loopback servers and S3
builds. No board was flashed. The last documented hardware version
remains .562. The [acceptance record](founder-acceptance.md) remains
at 115 developed and 42 finally validated out of 117. SEC-004 and
TEST-004 still block the long workloads.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 137652 | 2374608 |
| `grova_founder_s3_access` | 136320 | 2475024 |
| `grova_founder_s3_signed` | 137840 | 2488752 for each of two temporary pins |

### Arduino String growth

The pinned Arduino 2.0.17 implementation narrowed the saved length to
16 bits during buffer growth. Reallocating a 65536-byte string on the host
left a reported length of zero. The [Founder build](../tools/founder_wstring.py)
checks the original source digest and preserves the length in a generated
copy. The [regression](../tests/controller/check_wstring_growth.py) uses
the SDK implementation. It checked content, length and termination at six
sizes from 65535 to 325670 bytes after explicit reservation, automatic
growth and a failed reservation. All three link maps used the generated
object. The installed framework and legacy build are unchanged.

### Stop during a blocked history send

The [native test](../tests/controller/history_latency_cases.h) injected
200 ms of rendering work and a blocked socket. With .570 the command
waited 450 ms. With .571 the next loop pass served it after 200 simulated
ms. The 100 ms pulse ended on its timer. The stop cut a 300 ms pulse
short at 200 ms. In a separate run without a stop, the 300 ms pulse
ended on its timer during the blocked transfer.

| Simulated peer | Observed result |
| --- | --- |
| 5760 bytes accepted per 5 ms | 325767 wire bytes delivered in 280 ms |
| No further writes after a partial body | Slot released after 250 ms idle across clock wrap |
| One byte accepted every 100 ms | Slot released at 1000 ms and reused |
| A second history GET while the first was pending | HTTP 503 with a one-second retry hint |
| Interrupted header and body writes | Resumed bytes matched the uninterrupted response |

The simulation tests cooperative scheduling. JSON rendering still runs
synchronously, and a request can wait for a free input slot. Measure the
actual stop latency, peak heap use and throughput with concurrent HTTPS
and MQTT clients on the [supervised bench](founder-bench-qualification.md).

### Other regression checks

The compiled page was 690353 bytes and the gzip representation was
196338 bytes. Six Chromium suites covered dashboard transport, normal
operation, accessibility, history controls, desktop and mobile history
views. They covered one retry on explicit busy, changing the selected
period during a pending request and 91 formatted templates in both
languages. The paired build passed the HTTPS loopback and mobile tests
with role checks, TLS close retries and two simultaneous clients.
The image verifier rejected the private lab image. Signed receivers
accepted their own temporary publisher and rejected 12 and 9 unsafe
transfers respectively. Sixteen aborted OTA transfers retained zero
allocations.

The native controller suite, 25 lifecycle scenarios and 23 Wi-Fi scenarios
passed. Python discovery passed 808 tests including the local MQTT broker.
The final 220-test subset included two additional tests for route coverage
and descriptor privacy. The recorder now retains counters for all six
history, nine preview and seven snapshot routes. Replay rejects invalid
identity values and non-finite JSON numbers. Two legacy example reports
remained unchanged.

## Founder .570 dashboard and command processing

25 December 2026 · Host tests, loopback services and ESP32-S3 builds.
The last documented board version remains .562. The [acceptance record](founder-acceptance.md)
still has 115 of 117 developed and 42 finally validated. The workload
check returned `BLOCKED` for SEC-004 and TEST-004. No soak was started.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 137532 | 2370624 |
| `grova_founder_s3_access` | 136184 | 2471152 |
| `grova_founder_s3_signed` | 137720 | 2484784 for each of two temporary pins |

### Dashboard and persistence

The 35 [dashboard fragments](../src/controller/dashboard/index.json)
produced the exact .569 response bytes in both forms. The HTML was 688267
bytes and gzip was 195694 bytes. Both were present in the standard image.
Six Chromium suites covered transport, roles, dashboard operation, history,
the device wizard and backup. The paired HTTPS test also passed mobile
Chromium, two simultaneous connections, slot reuse and offline recovery.

The native controller suite passed. The [record tests](../tests/controller/operation_intent_test.cpp)
checked Pause and all five Run layouts, including individual bit flips
and timezone bounds. At the application boundary, 41 invalid record
lengths and 40 single-byte mutations held Pause. The integration test
with the production fan driver confirmed that fan PWM stopped before
the journal write. The host suite passed 25 lifecycle and 23 Wi-Fi cases.
The Python run passed 802 tests including the local MQTT broker checks.

### Live history and stop timing

The [load test](../tests/controller/history_latency_cases.h) exercised
the HTTP parser, history renderer and sender with 64 series of 120 samples.
The JSON matched the previous renderer byte for byte in both cases.

| Input | Response bytes | Largest reserve before | Largest reserve after |
| --- | ---: | ---: | ---: |
| Typical values | 65714 | 110208 | 87168 |
| Wide numbers | 325670 | 336327 | 332518 |

These are individual string reservation requests. Actual peak heap usage
on a board remains unmeasured. With builds finished, six alternating runs
per renderer each timed 21 warm requests. The median of the per-run
medians changed from 3.079 to 2.405 ms for typical samples and from
9.518 to 9.581 ms for wide numbers. Runs during concurrent compilation
varied considerably. These host measurements cannot predict S3 timing.

A simulated 200 ms render delay followed by 250 ms of blocked writes
kept a queued global stop waiting for 450 ms. Independent timer cutoffs
ended the 100 ms and 300 ms pump pulses on time in the simulation.
Check the stop delay for continuous loads and the actual pulse widths
on the [supervised bench](founder-bench-qualification.md).

### Build profile checks

The image verifier rejected the actual paired application because it
contained the private EC key. Synthetic images with a development tag or no tag
were also rejected by the OTA and packaging checks. The [three profiles](founder-production.md) remain separate.
Each simulated signed receiver accepted its own image and rejected the
other pin. The two runs rejected 12 and 9 unsafe transfers respectively.
The OTA cleanup test retained zero allocations after 16 aborted transfers.

## Founder .569 control and recovery

25 December 2026 · Local builds, simulated hardware and loopback network tests.
The last documented board version remains .562. [Final acceptance](founder-acceptance.md)
remains at 42 of 117 with 115 developed. The workload check reported
`BLOCKED` with SEC-004 and TEST-004 outstanding.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 137556 | 2372048 |
| `grova_founder_s3_access` | 136208 | 2472704 |
| `grova_founder_s3_signed` | 137744 | 2486208 for each of two temporary pins |

The original host reproductions observed fan PWM during a journal write
and continued operation after a manual event readback fault. The new
[integration test](../tests/controller/check_operation_stop.py) links
the production fan driver. Pause and global stop cleared both fan channels
and all five device outputs before the first NVS write. The test delayed
that write and separately failed its readback. A temporary fault in the
manual event journal left the Core paused after a simulated restart with
readable records. An isolated budget fault kept independent loads running.
The LTR390 fixture covers short transfers, invalid values, spontaneous
standby and an unexpected switch to ambient light mode.

The dashboard was 688267 bytes, or 195694 bytes compressed. Both byte
sequences matched the standard firmware image. The browser tests cover
two clients updating equipment, a restart during restore, stale fan
controls and late time confirmations. The initial backup and setup runs
reached the 180-second suite limit during concurrent compilation.
Both passed on retry. The separate setup run took 118 seconds for
German and English at 320, 390 and 1440 pixels. All 19 browser suites
passed across the runs, including two simultaneous dashboard clients.

The controller Python run passed all 796 tests including local broker
checks. The 25 lifecycle and 23 Wi-Fi scenarios passed. The OTA cleanup
test saw zero retained allocations after 16 aborted transfers.
The full native controller suite passed before the final HTTPS change.
The standard dashboard transport, output cutoff, input handling, journal
and fan revision checks were repeated afterwards. In the paired test the
client received the complete dashboard but saw no TLS close notification
when the last socket write stalled. The sender now retries that step
within the original five seconds. Tests verified both a successful
retry and timeout cleanup. Two concurrent sessions, slot reuse and
mobile Chromium access with separate roles also passed.

Two publisher pins were generated locally. Each signed receiver accepted
its own image and rejected the other. The negative transfer sets covered
12 and 9 cases. No publisher credential or paired image is distributed.

Package tests covered a conflict at the last text file and interrupted
replacement before and after the final rename. Rollback preserves the
last verified files on ordinary replacement errors. It cannot guarantee
recovery from loss of power or concurrent writers. The soak and bench
tests used synthetic records. No new physical run was recorded.

## Founder .568 bench preparation and diagnostics

24 December 2026 · Local builds, loopback connections and simulated
observations. The latest documented board firmware remains .562.
[Final acceptance](founder-acceptance.md) stands at 42 of 117 with
115 developed. SEC-004 and TEST-004 still block the long workloads.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 137556 | 2370640 |
| `grova_founder_s3_access` | 136208 | 2471200 |
| `grova_founder_s3_signed` | 137744 | 2484816 for each of two temporary pins |

The native controller suite passed without the 13 warnings seen on .567.
Named ArduinoJson views remain in scope through iteration. The device
fixture explicitly uses the target timer width. The 25 lifecycle and
23 Wi-Fi scenarios passed. The Python run covered 772 tests in 39 suites.
The compiled dashboard matched .567 byte for byte. Chromium passed
four targeted suites covering roles, diagnostics, simultaneous dashboard
loads and backup import and export. Web syntax, translations and display
widths also passed.

A parallel run exposed a scheduling-dependent gap in the redundancy
capture test. The loopback server still uses HTTP. A test clock now
supplies a fixed 10 ms service interval and checks the exact request
windows. All three capture cases passed ten consecutive runs. Real
capture timing and the independent gap rejection tests are unchanged.

**Paired HTTPS.** A verified loopback connection to the native mbedTLS
server ran the [four-sample measurement](founder-https.md#measure-two-concurrent-sessions).
It observed 1, 2, 1 and 1 active sessions in one boot with four completed
negotiations and no handshake errors. The test rejected memory requests
from viewers and operators. The regular build omitted the HTTPS fields.
An idle preconnection expired without a TLS failure. A partial handshake
timed out at 4000 ms across a 32-bit timer wrap. Mobile Chromium exercised
the paired page, roles, status and control permissions on loopback.
Paired MQTT checks also passed. Static RAM and native tests do not
establish peak heap use, worker stack headroom, latency or stop times on
the actual S3.

**OTA.** The signed transfer tests accepted the intended image under
each temporary publisher and rejected 12 and 9 unsuitable transfers,
respectively. The [rollback comparison](founder-rollback.md) checked
synthetic observations for a return to the previous slot, a failed SDK
request and an unavailable fallback. A return only proves which image
is now running. Independent records are needed to identify the attempted
candidate. No board was updated and no production keys were used.

**Bench preparation.** With a synthetic board ID and revision, the
[preparation tool](founder-bench-qualification.md#leeres-archiv-anlegen)
created nine empty worksheets from the regular .568 binary. The incomplete
plan failed preflight. The private HTTPS and publisher-pinned .568 images
were rejected. Physical measurements and the supervised recovery tests
remain open.

## Founder .567 paired HTTPS and release checks

24 December 2026 · Local builds and simulated observations. The latest
documented board firmware is .562. [Final acceptance](founder-acceptance.md)
remains at 42 of 117 completed items. The development count is 115 of 117.

| ESP32-S3 environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 137556 | 2370640 |
| `grova_founder_s3_access` | 136144 | 2470224 |
| `grova_founder_s3_signed` | 137744 | 2484816 for each of two temporary pins |

The V1 and S3 bring-up targets also built. The pump bench tests compiled
without upload or execution. All 744 tests across 36 Python suites passed,
as did the native controller suite, 25 lifecycle scenarios and 23 Wi-Fi
scenarios. The native compiler still warns about temporary ArduinoJson
views and a narrowing conversion in the device fixture. Static RAM
excludes TLS record buffers, handshake tasks, dynamic allocations and
fragmentation. An
actual S3 must establish concurrency limits and latency under load.

### SEC-001 paired profile

The [HTTPS procedure](founder-https.md) covers the trust anchor, addresses,
credential handling and USB fingerprint. Ten certificate tests passed.
A separate OpenSSL client exercised the mbedTLS server, HTTP framing,
dispatcher and role checks in one native process. The tests covered a
wrong hostname, plaintext, a stalled handshake, a stalled response,
short writes, a complete gzip response, rejected origins, authorization,
revocation and fresh access after offline recovery. The release checker
refused the actual paired application. Keep the key-bearing image private.

A mobile Chromium context connected to the native HTTPS endpoint on
loopback with a temporary trust store. The browser decoded the gzip page
and deflated status. Two separate clients received the expected role.
The same `stop_all` request was rejected for the Viewer and accepted for
the Administrator. The native fixture used simulated hardware and host
zlib in place of ESP ROM compression. All 19 regular browser suites
passed, including the HTTP and HTTPS station handover scenarios with
simulated replies. The browser blocked local file navigation in the
separate profile hub test. The offline test passed with the generated
HTML loaded directly into memory, including a byte-for-byte download.

The command matrix covers 39 commands. The native MQTT peer and
17 loopback checks covered ACLs, broker TLS, external inputs and
delivery of a signed command. USB recovery and per-origin browser
login still require the intended Core and phone. The regular development
profile keeps its LAN access.

### SEC-004 release and boot reports

The [release rehearsal](founder-signing.md#qualify-one-release-offline)
used disposable keys. Two compiled receivers accepted their own images
and rejected 12 and 9 unsuitable transfers respectively. A separate
2484864-byte signed-profile application passed staging, review, three
detached signatures, catalog selection and package verification. Its
2484928-byte transfer was compared with simulated status and security
reports for revision 103. The source checkout was under development.
The [boot comparison](founder-signing.md#compare-a-signed-boot-offline)
kept physical acceptance open. The 13 release and five boot tests cover
approval, retirement, signature scope, device identity and reported
protection settings. No production key, flash or eFuse was changed.

### TEST-004 archive review

The [nine-stage comparison](founder-bench-qualification.md#gemeinsame-prüfung-der-werkbankdaten)
passed ten integration tests with generated recordings. The remaining
work requires observations on a supervised bench. The long-run preflight
reported `BLOCKED` with SEC-004 and TEST-004 outstanding. No duration
was credited for a simulated measurement.

## Founder .566 role and bench checks

24 December 2026 · All observations below are offline. The last
documented board firmware remains .562. See the [open acceptance
checks](founder-acceptance.md) for what still needs to be measured.

### ESP32-S3 builds

| PlatformIO environment | Static RAM in bytes | Application file in bytes |
| --- | ---: | ---: |
| `grova_founder_s3` | 137556 | 2370624 |
| `grova_founder_s3_access` | 136176 | 2462080 |
| `grova_founder_s3_signed` | 137704 | 2484112 per test key |

Both signed builds used separate temporary publisher keys. Each simulated
receiver accepted its own transfer. The [replacement rehearsal](founder-signing.md)
reported 12 and 9 refused transfers, including transfers from the other
publisher. The standard image passed standalone identity and first-flash
package verification. The 99 OTA status tests, 70 package checks and 33
update evidence checks passed. Sixteen aborted simulated transfers left
no tracked allocations in the updater test. Static RAM figures come from
the linker and do not establish runtime memory headroom.

The native controller suite exercised the standard .566 application
through the OTA callback. Two independent Chromium contexts decoded
the same 686260-byte dashboard from 194880 gzip bytes each. The
separate host suite passed 25 lifecycle and 23 Wi-Fi setup scenarios.
The S3 bring-up and frozen V1 targets also compiled.

### SEC-001 on the isolated access profile

The [native application test](../tests/controller/check_paired_access.py)
exercised the USB account commands, HTTP request parser and application
dispatcher with simulated storage and outputs. A Viewer could read status.
A refused command left settings and output writes unchanged. The same
command ID remained available for an authorized write. An Operator could
release Pause and stop operation. Tests also covered role replacement,
revocation, a missing commit acknowledgement, an unreadable or damaged
record and a reset of the access table from the simulated USB console.
The Wi-Fi fixture changed station addresses with the ArduinoOTA listener
disabled.

The [network test](../tests/controller/check_paired_network.py) used a
simulated TLS stream and broker. It delivered a signed 4096-byte frame
in fragments. It checked the Core and boot context, slot role, sequence,
revocation and TLS configuration. The [browser checks](../tests/controller/check_access_ui.cjs)
used simulated status responses to test all three roles, the transition
to Viewer during Resume confirmation, and ordinary access without a
role header. The [lab procedure](founder-access.md#paired-lab-profile)
lists the remaining checks on a phone, a physical Core and a broker.

Under load the browser checks could observe a link after the page had
replaced it, or a fresh poll could overwrite the test sample during a
JSON download. The focus check now reads the active link and its exact
series in one browser operation. The export check holds only the
30-second poll while testing the local sample and read counts. Explicit
requests still exercise the ordinary refresh path.

A second [MQTT check](../tests/controller/mqtt_paired_interop.py) used
Paho and the native PubSubClient over TLS with Mosquitto 2.0.11 on
loopback. A signed Operator stop reached a simulated command handler
and produced a positive acknowledgement exactly once. Repeating the
frame increased the drop counter. A signed settings change returned
`ACCESS_ROLE`. The real network path used mbedTLS 2.28.3 and a
disposable certificate. The handler did not drive physical equipment.
All 17 loopback checks passed, including existing ACL, TLS and input
interoperability checks.

### Offline regressions

| Scope | Test cases | Evidence |
| --- | ---: | --- |
| SEC-001 | 20 | The HTTP inventory matches the shared command dispatcher. The paired MQTT tool signs exact JSON bytes and reserves counters across invocations. |
| SEC-004 | 10 | [Publisher replacement](founder-signing.md) compares two saved boots, release files and publisher keys. |
| TEST-004 and PERF-003 | 23 | [Reset and workload checks](founder-bench-qualification.md) cover sampled output levels, timing, board identity and independent workload stages. The acceptance list matches the feature matrix. |
| CORE-003 and DIAG-002 | 29 | [Fan status, trace and combined evidence](#fan-stall-evidence-checks) on synthetic fixtures. |
| SENS-001 and NET-003 | 28 | [Sensor recovery](../tests/controller/sensor_recovery_test.py) and [RTC retention](../tests/controller/rtc_retention_test.py) on saved fixtures. |

All 110 cases in the eleven listed suites passed. No real reset, sensor
interruption, RTC battery interval or loaded fan stall was measured.
The workload preflight returned `BLOCKED` with SEC-001, SEC-004 and
TEST-004 still partial. No long run was started.

## Fan stall evidence checks

24 December 2026 · All 29 synthetic checks passed offline. The
[bench procedure](board-bringup.md#fan-stall-evidence) uses Founder .565
diagnostics and independent timing on the instrument.

| Roadmap item | Checks | Evidence |
| --- | ---: | --- |
| DIAG-002 | [10 status tests](../tests/controller/fan_stall_test.py) | Both native ports, assignment, configured stall limits, saved Pause, identity, test reason, fault latch, duty and counter isolation. |
| CORE-003 | [9 PWM tests](../tests/controller/fan_trace_test.py) | Edge bounds, timestamp and level uncertainty, loss placement, sampling gaps, restart and late drive even when the initial edge is missing. |
| TEST-004 | [10 comparisons](../tests/controller/fan_evidence_test.py) | File substitution, wrong boot or fan, incompatible capture times, counter rounding, cutoff before the configured delay and conflicting observations. |

The synthetic FAN1 and FAN2 captures each contained one 8,000 ms command.
The external loss marker spanned 5,900–5,910 ms. The last active sample
at 8,990 ms and the first inactive sample at 9,000 ms each had 1 ms
uncertainty. The resulting cutoff latency was 3,079–3,101 ms. Limits of
3,101, 3,100 and 3,078 ms produced `PASS`, `INCONCLUSIVE` and `FAIL`
respectively. These numbers illustrate the comparison only.

No board was contacted. The measured response of a loaded fan, wiring,
actual feedback loss and mechanical behavior still require bench evidence.

## Founder .565 clock and fan checks

24 December 2026 · Offline checks for CORE-003, DIAG-002, NET-003 and
TEST-004. The last documented board version remains .562.

- The [fan regression](../tests/controller/fan_output_test.cpp) simulated
  FAN1 at 40% for a full 32-bit millisecond cycle in 4,096 steps. The
  final two-second sample had no pulses. Previously the driver granted
  another eight seconds of startup time. The corrected driver cut PWM and
  reported device fault priority on that update. After a deliberate restart
  the test observed no fault at 7,999 ms and a cutoff at 8,000 ms.
  Paused tests covered both channels, the idle peer, deadline cleanup and
  a latched stall. The endurance run remains separate.
- The [clock tests](../tests/controller/clock_test.cpp) distinguish
  startup from a later successful probe or enable operation. They cover
  disabled RTC use, a failed system time update, backup setup recovery
  and NTP correction. [Status tests](../tests/controller/app_test.cpp)
  check the initial sample and explicit null locally and its omission
  from MQTT.
- The [offline RTC comparison](board-bringup.md#offline-rtc-comparison)
  uses two saved status files. In the synthetic example, 3,613,000 ms
  between captures with 100 ms uncertainty gave a minimum span of
  3,600,400 ms and a signed error from −1,100 to +1,100 ms. The interval
  met a 1,100 ms limit. At 1,099 ms it was inconclusive.
  The [11 comparison tests](../tests/controller/rtc_retention_test.py)
  include 10,000 repeatable synthetic timelines. The calculated bounds
  covered each known error and never overstated the minimum span.
  External reference uncertainty could not extend the upper bound on
  clock advance since boot.

Both PlatformIO targets affected by the fan driver built locally.
`grova_founder_s3` used 137,556 bytes of static RAM and 2,365,853 bytes
of flash. The image check found `founder-dev.20261224.565`. The two
browser contexts each loaded 193,775 bytes of compressed HTML and
received status. The dashboard showed the initial RTC time and active
fan test in German and English. The fan card also showed a fault
during Pause.

Controller tests passed with Home Assistant discovery and the compiled
OTA image. All 48 legacy host scenarios, HTTP route checks, web checks
and 18 Chromium suites passed. The browser tests waited for page load
when switching controllers. An automation run hit the time limit while
builds were running and passed separately after compilation finished.

The [physical checks](board-bringup.md#open-physical-checks) still require
a loaded fan, independent power observations and a reference clock.

## Founder P0 offline checks

23 December 2026 · All 159 tests across these four suites passed locally.
No device was contacted. The firmware and the Founder LAN policy are unchanged.

| Roadmap item | Test suite | Tests | Evidence |
| --- | --- | ---: | --- |
| TEST-004 | [Sensor recovery](../tests/controller/sensor_recovery_test.py) | 17 | A synthetic loss at uptime second 24 and a fresh sample at 27.750 s gave a 2,751–3,750 ms interval. Tests covered both bounds, missing evidence, descriptor pairing and clock wrap. |
| OTA-001 | [OTA checks](../tests/controller/check_ota_test.py) | 99 | The combined check accepted a partial transfer and a new boot of the original application. It rejected changed configuration, mismatched silicon, a substituted candidate, unrelated boots and missing or changed output counters. |
| OTA-001 | [Update comparisons](../tests/controller/soak_update_test.py) | 33 | Existing checks for image identity, boot state, receipt continuity and archived settings still passed. |
| SEC-001 | [HTTP routes and command permissions](../tests/controller/http_routes_test.py) | 10 | The proposed matrix covers 7 Operator commands, 30 Administrator commands and 2 disabled commands. Checks include 4 grouped action types and 7 translations of restored settings. |

The [sensor interval](board-bringup.md#offline-comparison-of-a-sensor-interruption)
measures the gap from the loss observation to the fresh sample. The
[OTA comparison](board-bringup.md#check-an-interrupted-transfer-and-recovery-together)
requires separate sender and electrical evidence for physical acceptance.
The [permission checks](founder-access.md#future-command-permissions) inspect
the current C++ command literals and the design table. They do not authenticate
users or enforce roles.

## Founder .564 overlapping OLED warnings

The [display test](../tests/controller/display_test.cpp) reproduced a shared
timer in .563. A second fault at 59 seconds cleared half a second later,
but the first fault kept the warning visible past its original minute.

On .564, both Screen Off and GROVA Saver returned to idle at 60 seconds
in that case. When the first fault cleared instead, the second kept the
warning visible until 119 seconds, one minute after it appeared. Both
cases crossed the 32-bit clock wrap in simulation. The test recorded no
output commands or settings writes.

The controller suite passed with Home Assistant discovery and the compiled
OTA image. Legacy host tests, embedded web checks and all 18 mocked
Chromium suites also passed. The local
`grova_founder_s3` build used 137,540 bytes of static RAM and 2,364,517
bytes of flash. No board was updated. OLED-004 still needs physical wake
and return checks on SH1107 and SSD panels.

## Founder .563 OLED

### OLED-004

The [display test](../tests/controller/display_test.cpp) ran the production
display and output-test service against simulated time, graphics, Wire and
storage. Screen Off and GROVA Saver showed the existing carousel warning
for a new active fault. Repeated reads across clock wrap left the deadline
at 60 seconds. A second fault woke the panel while the first remained
active. Clearing the second fault returned to idle. Recovery followed by
recurrence triggered a fresh wake.

A turn or press dismissed the warning without changing the selection.
The command counter and storage write count stayed unchanged. Tests also
covered a fault already active before idle, Always On, an absent panel
and saver travel to both limits and back in all four rotations.
The [application test](../tests/controller/app_test.cpp) checked a real
Pause persistence error in simulated storage. The active mask cleared on
successful retry. A separate recovery left two conflict warnings in the
event log with an empty active mask.

Physical acceptance still needs the wake, power transition and return to
idle on SH1107 and SSD panels.

### OLED-003

The encoder fixture checks detents, contact bounce and press handling.
The display fixture exercises Pause, Resume, manual level, override,
return to automation, both timed stop paths and service start. Each
path covers confirmation, repeated input, hold to cancel, a 60-second
timeout in Always On, mode change, an intervening operation with the
same final mode, revision change, setup, loss of the panel and the first
press or turn during a warning. Invalid cases issued no control commands
or settings writes. The tests also cover explicit Cancel, named sensor
revision, override expiry, reassignment and the ten-second test deadline.

An immediate second press after Save previously cancelled the new
override before the Auto prompt appeared. The regression now checks
that the override survives. A running service test still accepts a direct
stop after a revision change and rejects a level increase.

Physical acceptance still needs critical confirmations and cancellation
with the fitted encoder, plus device and service checks on safe loads.
[Kai's navigation and readability checks](founder-562.md#manuelle-abnahme-durch-kai)
remain recorded separately.

The controller host suite with Home Assistant discovery, legacy host
suite, embedded web checks and all 18 mocked browser suites passed.
The final local `grova_founder_s3` build used 137,508 bytes of static RAM
and 2,364,621 bytes of flash. No board access, firmware transfer or
electrical test took place. Both rows retain their hardware flags.

## Founder .561 contextual help and rule decisions

Chromium opened the embedded dashboard at `/` with local fixtures at 320,
390 and 1440 CSS pixels in German and English. The setup suite followed
three paths from Overview.

- A valid humidity card came from another port. The missing dew point
  linked to the exact bound sensor and kept keyboard focus after refresh.
  The suite also checked a stale reading, an absent sensor, an unselected
  source, an unknown cause, lost connectivity and fresh status on return.
- The wizard identified a direct 12 V assignment and a companion supply.
  It withheld completion while the pump save was pending and on mismatched
  readback. A confirmed paused save led back to Overview. The separate
  release dialog listed the scheduled light and omitted the manual light.
- The deciding fan rule changed while demand
  stayed at 60 %, applied command at 45 % and speed at 980 rpm. The suite
  checked manual override, Pause, missing input, a warning link to the
  sensor, disconnection, and a read-only saved-rule simulation.

The fixture recorded no writes from navigation or simulation. Only the
explicit save steps posted equipment configurations with `start_plans`
set to false. The existing draft simulator continues to use the preview
endpoint. No device control or firmware API changes were required.

To reproduce the 390 × 844 comparisons from a host-generated blank fixture,
use a UTF-8 shell from the repository root.

```sh
git show 783fa3b:src/controller/page.h > .cache/before-561.h
node tests/controller/check_setup_ui.cjs --blank .cache/browser/blank.json --before .cache/before-561.h --screenshots .cache/help561
```

These are software results with simulated readings. Physical phone and
board acceptance remain open. No board was flashed or updated over the air.

## Founder .560 setup and device assignment

The Chromium setup suite used the embedded dashboard and local test
responses at 320, 390 and 1440 CSS pixels in German and English. It entered
from `/`, followed a detected sensor, saved a 5 V pump in Pause, inspected its
status and followed both port and sensor history links. It also checked
monitor preference persistence and Core isolation, offline and expired
status, missing readings and an incomplete configuration. Navigation issued
no writes. The fixture accepted only configuration requests in Pause with
`start_plans: false`.

The matrix checked an unknown voltage, two compatible 12 V ports, and a
blocked choice when a 12 V supply was claimed by an analog light. It
checked manual light operation after deselecting a schedule, the visible
08:00–20:00 window at 100 %, preservation of an existing schedule, and
withholding confirmation during delayed or mismatched status readback.
The port map remains covered separately by the device wizard suite.

To reproduce the 390 × 844 comparisons with a host-generated blank fixture,
run these commands in a UTF-8 shell from the repository root.

```sh
git show 76daa68:src/controller/page.h > .cache/before.h
node tests/controller/check_setup_ui.cjs --blank .cache/browser/blank.json --before .cache/before.h --screenshots .cache/setup
```

These results cover software only. No physical phone, board, load or OTA
acceptance was performed for .560.

## Founder .559 history view

At 390 × 844 CSS pixels in Chromium the German chart started at 783.5 px
on .558 (96f8b2b) and 420.5 px on .559. The English chart moved from
741.5 px to 420.5 px. Its height increased from 170 to 253 px. The same
fixture supplied 120 samples with a gap of five readings in both versions.

The history view suite runs in German and English at 320, 390 and 1440 px.
It checks all four ranges, source retention, a missing series, partial
coverage, live and aggregate gaps, offline recovery, an empty history
after reboot, comparison tracks, mismatched output timestamps and CSV
contents. It checks page width and rejects control requests and writes.
These results use simulated data. Hardware and OTA were outside this test.

To reproduce the screenshots with a blank status fixture from the host tests,
run these commands in a UTF-8 shell from the repository root.

```sh
git show 96f8b2b:src/controller/page.h > .cache/before.h
node tests/controller/check_history_view.cjs --blank .cache/browser/blank.json --before .cache/before.h --screenshots .cache/history
```

## Founder .558 dashboard warnings

Chromium used simulated status responses in German and English at 320, 390
and 1440 CSS pixels. With two rule warnings on one paused fan at 390 × 844,
the warning area measured 326.5 px on .556 (8a8a5ef) and 46 px on .558
when closed. The device section moved up by 280.5 px in both languages.
On .557, the German summary wrapped at 320 px with DejaVu Sans. Version
.558 adjusts the spacing and type below 360 px to keep the summary on
one line with that font while retaining the 44 px touch target.

The warning panel test covers zero, one and two warnings, multiple fans,
simultaneous faults, keyboard and touch input, focus during refresh, offline
status and a delayed response across reconnection. A separate schedule
test checks the pump budget reason. Opening and closing the bar sent no
control requests. These browser results do not establish hardware acceptance.

To reproduce the screenshots, save the .556 page and pass a blank status
fixture generated by the Founder host tests.

```sh
git show 8a8a5ef:src/controller/page.h > .cache/before.h
node tests/controller/check_warnings_ui.cjs --blank .cache/browser/blank.json --before .cache/before.h --screenshots .cache/warnings
```

## Founder .556 LED PWM

LED-001 reached its software milestone on 19 December 2026. The normal
build has no qualified PWM supply outputs. The [port review](equipment.md#led-001-port-qualification)
records the schematic, pin assignment, timer allocation and missing
evidence for the assembled boards. The following results use simulated
hardware only.

| Offline check | Observed result |
| --- | --- |
| Profile and port | The default catalog retained seven profiles. A synthetic one-port qualification rejected the other 12 V port. The 5 V, fan and analog ports, incorrect voltage, duplicate owner, companion power, automatic mode and active plan were rejected. |
| Brightness | Both simulated 12 V outputs reached 512 and 1024 counts at 50% and 100%. Zero interrupted a downward ramp and disconnected the pin. Raw, wrong-owner, timed, Boolean and out-of-range demands could not start the LED. |
| Stop and restart | Pause, setup testing, a storage fault and the OTA preparation callback interrupted simultaneous ramps. Clearing the recoverable blocks left both ports off. A separate process loaded the saved mapping from an active transition and stayed at zero after release. |
| Driver errors | Synthetic timer, attachment, duty write, update and stop failures left the GPIO latch low, detached the output where applicable and blocked a new start on the failed port. |
| Isolation | The 5 V timed pulse expired while both LED ramps advanced and the analog duties remained at 2048 and 4095. A reassigned 12 V switch accepted Boolean levels only. Fan PWM isolation, deadline and stall regressions passed. |
| Chromium | The existing device wizard offered the profile only for the advertised 12 V port. The German and English slider sent 50, 100 and 0 with the displayed boot and revision. Pause reset the input, a driver fault blocked Apply and the 320 px view fit. |

The Founder and legacy host suites, all 15 browser suites and the
three PlatformIO builds passed. The offline image check identified
`founder-dev.20261219.556` with 2,298,112 application bytes and SHA-256
`4ed4d8c2cd6906af5f3586ca5a5268081d79625ed14de7d300320e37cb088240`.
No board access, OTA, electrical OFF measurement or thermal test took
place. The seven prior functional results were retained.

## Minimum pulse width for sampled OFF traces

TEST-004. All 20 tests in `tests/controller/pump_trace_test.py` passed.
Synthetic traces for both 12 V ports used opposite polarities, 1 ms
sample spacing and ±0.1 ms timestamp uncertainty. With the optional
[`--min-pulse-ms` check](board-bringup.md#off-state-trace-check),
a width of 1.2 ms or less left the all-off series inconclusive.
At 1.200000000001 ms the sample gap was strictly smaller. An observed
ON level on either port still failed the check. These numbers test
the comparison boundary only. They specify no fixture limits.

## Founder .555 climate inputs on sensor cards

UI-004. With the current `signals` array, Chromium initially displayed
only the comparison name, stale leaf VPD and a dashboard button. The
card now identifies the vapor pressure and dew point references, surface
temperature probe, both measured pressure sources and leaf offset.
The German and English fixture preserved a stale reading and showed
a missing reference explicitly. An offset of −0.004 K retained its sign
and precision. Switching to a measured leaf with local air and standard
pressure cleared the prior offset and pressure probes. These checks sent
no commands.

Automation, diagnostics, main browser, accessibility, layout and dashboard
transfer suites passed. Native leaf, vapor pressure, rule and restore
tests passed. The local Founder-S3 build produced
`founder-dev.20261219.555` with 2,293,904 application bytes and SHA-256
`1628c2065d91bf9ffecc2916719d5d003382f51096559042e55980a84202b30a`.

## Founder .554 named air storage

CFG-001. The host cleared the final 32 bytes of a 3,180-byte version 8
record that held a single named air reference. The old loader accepted
the empty table, which selected local air for the same leaf signal.
The version 8 writer always includes at least one named reference.
The loader now rejects that inconsistent record. It also rejected a
record truncated to 3,148 bytes and a version 7 header on the longer
record. Each case left the stored bytes intact, exposed no sensor items,
refused export and kept Pause on a release attempt.

Restoring the intact fixture recovered the original source. Removing
the last link through the supported command still produced a readable
version 7 record. The native registry, rule, backup and plan regressions
passed, including 81 release-record faults. These checks model stored
bytes on the host. Real power loss during a write remains open.

The Founder-S3 build produced `founder-dev.20261219.554` with 2,292,656
application bytes and SHA-256
`00d06106d209d1a2df245e0b686595391031ae418d7ac72861a08bc2a00736eb`.

## Founder .553 MQTT input dependencies

MQTT-005, UI-004, CFG-002. The browser initially showed only the humidity
value and a remove button for `mqtt/room`. The German and English settings
now identify the direct fan, fixed climate inputs, named sensor and fan
using its air VPD. Changing the quantity under the same ID shows these
dependencies in the restore preview. Keeping the binding and adding a
second input leaves them off the affected list. Switching to manual
cleared the indirect fan reference while the measured value stayed
constant. A reserve-only binding showed its rule without a timing warning.
Review sent no control commands. All 15 browser suites passed, including
the compiled dashboard transfer and 1,579 bilingual entries in 11 catalogs.

The native device test accepted an external humidity of 50 percent for
a direct rule. The same input paired with 21 °C yielded `MISSING`.
The control case with a precise timestamp yielded a valid reading.
MQTT v1 reports whole seconds. The offline plan identifies affected
climate sources without changing the restore order. All 17 plan tests
and six archive and preview tests passed.

The local Founder-S3 build produced `founder-dev.20261219.553` with
2,292,608 application bytes and SHA-256
`11d4c5fedc763e8c5bac514964861a7e2e0e95455c8348622213159bae686f14`.

## Archived rule quantities

CFG-002. The restore planner proposed a sensor replacement that retained
the source ID but dropped the measured leaf VPD used by an archived rule.
The loopback regression now blocks this combination before file creation.
Changing the rule to estimated leaf VPD allows the matching sensor step.
The planner checks all 14 named quantities, including both pressure modes
and local or named air for both leaf quantities. The 16 plan tests and
six related archive and preview tests passed. All controller requests in
the new case were fixture reads or read-only previews.

## Founder .552 missing virtual inputs

CFG-002, UI-011. An English equipment check showed a German message
when the missing source used a 16-digit token. Chromium now identifies
the missing sensor in both languages for 12- and 16-digit tokens, with
the older text response and with structured details. A separate case
names a missing dew point margin on an existing sensor. Language changes
kept the draft blocked and sent no commands.

The native `--named-vpd-fan` test checked the exact source and signal,
including a later absent sensor taking priority over a missing quantity
in the same rule list or on a second fan. Successful previews and revision
conflicts omitted these details. Storage, output write counts and Pause
stayed unchanged. Restore preflight, scope and revision tests passed.
The Founder-S3 build produced `founder-dev.20261219.552` with 2,290,192
application bytes and SHA-256
`ef92c7edeebeb6fa4508a3671d9bc4d8ada90db1c6db9b95ef76621b252795ca`.

## Founder .551 indirect sensor rules

UI-004. A leaf VPD rule initially appeared on none of its three input
readings. At 390 px Chromium now shows the fan name and rule number on
the reference temperature, reference humidity and disconnected leaf
temperature. The unrelated humidity stays clear. Switching to manual
removes all three references. The test checked both languages and sent
no control commands.

The same fixture checked estimated leaf temperature, dew point margin,
temperature and humidity differences, CO₂, both pressure modes of drying
potential and directly bound equipment. Regular equipment carries its
mode without the fan-specific enable flag. All 15 browser suites passed,
including the compiled dashboard transfer. The Founder-S3 build produced
`founder-dev.20261219.551` with 2,288,480 application bytes and SHA-256
`075d5f20ec68b6d526c7f5cb5fa3e65bedff5a5b98d73e321c24a797903abfa0`.

## Founder .550 compact backup downloads

CFG-002. An eight-sensor browser fixture with leaf air, margin, CO₂
and pressure bindings produced an 8,288-byte download. The old file
picker refused it above 8,192 bytes. The new download contains the same
JSON in 6,157 bytes. Chromium reopened both files. The browser accepted
a 65,536-byte file with whitespace and refused the next byte. For both
scopes a separate size test used a synthetic padded field with a multibyte
character to check the exact 16,384-byte request boundary. Neither size
test sent a restore command. The controller still validates the contents.

The complex native equipment fixture produced 12,335 compact export bytes
and a 12,465-byte command. The controller restore preflight, session and
revision tests passed. The local Founder-S3 build produced
`founder-dev.20261219.550` with 2,285,360 application bytes and SHA-256
`85dc45e99ffd919e47807547dd63c350d87a8ccdc7322655cea46db7e3fad761`.

## Founder .549 named air for leaf VPD

VS-003. The previous firmware rejected a named vapor pressure for
leaf VPD. The native `--leaf-air` test exercises measured and estimated
leaf temperature, a shared parent and mixed dew point and vapor pressure
links. It accepts three levels and rejects a fourth level, a mixed cycle,
self-reference, a missing parent and an air VPD ID in place of vapor
pressure. Bad selections leave storage untouched. After the parent
expired, the simulated fan used its 17% fallback even with fresh local
inputs. A fresh reference restored the previous demand.

Backup version 7 survived restore and reload. Changing the input of a
parent used by an active rule failed. Storage grew from 3,148 to 3,180
bytes only with a link and returned to 3,148 after the last link was
removed. The offline archive and restore planner checked both dependency
types, parent identity and changed physical inputs. Chromium covered both
leaf modes, language changes, disabled cycle choices and mixed backup graphs.
The existing skew, burst and recovery tests passed. Hardware timing is open.

The local Founder-S3 build produced `founder-dev.20261219.549` with
2,284,016 application bytes and SHA-256
`e937020dd18ce4654cc6929f144c72551c07a98ad3a5fc37d8768e0c319309eb`.

## Founder .548 vapor pressure inputs

VS-003 and VS-008. On the native host, 18 °C at 40% RH and 20 °C at
35.3080177% RH produced the same named vapor pressure of 0.823891759 kPa.
Recomputing the pressures with different floating point operations gave
a drying potential of −0.000000477 g/kg at equal standard pressure.
The equality assertion failed before the change. Both sides now use
their named vapor pressure and return exactly zero for equal inputs.

All air readings refresh before consumers run. The native
`--vapor-inputs` case checks a later reference slot and reciprocal
comparisons, zero humidity, missing and expired readings, time skew
and recovery. The unit test covers both air intervals, both pressure
modes, a missing pressure and the 2,000/2,001 ms boundary. The margin
and leaf tests passed along with profile, history and discovery checks.
The physical timing check remains open.

The local Founder-S3 build produced `founder-dev.20261219.548` with
2,281,168 application bytes and SHA-256
`a25e48d8a8812047888edd2568898be6537fd09c893d50b8a1ca4802776a4f96`.

## Founder .547 named climate roles

PROF-002 and VS-008. The schema validator and binding preview rejected
`climate.dew_point_margin_k` as an invalid sensor role. The controller
now reads supported virtual IDs from the named sensor registry. The
physical role list is unchanged. The schema and controller accept the
original reproducer. Both preview routes passed 139 shared contract
cases. All 19 profile format tests, four examples, the catalog check
and the offline profile hub browser test passed.

The native `--profile-climate` test compares the source and quality of
every candidate with status for 28 source and signal pairs, including
expiry and recovery. Each healthy pair produced the exact requested fan
rule in a preview with plans stopped. An estimated leaf temperature
source failed a measured leaf temperature binding. The previews left
storage and output driver writes unchanged. Physical imports on two
layouts remain open.

The browser test checked the target temperature in °C and the relative
humidity difference in percentage points in German and English. The
named fixture puts a dew point first to catch lookups that match the
source alone. The review uses the unit for the exact source and signal.

The local Founder-S3 build used 137,308 bytes of RAM and 2,281,037 bytes
of flash. The image check identified `founder-dev.20261219.547`,
2,281,408 application bytes and SHA-256
`c5247653d380de1ca29f9ed65b476e259409af87dc528767c6984329166c4b59`.
No physical device was involved.

## Founder .546 build

The local Founder-S3 build for VS-003 and VS-007 used 137,308 bytes of
RAM and 2,280,269 bytes of flash. The image check identified
`founder-dev.20261219.546`, 2,280,640 application bytes and SHA-256
`cf0a63830f80b1e2426fc4cd921b901dca5ef9497ac63edfffda48f10de2fca4`.
No board was queried or updated.

## Founder .546 dew point timing

VS-003. On the host a surface reading preceded the two air readings by
1,000 and 2,001 ms. The previous code compared the surface only with the
older air timestamp. It reported an OK margin and commanded 44% in the
test fan rule. The air reading now retains its newest input age as well.
A sensor that captures both air measurements together uses one timestamp.

The native `--dew-graph` regression checks both orders of air temperature
and humidity. At 2,000 ms the rule uses 44%. At 2,001 ms the dew point is
still usable but the margin becomes null with quality INVALID and the rule
uses its configured 25% fallback. Fresh inputs restore 44%. The climate
unit test repeats the boundary across the 32-bit timer wrap and checks
that stale and missing inputs keep their respective quality. These are
simulated fan values. Physical update latency remains unmeasured.

## Founder .546 climate recipes

VS-007. Four valid retained series returned HTTP 400 before the fix.
Two had humidity differences in pp and two held drying potential in g/kg
with measured or standard pressure. The offline evaluator also rejected
these units. Both evaluators now accept them for series and constants.

`compare_recipe_api.py` passed 298 general requests and 40 requests over
28 named series covering all 14 quantities. The latter include signed
differences, three-sample means, a gap and recovery. Mixing pp with % or
g/kg with g/m³ is rejected. Exported inputs are rounded to three decimals,
so these comparisons allow 0.000501 absolute error. The 32-node, 120-sample
capacity test and six offline tests passed. The History browser test checked
the signed values and unit labels using simulated responses.

## Named climate discovery on Founder .545

VS-008. The discovery generator rejected `climate.dew_point_c` from
a named source because its only selection option accepted VPD. The
new [climate option](api.md#named-climate-signals-in-home-assistant)
covers all 14 quantities. The original VPD option and five defaults stay intact.

The native `--ha-signals` test compares each MQTT signal array with
HTTP status for three sensors. It exercises both leaf temperature and
pressure modes. The Jinja2 test renders 28 source and quantity pairs
from these packets, checks signed differences and units, clears expired
samples at ten seconds and restores the readings after fresh input.
It also rejects incorrect units, duplicate selections and unknown IDs.
Two loopback Mosquitto tests cover default discovery and the optional
subscription. Live Home Assistant and physical fan tests remain open.

## Founder .545 late status after a lost command reply

TEST-003, 18 December 2026. [PR run 1226](https://github.com/grovahome/grova-cube-firmware/actions/runs/50399252254)
failed on `c314966` in the diagnostics browser suite. The panel showed
the active `.local` hostname after a simulated loss of the reply to a
hostname change. The test now holds a successful status response that
started before the command and delivers it after the lost reply. This
reproduced the assertion locally on .544.

On .545 the browser drops that response. The hostname stayed hidden
and saving stayed disabled through the language change. A separate
successful read brought both back. The command count confirmed there
was no automatic retry. This exercises the mocked control and status
routes. No board or OTA transfer was involved.

The Founder-S3 build reported 137,260 bytes of RAM and 2,280,049 bytes
of flash. The image and staged read checks identified
`founder-dev.20261218.545`, 2,280,416 application bytes and SHA-256
`f6ae41cd61e14d9280d4ba952704b839a284254b5eacf39138e0f95009b269b2`.
All 15 Chromium suites passed locally, including the diagnostics test
and compiled dashboard transport. The 18 boot and 29 return cases,
sensor replacement controls, display offsets, dew point import, VPD
discovery and temperature replay isolation passed on the host.

## Temperature preview during ordinary fan operation

AI-003, 18 December 2026. [Decision 13](founder-decisions.md#13-ai-003)
limits the approved development scope to analysis, prediction, advice
and simulation. The .544 host case `--temperature-isolation` used the
same history and settings for the normal controller and the existing
comparison. It loaded the ordinary rule into the simulated fan driver.
Turning the replay option on, off and on again produced a comparison
of 29%, no comparison and 29%. The regular demand stayed at 24% in
the history and on the host driver. The three preview requests made
zero driver writes and left the saved settings unchanged. The next
control pass stayed at 24%. At 10,000 ms sample age it used the
configured 17% fallback.

The [replay checks](#founder-469-forecast-comparison) passed again,
including implausible extrapolation, prior error and disabled operation.
The [feedback and delayed-limit cases](#founder-537-temperature-feedback-and-delayed-limits)
reproduced the earlier results. The ordinary demand held during a pending
limit and dropped to zero at the active limit. All 13 offline estimate
tests passed. No new forecast variant or controller behavior was added.
The comparison showed no settling advantage. Predictive outputs remain
disabled and physical stability remains unverified.

## Founder .544 dew point dependencies

VS-003, 18 December 2026. The .543 browser enabled both the Core check
and restore for a four-level file. The controller already rejected it.
On .544 the browser blocked both actions for a fourth level, an indirect
cycle, a self-reference, a missing ID, a duplicate ID and a text ID.
It accepted three levels in non-topological file order and reciprocal
comparisons of physical readings. The editor also disabled a change to
the first sensor that would have put an existing consumer at level four.
The German and English messages and the automation and backup flows
passed in Chromium.

The native `--dew-graph` case rejected the four-level import at preview
and restore with zero storage writes and no revision change. Moving the
fourth sensor alongside the third passed preview. The same suite
covered skew, 249 rapid updates across uptime wrap, fallback and recovery.
The offline archive dependency test passed independently.

Founder-S3 built with 137,260 bytes of RAM and 2,279,825 bytes of flash.
The staged image check identified `founder-dev.20261218.544`. The 18
boot cases, 29 return cases, display offsets, replacement controls,
dashboard delivery and diagnostics also passed. No hardware was used.
These tests cover the supported dew point dependency. General virtual
input types and physical update latency remain open.

## Named VPD discovery on Founder .543

VS-008, 18 December 2026. The earlier generator emitted only the five
environmental sensors and rejected the new `--vpd` selection. The
[optional generator](api.md#named-vpd-in-home-assistant) now consumes
the existing named signal without calculating VPD again.

The native `--named-vpd-fan` case compared the rule, status, chart
history and MQTT snapshot for the same source and quantity. The
generated Jinja template rendered 2.118325 kPa, unknown when stale
and 2.118325 kPa on recovery. The fan used its configured 25% fallback.
Separate cases covered an omitted source, unhealthy settings, a renamed
source, duplicate rows, expired samples, wrong units and the two leaf
VPD IDs. The native registry test also verified deletion and damaged
settings. Chromium kept a selected card and its history link pinned to
the same ID through a stale sample and recovery.

On a temporary Mosquitto broker the optional reader received a virtual
snapshot from the selected controller. The generated default permissions
were unchanged. No configuration was published to an installed system.
The template tests ran with Jinja2. A running Home Assistant instance
and a physical sensor driving a fan remain to be checked.

## Founder .543 sensor replacement

SENS-003, 18 December 2026. Before the change a simulated SCD41 with
a different serial at the original address supplied valid CO₂ to the
old binding 2.5 seconds after data became available. The new regression
expected missing data. After the fix the exact source, shared CO₂ signal
and derived climate stayed unavailable until confirmation and a new
sample. The previous display correction did not apply to the replacement.

- The native device suite covered SCD41 and SHT4x changes, reconnection,
  unchanged neighboring channels, short serial replies of zero to five
  bytes and bad CRC. The `replacement` case started with saved identities
  and two channels now reporting the same serial. The changed channel
  used its configured 35% rule fallback while the other stayed valid.
  Confirmation required one storage write and a fresh measurement.
- The harness rejected each truncated record length and a bit change in
  each of the 20 bytes, a copied record from another position, inconsistent
  lookup, read and write failures and an uncertain commit. A new reader
  loaded the approved serial before and after replacement.
- The controller cases `--sensor-replacement` and `--sensor-offsets`
  exercised local Pause, boot, confirmation and command scope. The
  three native recovery captures and the 64-device inventory passed.
  Chromium verified cancellation, confirmation and blocked controls,
  plus boot evidence, dashboard transport and diagnostics. The 18 boot
  cases and 29 return cases passed again on the host.

PlatformIO built Founder-S3 with 137,260 bytes of RAM and 2,277,921 bytes
of flash. The [binding contract](api.md#sensor-replacement) covers the
built-in serial readers. Physical replacement remains open. No module
EEPROM was accessed or added.

## Founder .542 OTA return

OTA-001, 18 December 2026. With a saved Pause, a verified previous slot
and a driver fault on the candidate's first start, the .541 host path
made zero rollback requests. The regression expected exactly one.

The .542 controller harness passed 18 existing boot cases with a second
process reading the paused settings, plus 29 `--ota-return` cases in
`tests/controller/run_tests.py`. The latter model both slot directions,
SDK selection and restart in memory. Driver, equipment-read and
confirmation failures requested a return once. The restored application
read the unchanged settings, stayed paused with no schedule pending and
required manual release. The harness also covered a bootloader abort,
an ambiguous confirmation, a failed SDK call, unreadable or changed
images, invalid slot assignments, loss of Pause and power-on. Flipping a
bit in each of the 220 retained bytes individually invalidated the record.
The publisher mismatch and second use were rejected.

The Founder-S3 application built with 136,828 bytes of RAM and 2,271,901
bytes of flash reported by PlatformIO. The unsigned and temporary-key
builds both placed the retained record at `0x50000000`. The staged-image
callback and reinstall, channel and plan capability checks passed.
The signed callback accepted the test image and rejected eleven invalid
transfers. Chromium passed the German and English boot panel checks,
dashboard transport and diagnostics.

The [return contract](architecture.md#founder-ota-return) requires support
in both applications. Updating from an earlier sender cannot demonstrate
it. These tests simulate SDK state transitions. Physical interruption,
real reset and return with configuration and outputs observed, followed
by manual release, remain open. No installed build changed.

## Gateway recovery after retry

API-004, 18 December 2026. Before the fix an acknowledgement on the
second or fourth attempt left the next batch waiting for 120 or 480
seconds respectively. Two regression tests reproduced the extra delay.
An acknowledgement now resets only its own delivery reservation to the
normal one-minute interval from send time. Failure and uncertain delivery
retain the existing backoff and idempotency key.

Twelve unit and loopback tests passed. With a controlled clock the
fourth attempt succeeded after 60, 120 and 240 s retry intervals. The
next recovery was blocked at 59 s and delivered at 60 s. A late reply
left the newer reservation intact. Failed and incomplete status reads
preserved the cursor. An already queued batch could retry while status
was unavailable. The separate `event_webhook_interop.py` run used real
cooldown intervals and a fresh process per poll. Its loopback receiver
accepted exactly one warning and one recovery with distinct keys.

In a separate test, a local adapter forwarded two status GETs to Board 1
on .522 at uptimes 39,919 and 39,920 s. It simulated HTTP 503 before
baseline, then a short body and HTTP 503 between the successful reads.
Five fresh CLI processes returned error, baseline, error, error and
`no_events`. The saved cursor stayed at sequence 2 after baseline.
There were no warnings and the isolated local receiver saw zero POSTs.
The adapter simulated the interruption. No installed LAN, controller or
broker was taken offline.

## History clock conflicts across separate imports

HIST-004, 18 December 2026. Offline replay used private copies of the
[two .522 windows](board-bringup.md#board-1-history-and-memory-on-founder-522).
The first contained 120 SHT4x temperatures. For the second import,
subtracting 30 seconds from the observed epochs of 120 humidity points
simulated a clock correction. The controller and original files stayed
unchanged. Before the fix both imports succeeded, leaving 119 epochs
with two distinct capture uptimes on the same boot.

The archive now checks the epoch prefix of its primary key once per
identified capture inside the write transaction. The conflicting replay
failed with all 120 original points intact. The unmodified humidity retry
inserted all 120 points and the eight-series replay still matched 968
distinct points. All 42 archive and actuation history tests passed,
including rollback of expiry and partial inserts across timer wrap and
a separate boot with its own timeline.

## Sensor identity during offline recovery

TEST-004 and SENS-001, 18 December 2026. The [offline comparison](board-bringup.md#offline-comparison-of-a-sensor-interruption)
accepted CO₂ from an SHT4x and nine contradictory unit cases before
the fix. All twelve sensor recovery tests now pass, including pressure
on a BMP280 and rejection of humidity on that same type. The native
inventory matched all 136 signal and unit pairs across 64 simulated
devices. All six simulated SHT4x and SCD41 loss and recovery sequences
still passed. An omitted unit remains compatible with older captures.
The optional descriptor comparison brings the suite to 14 passing
tests. It rejects serial changes, an incremented replacement count even
with the original serial, a different boot, stale or mismatched raw
samples, reused files and ambiguous references. The paired status and
descriptor test crossed the 32-bit timer wrap. [Two healthy .522 pairs](board-bringup.md#offline-comparison-of-a-sensor-interruption)
matched on Board 1. Physical recovery remains open.

## Mobile history at full capacity

UI-007, UI-012 and TEST-003, 18 December 2026. The Chromium fixture
used a 320-pixel touch viewport, fourfold CPU slowdown, 57 sensor
series, seven output series and 120 samples across 32-bit timer
rollover. The selected measurement was a gap. All five refreshes
retained focus and the same timestamp and gap text while the slider
and its accessible position moved back one place each time. The next
keyboard step showed 29 °C. No write request or horizontal overflow
occurred. The final run took 26–39 ms per refresh through two animation
frames on this host. This is a regression observation without a phone
performance threshold.

The layout, history and accessibility suites passed with the .541
host fixture. They covered 320, 390, 820 and 1440 pixel layouts, five
touch destinations, offline states, keyboard focus and cancellation
without writes. Two browser contexts loaded the compiled dashboard.
The transport test allowed a same-origin frame and blocked the
cross-origin frame. A physical phone and screen reader remain open.

## Founder .541 history and memory review

HIST-001, PERF-001 and TEST-004. The .541 native suite passed ring
rollover, gaps, pruning, series limits, clock correction, capture timing
and HTTP memory recovery. The 13-curve fixture used 58,665 combined
status bytes and 12,225 equipment storage bytes. With the full sensor
inventory the combined status used 87,544 bytes. All 16 simulated
allocation failures recovered, with 43,329 bytes of response capacity
remaining at the observed 87,743-byte peak. The host
benchmark with `--with-live` retained all 64 series across seven batches
of 2,000 captures. Median batch time was 6,827 µs with Zig C++ at
`-O2`. Host storage and timing cannot establish the S3 memory margin.

Offline replay of the [Board 1 .251 log](board-bringup.md#board-1-startup-and-representative-memory-on-founder-251)
matched the recorded 22 samples, four devices, five rules, 173,684-byte
internal heap minimum, 2,340-byte loop stack minimum and 97,451 µs loop
peak. The five history routes and snapshot workload matched the saved
report. These data cover the representative .251 fixture. Full S3
configuration, fragmentation and loop latency under that load remain open.

## Founder .541 access and network checks

18 December 2026, host simulation and local loopback only. No
commissioned controller, broker or gateway participated.

| ID | Executed check | Result |
| --- | --- | --- |
| SEC-001 | Six HTTP route tests, native application and Wi-Fi HTTP fixtures | The [matrix](founder-access.md) covers all 34 registered method and path pairs once. Provisioning refused 17 operational GETs and nine POSTs before dispatch. All 54 interleaved origin refusals, direct request header checks, Wi-Fi setup and local client recovery passed. |
| MQTT-002 | Three broker cases in `mqtt_acl_test.py` and native replay checks | A disposable Mosquitto instance on loopback exercised controller, operator, observer and isolated input permissions, a clean reconnect and a broker restart with a retained fixture. The host separately checked output command replay, expiry and clock correction. |
| MQTT-005 | Native `external-inputs`, `reconnect-backoff`, `snapshot-wifi-loss`, `snapshot-broker-change` and input restore | External input limits, loss, reconnect and paused settings restore passed. A deployed broker outage with local fallback remains open. |
| API-004 | Nine gateway unit tests and `event_webhook_interop.py` | A refused receiver connection, process restarts and real cooldowns produced one warning and one recovery with distinct delivery keys. An installed LAN and gateway outage remains open. |

These results leave individual HTTP authorization, physical reconnect
and output behavior open. They do not change commissioning or enable pairing.

## Local cycle file review

HUB-006, 18 December 2026. All eleven journal tests passed. The
`review-share` command accepted the current aggregate export with
no newline, LF or CRLF. It refused the private summary, an obsolete
open-cycle export, a changed duration, duplicate keys, a boolean count,
extra content, a second document and oversized input. Rejections printed
no report or candidate contents. The check reads at most three bytes
past the expected JSON length and writes neither file.

A synthetic 60-second cycle with one watering produced the same file
digest in the CLI and in PowerShell. The [pilot worksheet](cycle-pilot.md)
still needs a real participant and a real cycle.

## Signature space in OTA boot evidence

OTA-001 and SEC-004, 18 December 2026. Two synthetic comparisons
previously accepted a 6,553,552-byte candidate for a signed receiver.
Its 64-byte trailer would exceed the 6,553,600-byte slot by 16 bytes.
The accepted handoff and the rejected boot comparison now reject
that candidate. Both accept the 6,553,536-byte boundary fixture.
The original slot is not retransmitted during recovery.

Nine selected `check_ota_test.py` cases passed for handoff, failed
boot, partial transfers and postflight evidence. These checks establish
size compatibility only. No board, transfer or reboot was involved.

[PR run 1214](https://github.com/grovahome/grova-cube-firmware/actions/runs/50373569809)
failed in `soak_update_test.py`. The synthetic local image omitted
`application_bytes`, causing ten errors. With the verified file length
in the fixture all 33 tests passed locally. A regression also checks
that a smaller length in a receipt cannot override an oversized file.
[PR run 1216](https://github.com/grovahome/grova-cube-firmware/actions/runs/50376699995)
passed on `fc847b66ee392070937bb913adf75dc810922d38`.

## Founder .541 expired sensor samples

SENS-001 and TEST-004, 18 December 2026. The native `rollover` case
started with SHT4x temperature and SCD41 CO₂ readings just before
the 32-bit millisecond counter wrapped. Both stayed usable across
zero within their ten-second window. A simulated mux fault prevented
new readings. The cached samples went stale. Advancing simulated time
to the old timestamps one timer cycle later made a stale reading valid
again on .540.

On .541 the driver remembers expiry. Both sources reported missing
measurements and climate values at the repeated timestamps, before
and after the next driver loop. Neither rule input nor the shared
registry reported a valid value. New samples restored both sources
after mux recovery. The normal device suite also passed.

The [offline comparison](board-bringup.md#offline-comparison-of-a-sensor-interruption)
previously accepted a sample before boot and a retained sample one
millisecond older than the previous reading. All nine tests now pass,
including the same timestamp and one millisecond newer on either side
of timer rollover. The native driver inventories and an existing
paused host status passed all six [recovery comparisons](#paused-sensor-recovery-comparison).

The .541 Founder S3 build used 136,604 bytes of static RAM, unchanged
from .540. The 2,269,648-byte application passed standalone, staged
image, channel, reinstall and journal checks. The timer jumps were
simulated. No physical fault, continuous uptime or long run was tested.

## Founder .540 staged entry point

OTA-001 and SEC-004, 18 December 2026. The .539 host callback failed
to abort a test image with entry point zero. Only the entry address
changed before the test recomputed the embedded digest and signed the
image with its temporary key. The offline helper rejected it. The host
test stops at the callback and cannot establish SDK activation or boot.

Both .540 receivers now check the [held header](architecture.md#founder-ota-channel-selection).
The native Wi-Fi test in `--staged` mode rejected wrong magic, a change
in either S3 chip ID byte, inconsistent segment counts and entry points
in data, outside loaded code or exactly at the end of a code segment.
It accepted the first and last aligned instruction addresses in the
fixture. All ten injected slot read failures kept the image blocked.
The `--reinstall` test rejected a change in each of the 16 held bytes
individually and accepted the original again.

The standard S3 build passed standalone verification, staging, channel,
reinstall and journal checks with a 2,269,568-byte application.
`python tests/controller/check_signed_ota.py --platformio pio` built
the optional S3 profile, accepted its signed 2,382,864-byte application
and rejected eleven invalid transfers including the correctly signed
zero-entry image. Failures reported `IMAGE` with Pause and output
inhibits retained. No board was contacted. Physical interruption,
rollback and production key provisioning remain open. The subsequent
[SEC-004 decision](founder-decisions.md#2-sec-004) defines the publisher
and key management policy.

## Founder .539 OTA buffer cleanup

OTA-001, 18 December 2026. The pinned Arduino updater allocated a
separate 16-byte header on the first sector write. Reset released only
the sector buffer. The [Founder build](architecture.md#founder-ota-buffer-lifetime)
now releases both together. The installed SDK stays unchanged.

After building `grova_founder_s3`, run the host test against simulated
flash. Both runs count allocations made by `Updater.cpp` only. The
baseline counts its array delete as a release to isolate the header leak.

| Command | Result after 16 aborts following the first sector write |
| --- | --- |
| `python tests/controller/check_ota_abort_heap.py --stock` | Failed as expected with exit 1 and 16 allocations totalling 256 bytes still live. |
| `python tests/controller/check_ota_abort_heap.py` | Passed with zero live allocations and zero retained bytes. |

The test split the first header after five bytes and varied its final
byte on each attempt. Allocation failure, flash write failure, premature
end and digest mismatch all left the header unavailable and the slot
unselected. A two-sector retry restored its own original header only
during finalization and released the buffer. Both builds generated the
same updater source. A modified framework source failed the digest check.

The default .539 S3 application passed standalone verification at
2,269,440 bytes. The native channel test rejected a missing header and
accepted the next valid transfer. Reinstall and journal capability
checks passed with the compiled image. The optional S3 profile built
with a temporary public key. `check_signed_ota.py --platformio pio`
accepted the signed 2,382,736-byte application and rejected ten invalid
transfers. The updater now provides the complete header or no header,
so the former short capture case runs at the updater boundary.

No board was contacted. The host test cannot measure device heap
usage or demonstrate physical interruption and rollback.

## Founder .538 signed OTA qualification

SEC-004 and OTA-001, 18 December 2026. The standard Founder S3 build
passed standalone verification at 2,269,520 bytes. The optional
[signed build](architecture.md#signed-founder-qualification-profile) failed
without a public key as intended. With a temporary key it produced a
2,382,928-byte application. A second build with a new key in the same
directory retained the new pin. Disassembly of ArduinoOTA's update
routine showed a call to the capture wrapper only in the signed ELF.

`python tests/controller/check_signed_ota.py --platformio pio` uses
OpenSSH, a host C++ compiler and libsodium. Local execution used Zig
0.15.2 and the static MinGW libsodium 1.0.22 library. The production
callback in the host fixture accepted the signed application with a
split header. It rejected eleven transfers. These covered missing and
short captures, a failed slot read, changes to the header, descriptor,
digest and signature, a missing signature, a signed developer image,
a different embedded key and another signer. Each rejection preserved
Pause and the output inhibits. The offline helper also rejected the
catalog namespace, a different hash algorithm and an existing destination.

Six partial-transfer and recovery checks passed against synthetic local
captures. They included key continuity in archived evidence, the
standalone recovery image and the extra 64 bytes required by a signed
receiver. Three existing catalog, bundle and first-flash signature tests,
the developer callback's `--ota-errors` checks and five HTTP route tests
passed. The ordinary OTA delivery path was excluded.

No board was contacted. The callback ran on the host. Stack reserve,
timing, SDK activation of a transfer carrying a trailer, interrupted
writes, recovery and rollback remain unmeasured. A temporary public key
provides no production provisioning, custody or revocation decision.

## Founder .537 temperature feedback and delayed limits

On .536 the native forecast comparison increased a fan request while
the projected temperature crossed an upper limit with a 60-second delay
and a zero-percent action. The rule did not yet have an active warning.
On .537 the comparison retained the ordinary 24% both before the
measured crossing and during its delay. The active limit returned 0%.
The replay test also covered disabled comparison and excessive extrapolation.

The new `--temperature-feedback` host test feeds the latest proposed
demand into a simulated room. Each of 120 steps represents 30 seconds.
The simulated fan closes one third of the gap to demand per step. The
room closes one fortieth of the gap to its equilibrium, with a 5 °C
reduction at full fan speed. The uncooled equilibrium changes from
26 to 28 °C at step 60. With a 22 °C target and a 5 °C proportional
band, the final continuous equilibrium is 25 °C at 60% demand.

| Comparison | Increased requests | First fallback step (zero-based) | Maximum absolute deviation from 25 °C in last ten samples |
| --- | ---: | --- | ---: |
| Disabled | 0 | No comparison | 0.0797 °C |
| Enabled | 8 | 35, prior forecast error | 0.0798 °C |
| Enabled with one missing observation | 4 | 31, input quality | 0.0797 °C |

The missing sample used the ordinary 17% fallback. Both rollbacks
persisted through the remaining frames. No simulated driver writes
or settings changes occurred. These results show no settling advantage
for this model. The fixture does not establish stability under real loads.

The native comparison, feedback, history, automation, replay policy,
age skew and PID checks passed, as did 13 offline forecast tests and
the Chromium automation suite. The Founder S3 build and embedded image
check passed for `founder-dev.20261218.537`, 2,269,536 application bytes,
SHA-256 `915616462279123cb76996c5f366778a9e91ecdaf812d39f06f9fdde7bcecb68`.

## Founder .522 settings after a rejected .536 boot

The [two-version failure check](founder-settings.md#return-to-the-original-reader-after-failed-confirmation)
used separate Zig 0.15.2 host builds from .522 (`31cd53d`) and .536
(`c5ddd97`). The .522 harness wrote each synthetic settings snapshot.
The .536 harness reported a pending SDK slot after confirmation, rejected
another transfer and saved the resulting storage. A fresh .522 process
then loaded that snapshot.

All three round trips passed. The paused schedule and exhausted daily
budget snapshots were byte-identical. The older reader kept the schedule
paused at a due time and refused further budget consumption after the
limit was restored. The released sensor automation retained its schema 3
journal. Only the Rest byte changed to Pause. The older reader kept both
tested outputs off until an explicit release. This exercise selected
the host processes directly. Physical rollback remains unverified.

## Rejected application in recovery evidence

The optional [failed boot comparison](board-bringup.md#board-1-ota-handoff-from-founder-451)
matched synthetic preflight, failed and recovered boots against a backup
and two application files. The CLI distinguished a safety failure from
failed confirmation, including a later valid SDK reading. It retained
`previous_image_running` as the recovery result. The check rejected
reused boot IDs, swapped files, mismatched identities and contradictory
fault, listener, Pause and output reports. All six targeted offline tests
passed. Boot order, electrical state and automatic rollback still need
independent evidence.

## Founder .536 recovery slot protection

On .535 the native application returned success from `prepareOtaTransfer()`
after the SDK still reported `pending_verify` following confirmation.
The Arduino updater would write to the other application slot. No write
to a physical device was attempted.

On .536 all 17 failed boot cases rejected transfer preparation without
another settings write. Pause and output inhibition held, including
when a later SDK query reported `valid` after failed readback. Each
saved configuration remained paused in a fresh host process. Seven
transfer-start storage failures also passed their recovery checks.

The Wi-Fi host fixture closed the setup AP and kept the station connected
without starting or servicing ArduinoOTA during the boot block. The
error-only callback and Wi-Fi HTTP tests passed. The Founder S3 build
used 136,596 bytes of static RAM and 2,269,109 bytes of flash. The image
verifier identified `founder-dev.20261218.536` in 2,269,472 application
bytes with SHA-256
`dca295eab86712112e8bade5559e625ef4ca8f5bfbbb248123f4f93bc1b3dcd3`.
Physical interruption, recovery and bootloader rollback remain open.

## Founder .535 OTA connection failure

The pinned ArduinoOTA implementation calls `Update.end()` after a failed
TCP connection. The Founder Wi-Fi host test reproduced the resulting
`CONNECT` → `END` sequence on .534. The second callback replaced the
cause with `END` and cleared the announced size.

On .535 the same test retained `CONNECT` and 0 of 20,000 bytes. The
observer received one failure and the counter recorded both callbacks.
A retry that stopped at 4,096 of 12,345 bytes reported `RECEIVE`.
Independent `END` errors remained visible. The test confirmed Pause,
inhibited outputs, stopped fans and unchanged simulated storage across
these failures. A failed Pause write still reported `PAUSE` after both
callbacks.

The Wi-Fi host fixture passed with `--ota-errors` and Zig 0.15.2.
Eight offline tests passed for failed transfers, local refusals and
same-boot receipts. The Founder S3 build and embedded version check
passed for `founder-dev.20261218.535` (2,269,408 application bytes,
SHA-256 `dfe3da48c01a2e37aaddcd1ee0a6c56a2bd44f4e28ce79dabd0d17c6e0a9e420`).
No board was contacted. Physical interruption, recovery on the original
slot and rollback after a bad boot remain open.

## Founder .534 browser language coverage

**UI-011 reached software testing.** The local browser uses German or
English for navigation, setup, device assignment, sensor and rule editors,
history, diagnostics and command feedback. Events, charts, boot diagnostics
and the panel guide can keep individual overrides. Browser language changes
do not set the physical display language. Names, file contents and technical
controller replies retain their original wording.

The Chromium accessibility test checked 1,559 pairs in eleven catalogs.
Both labels had to be present, with matching template fields. An unknown
key and an inherited property name fell back to the localized unknown
label. A missing English translation used the German label. Tests also
checked the document language, both PWM choices, saved preferences,
unavailable browser storage, focus and cancellation without control writes.

The control test dismissed the English pump ledger repair prompt, then
checked the German prompt and the request to a simulated Core. After a
lost acknowledgement the translated warning retained the no-retry message.
Switching languages after a rejected write kept the technical reply
available and sent no additional command.

| S3 artifact | .509 | .534 |
| --- | ---: | ---: |
| Application bytes | 2,102,448 | 2,269,360 |
| Compressed dashboard bytes | 137,600 | 174,770 |

The application sizes include all changes since .509. The .534 build used
136,596 bytes of static RAM and 2,268,997 bytes of flash. The verified
application SHA-256 was
`e266a799e88969d5c9fa15d2d61a593aad3192bdd41ffebd289ec5cc8fe25ef1`.
The dashboard decompressed to the 614,374 bytes of the source HTML.
The Founder S3 build, first-flash package verification, controller tests,
web checks and all 14 browser suites passed. The final 150 Python tests
covered pump traces, sensor recovery, weekly comparisons, OTA checks,
restore planning and HTTP routes. All passed. The display checks covered
109 shared labels and 17 guide entries. Physical OLED glyphs and spacing
remain open. Neither board received .534.

## Founder .533 Rule simulation and diagnostics

Previously the standard replay accepted arbitrary frames once the duration
and list type matched. Chromium accepted a 30 s interval over a simulated
millisecond counter wrap. It rejected 18 altered responses including
reordered sources, an invalid selected index, time outside the requested
span, an invalid winner and inconsistent demand for true, false and
unknown conditions. The existing temperature comparison checks still run.

Switching languages preserved the expanded result list, forecast comparison,
condition verdicts and open rule diagnosis. The browser showed source age,
priority and demand in both languages without simulating again. No physical
actuation or feedback was measured.

The Founder S3 build and package (2,265,392 application bytes), controller
tests, web checks, five HTTP route checks and 14 Chromium suites passed.

## Founder .532 Rule and condition drafts

Converting the controller's whole seconds to minutes and back in JavaScript
produced a fractional result for 3,272 supported values, beginning at 62 s.
The editor accepts floating-point conversion noise up to one nanosecond.
Chromium checked every whole second from 60 to 86,400 through a number
field, saved 62 s through the form and blocked empty, fractional and
out-of-range entries without a command.

The German and English views retained curve points, sensor choices, nested
operators, four verdicts and the dates 29 February to 1 March 2028. A
median comparison threshold of 0.0001 remained visible in both languages.
Switching languages did not submit another preview or a control command.

The Founder S3 build, package verification (2,253,120 application bytes),
controller tests, web checks, five route checks and 14 browser suites
passed. These tests used simulated controllers.

## Founder .531 Device assignment review

An equipment draft now records the boot as well as the equipment revision.
Changing either blocks the draft until the user discards it. A simulated
restart with an unchanged revision followed by the original status did
not re-enable saving. In two further cases the Core either rebooted or
reported a failed Pause save between commands. The only command sent
was the request to pause.

The wizard displayed the same two daily windows and 40% level in both
languages. Its Pause notice followed external state changes while open.
The watering review included a 1 ms pulse and the 15 minute catch-up
setting. Canceling sent no command. No board or physical output was used.

The Founder S3 build and package verification (2,240,768 application bytes),
controller suite, web and five route checks and all 14 browser suites passed.

## Founder .530 Schedule drafts

The controller allows every integer from 0 to 60 minutes for a missed
watering. The old editor only offered 0, 5, 15, 30 and 60. Other imported
values could become zero during a later edit. A Chromium round trip now
covers all 61 values. A seven-minute entry survived reload, both languages
and reconstruction of the pending configuration.

Daily windows and repeating intervals converted 1.001 seconds to exactly
1,001 ms. Entering 0.0015 or 0.0009 seconds produced a validation error
without a command. The language switch preserved an overlapping draft and
its warning. The same whole-millisecond check applies to automatic pulse
length, maximum runtime and the optional daily limit.

The Founder S3 build, verified package (2,230,656 application bytes),
controller and web tests, five HTTP route checks and all 14 browser suites
passed. No physical output or pump was operated.

## Founder .529 Portable profile review

Two identical previews could still disagree with the requested profile.
The browser checks role identities, candidate uniqueness, selected device
and source, rule count, quantity, fallback, direction and rule parameters
before offering an import. It continues to recheck the preview and back
up the device configuration before submitting a paused change.

Chromium rejected five malformed role lists and 17 altered previews. The
review kept both choices across a language change and translated the stale
preview warning. Profile names, descriptions and safety notes retain the
author's wording. Two additional comparisons used the compiled host
controller's responses for the temperature ventilation example. The
browser accepted SHT4x on channel 0 with FAN 1 and channel 1 with FAN 2.
Both layouts were simulated.

The Founder S3 build, verified package (2,226,048 application bytes),
controller tests, web checks, five HTTP route checks and all 14 Chromium
suites passed. Neither board received an import.

## Founder .528 Phase timer

The browser previously offered a transition if the response contained
a next ID, even at the last position. It now checks position, ID, version,
minimum duration, time counters and flags before displaying the plan.
The controls and command handler share action checks. A running timer,
exhausted revision or exhausted generation prevents editing.

Chromium blocked 17 invalid statuses and three valid but uneditable
states. It checked the 59 to 60 second boundary, the final phase, a zero
minimum and unsaved sub-second progress. Switching languages retained
the plan. Canceling installation and transition sent no commands.

The Founder S3 build, package verification (2,217,280 application bytes),
controller tests, web checks, five route checks and all 14 browser suites
passed. No live phase plan was installed or changed.

## Founder .527 Settings and MQTT

The S3 omits `mqtt.inputs` for an empty bank. Both that response and an
explicit empty list support backup and review with a healthy input store.
Chromium blocked download and restore for an explicit null, an object, a
null entry, duplicate input IDs and an unknown signal. A healthy reply
did not re-enable an invalidated draft. No command was sent by the checks.

Switching between German and English preserved the unsaved TLS certificate,
password and port, the input ID and signal and the single-setting file.
The review showed the old and new history limits and the data loss warning
in both languages. A canceled confirmation sent no command. Changing the
current limit disabled the reviewed step until the file was selected again.

The Founder S3 build and package (2,213,024 application bytes), controller
tests, web checks, five HTTP route tests and 14 Chromium suites passed.
These checks used simulated statuses and no physical broker or display.

## Founder .526 named climate editor

The Chromium automation test switched between German and English while
editing virtual climate sensors. It compared values, checkboxes and disabled
sources, checked dependent rules by name and dismissed the English removal
prompt without sending a command. After a simulated boot change both save
and removal remained blocked when the old status returned. Reopening the
sensor loaded a fresh draft.

The Founder S3 build, package verification (2,206,320 application bytes),
controller tests, web checks, five HTTP route tests and all 14 browser
suites passed. These are software checks. Neither board received .526.

## Founder .525 sensor references

The .524 browser accepted an 86 °C simulated raw reading and replaced a
usable saved pair with an entry that could no longer be read. The .525
browser applies the file import limits to live readings and validates the
pair again before changing local storage. It checks unique sensor sources
and channels, serial identifiers and a maximum age of 10,000 ms. It also
rejects duplicate display corrections and mismatched corrected values.
The comparison allows for independent rounding of raw and corrected
readings to three decimal places.

The browser tests preserve the original 21.5 °C pair through invalid
readings, show a 0.001 °C difference in both languages, and distinguish
humidity percentage points from percent. Language changes preserve the
selected channel, candidate and input. Tests cover a canceled English
confirmation and a disabled remove button outside Pause.

A read-only .522 descriptor snapshot from Board 1 on 18 December
contained five reference channels from SHT4x and SCD41. Offline replay
accepted all five. For each channel, duplicating the source or channel,
dropping the serial or increasing the age limit to 10,001 ms was rejected.
No reference was written on the board. This does not measure sensor
accuracy or establish CO₂ calibration.

The native suite, five HTTP route checks and all 14 Chromium suites
passed. The Founder S3 package verified with a 2,200,192-byte application.
The dashboard measured 159,714 bytes compressed and 560,265 bytes decoded.

## Founder .524 source selection

The previous browser checked ordering and timestamps but allowed the
reported decision and selected reading to contradict the observations.
The .524 check follows the controller's precedence for minimum valid
count, time skew, spread and the first usable source. It checks the
2,000 ms limit and rejects a value or source under a block. The selected
value must equal the exported sample. Only the spread comparison allows
for independent rounding of measurements and their difference.

On 18 December, 16 read-only previews on paused Board 1 (.522) used
SHT4x on channel 2, SCD41 on channel 3 and an absent SHT4x address on
channel 0. They returned four fallback selections, four below quorum,
four time skew blocks, two primary selections and two disagreements.
The control route count and all seven activity counters stayed unchanged.
No sensor was removed. Physical disconnect and reconnect remain open.

Both browser validators accepted all 16 saved responses. In copies of
each, changing one of the selected source, value, spread, skew limit
or decision produced 80 contradictions. The old check accepted all 80.
The new one rejected all 80. Browser regression includes a measured
22.76227 and 22.51125 °C pair whose exported spread was 0.251015 °C.
Switching languages keeps the policy draft, serial warnings and change
history without repeating the preview.

The Founder S3 package verified with a 2,192,240-byte application.
All native controller tests, five HTTP route checks and 14 Chromium
suites passed. The dashboard measured 158,179 bytes compressed and
553,852 bytes decoded.

## Founder .523 backup review

On .522 a failed retry after an insufficient storage result enabled the
equipment restore button. The .523 regression starts with 17 free entries
against a minimum of 18. An aborted retry, disconnect and reconnect,
language switch and missing storage evidence leave restore blocked.
A valid reply with 18 free entries permits the reviewed draft again.
An initial preview stays optional and older document-only checks remain
supported. The same guard applies to named climate sensors.

Browser checks cover file names, user device labels, translated modes,
missing virtual inputs, climate backup status and a checked browser
layout. The selected file, revision, controls and reset scope survive
language changes. A canceled English climate reset sends no command.
The four reset scopes were exercised with simulated responses.

The native controller and 14 Chromium suites passed, as did the five
HTTP route checks. The Founder S3 package verified with a 2,186,160-byte
application. The dashboard measured 156,767 compressed and 549,176
decoded bytes.

## Founder .522 OTA monitor

With a complete byte count the .521 page accepted a record carrying
both `"state":"failed"` and `"state":"finished"` as success.
The .522 Chromium regression rejects that record and nine other
contradictions. It covers duplicate fields, extra buffered data after
completion, a repeated band, missing counts, a changed total and a
backward final count. Valid failure reports before progress, between
bands and at full size still say that the transfer failed. Only a
consistent completion callback asks the operator to check the new boot.

The optional read-only test uses the local compiled page at the real
controller origin. It matches the preflight boot, ELF, board and
equipment revision. After the first status it opens one progress stream.
Background polls are suppressed during the transfer. The test never
uploads a binary or sends a control command.

```sh
node tests/controller/check_s3_update_progress.cjs IP PREFLIGHT_JSON DASHBOARD_GZIP APPLICATION_BIN --ready-only
```

The readiness check ends the monitor before any upload. For a separately
supervised normal update, omit `--ready-only` to check the browser's byte
counts against the local file size. Verify the new boot and settings
with the [offline transition check](history-backup.md#check-an-ota-transition-offline).

The native controller suite, 95 OTA tests, 13 restore plan checks,
five HTTP route checks and all 14 browser suites passed. The Founder S3
build and package verification passed at 2,173,456 application bytes.
The compiled page measured 153,917 bytes compressed and 539,323 decoded.

## Founder .521 retention and meters

The .520 browser offered to save a reading that denied the threshold
alert at exactly 0.25 mL. For the .521 regression the simulated pump
ran for 100 ms at 2.5 mL/s. The dashboard now recomputes the estimate
and checks the alert using integer products of milliseconds and the
scaled rate. This also covers the largest Wh limit just before and at
3,600,000 ms, when its scaled value exceeds JavaScript's safe integer
range. Duplicate outputs, malformed alerts and inconsistent estimates
cannot be saved or resumed. Settings remain locked while offline.

Switching between German and English preserves the pending duration,
output, rate and threshold. Browser checks include the warning before
deleting history, canceled confirmation prompts, comma input, decimal
display, missing storage and a loss of connectivity. Exactly three
commands reached the fixture, one each for the confirmed limit change,
meter start and save. These are command-based estimates. Actual energy
and flow require physical reference meters.

The Founder S3 build and package verification passed with a 2,172,592-byte
application. The native suite, 27 digital usage checks, five HTTP route
tests and all 14 Chromium suites passed. The compiled dashboard measured
153,709 bytes compressed and 538,669 bytes decoded.

## Founder .520 history tools

The browser test switches the chart language while editing expressions,
PID simulations and climate scores. It checks the local labels, selected
signals, errors and results without submitting a second request. Duplicate
or backward sample times fail validation. A forward step across the
32-bit uptime wrap remains valid.

The .519 dashboard displayed 87.5% for a fixture whose component order
did not match the request. The .520 check compares each source, signal,
unit, bounds and weight with the submitted row. It recalculates coverage,
points and total from the reported durations and suppresses inconsistent
scores. The browser regression includes fourteen malformed responses.

On 18 December, read-only climate score queries on Board 1 (.336) and
Board 2 (.327) used windows of 1, 5, 15, 30 and 60 minutes. Each request
combined SHT temperature and humidity with SCD temperature. Local replay
accepted all ten responses and rejected all ten copies with the order of
the components reversed. Neither board ran .520. No output or setting
changed.

The Founder S3 build and package verification passed with a 2,168,416-byte
application. The native controller suite passed, including 262 shared
recipe checks. All 14 Chromium suites passed. The compiled page measured
152,736 bytes compressed and 535,462 bytes decoded.

## Founder .519 primary views

The initial views now include German and English headings for the port
diagram, physical and virtual sensors, history tools, clock settings and
backups. Sensor cards translate age, quality, assigned rules, reserve
sources and virtual dependencies. The port diagram translates its
accessible names and the warning for the unused water contact.
User-supplied names and exact addresses stay unchanged.

The first browser pass caught two file inputs disappearing when labels
changed. Separate text spans keep both inputs intact. Chromium checked
that switching languages retains the selected equipment file, its preview
and the state of both review and restore controls. The time test dismissed
the English confirmation without a write before testing the German
confirmation. The sensor view kept the offline warning. Four layout
widths from 320 to 1440 pixels and an additional 390-pixel review using
the saved Board 1 status covered the five primary views.

The Founder S3 build used 136,596 bytes of static RAM and 2,159,045
bytes of flash. Both image checks, the native suite, five HTTP routes
and all 14 browser suites passed. The compiled dashboard transferred
150,790 compressed bytes per client. This was a local browser check.
Detailed editor workflows and physical OLED inspection remain open.

## Founder .518 device controls

The fan test first reproduced a German usage counter after English
selection. Device cards now translate current status, operating mode,
schedule, next change, lock reasons, manual controls and pump evidence.
Labels update in place. The PWM draft stayed at 47% through language
changes and a loss of connectivity. The offline view removed the live
state and disabled Apply. The pause test kept Stop available. Switching
languages sent no control commands and preserved the device name.

Chromium also checked target values in both locales, the 12.345 s daily
pump budget, unconfirmed completion after restart and daily limit
rejection. All 14 suites passed, including 147,557 compressed bytes
per client in the compiled dashboard check. Native tests, syntax,
five HTTP routes, the Founder S3 build and both image checks passed.
Static RAM was 136,596 bytes and flash 2,144,853 bytes. This was
software validation only. The rule editor, detailed diagnostics and
OLED inspection remain separate.

## Founder .517 staged load layout

An invalid first load address passed the .516 transfer callback in the
host harness. The fixture stopped before SDK finalization. On .517 the
same callback rejected the layout, held Pause and kept outputs inhibited.
The [visible segment checks](architecture.md#founder-ota-channel-selection)
also exercised overflow, later load ranges, missing executable content,
shared RAM in both directions, flash offsets and repeated pages. Further
cases covered a tiny final code segment, sixteen and seventeen segments,
nonzero fill, a missing digest and all ten read faults of the padded
fixture. The retry passed. All seven compiled applications from .511 to
.517 passed staged and reinstall checks.

The Founder S3 build used 136,596 bytes of static RAM and 2,133,637
bytes of flash. The 2,134,000-byte application and first-flash package
passed verification. The native suite, 25 lifecycle and 23 Wi-Fi
scenarios, 95 OTA and 13 restore tests passed. Of 70 packaging tests
69 passed and one Windows symbolic-link test lacked the required OS
privilege. SDK validation, signer qualification and recovery from a
physical interruption remain separate. No OTA transfer was performed.

## Founder .516 sensor review

An unexpected spike report passed the .515 browser check. The browser
now validates requested thresholds, counts, sample limits, current
status, finite readings and the strict deviation boundary. Two samples
on each side must fit in the window, including across uptime wrap.
Where supplied, capture identity and the reported extrema must agree.
Older summaries can omit identity. The installation check verified
the Core and boot separately before and after each snapshot.

The Chromium test also reproduces a measured deviation of 0.02404 °C
that previously appeared equal to the 0.02 °C threshold. The two
languages now show distinct numbers. A five-minute-old finding stays
in the counts for an hour window without triggering a suggestion.
[Installation results](board-bringup.md#sensor-reference-review-on-two-installations)
cover both boards. All 27 usage tests, including offline meter
acknowledgement, and five HTTP route checks passed.

The native suite and 14 Chromium suites passed on the final build.
The compiled dashboard used 144,872 compressed bytes per client.
Founder S3 used 136,596 bytes of static RAM and 2,132,633 bytes of
flash. Application and first-flash verification passed.

## Founder .515 overview and layout

The dashboard uses the selected browser language for measured and
calculated values, gaps, five-minute changes, profile and zone drafts,
memory and the layout editor. Exact source identities and user text
stay intact. Changing the language updates the reading cards without
rebuilding unrelated editors.

On 18 December the local Chromium checks exercised the overview at 320,
390, 820 and 1440 pixels. Switching languages preserved card order and
width, an exact temperature source and the unapplied profile draft.
The layout checks recorded no control writes. The S3 build used 136,596
bytes of static RAM and 2,130,953 bytes of flash. The application and
first-flash package checks, native controller suite and all 14 browser
suites passed. The two compiled clients each received 144,462 encoded
bytes. This was a local check. Other editors and physical OLED glyphs
remain open.

## Founder .514 reinstall comparison

On 18 December the initial host test changed a byte in the staged
payload and kept the version and digest unchanged. The .513 application
check accepted it. This reproduced a gap before SDK validation. The
test did not attempt an SDK activation.

The [reinstall checks](architecture.md#firmware-release-trust-boundaries)
now use the running image as the reference. Stable and beta fixtures
covered different lengths with equal trailing bytes, truncated segments,
unreadable headers and chunks, withheld bytes, changes on both sides of
a chunk boundary, checksum differences and a successful retry. The
transfer callback rejected a changed byte, kept the outputs inhibited
and accepted the unmodified retry. Native comparisons also passed with
the .336, .511, .512, .513 and .514 application binaries.

The .514 S3 build produced 2,123,008 bytes and used 136,596 bytes of
static RAM. The first-flash package verified against application SHA-256
`d6011b44551ba181497bb33e3d1b28fddc8bc2cace38b69e401dc9f453c91a4c`.
The OTA, update and package regressions passed 197 tests with one
Windows symlink skip. The full native controller suite, including 18
simulated boot scenarios, five HTTP route tests and web checks passed.
The compiled dashboard matched .513 byte for byte. No physical update,
read-time measurement, interrupted transfer or rollback was performed.

## Founder .513 common language selection

On 18 December the Chromium accessibility test selected English in
System and checked all five navigation buttons, accessible names,
headings, icons, focus and the paused onboarding steps. It verified
the event and safety, chart and period, boot and diagnostics and
OLED guide selections after reload. An individual override preserved
the other choices and marked the selector as mixed. A legacy preference,
an unknown common value and a failed storage write were tested.
Switching language sent no control commands.

All 14 browser suites passed, including navigation at 320 pixels and
two clients using the compiled page. The dashboard was 142,489 bytes
compressed and 501,307 bytes decoded. The web source checks, five route
tests and full native controller suite passed. The Founder S3 build
used 136,596 bytes of static RAM. Its 2,122,656-byte application and
first-flash package verified against application SHA-256
`65e38fbde76ce7ba4b8b481e29d6094c88bb353c64d8915157426a5689ae50fa`.
No board was updated. Additional editors still contain German text.

## Founder .512 diagnostics in German and English

On 18 December 2026 Chromium initially reproduced a German-only OTA
prefix form after selecting English. The diagnostic language now covers
the form, active hostname, system and transport metrics, fan recovery,
download controls and manual output test panel. The current name remains
separate from the name saved for the next start. A missing reply leaves
the result unknown and causes no automatic retry.

Changing language retained the prefix, voltage draft, output locks and
diagnostic JSON. Tests covered a refused save, lost reply, confirmed save,
cancelled fan recovery, missing caption, offline state and reload.
No switch of language issued an output or configuration command.
The five HTTP route checks, web source checks, full native controller
suite and all 14 mocked Chromium suites passed. The compiled dashboard
was 141,202 bytes compressed and 497,656 bytes decoded.

The Founder S3 application grew by 14,736 bytes from .511 to 2,117,712
bytes. The build used 136,596 bytes of static RAM. The first-flash package
verified against SHA-256
`e80a128f9cc3fa3d066a5ffdf123b33caa8684dd6658eb6570992cc9ad28db25`.
This release was tested locally. The OLED and individual outputs were
outside the browser test.

## Founder .511 application slots

On 18 December 2026 the native OTA tests accepted transfers in both
directions between distinct Founder slots. Invalid running partitions,
overlap, a shared slot, bad alignment, insufficient capacity and a
target outside flash prevented receipt. Changing the target after
receipt prevented activation. The full native suite passed, including
18 boot scenarios. Factory and misaligned running partitions held Pause
across a second process start.

The Founder S3 build produced a 2,102,976-byte application with SHA-256
`86714396abea72d9b5a99bab27d07112d6d144f035b217e12a66acafe885a0aa`.
The first-flash package passed offline verification. The OTA, update
comparison and packaging suites passed 197 cases with one Windows
symlink skip. Five HTTP route tests and the web source checks passed.
No board received this image. These tests do not establish automatic
recovery or enforcement of production signatures.

## Paused sensor recovery comparison

On 18 December 2026 the native Founder driver tests saved three
inventories for each of three simulated faults. The paused application
fixture supplied the output counters and boot context. The test set
its target name to `grova_founder_s3` because the host reports
`unknown`. [The comparison](board-bringup.md#offline-comparison-of-a-sensor-interruption)
recognized all six loss and recovery sequences.

| Simulated fault | SHT4x temperature and SCD41 CO₂ | Root scan evidence |
| --- | --- | --- |
| No service for 27 s | Stale, then fresh | No new isolation failure |
| Both selected mux channels time out | Absent, then fresh | No new isolation failure |
| Mux isolation fails | Absent, then fresh | Scope failures increased |

All eight Python cases and the full native suite passed. Checks covered
timer wrap, stale data reuse, time ambiguity, duplicated sensors, changed
boot or hardware, nonzero setpoints, changed activity and invalid files.
The comparison establishes no cause for the December 14 sensor loss.
The existing Board 2 recordings and recorder were unchanged.

## Pump software acceptance on Founder .510

On 18 December 2026 advancing the calendar by one hour immediately
after a sensor pulse bypassed the 60 s cooldown on .509. Founder .510
checks the monotonic stop time as well as UTC. The full controller
suite ran against simulated peripherals with these results.

| CORE-003 test | Observed result |
| --- | --- |
| Cutoff | The timer stopped timed outputs during delayed HTTP and MQTT work and six I²C stalls. A second request could not extend a pulse. |
| Cooldown | The RTC jump caused no additional high write or reservation. At 59,999 ms the status still showed 1 s. At 60 s the existing minute guard remained effective. Changing the assignment retained the wait on both the old port and the reused slot. |
| Interruption | Explicit Pause stopped a 500 ms demand at 100 ms. A simulated 86,400 s cooldown crossed the 32-bit millisecond wrap. The next valid demand started exactly at the limit. |
| Corruption and power loss | Malformed manual and schedule journals blocked release. Fresh processes restored manual, scheduled and sensor reservations at both write boundaries without refunding the charge. |
| Clock loss | Losing time during storage inhibited clock-dependent starts. Running pulses retained the independent timer cutoff. |

The S3 build used 136588 bytes of static RAM, 64 more than .509.
The image check and staged callback accepted the 2102672-byte binary.
The manual replay window remains [16 slot and event pairs](equipment.md).
Power loss discards monotonic timestamps. Stored calendar guards and
the boot lock still apply. These tests establish no electrical cutoff,
water delivery, airflow guarantee or independent protection input.
No critical load has been qualified by this software result.

## OTA monitor languages on Founder .509

On 18 December 2026 Chromium switched between English and German
at 1,024 of 2,048 bytes. The same mock stream stayed open, the progress
bar remained at 50% and its accessible label changed. The browser
checked the saved language after reload, the busy and waiting states,
completion checks, success, failure, interruption and cancellation.
Monitoring sent no control writes. All 14 browser suites passed,
including two clients reading the compiled dashboard (486521 bytes
plain and 137600 gzip). The Founder S3 build and both native suites
passed. The simulated OTA callback accepted the 2102448-byte .509
application. A physical transfer and restart remain open.

## Digital usage in pulse timing evidence

On 18 December 2026 the analyzer accepted a 4 µs timer lag despite
two expirations and only one start. The offline comparison now withholds
the timing result for inconsistent, regressing or unpaired digital
usage. An already active pulse may finish without another start.
All 19 trace tests passed. The electrical verdict remained independent
of the timer comparison. No physical output was measured.

## S3 load destinations and flash pages

On 18 December 2026 the offline reader accepted five invalid load
ranges and two collisions between the IRAM and DRAM views of shared
memory. It also accepted two separate payloads on the same virtual
flash page in both DROM and IROM, with or without an intervening
64 KiB gap. The fixtures had valid checksums and recomputed digests.
The reader now uses the Founder SDK's S3 memory regions and shared
RAM offsets and checks each mapped page, including the last page of
a multi-page payload. The local .509 application and first-flash
package passed verification against the application file hash.
Across the trace, OTA, update comparison and packaging suites, 216
tests passed. Windows skipped one symbolic link case (error 1314).
Production signing, interruption and recovery still need separate
evidence.

## Forecast statistics from the same capture window

On 17 December 2026 correct predictions still passed when seven
accompanying statistics contradicted the measurements. Thirteen
forecast cases passed after checking those fields when supplied,
including 21 malformed or conflicting values and opposite rounding
of the window endpoints. The comparison remains read-only.

## Timer diagnostics on Founder .508

On 17 December 2026 the diagnostics browser fixture switched the
restart blocker, unknown timer state, port counts and lag measurements
between English and German. Losing the connection and switching back
left no stale timer rows. The exported codes, counts and microseconds
were unchanged. Diagnostics, boot evidence, four-width layout, web
syntax, dashboard transfer (484769 bytes plain or 137155 gzip), Founder
S3 and local image inspection passed. Physical timing remains open.

## Saved usage windows on Founder .507

On 17 December 2026 a checksum-valid record with 100 ms and zero starts
was accepted on restart. This meter always starts and advances its
baseline while the port is off. The host restart test now rejects the
record without a write and reads the original correctly after restoring
the test data. The paused progress check and boot fixture reproduced
the same problem before correction. Tests passed for saved progress,
browser history, boot evidence, layout, web syntax, the exact dashboard
transfer (484356 bytes or 136974 gzip), Founder S3 and the .507 image.
No storage on a controller was read or changed.

## Shared counters during overlapping paused windows

On 17 December 2026 conflicting steady values of the same counter
survived a comparison of overlapping windows. All 21 host cases passed
after checking digital timer and usage counts whenever both sides have
complete coverage of the counter. A single shared whole second does
not establish overlap. A missing usage series cannot excuse conflicting
complete timer counts. No physical workload was run.

## Journal matches across a complete measurement window

On 17 December 2026 a watering observation matched despite conflicting
clock offsets around the first sample. All 14 history pattern cases
passed after checking the common overlap of all timestamp ranges.
The boundary test accepts a 999 ms spread. At 1000 ms it retains the
pattern and reports an unqualified clock without attributing the journal
entry. The heuristic cannot establish delivery or an enclosure opening.

## Founder checksum alignment bytes

On 17 December 2026 the offline reader accepted a changed first or
last padding byte with a recomputed image digest. The pinned esptool
writer leaves zeros up to the aligned checksum. Six image and package
cases passed with those bytes checked. The actual .506 application and
first-flash package also passed offline verification against a separately
computed application hash. This does not certify a publisher or a boot.

## Next scheduled action on Founder .506

On 17 December 2026 a null percentage was displayed as ON. The
German and English preview now checks the day, minute, device name
and demand and clears an older prediction while refreshing or offline.
Seven invalid cases, escaped names and valid day changes passed in the
event fixture. Core layout, schedule and general controls also passed.
Web checks, the byte-for-byte transfer (484009 bytes or 136876 gzip),
Founder S3 and the embedded .506 version check passed. These results
cover display only.

## Digital runtime between paused windows

On 17 December 2026 two ordered paused windows accepted a one-millisecond
increase on a digital port with no new start. All 20 comparison cases
passed after checking each port independently. The new test covers both
orders, a separate boot, a sub-millisecond start and the 3000 versus
3001 ms boundary across a two-second uptime gap. Incomplete coverage
cannot supply the time bound. No recorder or bench run was changed.

## Digital timer and usage agreement on Founder .505

On 17 December 2026 the diagnostics fixture exposed positive cumulative
on-time without a start. Chromium now checks omission of that counter,
the per-port expiry bound in System and the download, and consistency
of older aggregate-only timers. Missing legacy usage remains supported.
Diagnostics, four-width core layout and web checks passed. The host
decompressed 136350 bytes to the exact 482339-byte page. Founder S3
built and the local image check found .505 and the schema 3 reader.
This does not measure electrical cutoff.

## Versioned reader claims in partial-transfer evidence

On 17 December 2026 a numeric 1 in place of the local candidate's
boolean reader tag passed the offline comparison. Four host cases
passed after checking the embedded version syntax and requiring a
literal true for the version-bound tag. A receipt without either field
remains usable. This check cannot establish which bytes reached flash.

## Exclusive ownership of fixed-rate digital loads

On 17 December 2026 a second device claiming the pump port as its
switched supply still produced a consumption entry. The host now checks
the direct profile, slot and supply claims at each endpoint. All 15
digital estimator tests passed, including eight conflicting captures
rejected before creating a ledger and a separate supply left valid.
These checks establish attribution in the saved data only.

## Commanded time and start totals

On 17 December 2026 the previous tools accepted positive cumulative
on-time with zero starts, including a damaged ledger boundary. Nine
host tests passed after sharing the check across the digital estimator,
ledger imports, paused workload comparison, OTA and restore planning.
An active interval may accrue more time with no further start. A start
with less than a millisecond of usage is also valid. The check cannot
establish physical delivery or flow.

## Output status and review languages on Founder 504

On 17 December 2026 the events fixture switched an open release
dialog between English and German. Cancel retained focus and the
reviewed boot and equipment revision stayed pinned. Lost connectivity
and a changed Core blocked confirmation. No control request was sent.
Six Chromium suites passed across events, accessibility, layout,
diagnostics, the device wizard and general controls. Web syntax,
dashboard transfer (481473 bytes plain and 136111 gzip), the Founder
S3 build and embedded version inspection passed. This supplies no
physical actuation or restart evidence.

## Restore planning across two paused reads

On 17 December 2026 a local fixture reproduced staging despite an
additional pump start between two paused reads. Five planner tests
passed after the change. The new case blocked seven changes or missing
observations before publication. Matching evidence allowed one local
step, and legacy reads omitted the corresponding confirmations.
Requests were limited to the test endpoint's reads and validation
route. No live configuration was requested or restored.

## Live history response checks on Founder 503

On 17 December 2026 the browser displayed a temperature estimate in
percent after a response with an incorrect unit. The corrected history
suite blocked 18 inconsistent responses covering units, coverage counts,
timestamp bounds, forecast, filter, outliers, light exposure and target
times. It checked that an invalid reply clears derived messages before
the next successful read. Web checks, compressed dashboard transfer
(477229 bytes plain and 134786 bytes gzip), Founder S3 compilation and
embedded version inspection passed. This verifies display handling
only. Physical sensor accuracy is unchanged.

## Layout fixture regression in PR build 1110

On 17 December 2026 the unmodified layout suite timed out at its
initial history wait after 30 seconds against the page from da5e6af.
The fixture lacked volatile, max_series, omitted and per-sample epoch_s
fields required by the live API. The corrected fixture passed against
that same page. The layout test now checks all eleven samples and four
series explicitly. The device wizard uses the full empty response shape.

On Founder .502 the layout suite passed at 320, 390, 820 and 1440 pixels.
The device wizard and compiled HTTP dashboard transport tests passed
with the locally generated blank status. Production validation was
unchanged by the fixture correction. No physical device was contacted.

The fixture correction in `53185e7` passed
[PR build #1112](https://github.com/grovahome/grova-cube-firmware/actions/runs/50034330965).
The .508 layout check also passed locally at all four widths. These
checks do not depend on a connected controller.

## Live analysis languages on Founder 502

On 17 December 2026 the Chromium history suite switched a loaded
analysis between German and English. The request counter, selected
period, threshold, review key and expiration time stayed unchanged.
A dismissed outlier hint stayed hidden. The suite also checked decimal
formatting for the forecast, light reference and target limits.
Web checks and dashboard transfer passed (475349 bytes plain and
134256 bytes gzip with identical decoded content). Founder S3 build
and embedded version inspection passed. The remaining web forms and
physical glyph checks stay open.

## Transport evidence in completed comparisons

On 17 December 2026 six inconsistent declarations or measurements
passed completed comparisons before the fix. Five comparison tests
passed after the change. The extended transport case also rejects an
identity byte-total mismatch in an alternating run. A deliberate
comparison between valid compressed and uncompressed captures remains
possible. These are aggregate checks of existing reports. No recorder
or capture was changed, and no terminal workload result was obtained.

## Output demand types before reservation on Founder 501

On 17 December 2026 a corrected MQTT pulse failed on the previous
firmware after an invalid request consumed its ID. The new host scenario
checks nine malformed pulse requests and six invalid continuous demands
with no driver writes or storage changes, then corrects both with the
original IDs. Ten host scenarios passed across demand validation, replay,
deadline, boot and revision checks, API errors, action lists and the
startup guard. Founder S3 compilation and version inspection passed.
This does not qualify physical start or cutoff behavior.

## Postflight counters since restart

On 17 December 2026 four host tests passed for the new-boot counter
check and original-boot compatibility. The CLI fixture reused the
original archive and application. A different boot with complete
zero counters passed. A reused boot ID, missing evidence, a single start
with zero whole milliseconds and nonzero on-time failed. Original-boot
interruption checks are incompatible with this option. No update or
recovery was performed. Measure physical OFF throughout the transition
independently.

## Live history integrity on Founder 500

On 17 December 2026 Chromium rejected 20 malformed live snapshots
covering metadata, unexpected fields, duplicate series, timeline order,
invalid values and output identity. A duplicate response retained the
last valid chart as stale and blocked the identified download. Valid
wraparound samples, null gaps and selected-series age downloads passed.
The history and overview browser suites used aligned response fixtures.
Web syntax checks and the HTTP transfer check passed (470531 bytes
uncompressed, 132516 bytes gzip with matching decoded content).
The Founder S3 build and embedded version check passed. No device
history or production identifiers were used.

## Founder S3 flash mapping offsets

On 17 December 2026 the image reader accepted four incorrect DROM or
IROM mappings with valid XOR and recomputed digest. The installed
esptool 4.11.0 S3 target defines both mapping regions and the 64 KiB
alignment used by the image writer. The corrected reader passed four
image and three package tests. A local .499 first-flash package also
passed offline verification against the separately hashed application.
This does not establish publisher trust or confirm a physical boot.

## Digital start bounds for paused comparisons

On 17 December 2026 a fixture with three digital starts and four timer
expirations passed the old comparison. The corrected check counts only
the three outputs driven by the digital timer. Three comparison tests
passed with equality, impossible totals, ordered windows in either
direction, a different boot, incomplete observations, saturation and
both CLI modes. A gap between windows can contain activity. Its observed
expirations still require at least as many digital starts. No recorder
or field data changed. Electrical timing remains open.

## Connection failures before OTA writes

The installed ArduinoOTA implementation reports initial zero progress
before opening the connection. Its CONNECT error precedes the write loop.
On 17 December 2026 the new raw status and local candidate checks both
reproduced acceptance of a positive count in that phase. After the fix,
five offline cases passed across status, local candidate comparison,
archived evidence and the IMAGE boundary. The .499 boot panel fixture,
web checks, Founder S3 build and embedded version inspection passed.
A CONNECT error may still have zero progress or omit it entirely.
No payload was sent and an actual interrupted write remains open.

## Explicit command identity on output requests

On 17 December 2026 the new pump case failed on .497 because a local
request with an explicit null ID started a pulse. Founder .498 rejected
that input, empty and space-only IDs, control characters and wrong types.
The host fixture checked unchanged driver write counts and storage, a
valid retry with the same pump event, duplicate rejection, omission by
an older local client and a dedicated Stop. Nine host scenarios passed
across identity, deadline, JSON, target shape, equipment assignment, boot,
MQTT replay, interlocks and action lists. The Founder S3 build and embedded
version check passed. Physical switching and cutoff remain unmeasured.

## OTA progress and confirmation in the local panel

Founder .497 passed the web syntax checks, both Chromium fixtures for
diagnostics and boot evidence, the Founder S3 build and embedded version
inspection on 17 December 2026. The fixtures cover complete and partial
IMAGE reports, inconsistent counters, older phase-only data and uncertain
confirmation. The display reads the existing status. This provides no
physical interruption, rollback or boot confirmation evidence.

## File identity for the OTA off-state trace

On 17 December 2026 five off-state tests passed. A 600-row synthetic
seven-channel CSV was checked in one pass. Removing the BOM, changing
line endings or changing a single OFF level preserved the unpinned grade
but failed the original digest check without producing a verdict. The
report contains no filename. This test establishes file identity only.
Physical levels, scope alignment and test attribution remain open.

## Release order in saved boot evidence

On 17 December 2026 three synthetic stable and beta downgrades previously
passed strict offline grading without a catalog. The selector and verifier
now share the transition policy. Five targeted host tests covered numeric
ordering, invalid dates, explicit channel switches, reinstalls, legacy
labels and catalog selection. Four conflicting or incomplete CLI options
were rejected before file access. A host flag cannot prove console consent
or signing. No board transfer or recovery exercise was performed.

## Observed configuration identity in workload runs

On 17 December 2026 an unpinned workload comparison accepted two different
configuration fingerprints at the same equipment revision. The 17 local
comparison tests now pass, including different, incomplete, zero and
changing observations, legacy revision-only data and the extra pin
required for a strict same-image comparison. The recorder and physical
captures were untouched. The [final Board 2 audit](board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026)
records the separate 24-hour result and owner acceptance.

## Chart and overlay languages on Founder .496

On 17 December 2026 Chromium checked English and German series labels,
axis and slider descriptions, aggregate means, missing readings and
event overlays. Language changes preserved the selected point, series,
receipt time and offline state without new history requests. Output
comparison tests included percentage points and the causality warning.
Event, history and web suites passed. The host HTTP test expanded 131,483
gzip bytes to the identical 467,415-byte dashboard. The Founder S3 build
passed and the local application identified as .496. Analysis forms
and physical display verification remain open.

## Aggregate history evidence on Founder .495

On 17 December 2026 the period table and CSV ignored a false clock
consistency flag that the diagram already respected. The history browser
test passed with the original clock discrepancy, a valid uptime rollover,
16 malformed report variants and a wrong-unit response that cleared the
previous table and download. Web checks passed. The dashboard transfer
test decompressed 129,417 bytes to the identical 460,532-byte HTML body.
The Founder S3 build passed and the local application identified as .495.
Calendar accuracy on a physical controller remains a separate check.

## Offline S3 load ranges and entry points

On 17 December 2026 seven malformed applications with updated digests
passed the previous parser. Fourteen focused host tests now cover the
invalid ranges and entry points, adjacent segments, multiple padding
segments, bootloader checks and existing integrity and selection gates.
The locally built .494 application and bootloader passed first-flash
packaging and package verification against the standalone application
digest. No flash operation took place. Startup and rollback remain
physical acceptance items.

## Explicit command deadlines on Founder .494

On 17 December 2026 the local host fixture accepted a timed pump request
with a null deadline. The revised command parser rejected null, zero,
a negative number, a Boolean, a fractional number, a numeric string and
an out-of-range integer without touching the output driver or storage.
The same command and event IDs remained usable with a valid deadline.
An omitted local deadline and an unstamped stop still worked. All 15
targeted host scenarios and the Founder S3 build passed. The local
image identified as .494. Physical cutoff timing remains open.

## Shared observations across forecast windows

On 17 December 2026 two adjacent windows previously scored even when the
same captured temperature changed from 22 to 19 °C. Twelve forecast tests
passed after the fix. Shared observations survive an uptime rollover in
either input order. A changed value, age or wall time, including a missing
timestamp on one side, now blocks scoring. Independent boots remain
separate. This is local evaluation only.

## Journal reader in paired boot evidence

On 17 December 2026 the offline checker accepted a different, unmarked
application with equal schema 3 pump checksums. Both standard and strict
paired comparisons now reject this case. Four focused host tests covered
the local binary, a self-asserted receipt flag, the byte-identical recovery
exception and the release selector. The capability comes from the verified
image. No OTA transfer or hardware recovery was performed.

## Candidate silicon range after an interrupted update

On 17 December 2026 the status checker accepted a size-matched file for
revisions 101 and 204 although its header required 102 through 203.
The installed fixture was compatible throughout. Both mocked capture
and offline review now reject the two outside revisions and accept
both endpoints. Four focused tests passed. Without an observed revision
the optional check makes no compatibility claim. Sender identity and
the interrupted transfer still need separate evidence.

## Required idle counters for archived transfers

On 17 December 2026 three targeted host tests passed. With
`--require-idle-counters`, two absent snapshots, one absent snapshot and
an extra start between otherwise matching observations produced no
success report. Complete, unchanged snapshots passed. Older captures
remain usable without the option. A reboot cannot prove continuity.
The sender log and electrical trace remain separate requirements.

## OTA confirmation within one boot

On 17 December 2026 two negative tests reproduced a silent promotion from
SDK-only to accepted, once with both indicators in a mocked response and
once in paired local observations of one boot. Both now fail closed.
Four status tests and two offline comparison tests passed, retaining
SDK-only preflight across a genuine session change. No board was queried.
Physical rollback and interrupted transfer checks remain open.

## Warning language on Founder .493

On 17 December 2026 the diagnostics and event browser suites passed with
the shared language preference. Checks covered two concurrent limit
warnings, action priority, unknown limits, all existing pump block labels,
journal recovery guidance and an offline language change without a new
observation or control write. Web checks and the Founder S3 build passed.
The local image identified as .493. Other web views and physical display
checks remain open.

## Timer counter consistency on Founder .492

On 17 December 2026 the existing browser fixture displayed a total
alongside a filtered subset of contradictory port data. The new check
withholds the inconsistent snapshot. Chromium covered 11 invalid
combinations, an unused timer, legacy totals and a matching two-port
breakdown. System and boot diagnostic tests, web checks and the Founder
S3 build passed. The firmware image identified as .492. This establishes
consistency of reported counters only.

## Idle counters in paused OTA captures

On 17 December 2026 five targeted tests passed with mocked status reads
and saved fixture records. The new option takes two samples even without
exports. It rejects missing ports, changed starts or durations, saturation,
inconsistent timer counts and one-sided same-boot evidence. A separate
boot does not inherit the previous totals. The local .491 host status
supplied all seven ports to the parser. No hardware, sender or recorder
was used.

## Idle counters in paused workload comparisons

On 17 December 2026 four saved fixture pairs with zero sampled duty
were comparable despite changes in recorded starts, commanded time or
timer expirations. All four now fail. Six tests passed across the two
comparison modes. The strict option rejected missing or saturated
evidence. Separate idle windows can have different opening totals,
provided they do not decrease in the same boot. The recorder and
existing bench captures were untouched. No physical run was graded.

## Recorded status encoding in workload windows

On 17 December 2026 strict comparison accepted six inconsistent fixtures,
including identity responses in a declared deflate run and a missing size.
The three targeted comparison tests now pass, including both fixed modes,
legacy headers and error-bearing windows. Non-strict reporting retains
the observed transport counts even when they differ from the request.
Only synthetic files were used. The recorder was unchanged.

## Manual device revision checks on Founder .491

On 17 December 2026 an old pump request carrying revision 1 was accepted
after reassigning that slot at revision 2 in a host fixture. The new
dispatch check rejected old, future and mistyped revisions before driver
writes, event reservations or budget changes. The corrected MQTT request
reused both IDs. An explicit stop succeeded with an old revision.
Eight host cases, the schedule browser test and web checks passed.
In Chromium an obsolete button sent nothing, and the new one sent the
current revision and boot session. The local Founder S3 build passed and
the image reported .491. No broker or physical pump was used.

## Temperature review receipt consistency

On 17 December 2026 history returned six damaged review receipts and
a valid proposal attached to another controller row. The corrected
reader rejects those cases without overwriting the records. A changed
proposal also fails before journal creation. Four targeted tests passed
including competing decisions, changed evidence, expiry and CLI replay.
This establishes consistency of saved proposals, without proving reviewer
identity or the suitability of the reference at an installation.

## Forecast target timing on Founder .490

On 17 December 2026 the draft comparison accepted a measurement 5001 ms
early because the earlier reading was also old. The new host check
accepts a 5000 ms offset and rolls back at 5001 ms. The original frames,
driver write count and stored settings remained unchanged. Three replay
and preview host cases and 11 Python forecast tests passed. The latter
also cover repeated origin ticks and ambiguous endpoints. The Founder
S3 image built and identified as .490 with the pump reader tag.
Long-run forecast quality still requires real observations.

## Cumulative meter precision in variable-load reviews

On 17 December 2026 a constant high cumulative reading masked a 0.5 Wh
discrepancy at a tolerance of 0.01 Wh. The corrected review requests
inspection at all tested starting values. Decimal subtraction preserves
a 0.51 Wh interval on a large baseline and mixed integer and decimal
endpoints. File input with lost significant digits stops without a
report. The 12 calibration and variable usage tests passed, including
coverage and acknowledgement checks. These inputs do not qualify a load.

## Required pump evidence before release export

On 17 December 2026 ten local CLI cases covered both a release manifest
and a distribution ZIP. In each format the strict selector rejected a
typed version, absent records, an unreadable budget and a candidate
without the required schema 3 reader. Each refusal left the output
absent. A valid receipt with an unused scheduled journal allowed
byte-identical export in both formats. No transfer was attempted.

## History by period on Founder .489

On 17 December 2026 the Chromium history fixture passed in both languages.
Changing the period language reused the data without another history read.
It covered clock loss, partial days, a light integral, monthly retention,
a reload, unchanged CSV contents and an offline panel with no stale rows.
Web checks and the Founder S3 build passed. The host application delivered
453007 bytes of HTML or 126736 bytes in gzip form. Decompression matched
the uncompressed response. The local firmware image reported .489. No
physical controller or live history was used.

## Archived diagnostics and paused transfer progress

On 17 December 2026 the release selector exported a candidate for four
inconsistent diagnostic records. The failed-transfer checker also accepted
a changed saved meter total. Three local regression tests passed after the
fix. Manifest and bundle selection still accept valid measurements without
republishing them. The transfer comparison rejects changed, unsaved and
one-sided progress. The archive check still distinguishes resets across
boots. These were file checks with synthetic inputs. Sender logs, physical
interruption and recovery remain necessary for bench acceptance.

## Scheduled journal state checks on Founder .488

On 17 December 2026 seven checksum-correct mutations of a saved start
bypassed the existing boot interlock. One selected an analog port.
The others paired a reservation, failed or skipped run with a start,
reported elapsed time before a finish or omitted the start of an
interruption. The corrected reader preserved the bytes, rejected release
and left the output off for all seven. The 33 host cases covered 17
faults, ten restart and history scenarios and six extended journal cases.
The Founder S3 build passed with .488 and the reader tag in the image.
These checks do not measure physical OFF timing or power-loss behavior.

## Pump record diagnostics on Founder .487

On 17 December 2026 the local browser fixture covered legacy omission,
unused records, schema 2 and 3, invalid pairs and a failed storage check.
The German and English recovery warning appears for schema 3. Checksums
were absent from the panel and support export. Boot and general diagnostics
browser tests and the web checks passed. The Founder S3 build passed and
the image reported .487 with the schema 3 reader marker. No device was used.

## Single output demand validation on Founder .486

On 17 December 2026 a host command combining a timed pulse with an
explicit false state still started the pump. The dispatcher now rejects
mixed raw and logical targets, embedded NULs, simultaneous level fields
and durations on continuous requests. Ten malformed local or remote
requests left driver writes and stored bytes unchanged. The corrected
remote pulse reused the same command and event IDs, then stopped normally.

Ten host cases passed across command shape, boot binding, action groups,
acknowledgment pressure, overlapping stops, rapid restarts, HTTP origins
and MQTT replay. Founder-S3 built successfully and the local image reader
confirmed .486 and the journal capability. No board was involved.

## Uptime order in saved workload comparisons

On 17 December 2026 the comparator accepted an increasing memory minimum
across disjoint observations from one boot. Thirteen comparison tests
passed after adding the consistency check to completed and initial
windows. Tests covered reversed argument order, heap, PSRAM and loop
stack minima, overlapping ranges and independent boots. Equal or shared
uptime seconds remain unordered. Only synthetic local rows were used.
No running workload or terminal result was read or changed.

## Pump journal reader capability on Founder .485

On 17 December 2026 the Founder-S3 build passed. Both the Python image
reader and the native staged-image parser recognized the capability in
the 2048000-byte application. The native test read only local bytes. It
rejected a misplaced, altered, truncated or unreadable tag, including
across 512-byte scan boundaries. Two host cases checked that the guard
follows the extended journal across restart and clears again on schema 2.

Eight CLI selections covered stable and beta, a channel change, a
misplaced tag, an exact installed image, missing digest and schema 2.
Rejected selections published no file. Five related image and catalog
tests passed. No transport was started. Actual interrupted update,
recovery and production signature enforcement remain open.

## Pump evidence in paused updates on Founder .484

On 17 December 2026 the native application compared manual, scheduled
and budget checksums to the host storage bytes, including the extended
schema 3 tail and the return to schema 2. Unused entries were zero pairs
and unverified entries were null. The repeated local reads left storage
unchanged. MQTT omitted the object. Across 22 host cases the three
capacity profiles passed, including a peak of 87743 local bytes with
43329 bytes available under the limit.

Three focused Python tests covered status capture, same-boot and
new-boot comparisons and offline CLI behavior. They rejected incomplete
pairs, schema changes, contradictory storage flags, a changed checksum
and absent required evidence. The Founder-S3 build and embedded version
check passed. The next physical interruption test still needs the actual
paused receipts, independent timing and the recovery boot.

## Independent temperature fit replay

On 17 December 2026 a complete sample count still allowed an impossible
forecast, excessive extrapolation or a poor fit to enter the score.
The offline checker now recomputes the least-squares estimate using
capture times. It propagates the half-unit rounding uncertainty of each
three-decimal history value through the linear weights. It checks
residuals, projected change, the forecast and optional trend and span.
Ten tests passed, including irregular spacing, uptime wrap, a changed
prediction, fit limits, legacy coverage and strict multi-window CLI
validation. The evidence uses local fixtures. The historical Board 1
results were not rescored.

## Temperature comparison rollback on Founder .483

On 17 December 2026 the browser accepted both a gap followed by a new
forecast and a missing rollback index after qualification. The revised
automation suite rejects both, along with an incorrect index, unknown
cause, duplicate or reversed timestamps, an overlong span and a larger
than allowed demand. Uptime rollover remains valid.

The native temperature preview verified missing history, warmup, missing
source, input quality, spacing, poor prior fit and prior forecast error.
The first cause persisted after 25 further samples, ordinary frames were
unchanged and the mock reported no storage or output writes. Two related
replay cases, browser syntax and the Founder-S3 build passed. The embedded
version was verified as `founder-dev.20261217.483`. No predictive control
was enabled or assessed on hardware.

## Boot and update languages on Founder .482

On 17 December 2026 Chromium checked both languages, reload persistence,
keyboard focus across polling, fallback text, localized NVS totals and
the separation from the event log. The boot panel and language control
fit widths of 320, 390 and 1080 pixels. A zero-phase record with an
unsaved flag showed unverifiable progress. The offline case removed the
readings until reconnect. The boot suite observed no command requests
and the diagnostics export retained its existing exclusions.

The separate diagnostics browser suite, embedded JavaScript check and
Founder-S3 build passed. The page grew from 441661 to 445095 bytes
and from 122881 to 124083 bytes with gzip. PlatformIO reported 136524
bytes RAM and 2044793 bytes flash. Other browser views and physical OLED
glyph checks remain open.

## Digital usage totals over multiple windows

On 17 December 2026 two adjacent one-second windows each adding 1800 ms
were accepted in reverse import order. The combined 3600 ms exceeds even
the rounded two-second span. Seven historical record faults also passed
into the sum. The ordered ledger scan now rejects both types of evidence.
Nine targeted ledger tests passed. The malformed cases rolled back the
new window and its boot identity together. A corrected pair retained
2600 ms and a separate boot still has independent counters.

## Digital usage windows and running image identity

On 17 December 2026 the estimator counted windows with a zero ELF and
different running slots within one boot. Eleven focused host tests now
pass. They include mismatched capture pairs, later windows from the
same boot, a different slot after restart, concurrent imports and a
legacy ledger upgraded without recounting a window. Conflicting pairs
leave a new ledger unopened. Rejected later windows leave totals intact.
The host estimate uses commanded time. Actual flow or energy still needs
a meter.

## Runtime diagnostics in saved update comparisons

On 17 December 2026 an archived comparison accepted a changed reset
cause, rising heap and loop stack minima, inconsistent nested identities
and missing follow-up diagnostics within one boot. The offline verifier
now rejects those records even without an expected reset argument. Three
focused tests passed, including decreasing minima, a changed task count
and an independent reset cause on a different boot. No controller was
involved. A reset reason alone cannot establish the cause of a rollback.

## Pump slot changes on Founder .481

On 17 December 2026 the host application reproduced a second start
inside a sensor cooldown, including after process restart, and a repeated
scheduled minute after swapping the light and pump. Reusing the old slot
on another port also lost the first port's longer cooldown.

Nine new host cases now pass. The original port stays off with one second
left, refuses the consumed local minute after cooldown, then accepts the
next eligible 500 ms request. The blocked attempts leave the journal
unchanged. Slot reuse preserves the old guard across restart and the
journal returns to schema 2 once both records cover their ports. A bad
checksum, truncated extension and individually missing minute or timestamp
with a recomputed checksum keep operation paused. Another 65 host cases
covered time changes, reservations, daily limits, migration, restarts,
readback and damaged journals.

The Founder-S3 build passed and the image reader verified the embedded
version `founder-dev.20261217.481`. A physical interruption during the
extended write, actual cutoff and water delivery remain open. For a
downgrade with an active extension see [journal compatibility](scheduling.md#pump-execution-and-interruption).

## Identity guards in matching workload windows

On 17 December 2026 the strict comparator accepted three synthetic
pairs in which only one side pinned the controller, equipment revision
or boot. Those cases and a one-sided slot pin now fail. Two different
boots still compare when each matches its own pin. Three selected
comparison tests passed using temporary files. No recording was read
from a bench run.

## Offline validation on 17 December 2026

The starting point was Founder .480 at `821e7cf` with
[PR run 1078](https://github.com/grovahome/grova-cube-firmware/actions/runs/49782123035)
green. Across the changes below, 58 distinct test methods passed
locally. The selections covered 13 single-pulse tests, 18 OTA status
and backup tests, 14 offline receipt tests, ten package and catalog
tests and three history tests. Each method counts once. The firmware
and recorder were unchanged.

### CORE-003 and TEST-004 acceptance review

All seven ports passed the [Founder output check](board-bringup.md#founder-funktionstest-je-ausgang).
Kai confirmed pump switching on `OUT5_1` and the return to off on both
analog ports. The following review covers separate protection and timing
questions. Only the single-pulse analysis changed in that review.

| Check | Existing software evidence | Separate Board 1 investigation |
| --- | --- | --- |
| Pump start | [Clock and schedule changes](#founder-476-pump-occurrence-checks) and [stale sensor decisions](#founder-473-pump-inputs-after-storage) inhibited simulated starts after reservation. | Correlate the refused request and its reservation with the loaded output staying off. |
| Timer | [Delayed timer ticks](#founder-timed-digital-deadline-lag) and [one isolated expiry](#timer-lag-for-one-board-1-pulse) distinguish interrupt lag from electrical pulse width. | The optional timing protocol compares one pulse with agreed limits during overlapping HTTP and MQTT traffic and records water stop separately. |
| Daily budget | [Cold starts](#pump-reservations-across-cold-starts) covered both write boundaries for manual, scheduled and sensor requests. [Slot changes](#remapped-pump-restart-and-daily-limit) preserved the spent port allowance. | Check first-use storage capacity, retained charge and absence of replay across physical power loss and reassignment. |

Use the [Board 1 worksheet](board-bringup.md#board-1-worksheet-for-core-003-and-analog-outputs)
for independent measurements. No board was contacted in this run.

## One partial transfer before recovery

On 17 December 2026 the offline `--failed-transfer-image` comparison
used a temporary configuration ZIP and two receipts generated from
mocked status and configuration responses. A 12-byte partial write
matched the local candidate for an SDK-only boot with a receive
error and for an accepted boot with an end error. Neither report
included recording arguments.

The test rejected a stale failure, two new failures, changed boot or
slot evidence, missing or conflicting file information, a different
equipment revision and a same-size candidate substitution. The two
options requiring a boot or slot change conflicted with this mode.
Four selected OTA tests and two offline receipt tests passed. The
sender log, physical interruption, output isolation and recovery
boot remain open.

## Founder build target in OTA receipts

On 17 December 2026 the status checker verified the build environment
but dropped it from the receipt. Offline comparison accepted the V1
target, the S3 bring-up target and null on either side. The checker now
retains the verified target. All six counterexamples fail. Legacy
receipts with no build field remain readable. Seven mocked status and
backup tests and three offline receipt tests passed.

## Previous application digest on upgrade

On 17 December 2026 a simulated upgrade exported a new application
despite an all-zero installed file digest. An offline comparison across
boots also accepted null, malformed and all-zero digests. Manifest and
ZIP selection now refuse the placeholder before export. Comparison
still allows a legacy omission or a valid different file after restart.
Two receipt and three package tests passed offline.

## Memory minima in OTA diagnostics

On 17 December 2026 the mocked OTA check accepted a heap minimum
above the available heap and increases in either the heap or loop
stack minimum across a configuration read. The offline postflight
check also accepted a minimum one byte above the current value.
Both targeted tests passed after correction. A lower minimum equal
to the available heap remained valid. These checks used synthetic
responses and establish no physical memory margin.

## Shared capture order in measured-age pulls

On 17 December 2026 two simulated sensor histories from one boot had
shifted windows. Changing both uptime and epoch by one second in the
second window created a conflicting predecessor or successor for a
shared capture. Each variant previously committed data. Both now
stop before the SQLite transaction and leave the archive empty.
The original windows still inserted 22 points and replayed all 22.
Three selected host tests passed, including a 64-series storage limit
and retry with 7,680 points. All requests used mocked responses.

## Finite package metadata

On 17 December 2026 the first-flash CLI verified two fixture packages
with unchanged binaries despite `NaN` in `source_dirty` or `1e400` in
nested component metadata. The shared manifest reader now rejects
both inputs. Six selected package and OTA catalog tests passed,
including the 16 KiB boundary and both signature namespaces.
No package was installed.

## Partial transfer size in archived receipts

On 17 December 2026 the offline preflight reader accepted nine
contradictions in a saved candidate comparison. They included a
one-byte size mismatch, zero or complete writes, missing progress
and an unusable fingerprint. The corrected reader rejected all nine
and an additional case above slot capacity. A partial write with
the matching local fixture passed. Six selected `CheckOtaTest` cases
passed using local files and mocked status data. These checks cannot
identify a transfer without the sender log.

## OTA failures within one boot

On 17 December 2026 five pairs of simulated receipts passed offline
comparison despite a missing or decreasing failure count, a changed
error phase, a changed byte count or missing progress. The last three
kept the same count of two. All five pairs now fail. Identical records,
a higher count, another failure at saturation and a reset to zero on
a different boot remain valid. Six selected `SoakUpdateTest` cases
passed. No transfer was interrupted.

## Saved progress before OTA export

On 17 December 2026 the offline selector exported a candidate with
matching recovery files even when the installed receipt reported
631 used and free entries in a 630-entry partition. A changed meter
record revision or one millisecond of unsaved operation also passed.
The selector now rejects all three cases and an empty progress object
before creating the destination. A valid 16 KiB receipt with both
observations passed with the manifest and ZIP. Both selected release
tests and two related offline receipt tests passed. No transfer or
reboot was performed.

## Uncertain level within a pump pulse

On 17 December 2026 the existing five-millisecond fixture still gave
PASS after the sample at 4 ms changed from 5 to 2, between the off
and on thresholds of 1 and 4. Both neighbours confirmed on. The
analyzer now reports INCONCLUSIVE, keeps the visual stop interval
and withholds the derived delay and traffic overlap. Intermediate
samples on a confirmed transition still widen its edge bounds.
All 13 `TraceTest` cases passed offline. The prior pump start,
timer and budget checks stand. No loaded output was measured.

## Founder .480 navigation

On 16 December 2026, [PR run 1076](https://github.com/grovahome/grova-cube-firmware/actions/runs/49779846346/job/153359935749)
failed the UI-009 viewport assertion. On .479 a local 320 px reproduction
with DejaVu Sans placed the Pause banner 2 px above the viewport after
re-selecting Overview. Explicitly scrolling down before pressing Enter
reproduced the failure with the default font as well.

Founder .480 scrolls to the top after the navigation guards allow the
selection, including the current view. The test now starts with the
banner off screen and checks both banners, focus and page width across
all five views at 320, 390 and 1180 px. It passed locally with both
font settings. All 13 full browser suites and selected diagnostics
passed with simulated data. The compiled dashboard served two clients.
The web checks and Founder S3 build passed with the embedded version
`founder-dev.20261216.480` and 2,040,080 application bytes. No hardware
was used. The next PR result was pending at commit time.

## Founder .479 local regression

On 16 December 2026 all three PlatformIO builds passed (`grova_core_v1`,
`grova_founder_s3_bringup` and `grova_founder_s3`). The Founder S3 image
contained `founder-dev.20261216.479`. Its 2,039,968 bytes had SHA-256
`80e18e2f9b4d39a13f11878c40e490f1988b65b660ea4ed4520e57ed748ba12f`.
The first-flash package verified against that digest. Selection from a
signed Beta archive reproduced the application byte for byte for upgrade
from `founder-dev.20261215.451` and reinstall of .479. Both checks used
temporary signing keys.

A separate rebuild from the staged sources produced the same version
and byte count with a different SHA-256
(`3cc6fa13988b22fffc4922b756005d5a5bf0f2e392edca3df8901fec116ad39d`).
The host and the native firmware policy each accepted both exact
reinstalls and rejected both cross-build substitutions. Keep the
selected file and its digest together. Do not substitute a CI rebuild
on the strength of its version string.

- The selected native checks included 16 boot scenarios and 60
  two-boot recovery cases. The separate reinstall check used both
  .478 and .479. Earlier transfer progress, disconnect and last-byte
  failure checks were excluded from this run.
- All 376 cases across 20 offline Python suites and 73 selected OTA
  checks passed. Packaging passed 67 cases with one Windows symlink
  skip. The profile hub and static web checks passed.
- The native C++ and Python OTA parsers agreed on 18,214 generated
  labels, including month and leap-day boundaries, leading zeros and
  numeric width limits. They rejected the same 11,113 labels and gave
  the same channel and ordering key to each accepted label.
- From the staged sources, the dashboard and profile catalog generated
  byte-identical build inputs. The Core V1 pump safety test compiled
  with upload and execution disabled.
- Thirteen browser suites and the selected diagnostics checks passed
  with simulated responses, including the two-client dashboard check.
  All also passed with a fresh .479 empty controller response, which
  added `boot_nvs` to the earlier .468 fixture.

The .451 native controller was rebuilt from `4542a72`. Each controller
wrote synthetic snapshots for the other to load in fresh processes.
Equipment reload, nine event-ring cases, sixteen budget-history cases,
three bound-sensor cases and two pump restart cases passed in each
direction. Loading the other version's saved plan also passed sixteen
boot checks on .479 and eleven on .451 (47 forward, 42 reverse).
These checks cover shared formats. In a separate compatibility probe,
.451 loaded an ordinary assignment but rejected the .479 schema 9 zone
record, kept Pause, refused resume and left the record unchanged. The
.479 controller loaded the zones again. These were mock storage tests.

A three-process check started with a released .451 or .479 plan and saved
the mock .479 storage immediately after the OTA boot decision, before
any release request. Both controller versions reloaded it in Pause
without pending automatic resume in all 64 combinations. The regular
host suite retains the 16 cases with .479 on all three boots. The middle
boot covered all 16 OTA boot scenarios, including a failed Pause write,
driver and settings failures, missing or invalid slots, unreadable
image or state, a still-pending slot and confirmed acceptance.

The offline handoff check used local application files with simulated HTTP
receipts. From .451 to .479 ten scopes matched and only `history_limit`
was omitted. Requiring all scopes or local records failed as expected.
Strict recovery to .451 failed for the missing running digest. From .478
to .479 all eleven scopes, local records, disarmed saved progress and OLED
language matched. Only a separate SDK-only receipt for the original .478
slot qualified as `previous_image_running`. Both updates rejected a reused
boot, wrong slot or image digest, a changed equipment revision or RTC
setting, loss of Pause and a pending schedule resume.
Both upgrade paths also passed with the signed .479 Beta archive and
the matching recovery file. Each rejected a separately signed .478
archive, an unrelated publisher key, the Stable channel and substitution
of the new application for the original recovery file.

No device was contacted. For Board 1, preserve a baseline and independently
verify a new boot, expected running image and slot, matching saved settings
and continued Pause. Capture physical output inhibition and recovery evidence
separately. CI for this revision was pending at handoff.

### Founder .479 loop stack

In the local S3 ELF, Xtensa `entry` frame sizes on the direct call path
from `httpCommand` through equipment restore and `parseFans` to
`parseCondition` summed to 5,856 bytes. From `setup` through equipment
initialization to the same parser they summed to 5,824 bytes. These
partial static sums exclude other callers and deeper calls. They cannot
establish the remaining margin on the 10 KiB loop stack.

On Board 1 with loads isolated, use a configuration that fits the actual
NVS partition and includes both automatic fans with compound conditions.
Record `minimum_free_loop_stack` on the first healthy status after cold
boot and again after preview and a supervised paused restore. Compare
samples within one boot and keep the boot after restore separate.

## Founder .479 first pump budget

On 16 December 2026 the old restore path accepted a mocked free-entry
count one below the combined minimum. The revised check refused the
request before any Pause, settings or driver write. At the combined
minimum the mock stored the 32-byte budget, 8-byte presence marker and
configuration. A second preview omitted the six initial entries. All
12 planner tests, equipment and layout browser checks and the selected
native regression passed. Founder S3 built with the expected embedded
version and 2,039,968 application bytes. Verify available capacity on the
physical partition before and after a first budget and a later edit.
The minimum alone does not demonstrate a successful Flash write.

## Founder .477 and .478 setup

On 16 December 2026 the local Wi-Fi wizard switched between German and
English across network selection, password retry, direct access and address review
using mock HTTP responses. At 320 px, controls and text fit, input
survived a language change and no submission was repeated. Only the
locale was stored. With browser storage disabled the German default
and manual selection worked. Static checks covered 76 message entries,
matching placeholders and 12 HTTP error codes.

A pending POST for the same SSID reproduced a false success link from
the earlier saved network. Founder .478 passed six browser cases with
delayed or lost replies, replaced or missing attempts, an invalid address
and a matching saved trial. Native HTTP checks covered token lifetime,
rejected and subsequent trials and restart. All 25 lifecycle and 23
Wi-Fi setup scenarios passed, as did the selected controller regression.
The Founder S3 builds and embedded versions passed (.477 at 2,038,672
and .478 at 2,039,632 application bytes). Physical phone, router and
address changes remain open.

## Offline comparison identity

On 16 December 2026 the comparator first accepted 13 inconsistent
synthetic completed-run or initial-window pairs. These included a
zero ELF, impossible revisions, invalid slot labels and changes of
build or slot under one boot ID. All 12 comparison tests now pass.
They also cover separate boots and older windows without a slot.
No live recording or board evidence was used.

## Founder .476 pump occurrence checks

On 16 December 2026 the host reproduced six pump starts after a clock
or eligibility change during a durable reservation. Three followed a
one-second backward correction. One crossed the sensor decision minute,
one missed its schedule window and one had been superseded by a newer
slot. After correction all six produced zero positive driver writes,
kept the event consumed and retained the 500 ms charge. Both same-minute
controls and a permitted one-minute catch-up pulse still started.
Two additional 30 s corrections before dispatch blocked unbudgeted
sensor and scheduled starts. The prior clock-step test now injects the
first correction immediately after the simulated HIGH edge. It kept
the start timestamp, the 499/500 ms cutoff and no replay on returning
to the scheduled minute. The selected native regression passed.
The Founder S3 build and version verification passed with 2,029,648
application bytes. Measure actual switching and cutoff timing on an
isolated load before qualification.

## Founder .475 reinstall identity

On 16 December 2026 offline checks reproduced five contradictory
observations. One compared different application files on the same
boot. Four reused a release number with a different label, ELF, file or
running image. All five were rejected after the fix. A preflight file
passed the recovery-file check, while substituting the target failed.
The 24 update tests and 73 selected status tests passed. The 24-case
channel matrix covered JSON and ZIP selection. Of 68 package tests,
67 passed and one symlink case was skipped on Windows.

The native staged reader tested both channels, each of 32 changed
trailer bytes, unreadable and absent digests, an upgrade and two local
binaries (.474 and .475). Sixteen controller boot cases passed. The
Founder S3 application had 2,029,536 bytes and the embedded version
`founder-dev.20261216.475`. A temporary Ed25519 test key signed the
first-flash manifest and Beta catalog in their separate namespaces.
The pinned package verified. Selection from .451 and .475 exported
identical application bytes. No firmware was published or installed.
Physical reinstall, SDK validation, rollback and production key
qualification remain open.

## Handoff backup coverage

On 16 December 2026 both strict outcomes passed with all eleven
configuration scopes from mock local responses. Both rejected a
changed RTC setting and a three-scope archive under the full-coverage
option. A version 9 fixture with only history added reported seven
omissions, including an RTC setting observed only after boot.
All 22 offline update tests and 73 selected status and packaging
checks passed. Transfer scenarios were excluded.

## Restore file verification

On 16 December 2026 a same-length byte substitution during the file
sync reached the destination with the old size check. The planner now
rejects that write and leaves neither a destination nor a temporary
file. All 11 local planner tests passed, including an existing target,
failed sync, blocked scope and successful single-step output.

## Founder .474 startup information

On 16 December 2026 a mocked browser exposed the missing running image
in local diagnostics and a rendering failure when a meter estimate was
absent. The new check passed at 320, 390 and 1,080 px. It distinguished
accepted, SDK-only, pending and failed confirmation states, discarded
zero digests and inconsistent counts, showed unsaved and unreadable
progress, removed stale observations offline and sent no control request.
The export retained its field boundary. Seven other browser suites,
the static web check and the native controller cases passed. The compiled
dashboard delivered 122,778 compressed bytes per simulated client.
The Founder S3 build passed with embedded version `founder-dev.20261216.474`
and 2,029,408 application bytes. No physical acceptance or CI result is
implied.

## Measurement context and running image

On 16 December 2026 four counter comparisons and two analog worksheet
cases reproduced acceptance of one-sided or invalid running digests.
Both analyzers now compare the available image observations. With
`--application`, synthetic before and after files matched the verified
local image. Another valid binary with the same version and ELF but
different content failed that check. The independent CSV width verdict
survived while the counter delta was withheld. Both commands rejected
oversized status input. All 16 trace and five analog tests passed.
This supplies no physical load or voltage result.

## Off-state trace checks

On 16 December 2026 all 15 pulse and off-state trace tests passed.
Synthetic traces included inverted levels, uncertainty boundaries,
an uncovered interval, a missing sample, duplicate columns, a partial
Founder set and a single ON sample on each of the seven outputs.
An ON sample in a trace margin still failed. All checks used saved
fixtures without controller access. No physical trace was graded.
An additional 4,200 generated traces agreed with integer threshold
calculations across both polarities, seven outputs, five sample
positions, three uncertainty levels and both timestamp extremes.
The expected classifications were 1,260 PASS, 1,820 INCONCLUSIVE
and 1,120 FAIL.

## Founder .473 pump inputs after storage

On 16 December 2026 the native fixture reproduced six starts based on
an outdated decision. A three-millisecond storage delay took a sample
from 9,997 to 10,000 ms during a plan or budget reservation. The other
cases changed a value, crossed millisecond wrap, lost quorum with a
fresh primary, or switched to a fallback. All six now keep the simulated
pin low, retain a failed occurrence and prevent immediate replay.
A two-millisecond delay kept the sample valid and the control started.

The Founder S3 build, embedded version check, native application cases
and five browser suites passed. Schedule UI showed both new reasons
with zero drive and sent no commands. On a supervised fixture measure
the input age at reservation, storage latency and actual pump edges,
including expiry and loss of one source. Hardware and CI remain open.

## Founder .472 clock checks after reservation

On 16 December 2026 ten native fault cases reproduced a start after
the command deadline, a backward clock correction, clock loss or a
change of budget day during journal writes. They covered local,
grouped, MQTT, scheduled and sensor requests with and without daily
limits. All ten then passed without a positive pump write. The
in-window control started. Group failure parked the other member.
Manual event IDs stayed consumed after reload and scheduled cases
recorded `START_FAILED`. A charged 500 ms remained reserved.

Initial expiry and replay checks still use a common dispatch sample.
The timed-start test now additionally requires a final time sample
after persistence. The Founder S3 build, embedded version check and
native regression with the earlier OTA transfer cases excluded passed.
Physical timing and load behavior remain open.

## Founder .471 settings capacity

On 16 December 2026, .470 and .471 built for Founder S3 with matching
embedded versions. The .471 native capacity fixture serialized 12,225
bytes of equipment and 8,206 bytes of dashboard data. This requires at
least 385 and 259 NVS entries respectively. The default five-page NVS
partition holds only 630 entries including other settings. See the
[entry calculation](api.md#restore-preview-storage-evidence). The mock storage accepts both records
to exercise response construction. This is **not** an installable
maximum configuration. The combined status was 58,583 bytes.

The first test reproduced staging a layout with only 258 free entries
and accepting a restore command with zero. The corrected path refused
an insufficient or unknown count before a Pause write. A simulated 259
entries passed the lower-bound check for the layout. A real write may
still fail. All three previews reported live space without changing
settings or outputs. The startup counters survived repeated status
reads, stayed out of MQTT, and cleared on SDK error or inconsistent data.

Ten planner tests, 73 selected OTA checker tests, 22 update tests,
twelve restore failure and restart pairs, seven browser suites and
the native status and restore checks passed. The backup browser test
blocked the restore on a shortfall, missing count or boolean count
and permitted a recheck without a command. Physical replacement
capacity, write latency, recovery and CI remain unverified here.

## Signed release and local progress handoff

On 16 December 2026 the handoff CLI checked a signed Stable upgrade
against the exact standalone application using a temporary Ed25519 key.
It refused a signed replacement with the same version and ELF but
different content, a downgrade, a first-flash signature, an unsigned
bundle, invalid ZIP, missing channel and incomplete options. The
signature is checked on the host using an independent public key.

Before the change, a missing or changed OLED language could pass
handoff. The checker now retains the effective language. The optional
saved-progress check also rejected unsaved partial seconds, changed
totals, invalid assignments and unreadable state. Both accepted boot
and return to the original image required disarmed phase and meter
state when this evidence was supplied. Checks used mock responses.
72 selected OTA checker tests and 21 update tests passed. The release
package suite passed 67 tests with one skipped. The separate native
regression on .469 also passed with the previous transfer cases excluded.
No production key, physical update, rollback or CI result is asserted.

## Founder .469 forecast comparison

On 16 December 2026 the native replay returned 24 percent from the
ordinary controller and 29 percent from the optional comparison. The
ordinary frames matched the run without the option. A later gap left
earlier comparisons unchanged and latched a return to ordinary behavior.
The test also covered a poor prior prediction, excessive extrapolation,
zero demand, current and projected limit actions, a stale observation
at 10,000 ms, uptime wrap and a full 120-frame ring with constant input.
Neither the driver write count nor the settings changed.

Seven host temperature estimate and nine baseline tests passed, along
with the history policy suite, six-rule redundant-source replay and
seven browser suites. The browser test checked opt-in, clearing the
choice on a condition change, individual comparisons and the absence
of the option from the saved configuration. The Founder S3 application
passed the embedded .469 version check at 2,021,008 bytes.

This tests open-loop replay. A supervised installation would need
independent forecast error measurements against persistence, response
and settling under changing load, sensor dropout and recovery traces,
and verified return to ordinary control before considering live use.

## Founder .468 zone ownership

The SEC-002 checks also covered the PID endpoint. The native HTTP
fixture refused 54 interleaved POST requests with invalid browser
origins. The setup interface denied 17 GET and nine POST handlers.
Media type, framing, oversized requests and local recovery passed
on the operational API. These tests used simulated clients only.

On 16 December 2026 a native fixture saved a two-zone configuration
with three assignments and loaded it in Pause in a new process.
Separate fan requests reached 0 and 100 percent, then 100 percent on
both channels. Loss of the southern input returned its request to zero
while the other stayed at 100 percent. Pause cleared both. Conflicting
primary and companion claims were rejected. The latter configuration
passed validation with separate supplies. Invalid IDs, disabled fans,
older schema labels, stale writes and schema 9 backup preview were tested.

Both firmware previews matched 123 portable fixtures. Also passed were
19 format cases, nine restore planner tests, 71 selected OTA checker
tests and 12 native fan, automation and backup scenarios. Eight browser
suites passed, including the offline profile hub, separate draft and
saved zones, blocked demand and backup review. The Founder S3 build
passed the embedded .468 check at 2,014,624 bytes.

At the bench, trace each assigned channel and companion with individual
and simultaneous requests. Compare source loss in each zone with the
other zone's measured output and check global Pause and a cold restart.
No physical observations or shared-load control are claimed.

## Founder .467 OLED languages

On 16 December 2026 the native OLED fixture switched to German, reloaded
the saved choice, displayed a decimal comma and retained a custom device
name in the resume review. Cancel kept Pause active. A failed save kept
the old language. A short record, a broken complement and an unsupported
code defaulted to English without writes. The test switched back in
portrait. Static checks covered 109 ASCII captions at 21 and 10 cells
and all 17 label pairs shared with the browser guide.

Seven browser suites passed after the language indication was separated
from display geometry. They included unknown language fallback, offline
state, guide selection without commands and the geometry restore preview.
The Founder S3 image passed its embedded .467 check at 2,010,992 bytes,
8,464 more than .466. Inspect glyph spacing, badges, saved markers and
confirmation labels on both physical panels in each rotation. Web
editors and setup protocol messages still need broader localization.

## Founder .466 local record comparison

On 16 December 2026 an offline handoff accepted 19 variants with
invalid, lost or changed local record evidence. The preflight checker
dropped the new fields. Both failures are covered by regression tests.
The checker now retains the pairs, rejects changes during the export
and compares them across boots when the original capture provides them.
Legacy captures cannot establish a match.

The 21 update tests, 70 selected OTA checker tests, 16 simulated boot
scenarios and five route checks passed. Native tests checked that
volatile progress leaves the saved pairs intact, a save changes the
pair and an unverified offset write reports null. The combined status
fixture used 58,470 bytes. The Founder S3 application passed the
embedded .466 version check at 2,002,528 bytes. Physical storage
retention across a supervised update and recovery is still untested.

## Founder .465 PID replay

On 16 December 2026 the native policy tests passed step changes, both
limits, saturation recovery, rate limiting, derivative filtering,
manual tracking and invalid inputs. The 2,916 arbitration combinations
also passed. A simulated HTTP replay across uptime wrap yielded 30, 35,
missing, 30 and 44 percent. The second channel repeated an observation
and then exceeded the 30-second age limit. A 45,001 ms capture interval
also broke tracking. No driver or settings writes occurred. The endpoint
rejected unknown parameters, invalid types, actuator series and oversized
requests.

Seven browser suites passed on local fixtures. The history check covered
gaps, form limits, a foreign boot and a delayed reply after editing.
The Founder S3 build passed the embedded .465 check at 2,001,888
application bytes. These are local results. Before enabling any physical
PID output, measure delay, gain, settling, overshoot and safe rate limits
per actuator and load. Check sensor loss, interlocks, manual transfer
and power recovery under supervision. No closed-loop stability claim is made.

## Founder .464 fixed-rate estimates

On 16 December 2026 native tests measured commanded durations using
the simulated timer. A 100 ms pulse at 2.5 ml/s estimated 0.25 ml. A
1,000 ms interval at 36 W estimated 0.01 Wh. The warning changed at the
threshold. Tests covered non-integral threshold times, saturated starts,
backwards counters and exact duration limits.

A new process loaded the saved totals, excluded an 80 ms gap and added
120 ms after explicit resume. The estimate reached 0.55 ml over two starts.
Stale equipment, variable supplies, non-pump flow, stale or duplicate
commands, storage failure, lost acknowledgement and one mutation per
byte of the 112-byte record were checked. Meter commands made no driver
writes. The 19 digital usage and 41 actuation history tests passed.
Six browser suites passed including decimal entry, cancellation, warning
display and blocked states. The Founder S3 build passed its embedded
version check at 1,990,960 application bytes.

For hardware acceptance compare recorded start counts and intervals
against independent traces, measure flow or Wh across several loads and
compare error at short and long durations. Verify cold-start gaps and
power loss around a checkpoint. No meter accuracy is established here.

## Founder .463 profile phase clock

On 16 December 2026 the native app crossed a 60-second minimum in two
operating intervals separated by 900 seconds in Pause. Changes to the
wall clock did not move the phase. The test refused an early, stale,
duplicate or remote change and nested output commands. The clock made
no driver calls. A separate process recovered phase two and 2.25 seconds,
ignored a release before arming and reached three seconds after another
0.75 seconds. A rejected write kept the prior phase. A lost acknowledgement
disabled the cursor until reload, which found the committed transition
exactly once.

The 280-byte three-phase record rejected a bit change at each byte
position and a truncated read. Clearing used 12 bytes. Sixteen phases
with 48-character IDs used 1,008 bytes and survived reload. A seventeenth
was refused. Both previews passed 123 profile cases. The 19 format tests,
10 journal tests and seven browser suites passed, including confirmation,
cancellation, minimum time and stale boot controls. The Founder S3 build
and version check passed at 1,979,168 application bytes.

For physical acceptance compare a multi-day active interval and Pause
against an independent clock. Check NVS headroom and cut power before
and after a confirmed save with loads isolated. Verify the recovered
position, disarmed clock and absence of any phase-driven output change.
Automated changes to equipment at phase boundaries remain out of scope.

## Founder .462 checkpoint partition

On 16 December 2026 four reconstructed first-flash packages initially
passed despite a wrong subtype, changed offset, changed size or duplicate
history partition. All four were rejected after the fix. The expected
table passed. First-flash tests passed 44 cases with one skip. The native
check also rejected a missing partition, wrong type, encryption and
overlap, while accepting both adjacent boundaries. The checkpoint and
archive retry tests passed again.

The Founder S3 build passed at 1,970,496 application bytes. The locally
assembled first-flash package and unsigned Beta ZIP both matched the
standalone application digest. No partition was mounted on a device.
Hardware checks remain as listed for .461.

## Founder .461 manual history checkpoint

On 16 December 2026 the native app captured 125 intervals and saved one
series. A fresh process read the 6,883-byte file and found 120 retained
captures including a gap and ages. Live history stayed empty in that
process. SQLite inserted all 120 rows and recognized 120 existing rows
on retry. The command tests covered saved Pause, invalid slots, missing
data, unavailable storage, the free-space threshold, allocation failure
and occupied files. Eight damaged copies and one foreign Core with a
recomputed checksum were rejected. Sampling and checkpoint commands
made no settings writes.

The retention, allocation failure, fragmentation, seven slow renders and
median condition tests also passed. The Founder S3 image built and its
embedded version checked at 1,970,288 application bytes. These tests used
host files and a simulated mount. They establish no physical SPIFFS result.
On a designated test unit, check a prepared volume and refusal of a blank
one, measure peak internal heap, PSRAM fragmentation, mount and write
latency, and verify retained files and zero outputs across interrupted
saves and a cold restart. Leave the recorder workload separate.

## Founder .460 running image verification

On 16 December 2026 a regression first reproduced an incorrect match
between two valid applications with the same ELF descriptor and version
but different payloads. The running partition digest now distinguishes
them. The host rejects a missing required observation, an invalid digest
and substitution of the full local file hash. The release selector also
checks available running digest evidence before exporting a current
version or confirming the local recovery image.

Sixteen native boot scenarios passed. A read error and an all-zero
result both withheld SDK confirmation and kept the output inhibit.
Repeated status and acceptance checks did not repeat the partition
scan. Six native status and memory checks passed. The complex fixture
produced 58,251 status bytes. The Founder S3 build and embedded version
check passed for .460 at 1,943,088 application bytes.

The local CLI fixture produced separate first-boot and original-image
receipts, rejecting swapped checks, a repeated boot, changed equipment,
the wrong image and incomplete Pause. The 21 saved-update tests passed,
including removal of 12 fields on each side. The packaging suite passed
66 tests with one skip. Physical startup latency, flash behavior, output
traces, interruption and automatic rollback remain unverified.

## Founder .459 single-step restore

On 16 December 2026 nine loopback and host tests passed. The CLI walked
five changes in order and published one file per differing step. Matching
and blocked plans produced none. An existing file remained intact and a
simulated sync failure left no partial file. Each of the seven system
scopes exported exactly the expected and archived values with the boot
and two revisions. Requests stayed on read and preview routes.

The native app accepted the seven setters and rejected stale context,
incorrect values and extra fields. Browser checks covered the seven
previews, invalidation, cancellation and a confirmed retention change.
Backup, dashboard transport, UI, accessibility, responsive layout, events
and history checks passed. The Founder S3 build passed and the embedded
version check identified .459 in 1,943,488 application bytes.

These results are local. For physical acceptance, compare the captured
and re-exported scopes after restart in saved Pause on each compatible
Core. Verify that a foreign same-Core archive is rejected and check
portable equipment against the actual connections before authorizing
it separately. Cross-board transfer and physical persistence remain open.

## Founder .458 serial-bound display offsets

On 16 December 2026 the native storage and command checks covered both
quantities on a simulated SHT4x, unchanged raw inputs, stale data, wrong
serials, MQTT refusal, a full table, a duplicate entry, unsupported schema,
offset bounds and a rejected CO₂ correction. A stored revision survived
reload. Mutating one bit in each of the 332 byte positions disabled the
table. Tests also covered truncation, a rejected write, an unacknowledged
commit, readback and explicit recovery.

The driver fixture reported a corrected SCD41 temperature separately and
kept the raw value. Losing the device or replacing its serial on the same
lane withheld the correction. Reading the descriptor did not poll the
sensor. The driver suite and stale, channel and mux fault cases passed.
Chromium covered cancellation, saved Pause, explicit storage, replacement
and removal. Backup, layout, history, accessibility and two-client
transport checks also passed. The local Founder S3 build and standalone
image verification passed at 1,931,728 application bytes.

Only the comparison display applies these offsets. On a supervised bench,
record raw and corrected temperature and humidity beside a reference at
several stable points, check the saved entry after power loss and swap
the sensor on the same lane. Qualify CO₂ separately with appropriate
instrumentation. These local tests establish no accuracy or CI result.

## Founder .457 history retention

On 16 December 2026 the local Founder S3 build and image verifier passed
at 1,922,160 application bytes. A second native process loaded the weekly
limit with three PSRAM allocation attempts, including sample ages. Its
125 simulated captures made no settings writes. Lowering the limit kept
the live JSON and retained daily series unchanged. Tests covered the
legacy default, disabled exports, allocation failures, corrupt, short and
unreadable records, a rejected write, a lost commit acknowledgement and
explicit repair. The render tests serviced simulated deadlines on all
seven ports. Status capacity, API contract, median and trend inputs,
recipes and memory recovery passed.

Chromium covered cancellation, a Core change, saved Pause, dropping an
active chart back to the live range, removing the CSV source and recovery
from an unverified limit. Layout and accessibility checks passed. The
41 host history tests, seven restore planner tests, 19 selected backup
and preview tests and 12 update receipt checks passed. The version 9
comparison tolerated changed memory availability and rejected a different
saved limit. Tests used synthetic data and local fixtures.

On a paused unloaded fixture, compare free and largest PSRAM blocks and
response and stop latency at each cap under a full-width workload.
Interrupt an explicit change under supervision, read back the cap and
check exports on the next boot. Confirm the write count under sustained
sampling. No physical measurement or CI result is included here.

## Founder .456 local action groups

On 16 December 2026 the native application exercised a timed device,
an analog light with an assigned power output, a switch and a manual fan.
Wrong boot, revision, expiry, missing time, MQTT, an intervening Pause,
invalid target types, duplicate membership, a disabled fan, a scheduled
owner, a tacho fault, startup lock and an exhausted runtime allowance all
prevented the group from writing settings or drivers. Removing assignments
invalidated the old revision and left no usable members on the new one.
Replay failed after eviction from the ordinary command cache. A fresh
command ID could not repeat a reserved pulse event.

A simulated journal write failure after continuous requests produced one
positive fan write followed by global Pause and zero final demands. The
test establishes that partial execution is possible. The native command,
replay, event journal, budget restart, HTTP stop ordering, pump arbitration,
Pause and backup regressions passed. The local Founder S3 build and image
verifier passed at 1,915,968 application bytes.

For physical qualification, start with isolated instrumentation and approved
test loads. Capture all member channels, stop order, fan response, the
timed edge and cutoff against the requested duration. Check for any pulse
on refusal, failure or restart and verify saved Pause after an execution
fault. No physical or CI result is included here.

## Founder .455 slot confirmation readback

On 16 December 2026 a simulated successful SDK call left the running slot
pending. Before the change the application reported acceptance. Founder
.455 requires a valid readback on that slot. The 14 native boot cases
passed, including a still-pending record, a missing record and a read
error after SDK success. Those three cases made one confirmation attempt,
kept Pause and the output inhibit and refused Resume. A later successful
status read did not clear the failure. The local Founder S3 build and
image verifier passed at 1,913,664 application bytes.

This is simulated application behavior. On Board 1 capture acceptance and
the SDK slot state separately from the changed boot, expected ELF,
configuration and saved Pause. An uncertain read can follow a committed
write. Do not infer a rollback or retry from the application status.
Bootloader selection and physical interruption still need supervised
evidence. No CI result is included here.

## Founder .454 restore dependencies

On 16 December 2026 a simulated MQTT replacement omitted a fixed humidity
input that the ZIP left configured on the target. The planner recommended
review before the fix and blocked the incomplete replacement afterwards.
All six restore planner tests and 18 selected archive, climate, MQTT and
preview tests passed locally.

Before the dashboard change a sensor revision change left equipment
restore enabled. The native paired request also reached restore without
its boot ID. The new native checks for both registries rejected missing
and wrong boots and changed, null or boolean dependency revisions with no
storage or driver writes. Matching requests saved in Pause. The three
native restore checks, 12 simulated write-fault and restart pairs, syntax
check and Chromium backup, layout and equipment suites passed. The local
Founder S3 build and image verification passed at 1,913,600 bytes.

For physical acceptance, use two compatible unloaded fixtures in separate
sessions. Keep each Core's own registry backup. Compare the reviewed
assignment, input bindings, revision increments and saved Pause after a
restart. Confirm that foreign sensor definitions and stale selections are
refused. No physical or CI result is inferred from these tests.

## Founder .453 overview widgets

On 16 December 2026 both native preview routes passed 123 portable
profile cases. The format suite passed 19 tests. The compiled dashboard
passed Chromium checks for layout at 320, 390, 820 and 1440 pixels, backup
and preview, event rendering, history, accessibility, transport and the
equipment editor. The layout check exercised all eight controls, including
the newest warning and an empty log. Hiding the warning widget left the
active warning banner visible. A changed boot cleared the profile and
zone summaries and disabled the old preset.

The local Founder S3 build and verification passed with a 1,912,080-byte
application. These checks used simulated data. On Board 1 in Pause, enable
all eight widgets with a populated history, warning and multi-zone preview.
Compare dashboard load, status response times, missed polls, free internal
heap and largest free block with the default layout under the same load.
Record browser, viewport and firmware identity before judging capacity.
No board measurement or CI result is included here.

## Founder .452 channel selection

On 16 December 2026 the standalone native channel test covered numeric
ordering on both channels, invalid dates and versions, an exact
cross-channel choice, a mismatched label, one-time use, timeout across
clock wrap, cancellation, loss of Pause or station service and a failed
begin. Simulated transfers preserved saved settings. The catalog and
ZIP CLI matrix ran ten cases per format, including both switch directions
and attempted downgrades with switch consent. Refusals left no export.

The local Founder S3 build and standalone verifier passed. Its 1,909,392-byte
application matched the pinned first-flash package and the Beta ZIP export
selected against .451. Of 67 package tests, 66 passed and Windows skipped
the symlink case. The USB console and physical activation still need a
supervised board check. No image was installed.

## Integer measurements in the history archive

On 16 December 2026 a synthetic import of `2**53 + 1` rounded down
by one and the same snapshot conflicted on replay. Binding `2**63`
as a SQLite integer raised an overflow. The corrected import rejected
both signs of `2**53 + 1` and the positive `2**63 + 1`, rolling back
an earlier insert and retention expiry. The exact values `2**53`
and `2**63` survived readback and replay. All 41 local
`actuation_history_test.py` cases passed. The archive schema is unchanged.

## Timer lag for one Board 1 pulse

On 16 December 2026 synthetic before and after counters reported a new
4 µs lag after a previous 90 µs peak. The pump trace CLI accepted a
4 µs limit and rejected 3 µs for that deadline. Zero lag met a zero
limit. No new deadline, repeated deadlines, another port expiring,
a different boot and a saturated lag left the comparison unavailable.
The simulated electrical width and exit code stayed unchanged.

All 11 pump trace and five analog worksheet tests passed locally.
The simulation did not measure the [loaded pulse or water stop](board-bringup.md#board-1-worksheet-for-core-003-and-analog-outputs).
Those measurements are separate from the Founder output check.

## Installed receipt parsing before release selection

On 16 December 2026 the selector rejected a valid UTF-8 receipt with a
byte order mark and exported an application despite a `NaN` in an
unrelated field. After switching to the configuration receipt reader,
both catalog and bundle selection exported the expected application
with a 16 KiB receipt including the mark. An extra byte, duplicate
`paused`, `NaN` and `1e400` each prevented export. The local package
suite passed 65 cases. Windows skipped the symlink case because the
test process could not create one. No device or signing policy changed.

## Board 1 OTA receipt checks

On 16 December 2026 a simulated accepted boot with a new ID, expected
slot and matching ELF produced a healthy receipt despite
`equipment_settings_ok=false`. The conflict passed both before and after
the equipment export. The corrected health check rejected both cases
without issuing a receipt. Saved capture and postflight checks also
rejected false, null, numeric and string values for that flag.

Twelve selected `check_ota_test.py` cases, all 18 `soak_update_test.py`
cases and two release selector tests for installed receipts and recovery
files passed locally. The [Board 1 procedure](board-bringup.md#board-1-ota-handoff-from-founder-451)
still needs physical evidence.

## Local recovery files before OTA export

The 15 December offline replay used the Board 1 .336 receipt from
9 December and its original application. The selector matched the
embedded version, ELF and application SHA-256 before exporting .451
from a beta ZIP. A separate run using the .325 receipt and the version 3
configuration ZIP also produced a byte-identical .451 application.
Combining that archive with the later boot, using a merged first-flash
image for recovery, or substituting the new application prevented export.

Synthetic catalog and bundle fixtures exercised both options independently
and together. An altered payload with the same ELF and version, an
incompatible chip revision, absent digest, damaged ZIP and changed
configuration evidence all left the destination absent. No controller
was contacted. See the [selector options](architecture.md#firmware-release-trust-boundaries).

## Board 2 interim replay

On 15 December the auditor checked a fresh copy of the .327 retry
against the [verified start](board-bringup.md#board-2-sensor-stop-and-retry-on-founder-327).
A stale copy of the same run failed only the age check. The 13 December
recording failed with the retry pin, and its own pin led the interim
command to reject the terminal record. Its full audit still reported
BLOCKED at 80,406 s with a 540 s signals gap. The completed 10 December
capture still reconciled as FAIL at 86,400.06 s.

The host test compares the interim and final recorder arguments after
the duration and freshness options. It checks both line endings,
mixed modes, an incorrect start, a changed file, a missing age result,
a route gap, failed status checks and both terminal states. Only the
final audit reconciles the raw file with the server report and result.

The [completed retry](board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026)
finished on 16 December. The auditor returned FAIL for two status
timeouts. The owner accepted the 24-hour milestone on 17 December
and deferred the status recheck to “Action” testing.

## OTA progress on Founder .451

The [HTTP observer](api.md#current-founder-esp32-s3-api) retains one
client before ArduinoOTA takes over the loop. It uses a fixed-size line
and one nonblocking send per event. The callback never dispatches other
HTTP requests. A partial write or a full socket retires the observer.
The web loop closes the connection when it regains control.

On 15 December the native HTTP fixture exercised setup, foreign origin,
missing and wrong Core ID, OTA unavailable, a competing observer,
disconnect, a wrapping millisecond timer, expiry and both terminal events.
It checked that blocked and short writes made one attempt, with no
subsequent send or change to saved settings or output drivers. The Wi-Fi
fixture covered decile reporting, USB enabled and disabled, a failed end
after the final byte, and a successful completion callback.

Edge received simulated split and coalesced messages, an occupied observer,
a wrong boot ID, invalid sizes, decreasing counts, conflicting totals,
an early close and a manual cancel. It only displayed transfer completion
after a full count followed by the finish event. Monitoring sent no
control request. The local S3 image (1,907,760 bytes) and first-flash
bundle passed offline verification. All three PlatformIO environments,
25 lifecycle scenarios, 23 Wi-Fi scenarios, the native controller suite
and all 13 browser suites passed. Live delivery under flash writes,
the last message before restart, interrupted transfers and recovery
still need physical acceptance.

## Same-Core restore planning

On 15 December the loopback test in
`tests/controller/configuration_restore_plan_test.py` ran the CLI six
times against a simulated target with a newer build and revisions.
Only the fixture advanced through MQTT bindings, named sensors, timezone,
equipment and dashboard layout. The last report showed no differences.
The archive stayed byte-identical. Every POST used the preview route.

Other cases covered changes to the boot, revisions, Pause, duties,
setpoints, settings health, identity and indirect MQTT bindings. Even
with a valid firmware preview the plan blocked a ZIP that would remove
the only definition or binding of a required source. A missing layout
in the ZIP produced no dashboard request.

Four saved configuration ZIPs from Founder .252, .279, .310 and .325
also matched loopback targets populated with the archived values at
newer revisions. The .310 and .325 runs included the original capture
receipts. No board was contacted. Coordinated writes, physical output
levels and two-board recovery remain unverified.

## Virtual inputs in the ZIP preview

On 15 December the ZIP preview sent an equipment draft to the simulated
controller after a sensor kept its ID and changed its temperature input.
The regression now expects the preview to stop before that request.
Loopback HTTP covers the second fan with a missing source, a changed
humidity input and the original definition restored. The first two
previews exit with code 1. Only the third submits the equipment preview.
The archive bytes stay unchanged in all three cases.

A second test checks twelve signals across a device and both fans.
Changes to paired source tokens and physical inputs affect only rules
using those references. Leaf offsets, surface inputs, CO2 sources and
pressure modes are checked separately. A rename, a different record
order and unrelated options leave those rules compatible.
These are read-only host tests. Restoring on two boards is still open.

## Founder .450 address wizard and name conflicts

The 15 December browser test used simulated endpoints at 320 px.
It required the setup key before a trial, checked all four address
fields and exercised cancellation, server rejection and a new address
link. A different setup identifier blocked the password field.
The expected Core showed the countdown and enabled confirmation
only after the readiness flag. A lost acknowledgement caused a
status read and no repeated command. An explicit return to DHCP
cleared the password field. The link and status requests contained
no setup key. Both forms received a visual check.

The native fixture booted two stores with the same prefix and
matching first MAC octets. The full suffixes distinguished them.
A prefix update while running and an injected failed save left
the settings unchanged. In Pause only the intended prefix record
changed. A simulated restart activated the new label on the same
station address. The second store retained its original name and
address. A companion resolver test used the same names and IPs.
Two answers for the first label stopped the OTA check before HTTP.
The second label still passed. A queued rename failed under both
names. After a simulated reboot both expected identities passed.

The final S3 image passed verification at 1,901,328 bytes
(SHA-256 `f96a12e13799b6af347fc1a2e040f8298e26cedb4452e0027a1f9adf0885692d`).
The controller suite accepted the .441 and .450 application images.
All 13 browser suites passed. Windows ran 487 Python tests, with
486 passes and one symlink privilege skip. The five HTTP route
tests include the new address route after the table correction in
`efff5d1`.

[Name recovery](wifi-setup.md#recovering-a-local-name-conflict)
requires an operator. The tests do not demonstrate automatic mDNS
renaming, packet propagation or the behavior of a real DHCP server.
Repeat with two physical Cores, an intentional name conflict, a
lease change, an unused static address and a failed trial. Verify
normal OTA and setup reachability, including after power loss.

## Guarded station trials on Founder .449

The 15 December native Wi-Fi test set the timer close to wrap,
applied an address after a one-second delay and required two seconds
on the candidate address. Losing the lease restarted that interval.
At 120 seconds the confirmation was refused. Reboot without a
confirmed record used DHCP. An old ID could not confirm a later
trial. A replacement WLAN used DHCP, and restoring the prior
association recovered the saved address. Another credential checksum
did not select that profile. Each of 28 one-byte changes, and an
injected read failure, left the static setting inactive.

With the real HTTP form decoder, a station request in one-byte
fragments reached the test driver exactly once. Requests with the
wrong origin, hostname, interface, query string, duplicate field,
embedded zero or missing setup key did not. The Wi-Fi HTTP fixture
then combined the production routes and coordinator with simulated
radio, storage and Pause. It rejected the wrong Core, missing Pause,
active setup AP, blocked address and old local socket. A timed-out
trial preserved storage. A later explicit retry after a rejected
write saved only the station record. Reboot restored the new address,
and the separate DHCP command survived a second reboot.

The S3 application passed offline verification at 1,894,240 bytes
(SHA-256 `e409b4270b5c0af610f1e1acb57a8fd0dd31e5840afa5e25a7cd0d76b5ed507e`).
The 25 lifecycle and 23 Wi-Fi scenarios, controller suite with .449
and .441 staged applications, and all 13 browser suites passed.
Physical AP recovery, DHCP, DNS, gateway reachability, conflicts and
NVS power loss still need a controlled network test.

## Station IPv4 input validation

The 15 December native Wi-Fi test covered 33 IPv4 prefix lengths
on two private ranges and 496 masks with an internal gap. Cases
also covered noncanonical or overflowing octets, network and
broadcast addresses, a foreign gateway, self-reference, invalid
DNS addresses and overlap with the setup AP subnet. Rejected
settings left the preceding valid tuple unchanged.

This test concerns address syntax and network relationships. It
cannot prove address availability, router reachability, DHCP pool
exclusion or DNS service on a particular LAN.

## Reset selection on Founder .448

On 15 December the browser opened System with no reset selected.
Each of four selections exposed a single action. In a running session
the three setting resets required Pause. The shared layout could
return to its defaults without changing operation. Cancellation sent
no command. The accepted layout request contained the current boot
ID and the revision returned by the preceding layout read.

In Pause the test verified the current target pair, registry revision,
rule locks, unsaved equipment edits, pending schedule release,
rejected writes and a lost acknowledgement without automatic replay.
A simulated reboot cleared the selection without a command.
The settings page fit the tested mobile widths. The 390 px equipment
view also received a visual check.

The Founder S3 image passed offline checks at 1,887,600 bytes
(SHA-256 `9a86ebd41feac7ac541e0e58af57827397066a692f7c0264e9cee393b0a84652`).
The full controller suite, including the 120 reset pairs, staged
images .441 and .448, and all 13 browser suites passed.

The bench gate requires comparing the four stored scopes and actual
outputs across reset and power interruption, checking retained
reservations, and re-provisioning WLAN on a designated board.

## Independent resets on Founder .447

On 15 December the earlier climate target reset accepted a request
with `confirm` set to false. On .447 the five existing reset and
repair commands rejected four invalid confirmation forms, a confirmed
request without a boot ID and five extra fields each. A nested
cross-scope field also failed. None of the 51 commands caused a
storage or output write. A failed layout reset preserved the earlier
successful target reset. A deliberate retry after recovery succeeded.

Each of the 24 permutations of equipment, named climate sensors,
climate targets and shared layout started with four populated scopes
in Pause. Every successful command changed only the requested record.
Four further runs per permutation failed a write at the first, second,
third or fourth step. Each failed command left storage unchanged and
the sequence stopped. Fresh processes reloaded all 120 snapshots,
checked prior successful resets, retained scopes and Pause, and showed
no positive simulated output or fan write. This covers injected write
failure, with a separate [readback and pump reservation test](#scoped-equipment-reset-on-founder-444).
Physical interruption during a write still needs a bench test.

The Founder S3 build passed with a 1,885,504-byte application
(SHA-256 `0e17f27c152a3a14bdafd5b2e79f1be4123f6f13cbf8d39b793b6f247f56b169`).
The controller suite and all 13 browser suites passed. The ordered
restart cases also passed separately with the same host build flags.

## OTA hostname and station address

On 15 December the optional `check_ota.py --verify-local-name`
check ran against a loopback server with a simulated name resolver.
Only the status GET reached that server. An additional test used
duplicate results for one address and confirmed both lookups around
the status and equipment reads. Empty, incorrect, multiple and
unavailable results each failed both before and after status.
A changed station address, a changed controller, invalid WLAN
flags and direct mode failed the second status check. Malformed
labels and nonnumeric origins failed before network I/O.
A changed final answer after reading the three backup scopes left
the previous archive intact. These tests made no real LAN discovery
claim. Resolver caches and the OS lookup timeout still apply.
The Windows controller suite passed 485 of 486 Python tests. The
symlink test skipped because the account lacked link privileges.

## Station lease changes on Founder .446

On 15 December the native Wi-Fi fixture changed the station IP
1,999 ms into the trial without losing association. On .445 the
controller had already accepted credentials before the new address
had lasted two seconds. It also reported OTA readiness with an old
lease before the next loop. Both checks failed on their respective
earlier paths.

Founder .446 required the full two seconds on the replacement
address without extending the trial deadline. Changing the IP
again while the setup AP was open kept OTA closed. After setup,
two more changes each caused one ArduinoOTA end and begin pair,
with a stable hardware-derived name. Ten further loop iterations
per address caused no re-registration. The station did not rejoin
and storage received no write attempt. The browser displayed both
simulated addresses for the same Core without locking the page.

The S3 image passed offline verification at 1,884,640 bytes
(SHA-256 `620828fd26f739dbd4cf1f02d1249b9455ee754b744bdbc5cd3af4535a624122`).
The 25 lifecycle and 23 Wi-Fi cases and the controller suite with
.441 and .446 staged applications passed, as did all 13 browser
suites. The simulated listener
records calls only. On the bench, renew the station lease without
a radio disconnect. Check the new OLED address, expiry of the old
mDNS response, actual OTA discovery and distinct controller IDs
on the LAN before accepting this case.

## Dashboard target on Founder .445

On 15 December the production HTTP receiver ran with both external
and internal buffers. An extra suffix, a truncated identifier and an
unrelated Core ID all yielded 409 before the application read the body.
Duplicate and empty headers yielded 400. No output or stored setting
changed. A correctly pinned request and a subsequent unpinned
legacy request succeeded in both modes.

The browser changed the simulated Core ID at the same address.
The old tab displayed the change and sent no command, including
when the first ID reappeared. After reload, a simulated 409 between
status and command also prevented a second POST. The test checked
the identifying header on every dashboard control request. This
does not cover the initial choice of URL, an untrusted peer, or
a legacy destination that ignores the header. Physical DHCP lease
changes and mDNS conflict handling remain open.

The Founder S3 build passed. The application was 1,884,544 bytes
(SHA-256 `da494a2417750ebee5c411fcc77b0b7bb91b386b7fd4c43def4f400272c653d8`).
The controller suite, including staged .441 and .445 images, and
all 13 browser suites passed. After replacing the controller in the
diagnostics fixture, the test now checks the warning and reloads
before setting the replacement controller's simulated clock.

## Scoped equipment reset on Founder .444

On 15 December four clean-process pairs started a simulated automatic
pump with a 500 ms daily limit, reserved its whole allowance, and
entered Pause. The local command required explicit confirmation,
matching boot and equipment revision, no active output test and a
healthy equipment store. Requests during operation, a command crossing
an operation change, remote access, extra fields and stale or malformed
confirmations left storage untouched.

The snapshot comparison allowed a change only to
`founder-devices/configuration`. A failed write preserved the former
two assignments. Success, lost commit acknowledgement and a failed
readback after writing produced an empty mapping with both fans disabled
on the next boot. Both uncertain writes kept release blocked on the
original boot. None of the four restarts drove a simulated output.
Reassigning the original pump after the cooldown produced
`PUMP_DAILY_LIMIT` in each case. No extra runtime was granted.

The browser test covered pending releases, unsaved drafts, cancellation,
a rejected save, a lost reply followed by refresh without repetition,
and a confirmed reset. The verified S3 image measured 1,882,576 bytes
with SHA-256
`23dafbc7429ad9287f813f4bab05f5cbcd8de7e9c509f431a19a3c00eeb20af0`.
Hardware acceptance requires checking both channels, physical outputs
and retained records after a real power cycle. No device was reset.

## Per-output demand arbitration on Founder .443

On 15 December the .442 native application failed the new assertion
for a pump's execution block after a completed pulse. The timer had
stopped the channel. Its winning humidity rule still requested 100%.
On .443 the same host test reported the cooldown, a one-second UTC
reversal, one second of remaining cooldown, and the consumed minute
after cooldown expired. No additional HIGH command or storage change
occurred in these blocked passes. The later eligible minute started
exactly one more pulse. Pause stopped it. Both an OLED level change
and a separate manual run request were rejected for the automated pump.

With six rules and three normal demands per rule (0%, 50%, 100%), the
native suite checked 729 combinations under each of four policies.
All 2,916 cases also tested two opposing limit actions, a missing sixth
input and recovery. Equal demands retained configured order. An
exclusive conflict interrupted a running simulated pulse. A simulated
fan tachometer fault cancelled an override and a cleared fault returned
to the rule demand. Pause also cancelled manual demand. The production
fan arbiter passed all 101 input levels with synthetic 20% and 70%
limits, minimum run and simultaneous stop conditions. Those percentages
are test fixtures only.

The schedule browser test displayed the three pump blocks with zero
drive and no control POST. The verified .443 S3 application measured
1,879,104 bytes with SHA-256
`a3846636b3ebd75c2e16970ebec598e7b53005ddc419075070646babd8400930`.
Physical acceptance still requires measuring drive during concurrent
requests at a single port, including cutoff, override, tachometer
fault and Pause. No shared group or physical load was tested.

## Staged application identity on Founder .442

On 15 December the native Wi-Fi harness accepted 58 distinct local
Founder versions spanning .236 to .442, including .327 and .336.
Each standalone file first passed the offline image verifier. The
harness then erased the first 16 bytes **in memory** to reproduce what
the pinned Update library exposes before activation. It accepted every
staged copy and refused all 58 corresponding copies with a zeroed ELF
fingerprint. CI supplies the newly compiled application to the same
test with `--ota-application`.

The callback rejects an implausible or inconsistent initial size. At
the final progress notification it reads the inactive slot in chunks
of at most 512 bytes. It checks the appended-digest flag, first segment
bounds, application descriptor, nonzero ELF identity and a single
terminated Founder version in that segment. The .442 application needed
1,450 simulated reads. Tests covered 51 placements around a chunk
boundary, invalid version characters and lengths, wrong slot, duplicate
marker, missing or truncated metadata, failed reads and retry. An
`IMAGE` refusal aborts the writer before activation.

The native controller suite, 25 lifecycle cases, 23 Wi-Fi scenarios,
JavaScript syntax and 13 browser suites passed. Of 483 Python tests,
482 passed. Windows denied symlink creation in the remaining package
test, which was skipped.

The verified application was 1,878,448 bytes with SHA-256
`4ac5f2eafea790a7086d764a53531c215f307bcedcf088b9ae7229f0de6615e2`.
The offline first-flash package matched this exact digest. The marker
and fingerprint check does not authenticate the publisher. The harness
does not emulate silicon checks, bootloader selection or flash timing.
On isolated hardware measure the final read time, confirm the old slot
after refusal or interruption, verify retained settings in Pause, and
exercise successful activation and recovery independently.

## Founder .441 browser and request isolation

On 15 December 2026, each of the eight operational POST routes
received three disallowed combinations of Origin and Fetch Metadata.
Each request paused once inside a header or just before the last body
byte. A second client completed a same-origin events request in between.
All 48 resumed requests returned 403 with `REQUEST_ORIGIN`. No handler
read the body argument, changed the saved settings or drove an output.
A subsequent local control request succeeded.

The native route supplied the actual response headers and gzip body
to the loopback browser test. Two independent Edge contexts each loaded
107,510 encoded bytes, decoded 389,407 bytes and read status. A local
frame on the controller origin also loaded and polled. Edge reported
a framing policy refusal on a different port before a status poll.
The native tests checked the same policy for uncompressed responses
and the setup pages at both `/` and `/wifi`. All 13 browser suites
and the native controller suite passed. The verified S3
application measured 1,877,776 bytes with SHA-256
`355a0868e0d896eafb8478b51ed30cb1492f54fd242a56429a35d505eb3bfdf4`.

Together with the [two-client receiver](#bounded-founder-http-input),
[commissioning](#commissioning-through-the-founder-http-receiver) and
[timed output checks](#founder-431-overload-tests), this covers the
software acceptance for SEC-002 under the current
[local access decision](architecture.md#founder-local-access-decision).
There is no operator session to expire. Individual authorization remains
open under SEC-001. Verify on the S3 with simultaneous station clients,
a phone on the setup AP, the direct interface and a measured cutoff.
No external gateway or live network was qualified.

## OTA start on Founder .440

Before .440 the transfer callback entered Pause in RAM. A later reset
could expose a previously saved schedule release. On 15 December the
native application started a light and a pump, then invoked the production
OTA preparation function. At every simulated settings or ledger write the
driver was inhibited, Pause was active and all five controlled outputs
were off. Release remained blocked throughout the session.

Eight fresh-process pairs covered the normal stop, a failed write or
readback of either Pause record, fan persistence failure, a scheduled
ledger failure and simultaneous failure of both Pause writes. The
simulated reboot met another eligible pump minute without driving the
light or pump. With both release records still open, the separate
recovery block prevented release until a verified Pause succeeded.

The Wi-Fi harness substitutes the updater. It exercises local refusal,
the CONNECT and END callbacks, suppressed byte counts and a later
ordinary receive error. In the pinned ArduinoOTA source, the start
callback runs after `Update.begin` and before the payload loop.
`Update.abort()` clears progress and size and sets an error. This
skips writes and prevents `Update.end()` from accepting the transfer.
The framework may still attempt a connection. Recheck this ordering
when changing the framework.

The lifecycle and Wi-Fi tests passed 25 and 23 scenarios. All 64
OTA checker tests, the native controller suite and 13 browser suites passed.
The verified
S3 application measured 1,877,264 bytes with SHA-256
`c19c860a11e70d3d69fd30de82c16925b82aaa4659b0f37f6f75eca5e2b642e5`.

The application command alone cannot establish image identity or
publisher trust. A fully unwritable store or loss of power before any
stop record lands can leave an old release intact. On a load-isolated
S3, measure output levels from transfer start through interruption,
power cycle, slot selection and subsequent recovery. Inspect the saved
equipment and both Pause records. No board transfer was made here.

## History rendering under load on Founder .439

On 15 December the host filled the live ring with 64 series, retained
720 simulated hourly captures and inserted a one-millisecond delay per
string append. On .438 the full live response finished 16,293 simulated
milliseconds after the test deadline without servicing the cooperative
test state during construction. The independent digital cutoff uses a
separate timer.

With .439 each of the seven service ports crossed its deadline during
JSON construction. The three simulated digital deadlines had zero
timer lag. The test observed the cooperative stop at the following
append, 1–16 simulated milliseconds after the deadline. The live,
selected-series and aggregate writers returned six complete
`HISTORY_BUSY` errors after 254–263 simulated milliseconds. The
catalog completed in 195. All seven immediate retries matched their
pre-delay responses byte for byte. A final append at 249,999 µs
succeeded and one at 250,000 µs returned 503. The fixture included
timer wrap and counted zero NVS write attempts during history work.

The controller suite and offline S3 build passed. The 1,876,912-byte
application passed image validation with SHA-256
`f43784c011741db14dcaffd80ccd95c8224deafe660282ef83e3da1238290b73`.
These injected costs are a stress test. Measure actual latency, aborted
responses and cutoff jitter with all series and fragmented PSRAM on
the S3 before setting hardware expectations.

## Founder settings upgrade and inventory on .438

The [settings inventory](founder-settings.md) groups 28 current or
referenced key names in 20 rows across the eight application namespaces.
The review matched namespace opens in the selected S3 sources, literal
keys and both formatted fan keys. It also covers the four older OLED
fallback names. No raw settings or board secrets are part of the test.

On 15 December the full controller suite exported a fresh .438 harness
from 8089eef. The [offline comparison](founder-settings.md#comparing-two-builds-offline)
exchanged six fixtures in each direction with the retained .433 harness
from 13c3db0. Both readers passed released and paused schedules,
reserved and completed runs, and partial and wrapped event rings. The
tool rejected identical executable paths. These twelve results cover
intact configurations. The [fault matrix](#coordinated-restart-recovery-on-founder-438)
covers recovery under .438. Neither a physical upgrade nor a downgrade
after a storage fault was performed.

## Coordinated restart recovery on Founder .438

On 15 December a host comparison used the same released light and pump
schedule before and after a cold start with a temporary storage error.
On .437, five of seven cases produced a simulated pump HIGH at the due
minute on a **second**, healthy start. The five faults affected the Rest
byte, the operation record, both together, fan settings and Wi-Fi storage.
Equipment and clock faults already held Pause.

The .438 controller suite launched two fresh processes for every nonempty
subset of the six mandatory checks, giving 63 pairs. The harness failed
the real Rest and operation reads or the equipment namespace open.
Clock, fan and Wi-Fi readiness came from the subsystem test doubles.
Each pair kept both simulated outputs low through the due slot. When
both reads failed the first boot preserved the original records and
stored a separate block. A refused clear denied release. After a verified
Stop, a third initialization remained paused and allowed explicit release.
Eleven further cases covered a missed lookup, failed read, truncation and
individual byte faults in the block. The existing 60 paired blocked
boot cases and 81 invalid intent cases also passed.

The offline Founder S3 application passed embedded version and integrity
checks at 1,876,816 bytes, SHA-256
`1478b2bc7d38bbe62abbc9bd38d2aab96d8d060c9f1ab1073c6a89558c099d46`.
No board was updated. Flash interruption and physical output observation
during restart remain open. If the application namespace is unavailable
and neither primary record can be closed, the firmware cannot guarantee
persistence of the block.

## Daily budget history on Founder .437

The controller fixture spent the daily allowance in two manual runs
and removed the limit in Pause. Sixteen fresh processes checked the
stored state on 15 December. They covered intact data, a missed lookup,
missing reservations, a failed marker read or lookup, legacy migration,
two migration write faults and eight single-byte marker faults.

A marked missing budget blocked re-enabling the limit. Paused repair
reserved every switched port for the current UTC day. A readable
reservation survived migration or a recovered read fault unchanged.
Marker corruption blocked repair and preserved both records. No test
could replay a one-millisecond manual request against the spent day.
Refusing the initial marker write left the assignment at revision zero.
A reviewed repair retained the initial empty budget and allowed a
separate save in Pause. An actual interruption on flash is still open.

The offline S3 image passed integrity and embedded version checks at
1,876,448 bytes, SHA-256
`d6f8c4875b1d6397cf45f6f6d2da140fd1d811751730921c1c7bb041a70a24a1`.

## Pump journal presence on Founder .436

The native controller suite ran 15 cold starts per journal on 15 December.
It removed a manual or scheduled journal behind its eight-byte marker,
failed the first marker lookup or read, truncated the marker and changed
each of its eight bytes in turn. The remaining cases covered legacy
migration, a refused marker write and an unconfirmed commit. Invalid
states blocked release without a simulated pump HIGH. A valid unmarked
journal acquired its marker once, kept the original reservation and
required no write on the next load. Corrupting either marker immediately
after its first write also prevented the first pulse.

The S3 image passed the embedded version and integrity checks at 1,876,336
bytes, SHA-256
`456eebc35b6fd4dc12f5b41b81aaddbfd1d0bac09f6becdb8e1f398023363a7b`.
A bench check must interrupt the first reservation before and after the
marker commit and observe the physical output through restart. Loss of
both keys and rollback to an older intact journal remain undetectable
with these local markers.

## Local equipment storage diagnostics on Founder .435

On 15 December the controller suite isolated a failed namespace open,
an empty assignment, manual event journal faults, scheduled run journal
faults and an unavailable daily budget. The scope of each failure matched
the [local status contract](api.md#equipment-storage-diagnostics).
The manual journal stayed blocked after a configuration save. Assignment
repair cleared the corresponding detail. A healthy boot and the MQTT
status path omitted the group.

The Python suite ran 481 cases, including consistency checks before
and after the equipment read, on postflight and on soak capture.
480 passed. The Windows symlink privilege check skipped one case.

All 13 Edge browser suites passed. A simultaneous failed resume and two
journal faults retained the recovery instructions. The download included
only recognized boolean values, excluding injected text and an unknown
name. Two concurrent sessions each received 107,434 compressed bytes.
The offline S3 build used 134,148 bytes static RAM. The 1,875,920-byte
application passed the embedded version check with SHA-256
`ea2877f9cbe0088db566fc938a0bf92dfc2e75423545a44e1a4cca40c2a45392`.
Actual storage failure and interrupted recovery on flash remain open.

## Checked equipment mappings on Founder .434

The host changed a stored light from OUT12_1 to OUT12_2 in an otherwise
valid released configuration. Boot left no assignments, denied release
and kept every auxiliary output off. A reviewed save in Pause and a
second boot stayed paused. Changing a fan name, checksum digit or marker
also failed. A legacy record with both fan readiness flags loaded without
a write and acquired the new field on explicit save. Its portable
fingerprint matched the checked version at the same revision. Invalid
legacy plan baselines and release fingerprint mismatches remain separate
test cases. The 13-curve record took 12,225 of 12,288 bytes.

On 15 December, separate native harnesses for 13c3db0 and .434 exchanged
eight NVS snapshots. Each version wrote a released plan, a paused plan,
a plan with history and a reserved run. The other version passed all
four corresponding restart checks. This tests record compatibility.
Flash interruption and an actual firmware downgrade remain bench work.

The offline Founder S3 image passed embedded version and integrity checks
at 1,873,808 bytes, SHA-256
`9643f67a61301fc5994ae11544fa737fd4ac8bbf822032f744db23cc265117b3`.

## Verified application export from a local catalog

On 15 December a local .433 beta bundle was selected against the
saved Board 1 .336 preflight, including the board ID and independently
measured digest. The selected 1,873,600 bytes matched the [S3 build](#founder-433-memory-pressure).
Default stable selection returned an error without creating a file.
A second export to the same destination failed and preserved its hash.
No controller was contacted and no catalog workflow was dispatched.

The package suite ran 65 cases on Windows. 64 passed, with one
filesystem symlink case skipped for privileges. The tests covered a
signed ZIP with and without its trusted key, both catalog formats,
mismatched pins and installed evidence, missing embedded version,
staged digest mismatch and pre-existing output. A simulated source
replacement after image verification left the exported bytes identical
to those verified. The manual workflow now includes a byte comparison.
Its hosted run and production signer provisioning remain separate.

## Founder 433 memory pressure

The .432 fixture failed to recover either HTTP input slot after a
transient shortage. With .433 the simulated clock crossed rollover and
1,000 loop passes made no allocation retry before five seconds. The
first retry restored one full input frame. The next added a header-only
frame while preserving a partially received command. Denial of a 16 KiB
POST body on the second receiver returned 503 without an NVS change.
The original command succeeded only when its final byte arrived.
Healthy slots required no more allocation attempts.

One request header object occupies 5,072 bytes on the host, with a
compile-time upper bound of 5 KiB. The full host frame uses 21,457
bytes including the body and terminator. This excludes socket and
allocator overhead. The S3 application used 134,148 bytes of static
RAM and contained 1,873,600 application bytes, SHA-256
`f78b34ee5603eff4c39ec51e188e484e72e52bf8c0333631a7e70d11ebbf30e2`.

With a simulated largest free PSRAM block of 256 KiB, live history,
daily buckets and sample ages survived failed weekly and monthly
allocations. At explicit history initialization with 320 KiB and then
600 KiB, each missing tier became available in turn. Existing buffers
were reused. Only HTTP slots retry automatically.

The [full inventory fixture](#combined-sensor-and-equipment-capacity-on-founder-427)
ran with four allocated history objects and both HTTP slots. One
unfinished POST overlapped 32 status requests. Alternating simulated
64 KiB and 128 KiB contiguous String limits produced 16 complete 503
errors and 16 complete recoveries with no further explicit PSRAM
allocations or stored changes. Peak status was 87,137 bytes with
43,935 bytes spare. Signals used 35,759 of 49,152 bytes. Both checks
require at least 20% headroom in those **host response budgets**.
They measure serialized lengths. They do not imply an S3 heap reserve.

The full controller suite also covered the 32-node history recipe
over 120 captures with allocation failure and recovery. The portable
profile fixture returned 48 candidates for one role and rejected
oversize bindings and import responses without a partial draft.
Confirm real stack and heap low-water marks, fragmentation over time,
concurrent Wi-Fi costs and the maximum installed layout on hardware.

## Founder 432 OTA hostname readback

The original hostname fixture failed when a commit returned an error
after the new bytes became visible. On .432 an unconfirmed commit, an
unreadable length, a failed read, a truncated record, a changed byte
and a return to the old record all report an uncertain saved prefix.
The active OTA name and Wi-Fi readiness remain intact. A rejected
write with unchanged old data keeps the old confirmed prefix. Explicit
repair rewrites once. A subsequent identical save adds no write.
A simulated reboot accepted a complete record after a lost acknowledgement.

The shared and Founder native suites passed. The diagnostic browser
suite preserved a new draft and showed the existing advertised name
after a simulated failed save. Only a second explicit click retried.
The final .432 S3 image contained 1,873,584 bytes, SHA-256
`02b6df244a9ec9f3d1b82fa41e6155aefbc80908e03301e4f73caa7c03a5fd34`.
A real power interruption and mDNS checks still require bench evidence.

## Commissioning through the Founder HTTP receiver

On .431 the app fixture links the production Wi-Fi route registration,
setup page, form and request authorization. The normal network and AP
use different simulated local addresses. A station form delivered one
byte at a time preserved UTF-8, spaces, escaped punctuation and the
password. A second submission without its key failed. The receiver
rejected a query, a duplicate decoded SSID and a decoded null. No
password or setup key was returned. The AP required the setup request
header even with a valid station key. Both scan methods, an open
network, direct commissioning and exact AP authority passed. A stalled
setup-page write expired in 250 simulated milliseconds. The next
request succeeded.

The setup interface rejected all 16 operational GET and eight POST
handlers before dispatch. The integrated API error test distinguishes
a setup-interface denial (403) from an active Wi-Fi trial on the
station (400). The complete controller suite, 25 lifecycle scenarios
and 23 Wi-Fi scenarios passed. The app fixture substitutes the radio
coordinator. The separate Wi-Fi tests exercise that coordinator against
a fake radio. Real browser-to-S3 commissioning still needs both networks.

## Founder 431 overload tests

The Wire fixture held a root probe and a channel 3 probe inside the
driver for its configured 40 ms timeout. In each transaction the
production digital timer callback stopped three simulated pulses at
1, 20 and 40 ms. Both probes reported failure, the mux returned to zero
and the next direct RTC probe succeeded. The simulated callback ran
once per millisecond. This does not measure hardware interrupt latency.

A slow Pause occupied one HTTP receiver. Another client requested
release 100 ms before the end of each of the seven supervised port
tests, then stalled while reading the rejection. Each reply timed out
after 250 ms. With .430 the two analog and two fan tests were still
active 150 ms after expiry until the next cooperative check. With .431
all seven stopped on the simulated deadline during the reply. No
release changed storage. Digital expiry used the timer. The test
links the analog driver and substitutes the fan interface. The separate
fan fixture exercises both production fan channels and stall handling.

The MQTT fixture records main-loop service calls at every retry from
75 to 100 ms across clock rollover. Writes outside the service pass
made no driver calls. The existing delayed DNS, broker connection and
snapshot scenarios cover three further timer cutoffs. See the
[overload behavior](architecture.md#founder-overload-behavior) for
the distinction between interrupt and cooperative operation.

The full .431 controller suite and the S3 build passed. Static RAM was
134,140 bytes. The application contained 1,873,376 bytes, SHA-256
`964cb9aee39427698383a02a770a77ebaa055a27d811cbbf124c994d60d8444b`.
Measure cutoff, jitter and bus recovery on physical hardware separately.

## Overlapping HTTP commands on Founder 430

Before the fix, withholding the final byte of an HTTP release,
completing Stop all on a second socket and then delivering the byte
produced HTTP 200 and cleared Pause. The .430 controller suite now
gets HTTP 400 with `CONTROL_CHANGED` after Stop all or repeated Pause.
The stored state is identical to the snapshot after the stop. A fresh
release with the same command ID succeeds. An earlier Stop still pauses
the controller if its last byte arrives after that release.

A local Pause invalidated a pending plan start without saving equipment.
A pump request begun before release consumed no event and wrote no high
level. The complete fresh request started once. An MQTT Stop followed
by release invalidated older switched, analog, fan and test demands.
A fresh demand still worked in each case. Zero and stop requests passed.

The shared lifecycle and Wi-Fi suites and the full controller suite
passed. The S3 application reported .430, 1,873,328 bytes, SHA-256
`3ee59179d2bbd9e690f68302bbd2daad4ca8f98646975421ca4e71ea4381975c`.
These were simulated requests. Real interface timing is still open.

## Founder 429 HTTP receive diagnostics

The .429 simulated receivers reported six complete requests, three
framing rejections, two partial timeouts, one idle connection, one
partial disconnect and one socket error. Both memory configurations
reached two concurrent receivers and returned to zero. The peak
connection lifetime was 5,000 simulated milliseconds. No simulated
clock time elapsed in the receive step. Measure actual execution time
and socket behavior separately on the S3.

The controller suite, 13 browser suites, 173 recorder tests and five
route checks passed locally. Malformed fields disappeared from the
System view and download. An extra credential field never entered the
download. Counter changes require a single boot and usable observations.

The [Linux host build for .428](https://github.com/grovahome/grova-cube-firmware/actions/runs/49607536942/job/152767514891)
exposed a missing direct initializer-list include. With the include,
all 437 split points passed again locally. The S3 rebuild used 134,124
bytes of static RAM. The 1,872,688-byte application reported .429,
SHA-256 `57a6a4f684c36f87841fbdf489c1587438c9c53b436aab729b6a26ce68f86b6f`.

## Bounded Founder HTTP input

On 15 December the .428 host suites passed. The parser checked 437
split points across a history URL, a JSON command and a Wi-Fi form.
The tests covered header, argument and body limits, truncated requests,
invalid encoding, repeated headers and unsupported framing.

The two simulated sockets passed both with fixed external buffers and
with external allocation denied. A paused input transfer did not block
a second status response. Each pass attempted at most one 1,024-byte
receive without advancing the simulated clock. A 100 ms pulse ended on
its timer tick. A late final command byte after five seconds produced
no write. Slow and idle clients expired across millisecond rollover.
Both a disconnect and a socket error discarded a partial command.
A fresh same-origin 16 KiB command succeeded. A following GET had no
stale body or origin. The five API route checks passed.

PlatformIO reported 134,076 bytes static RAM, up 1,664 from .427.
The verified S3 application contained 1,870,304 bytes, SHA-256
`7655836ab886dd9ec222d06eb2855cb13e6cbc68bef3c2c9b83b2b78a6b072a6`.
The host substitutes sockets and the WebServer dispatch layer.
Verify station and direct AP setup, simultaneous browser requests,
S3 heap, input latency and electrical cutoff on a separate bench run.

## History poll during a controller change

The [PR run on b767bbc](https://github.com/grovahome/grova-cube-firmware/actions/runs/49601500817/job/152745774830)
compiled the firmware but failed in the history browser suite. Lux-hours
were present without the expected calibrated photon dose. Holding a
poll from the previous simulated controller across the identity change
reproduced the same assertion locally. A second refresh while that
request is active returns false.

The fixture now holds that response deliberately, verifies the busy
result, starts a fresh poll once idle and checks connection, controller
ID and equipment revision before reading the calendar. Four consecutive
Edge runs passed. The other controller has no calibration. The original
controller still must show 2,160 lx·h and 0.1944 mol/m² for the same
source, without a photon estimate for the under-covered comparison day.
No firmware or conversion formula changed for this regression.

## Founder 427 offline checkpoint

On 15 December all three PlatformIO builds passed. The native shared
and Founder suites passed, including the three commissioned-pair fault
cases. All 13 browser suites passed with Edge, including two concurrent
contexts. Windows Python discovery ran 477 tests with 476 passes and one
skip because the account lacked symbolic-link privileges. The 172 soak
tests are included in that total.

The clean checkout at `55016b0` packaged and independently verified
the [Founder .427 application](#rule-evaluation-time-on-founder-427).
The first-flash image was 1,931,664 bytes with SHA-256
`56063a51e73906ef15027de4ac1f99262493b105bd9f1d994e25fbbdc787bb31`.
The local unsigned Beta ZIP selected the same application digest as
an upgrade from Board 1's .336 SDK-only receipt. The default Stable
selection rejected the Beta-only ZIP. These checks involved no
publication, upload, reset or change to a controller.

## Combined sensor and equipment capacity on Founder .427

The controller host runner seeded all eight candidate addresses on
each of eight mux channels in an isolated copy of the production device
cache. There were no root devices masking a downstream address. The
production serializer returned 28,891 bytes for the inventory member.
Both HTTP responses contained the same 64 devices and 136 valid
readings aged 1,234 ms. No physical sensor or bus was used.

The fixture combined five auxiliary devices and two fan ports, 42 rules,
13 curves, 12,254 stored equipment bytes, a full event log, eight named
virtual sensors and four external inputs. Status used 86,757 bytes and
Signals used 35,759 bytes. One byte less than the required append budget
for Signals returned 503. The next GET matched the original snapshot.
Compact MQTT status used 4,647 bytes and virtual telemetry 6,119 bytes.
Actual heap and stack reserves, fragmentation over time and network
latency require separate measurements on the S3.

## Portable profile descriptors on Founder .427

On 15 December the host validator and the two Founder preview routes
matched their respective expected outcomes for 123 shared inputs. Ten
new schema 2 cases combine an exact importer version, three widget
choices, two zones, separate temperature rules and all 16 phases.
Minimum durations span zero to 31,622,400 seconds.

The simulated fans offered two variable slots. A required switch had
no candidate and the import rejected the fan binding. An unassigned
required sensor or device blocked the draft until both zones were
bound. The two-slot draft kept separate targets and sources, excluded
phases, zones and layout from equipment storage and disabled plan start.
Adding a script field independently to a phase, zone, view, rule,
device or sensor failed validation and both preview routes. The
harness checked Pause, outputs, revision and unchanged storage.
Physical capability matching and automatic phase execution are separate.

## Preflight checks before release selection

On 15 December the selector accepted ten contradictory preflight receipts
in each catalog format. The manifest and bundle paths now share the
update verifier's preflight checks. Both reject failed health or storage
checks, nonzero or incomplete analog setpoints, contradictory failure
counts, invalid slots and mixed or incomplete acceptance evidence.
A later-boot SDK-only receipt records its slot and checked fields without
adding an application acceptance claim. Older receipts without these
optional checks retain their original scope. No transfer is involved.

## Cycle summary integrity

All ten local journal CLI tests passed on 15 December. Two separate
cycles with different titles, controller IDs, dates, phases, private
notes, event IDs and attachment references produced identical shared
JSON for equal durations and counts. Observations at both endpoints
were included. Seven malformed SQLite states, including a missing
cycle, reversed dates, fractional seconds and out-of-cycle observations,
failed without emitting a private or shared summary. Existing open,
closed, empty and concurrent retry tests passed. A pilot user still
needs to review a real cycle and inspect the proposed sharing output.

## Coverage at each live history window

On 15 December the .427 native history tests passed 54 linear series
across 1, 5, 15, 30 and 60 minutes. Each case crossed the uptime wrap
and a one-hour wall-clock correction. Each duration lost zero through
one more than the permitted number of consecutive samples. Below 80%
all distribution and trend fields were unavailable. At sufficient
coverage the retained endpoints gave the expected change and rate.
The two-point window had no regression slope. Full windows matched
the reference median, mean and population deviation.

The dwell calculation excluded intervals on both sides of a gap.
At 60 minutes, 120 retained points covered 119 intervals. The test
also checked partial crossings of both bounds. Sustained allocation
and fragmentation in physical PSRAM still require an S3 run.

## Dashboard downloads during a timed pulse

On 15 December the .427 controller host suite passed the
`--dashboard-cutoff` case. A stalled identity transfer and a gzip
transfer occupied both slots. The third client received 503 and
Retry-After 1 for the page, then stalled during a status reply.
The fixture delivered timer ticks during the 250 ms send budget.
The simulated OUT5_1 pin was high before 100 ms and low at 100 ms,
with one recorded expiry and no further HIGH writes.

The gzip client received its full advertised body. Each tested page
step attempted one send without advancing the simulated millisecond
clock. The stalled page expired at five seconds and a fresh status
reported both slots free, one busy response, one page timeout, one
completed transfer and one failed status send. The tracked external
allocation count returned to baseline. The 13 browser suites separately
covered deferred rendering, reconnects and concurrent page delivery.
Real S3 heap fragmentation, input parsing time, jitter and pin timing
under concurrent loads remain bench measurements.

## Rule evaluation time on Founder 427

The controller host suite passed the multi-rule decisions, manual
override, conflict, timer catch-up and consumed-slot regressions on
15 December 2026. All 13 browser suites passed with the .427 HTML.
At 390 px a two-rule fan showed 100% last demand and 60% drive under
local override. The winner label disappeared during override and
returned after release. Age 1,500 ms and tick 4,294,967,290 rendered
independently across rollover. Zero, missing tick and unevaluated state
were distinct. The next-action checks covered Pause, today and two
calendar days ahead. Two browser contexts loaded the generated page.

The S3 build passed. The verified .427 image was 1,866,128 bytes,
SHA-256 `e99691414ec6f0eea2c103f3fea19358ed0e8ea34d05f80bbda20c1a8ae594a2`.
Physical acceptance still requires correlating a transition, override
and release with measured output and the corresponding status events.

## Repeated clock times in history patterns

On 15 December 2026 the offline journal comparison incorrectly attributed
a single observation to a possible opening or watering when the clock
repeated the observation time without a second matching pattern.
The analyzer now splits the time series at missing clock readings or
discontinuities relative to monotonic uptime. A single observation needs
one matching clock span and one candidate window to expose its timestamp.
The pattern remains a hypothesis in every case.

All 13 history pattern tests passed. Both detectors retained the
unambiguous match outside the overlap and withheld the ambiguous time
inside it. The new cases cross the uptime wrap and keep journal text
private. Real opening, light and watering observations are still needed.

## MQTT stalls and timed output cutoffs

On 15 December 2026 both host suites passed on Founder .426. The
`stalled-cutoff` network scenario links the production timed digital
driver with the production MQTT loop. DNS remained unresolved for
31,000 simulated 1 ms passes across millis wrap. A single pending
connection worker then waited another 31,000 passes. No telemetry was
queued for replay. The first publish after availability used the latest
status. During a blocked snapshot, one socket attempt per pass stopped
at 1,000 ms, with one write failure and a closed transport.

Each phase armed one 125 ms pulse. All three simulated GPIO transitions
to low occurred at their scheduled tick and no tested service call
advanced the fake clock through a delay. This checks software progress
and timer state when the test delivers the callback every millisecond.
The existing [TLS checks](#founder-320-private-ca-tls-acceptance)
cover real loopback certificates. Measure ISR lag, loop latency and
heap on the S3 under broker loss and actual TLS backpressure separately.

## Founder 426 Wi-Fi request origins

On 15 December 2026 a simulated station request with the correct setup key
and a foreign Origin failed the new rejection test on .425. On .426 the
shared check rejected all 21 cases with HTTP 403, REQUEST_ORIGIN and
no-store. The fixture tested a foreign origin with same-origin metadata,
cross-site metadata with the matching origin and cross-site metadata alone.
It covered credential submission and both scan methods on station and AP,
plus AP commissioning. No trial or direct mode started and simulated NVS
remained unchanged. Matching origins with host case and port 80 differences
still passed the separate authorization checks.

Both host suites passed, including 25 lifecycle and 23 Wi-Fi scenarios
and the eight operational JSON routes. The S3 build passed and the image
verifier read .426 and application SHA-256
`4bb3141b7b85396cd24d4061c5261c70a8c1f6d42bec07153bfb8cb86f7ad476`.
Real provisioning and network load remain separate bench checks.

## Unconfirmed clock settings on Founder 425

Both targeted clock cases on .424 reported ready after the storage call
failed despite bytes matching the new setting. On .425 small fixed
records and variable-length settings use the same readback decision.
The firmware retains the bounded stack buffer for the clock records.
A clean reload selects the saved timezone or disabled RTC. A rejected
write with unchanged, different bytes still leaves the valid timezone
usable.

The focused tests, controller suite, 25 lifecycle tests, 23 Wi-Fi
scenarios and Wi-Fi HTTP tests passed. These are simulated commit
outcomes. The S3 image was built and packaged without installation.

Local S3 image and verified package (1,865,424 application bytes,
SHA-256 `67ae778c6728ff4f545948ace4499e067081b57a1f4ff3059b097d723e531ff4`).
Hardware interruption and output timing remain untested.

## Unconfirmed backup writes on Founder 424

On .423 a failed commit acknowledgement with visible new bytes left
the old assignment eligible for release. The same issue was reproduced
for equipment and virtual sensors. Founder .424 also handles an unreadable
payload of the requested size or unknown length on an existing key.

The restore fixture now exercises six faults per scope. The three new
faults leave revision two in simulated storage and block immediate Run.
Fresh processes observe the new revision and no positive fan demand
until explicit release. All twelve scenarios, the full controller suite,
25 lifecycle tests, 23 Wi-Fi cases and Wi-Fi HTTP tests passed.
The host models visible bytes after a commit error. It does not establish
actual flash durability.

Local S3 image and verified package (1,865,088 application bytes,
SHA-256 `aefe60fce6baa87e926c5af9f3e6142a69cf066293cf230b2d20cae423bb7553`).
Hardware interruption and output timing remain untested.

## Unconfirmed final release on Founder 423

The host Preferences fixture can now return failure after making a
write visible. This models uncertain persistence and does not establish
how physical flash behaves. On .422, an unconfirmed final Rest release
left both gates open. The following 08:01 boot issued a pump HIGH.

Focused tests now fail the acknowledgement on either record. The next
boot stays paused without even a transient light or pump HIGH until a
fresh release. The existing rejected-write case still preserves the
intent if the Rest byte verifiably remains paused. The controller suite,
25 lifecycle cases, 23 Wi-Fi cases and Wi-Fi HTTP tests passed.

Local S3 image and verified package (1,865,184 application bytes,
SHA-256 `6e16e2840c784f46b913b91e380d892a03e113e5d86e75fff8aa74358f733129`).
Hardware interruption and output timing remain untested.

## Two missed release lookups on Founder 422

With both release records missed once, .421 resumed a pump on the next
normal boot after either a brownout or a repair matching the released
equipment. On .422 each conflicting lookup is reported as invalid.
A record found on recheck can be validated for mandatory revocation.
It cannot authorize automatic Run. Unguarded repair is rejected without
a write. Paused repair and the brownout scenario each stay off through
the following 08:01 slot until explicit release.

The focused cold starts, controller suite, 25 lifecycle cases, 23 Wi-Fi
cases and Wi-Fi HTTP tests passed. Complete storage loss and the loss
of both Pause writes remain outside this guarantee.

Local S3 image and verified package (1,865,168 application bytes,
SHA-256 `075ca82be17caa51899bd8a9131db4a343485296b0bde50583885f5f5a47a7b1`).
Hardware interruption and output timing remain untested.

## Shared layout and OLED lookup consistency on Founder 421

On .420 the dashboard host accepted revision zero after a missed lookup
of a revision-one layout. An OLED fixture loaded a stale panel setting
despite a newer checked record. Founder .421 rejects the stale request
without a write, returns HTTP 503 for an uncertain read, and reports
revision one after recovery. The OLED uses its default geometry during
the fault and reads the checked value on a clean start. The focused
fixtures and controller suite passed. The HTTP timing counters include
both the lookup failure and the independently malformed layout.

Local S3 image and verified package (1,865,136 application bytes,
SHA-256 `01f5d748ea42e404905a566d536baf7387a81de120fe851011ae5156fb62abeb`).
Hardware interruption and output timing remain untested.

## Unavailable configuration exports on Founder 420

Both .419 exports reported success after a missed lookup despite a
saved fan rule bound to a virtual sensor. The .420 fixture independently
hides the equipment or sensor key, checks that the affected backup fails
and verifies both stored records remain unchanged. The fan receives no
positive demand through a clean reboot until explicit release.

Two additional host faults previously reported default climate targets
or automatic source selection as verified. Each optional check now fails
independently and the original 24 degree target or fixed sources return
on clean reload. The focused tests and controller suite passed.

Local S3 image and verified package (1,865,104 application bytes,
SHA-256 `c2bab20293e464971003ba991a25b63c91c43c85424e12ea3f8f18a60e9c4d67`).
Hardware interruption and output timing remain untested.

## MQTT settings after missed lookups on Founder 419

The host previously reported healthy settings when a one-shot lookup
missed the MQTT broker or four saved inputs. Conflicting probes now
report unhealthy MQTT settings. The input case also clears inputs_ok,
so an empty runtime bank cannot stand in for a verified saved list.
The four original bindings and both broker formats recovered on clean
reload. The focused network fixture and full controller suite passed
using mocked transport. No broker or board connection was made.

Local S3 image and verified package (1,865,024 application bytes,
SHA-256 `f06eed95be985366ab7ccf925afce72922f47b8768f4e1887bd8bd15d18ddacd`).
Hardware interruption and output timing remain untested.

## Stored clock and network selections on Founder 418

A missed RTC lookup previously enabled the calendar despite a saved
opt-out. A missed timezone lookup marked the default zone valid. The
clock fixture checks both policy formats, including an older opt-in
under a disabled checked policy, and a nondefault timezone. Each
conflict blocks readiness, preserves the record and recovers on reload.

Separate Wi-Fi fixtures exposed a falsely valid default hostname and
fallback to a compiled network on a missed credentials lookup or failed
namespace open. Setup now remains required for the latter two cases.
The original network is selected on clean reload. Confirmed absence
retains legacy fallback. The focused tests, 25 lifecycle and 23 Wi-Fi
scenarios, Wi-Fi HTTP tests and full controller suite passed.

Local S3 image and verified package (1,865,040 application bytes,
SHA-256 `f23bbd0a2102abb3337595640f2dd36dd4791554b6d7b8d529283392bb80a490`).
Hardware interruption and output timing remain untested.

## Factory initialization after inconsistent lookups on Founder 417

On .416 the fan and Wi-Fi fixtures both attempted factory writes after
a single missed key lookup. The shared check from the pump journals now
distinguishes a confirmed absence from conflicting results. The affected
settings stay unavailable without writes. The unaffected fan remains
ready and the simulated station keeps its original saved network.

A clean reload recovered the 23 percent fan setting and the exact setup
key. Both focused tests, 25 lifecycle and 21 Wi-Fi scenarios, Wi-Fi HTTP
checks and the full controller suite passed.

Local S3 image and verified package (1,864,880 application bytes,
SHA-256 `212f46c9baeb96a249e65f66c8dd063d385b82601f35c910b1eb534424b136ca`).
Hardware interruption and output timing remain untested.

## Reactivating a pump budget on Founder 416

The host consumed 600 ms and 400 ms on one port, removed the cap and
rebooted. With one missed budget lookup, .415 accepted a new 1 ms pulse
on the same UTC day after restoring the 1,000 ms limit. On .416 the
first save is blocked. Paused repair re-reads the original record and
the saved limit takes effect without modifying those bytes. Both the
intact and repaired cases show zero remaining time and no pump HIGH.
Focused cases and the controller suite passed.

Local S3 image and verified package (1,864,816 application bytes,
SHA-256 `2acebbdbcd3bca8aca9ceab7b685593060b9ce35937732ec8c2ce748ac22493c`).
The host fixtures do not establish physical output timing or water delivery.

## Pump journal presence checks on Founder 415

On .414 a one-shot negative key lookup replayed the scheduled 08:00
pulse from a STARTED snapshot. The manual event fixture accepted the
previously used alpha ID. On .415 a conflicting second lookup blocks
release and leaves the journal bytes intact. Both targeted cold starts
and the full controller suite passed. Two negative lookups remain
indistinguishable from a genuinely unused journal.

Local S3 image and verified package (1,864,864 application bytes,
SHA-256 `f65a7ad9df465844833ce71f7dc03ec35ddfa9e24d1824c2ea3e52e425e78d00`).
The host fixtures do not establish physical output timing or water delivery.

## Missing half of a release on Founder 414

The host can now simulate a single false negative from Preferences::isKey.
On .413 a missed Rest or operation lookup followed by repair of a truncated
assignment recreated the released fingerprint. Both fresh processes
issued a pump HIGH. On .414 each unguarded repair is rejected without a
write. A saved Pause or a guarded paused save permits repair and the next
boot stays off until explicit release. A separate missed Rest lookup at
brownout revokes the Run record before another normal boot.

The targeted cases, full controller suite, 25 lifecycle and 20 Wi-Fi
scenarios and Wi-Fi HTTP tests passed. A factory blank retains its initial
setup path. These cases assume at least one release record remains visible.

Local S3 image and verified package (1,864,736 application bytes,
SHA-256 `42971ba4b28d82bcc581164fd783044a6f731c91975b7904e9b325d722263030`).
Hardware interruption and output timing remain untested.

## Fan policy repair during pending release on Founder 413

With a pending Run and temporarily unreadable FAN2 settings, .412
skipped intent revocation after a failed Rest write. A fresh process
with readable fan settings issued a pump HIGH in the 08:01 slot.
The targeted restart now fails each Pause write separately and checks
a successful repair. The failed writes leave the policy unchanged
and report pause_save_failed. In all three cases light and pump stay
off through reboot until explicit release.

The repair writes both Pause records without trying to persist ordinary
fan modes through a failed channel. The controller suite passed.

Local S3 image and verified package (1,864,640 application bytes,
SHA-256 `6d13c97846a03cfac6b9a350c0cb84a672352f54553fc70eeba0af161f45b0cf`).
Hardware interruption and output timing remain untested.

## Interrupted equipment and sensor restores

Starting from a running fan bound to a named sensor, the host restored
equipment and virtual sensor exports separately. Rejecting either Pause
write kept the target unchanged at revision 1. Failing readback after
the target write left revision 2 on disk. Both Pause records preceded
each target write and the command reported failure.

All six snapshots booted with zero positive fan commands. Explicit
release restored demand above 60 percent. The focused scenarios and
controller suite passed on .412 without another firmware change.
Physical flash and fan behavior remain untested.

## Named sensor edits during Pause repair on Founder 412

The browser previously offered the save button during a failed Pause even
though the controller would reject the change. The automation fixture
now checks a failed save, invalid application settings and an invalid
Rest check separately. Save and remove stay disabled, form submission
sends no command and the name survives status recovery. The normal rename
then succeeds. The targeted browser test, controller suite and all 13
browser suites passed. Two local browser contexts loaded the compiled
dashboard (106,512 encoded bytes and 386,285 decoded bytes each).

Local S3 image and verified package (1,864,624 application bytes,
SHA-256 `da755ec4d04cb05fd3ff5da6680abd33bbb0415ec576df96b039072cef6c85a7`).
Hardware interruption and output timing remain untested.

## Remapped pump restart and daily limit

The .411 host fixture exhausted 1,000 ms on OUT5_1, swapped the logical
pump and light slots and set a fresh pump occurrence for 08:04. The
prior release paired with the new mapping kept both simulated pins low
and reported a resume error. The saved Pause control required release
without an error. A matching Run started the light automatically.

After release all three cases reported PUMP_DAILY_LIMIT with identical
budget bytes and no pump HIGH. The following UTC day allowed a 500 ms
pulse. The focused cases and controller suite passed without a firmware
change. This does not qualify physical timing or water delivery.

## Bounded configuration receipts

The configuration preview previously reached a mocked target with an
oversized capture. Update verification accepted oversized postflight
evidence. Both readers now stop after at most 16,385 bytes. The focused
tests accept 16 KiB including a UTF-8 BOM and reject one more byte.
On rejection the preview makes no request and update verification emits
no success report. All 77 check_ota and soak_update tests passed using
synthetic data. No hardware was involved.

## Consistent storage evidence for OTA

The health check previously accepted settings_ok=true with a false equipment,
clock, fan or Wi-Fi check. Synthetic status samples now reject each conflict
before and after an export. Saved preflight and postflight evidence rejects
false, numeric, null and text values when reporting successful health.
Legacy receipts may omit these fields. Optional settings and Pause-only
checks retain their previous scope.

The focused regressions passed. Across check_ota, soak_update, analog_worksheet
and package_firmware, 142 tests passed and one was skipped on Windows.
These tests used synthetic data and did not assess a board run.

## Pause after baseline readback failure on Founder 411

A host plan saved without time acquired its baseline at 08:00. The write
landed, but readback failed and the Rest write was rejected. A snapshot
taken before the next control pass on .410 resumed a pump at 08:01.
On .411 the app invokes the two-record Pause path before returning.

The focused fixture independently failed the Rest and operation writes.
In each case the other Pause record survived and the app reported a
failed save. On a fresh process in the active window neither light nor
pump received a HIGH until explicit release. The full controller suite
passed. Loss of both writes can still leave the prior release intact.

Local S3 image and verified package (1,864,144 application bytes,
SHA-256 `696e20f14a582acbe04f2404eeb58ceaad1a5ddb97618821150ee88467089724`).
Hardware interruption and output timing remain untested.

## Sensor cooldown chronology on Founder 410

A fresh host process booted without time from a real simulated STARTED
snapshot. Moving recordedAt back one second and recomputing the checksum
caused .409 to issue HIGH after 59 seconds of a 60-second sensor cooldown.
On .410 the damaged record remains unchanged, Pause holds and release
fails. With the original snapshot and no daily cap, demand stays off at
59 seconds and starts a 500 ms pulse at 60 seconds. The targeted restart
and full controller suite passed.

Local S3 image and verified package (1,864,112 application bytes,
SHA-256 `5f272071d0cd84d08c5abff045d1ef6b86b2cc0576d26fa2a63674e8e4dda128`).
The host fixtures do not establish physical output timing or water delivery.

## Timed plan baseline on Founder 409

On .408 a zero since_token let a pump plan saved at 08:10 issue a HIGH
at 08:11 for its 08:02 occurrence. The host fixture uses a 30-minute
catch-up window. Founder .409 rejects zero and impossible dates on load.
Both cases stay paused through local repair and a fresh process until
explicit release. The intact control retains its original start boundary
and scheduled lighting. The waiting-for-time sentinel remains supported.

Local S3 image and verified package (1,864,112 application bytes,
SHA-256 `c2d4455e6fc0b5cb6b19c95bbc3f43e54198e3736a8ef0cf30bc048d04889751`).
The host fixtures do not establish physical output timing or water delivery.

## Mandatory Pause with unreadable Rest on Founder 408

A simulated brownout on .407 with a blocked Rest read left a Run
that resumed in the next process. Founder .408 revoked the independent
operation record without overwriting the unreadable Rest byte. The
fresh-process checks covered brownout, watchdog with unavailable Rest
storage and pending OTA with a failed read. There was no OTA confirmation
or simulated HIGH on the blocked boot. A following normal boot remained
paused through the due slot until explicit release. The full controller
suite passed. If both stores reject writes, durability is still unknown.

Local S3 image and verified package (1,864,096 application bytes,
SHA-256 `57a6552a4e42a86926361f30fcbba776968fb0c130db8c5de7f107ddcc5c34d5`).
Hardware interruption and output timing remain untested.

## Lost equipment acknowledgement at a due slot

The .407 fixture started a scheduled light and pump and submitted a
paused revision change through the control route. Both simulated pins
were LOW at every write and every attempted send. Blocking the socket
for 250 ms lost the HTTP acknowledgement. Retrying revision 1 returned
400 without changing storage or introducing another HIGH. The snapshot
taken before the retry loaded revision 2 in a fresh process and stayed
off until explicit release. The focused test and full controller suite
passed without a firmware change.

## Configuration preview target identity

A valid ZIP structure with a zero ELF fingerprint used to reach the
mock target. Verification now stops before the first request. With
board ID, boot session and revisions held constant, the preview also
rejected seven previously accepted changes or invalid values involving
silicon, slot, build environment, version and ELF. The unchanged control
still passed. Only target readings are compared to each other, allowing
older archives. All 60 cases in check_ota_test.py passed.

## Pump journal slot consistency on Founder 407

A .406 host restart issued a simulated HIGH when a checksummed entry
claimed an unused slot with zero tokens but retained the previous
command. On .407 that entry, a slot with only a timestamp left and a
legacy marker with command details were rejected without a HIGH or
journal replacement. The existing schema 1 control was also reloaded
after migration and remained consumed. The full controller suite passed.

Local S3 image and verified package (1,864,048 application bytes,
SHA-256 `5f78a35ba950ab7806dd8425938b4079b5bf26e3b6870b23a1ec6b4a2000ccf1`).
The host fixtures do not establish physical output timing or water delivery.

## Pause storage evidence from earlier firmware

A pre-.406 status can contain a failed Rest check even when the save
warning is false. Six synthetic payloads were previously accepted.
The shared verifier now rejects failed or nonboolean Pause and application
checks and malformed settings objects. Missing legacy fields remain
optional. Unrelated clock health is independent of this check.

Both sides of a simulated backup, saved capture and postflight evidence,
and ZIP and manifest selection were exercised. Of 141 OTA, update, package
and analog worksheet tests, 140 passed and one Windows symlink case was
skipped. This used synthetic evidence only.

## Pause retry for damaged Rest storage on Founder 406

On .405 an invalid persistent Rest byte blocked release but did not
raise the retry flag used by the dashboard. The host checked bytes
2 and 255, a wrong-length value and failed readback. The warning now
persists until Pause is saved successfully. The diagnostics browser
fixture exercised both application and Pause faults, each sending
exactly one Pause request and leaving the release dialog closed.
The controller suite and targeted browser test passed.

Local S3 image and verified package (1,864,000 application bytes,
SHA-256 `b21f6f3c9a65d5876342a5ff0309668a3ac5261174088991c2903d14f8b26a5e`).
Hardware interruption and output timing remain untested.

## Cancel pending resume on Founder 405

The browser fixture showed “Betrieb fortsetzen” while a Run was waiting
for time. The dashboard now offers “Alles pausieren”. The observed click
sent exactly one Pause command without opening the release dialog.
MQTT input restore, climate reset and hostname changes were disabled
until confirmation. The fixture then restored the reviewed inputs.

The full controller suite and all 13 offline browser suites passed.
Two browser contexts received the compiled dashboard (106,404 gzip bytes,
385,898 decoded). The local S3 build and verified package contained
1,863,968 application bytes, SHA-256
`43caa85ba8c93db48620b9d6aecbe93e43b40859aacdcdffa35fa5ec45246335`.

## Maintenance during automatic resume on Founder 404

On .403 the command fixture accepted both a climate target reset and
an OTA hostname change with a pending Run. Founder .404 rejected them
before writing targets or changing the simulated hostname. After
stop_all, both succeeded. The two monitored pins saw no HIGH before
explicit release, including the next boot. The controller suite passed.
The hostname adapter models the prefix in memory only.

Local S3 image and verified package (1,863,792 application bytes,
SHA-256 `cd13a869ddcfa3513fdd81e073fb299029da75bda48911e1a770958b8c16e517`).
Hardware interruption and output timing remain untested.

## Manual time during restart on Founder 403

On .402, setting manual time during WAIT_TIME triggered a simulated
HIGH on the next control pass. The fixture now exercises browser time
with and without an RTC write. A failed Pause prevents the simulated
RTC write. An invalid timestamp leaves the pending release untouched.
With valid time and a confirmed Pause both paths kept light and pump
off across a second boot until explicit release. The controller suite
also covered normal automatic clock recovery.

Local S3 image and verified package (1,863,776 application bytes,
SHA-256 `718817b75460523cfa0f72699e8c4e9c38989224a19ffbcdf0b98c55e52914a9`).
Hardware interruption and output timing remain untested.

## MQTT input restore on Founder 402

The .401 app accepted a local input restore during startup with a Run
still pending. The new fixture checks rejection before the simulated
network adapter changes a binding. After stop_all the same restore
succeeded once. At a due slot and after another restart, the light
and pump received no HIGH until explicit release. The adapter records
binding changes in RAM, so this restart checks release persistence only.
The full controller suite passed.

Local S3 image and verified package (1,863,664 application bytes,
SHA-256 `23c86fd63c8b9792a3ce8a1c3fd4d97b909f5715ddf0bdb7d3462e96dfaecd03`).
Hardware interruption and output timing remain untested.

## Named sensor reconstruction on Founder 401

With the named registry missing and the operation read blocked on .400,
recreating the same sensor restored the original bytes. The following
host process failed the fan Pause check. Founder .401 blocks the change
without a write on failed operation read, failed Rest read or unsuccessful
Pause persistence. After stop_all, restoring exactly the previous bytes
and booting again gave no positive fan command until explicit release.
The original intact sensor and changed-source tests also passed.

Local S3 image and verified package (1,863,664 application bytes,
SHA-256 `016d166a72d5a9ae7967a475cf8cb36ca1f56d70e0f0f8782ab12fa3fe949754`).
Hardware interruption and output timing remain untested.

## Unavailable ELF identity in saved evidence

A preflight with an all-zero ELF fingerprint previously succeeded, and
two matching zero fingerprints could support a pump cutoff observation.
Both now fail identity validation. An explicit zero expectation is rejected
before a status request. Older preflight status without the field remains
supported without an ELF match. The OTA, pump trace and analog worksheet
suites passed 60, 10 and 5 cases respectively.

## Partial pump reservations on Founder 400

After exhausting the 1,000 ms allowance, clearing the stored day and
recomputing the checksum let .399 accept a further 1 ms request.
Founder .400 rejected both a missing day and a missing duration on reload
with no new HIGH or storage change. The repair matrix covers either
field on all three switch ports, including a later valid day on another
port. Empty pairs remain valid. The full controller suite passed.

Local S3 image and verified package (1,863,584 application bytes,
SHA-256 `8e7fa9d02ab45f38213b108cd438eb24d1789fd5f7de2f5ce15d969459fd1e5a`).
The host fixtures do not establish physical output timing or water delivery.

## Sensor cooldown on Founder 399

With a valid checksum but a zero reservation timestamp, .398 issued a
simulated HIGH at 59 seconds of a 60-second cooldown. The test removes
only the timestamp from a real host reservation and restores the clock
after boot. Founder .399 preserved the bad journal, blocked release and
kept the output off. The intact control with the same delayed clock
stayed off at 59 seconds and permitted the 500 ms request at 60 seconds.

Local S3 image and verified package (1,863,552 application bytes,
SHA-256 `319b1346ab993bef5999986ff58b597415e742e602acb58df2b4ea9f3d26b62c`).
The host fixtures do not establish physical output timing or water delivery.

## Windows host directory cleanup

A completed Founder executable was briefly locked during cleanup on
Windows (error 5). The controller runner now shares the host runner's
bounded backoff. Three tests cover transient and wrapped locks, permanent
and unrelated failures and propagation of the original test error.
Both native suites completed on Windows with Zig. This is test infrastructure
only.

## Repair commands with unreadable gates on Founder 398

On .397 a failed operation read let a budget repair through. Resetting
an empty named sensor registry was also accepted with either release
read blocked. Both commands now reject the request with zero write
attempts after either transient fault. After stop_all saved Pause, the
budget repair and empty reset succeeded. Neither monitored port showed
a simulated HIGH during the due slot or another boot before release.

The full controller suite, local S3 build and package verification passed
(1,863,552 application bytes, SHA-256
`bec271b7eb66ba8750e87df60929fca0c85fef3419c9c126a60467975dfd06bf`).
Hardware interruption and electrical acceptance remain open.

## Pause during provisioning on Founder 397

On .396, an old Run in RAM overrode a Pause saved while the setup gate
was active. The app fixture models the persistent Pause made by Wi-Fi
setup, releases the setup gate at a due slot and reloads in a new process.
Neither monitored pin received a simulated HIGH before explicit release.
The ordinary temporary setup blocker still allowed the existing plan
to resume when no Pause was saved.

Controller tests, local S3 build and package verification passed
(1,863,536 application bytes, SHA-256
`3ee2f32c197754ff9e91a62c18c5ab5401ca67118a4596afc36392795828afec`).
The fixture does not measure radio handover or electrical behavior.

## RTC repair on Founder 396

On .395, restoring clock settings before the first control pass let an
old release run. The app fixture now models invalid clock storage with
a valid calendar. Both ordinary repair and a failed Pause write followed
by retry left light and pump at zero with no simulated HIGH, including
another process start. Explicit release then ran the light. The clock
fixture separately covers damaged RTC records and readback. A pending
plan waiting only for time still resumed in the controller suite.

The local S3 build and offline package check passed (1,863,536 application
bytes, SHA-256
`2d3ce9874e21a05e50a401461fcf7c49c0a476503fe6be9b78a8dab015ed6187`).
RTC retention and physical output timing still require bench acceptance.

## Analog worksheet Pause consistency

All twelve conflicting synthetic cases previously passed the endpoint
check. With zero duties and setpoints, either snapshot now rejects
an active or pending release or a failed Pause save, including numeric
zero in place of a boolean. Explicit false and omitted legacy fields
still work. The blank worksheet remains inconclusive. These tests do
not establish voltage or behavior between the two snapshots.

## Wi-Fi setup storage on Founder 395

The old host paths attempted to rewrite an unreadable setup key and
accepted an altered new key, a retained previous network and a missing
direct-mode record. The new fixtures confirm preservation and reload
of the original key, rejected setup writes on key failure, reconnection
to the original simulated network and HTTP 409 with Pause on the
unconfirmed direct-mode write. A confirmed retry succeeded. Readback
does not guarantee rollback when the storage contents are uncertain.

The host suite passed 25 lifecycle cases, 20 Wi-Fi setup cases and its HTTP
fixture. The full controller suite including Founder direct mode passed.
The local S3 build and offline package verification passed (1,863,424
application bytes, SHA-256
`0c756e37dc27aa4cac3143f96c75c67c186ae5782555efca5ef7cdc605873b75`).
No physical radio or real NVS was exercised.

## Fan policy readback on Founder 394

The .393 host fixture accepted a repair even when the storage adapter
acknowledged the full write and retained the damaged policy. Founder .394
compares all 268 bytes before applying the policy. A stale valid policy,
damaged repair and unreadable repair all failed on the host, leaving FAN2
ready. A confirmed retry restored readiness. The existing single-byte
mutations, legacy migration and full controller suite passed.

The local S3 build and offline package verification passed (1,863,360
application bytes, SHA-256
`57202e2f1ce47ff7321bf3dd49667359b57dab944dc0407b91886762a5569757`).
Power interruption and physical outputs remain untested.

## Pause evidence during release selection

The selector previously trusted the top-level Pause assertion despite
an explicit pending or active release or failed Pause save. Both catalog
formats now reject those receipts and the numeric value zero in place of
a boolean. Valid flags survive in the installed observation. The original
legacy fixture still omits them. Of 135 package, OTA and update tests,
134 passed and the Windows symbolic-link case skipped.

## JSON dispatch on all operational POST routes

The host fixture enumerated the operational POST handlers for origin,
media type and body length tests. All eight refused malformed lengths and
unsupported media types. Valid framing reached the normal JSON handlers.
The climate score and recipe routes accepted 2,048 and 8,192 bytes
respectively for parsing and refused one extra byte with 413 before
copying the request body. The full controller suite passed. These are
dispatch checks after the HTTP framework has received the request.

## Founder setup interface route coverage

The host walks the production route map with Wi-Fi setup registration
stubbed. The shared landing page is excluded. All 24 operational handlers
returned 403 with SETUP_INTERFACE and no-store even with local request
headers. There were no indexed request body reads, NVS write attempts
or output driver writes. The normal status and origin scenarios and five
HTTP route documentation tests passed. This fixture does not exercise
the physical access point or socket ingress.

## Manual pump journal consistency on Founder .393

The previous host build allowed a repeat after a gap, a shortened ID
with leftover bytes, a control character or a duplicated slot/event pair
displaced an earlier reservation. It also accepted an inconsistent next
write position. All five synthetic records had recalculated checksums.

Founder .393 preserved each damaged history, kept Pause and refused
release. A partially filled list and a wrapped list both rejected retained
IDs and accepted a new one. The same ID on two different slots remained
valid. These eight fresh-process tests and the full Founder suite passed.
The 16-entry format and its retention limit are unchanged.

The S3 application contained `founder-dev.20261215.393` and used 132,412
bytes of static RAM. Offline package verification matched its 1,863,216
bytes against SHA-256 `0ef39ce73c21615bcc5ef69c810822b0cfafc24fd97f96f2edd57047d66a204b`.
No physical output was measured.

## Equipment save poll order

The [PR workflow at 0f7101c](https://github.com/grovahome/grova-cube-firmware/actions/runs/49472010608)
failed in the browser test for a lost equipment acknowledgement. Triggering
the regular poll before observing the disabled button reproduced the
failure. The test now drains outstanding status work, checks the uncertain
save and calls the captured poll itself. The editor unlocks after status
confirms the change and the POST count stays at one.

All 13 mocked browser suites passed locally. The
[push](https://github.com/grovahome/grova-cube-firmware/actions/runs/49473384182)
and [PR](https://github.com/grovahome/grova-cube-firmware/actions/runs/49473392233)
runs at `d1eabe9` both passed. The production dashboard was unchanged.

## Scheduled pump journal consistency on Founder .392

The host saved a running 08:00 pump slot. With a recomputed checksum,
both a missing token and a nonexistent day 366 in 2025 allowed the same
slot to start again after the startup lock. The controller now verifies
calendar and run fields before accepting or migrating the journal.

Six cold starts covered a missing token, day 366 in 2025 or 2100,
an invalid legacy day, zero requested duration and a missing start time
in a STARTED record. All six kept Pause, refused release, preserved the
journal bytes and recorded zero HIGH writes to the simulated pump. Valid
legacy migration, matched release and the leap-year rollover passed.
The complete controller host suite passed.

The S3 application used 132,412 static RAM bytes and contained the
version `founder-dev.20261215.392`. The 1,863,072-byte application
(SHA-256 `e2ef27c19c0925e26ab2581cc61ee68733719c3df1866074891da6e9ff78328e`)
matched the offline package. No hardware was operated.

## Compressed status disconnect on the host

The simulated socket interrupted the first body write, accepted two bytes
including a zero byte on retry and then returned a zero write count.
The handler closed the connection after one simulated millisecond of retry
delay, recorded two of three body bytes and released its external memory.
The other status alias then delivered the complete binary fixture. The
full controller host suite passed. This test measures no network latency.

## MQTT status byte boundaries

The Founder status capacity cases with zero and thirteen curves passed
the same four limits for the MQTT payload and independently for simulated
String appends. One byte below the full length yielded the exact compact
summary. One byte below the compact length returned no payload and cleared
the compact flag. Each exact limit reproduced the corresponding complete
payload byte for byte after the failed attempt. These tests do not measure
on-device allocation peaks.

## Empty Founder silicon compatibility range

The standalone checker previously accepted a header with both revision
bounds at 65535 when no board revision was supplied. No observed revision
can match that interval. The checker now validates the lower bound even
without an observed revision. The 65534 boundary still passed with an open
upper bound. First-flash packages rejected the invalid interval in either
the bootloader or the application with consistent hashes.

The .391 application passed offline verification. Of 61 package and
selection tests, 60 passed. Windows skipped the symbolic-link case.

## Build and silicon in bench snapshot pairs

A changed chip revision or build environment previously left the pump
counter delta and analog status comparison available. The shared reader
now requires both snapshots to agree whenever either reports the field.
An integer chip revision of zero remains valid. Boolean, floating-point
and out-of-range readings are rejected. Legacy pairs can omit both fields.
All 15 offline tests passed with synthetic input. No electrical result
is inferred from these checks.

## Pause evidence in OTA receipts

The mocked status checker previously accepted all seven duties at zero
even with a pending restart or failed Pause save. It now checks each
available flag on both sides of an equipment export and retains the
reported fields. Twelve combinations of three flags and four invalid
values failed both at the first read and at the second. Losing the fields
during export also blocked the receipt. A legacy response with no such
fields remained usable without adding claims to the receipt.

The same twelve combinations were rejected separately in saved preflight
and postflight evidence. All 59 OTA and backup tests and all 15 update
tests passed using offline fixtures. No device was contacted.

## Recovery from invalid archive size limits

A format 4 archive with one retained measurement was reopened with a
negative, fractional, text or smaller-than-current size limit. Ingest,
prune, retention changes and backup refused all four cases, even when
the point was old enough to expire. The settings and point stayed intact
and no backup was published. A read-only export at the original observation
time matched the original JSON Lines. Restoring the 1,024 KiB limit allowed
backup and subsequent expiry. All 40 history and actuation tests passed
on the host.

## Pump reservations across cold starts

The controller host suite captured the NVS state after each reservation
and again after charging the daily budget, before the first simulated
pump HIGH. Six fresh processes loaded those snapshots. All passed.

| Path | After the first write | After the budget write |
| --- | --- | --- |
| Manual | Duplicate ID blocked, 0 ms reserved | Duplicate ID blocked, 600 ms reserved |
| Scheduled | Same slot blocked, 0 ms reserved | Same slot blocked, 500 ms reserved |
| Sensor | Demand blocked through 59 s, new pulse allowed at 60 s | Demand blocked through 59 s and by the 500 ms daily limit at 60 s |

A fresh manual ID and the next scheduled slot both worked and charged
the expected additional runtime. No firmware change was needed.
The GPIO counters are host observations only.

## Offline controller Python tests

From the project root, use a test environment with the CI dependencies
`jsonschema==4.25.1`, `paho-mqtt==2.1.0` and `cryptography[ssh]==50.0.0`.
Run the following command.

```sh
python tests/controller/run_offline_python.py -v
```

The runner discovers the controller Python suites, including local HTTP
fixtures. It skips Mosquitto setup and startup at the fixture boundary.
It still exercises the MQTT tests that use local data or mock clients.
The regular CI broker suite runs separately and is unchanged. Missing
packages produce an early error. The .388 Windows run passed 436 tests,
skipped five broker cases and lacked permission for one symlink case.

## Founder .389 offline checkpoint

The three PlatformIO targets `grova_core_v1`, `grova_founder_s3_bringup`
and `grova_founder_s3` built without upload. The Founder application
used 132,412 bytes of static RAM. The image verifier and first-flash
verifier agreed on the selected application in the separate build directory.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Founder .389 application | 1,862,848 | `33fea490352cb6a18ec3e60f6ebc0b541c733b3bd20e1f50fdbfd29f6fc39fb3` |
| Merged first-flash image | 1,928,384 | `6dceea1e264d65849b0d4889398c4a80baa036e1bca2788e2606a58aa7293ed4` |

Both Zig host runners passed, including 25 lifecycle cases, 17 Wi-Fi
setup cases, eleven OTA startup scenarios and the dashboard socket
failure cases. All 13 mocked browser suites passed. The final host run
reproduced the same blank status and compressed dashboard fixtures byte
for byte. The offline Python runner at `ba14855` passed 449 of 455
tests. Five Mosquitto integration cases were excluded and Windows lacked
permission to create the symlink required by one packaging test.
These checks establish no on-device timings, recovery or electrical results.

## Pinning the selected distribution application

Use `--expect-application-sha256 HEX` with either the first-flash verifier
or the OTA selector. For OTA, supply the independently selected application's
digest and choose the intended channel. A digest for a different channel
fails even when that channel also has a valid catalog entry.
The .344 beta ZIP and first-flash package both matched the built S3 application
with digest `dd66293eaee9ecb24e9fe6ba8f487206842daf0c49cb91dfb4cf5cb21cda75b2`.

On the clean checkout at `3078115`, packaging the existing S3 build with
`--skip-build` reproduced the 1,888,704-byte factory image found in all
three retained .344 packages. Its SHA-256 was
`8473dd6d36a0007c5d36203ca49894eb0d9cd18a91e38f4421f2a5f57bc49b8e`.
The separately hashed build ELF matched the descriptor in the selected
beta application. The first-flash manifest's `source_commit` and
`source_dirty` describe the checkout during packaging. This check reused
the existing compiler outputs and exercised only local assembly and verification.

## Founder .344 aggregate count bounds

The live recorder admits one capture every 30 seconds at most. A series
contributes one value per capture. Five-minute, half-hour and hourly buckets
can therefore hold at most 10, 60 and 120 valid values, respectively. A
compile-time check requires the ceiling of bucket duration divided by capture
interval to fit the stored 8-bit count. Summary counts remain 32-bit.

The S3 ELF reports 246,232 bytes for daily history, 286,744 for weekly
history, 610,840 for monthly history and 15,360 for sample ages. Together
they request 1,159,176 bytes before allocator overhead, 86,016 fewer than
.343. The host test filled three consecutive hourly buckets across uptime
wrap, checked 120 values in each, a count of 360 in the combined summary
and one value in the new hour. The complete Founder host suite passed.

## Founder .343 aggregate history storage

The S3 ELF reports the following fixed PSRAM requests in bytes. Each tier
stores its 16-bit count separately from its three 32-bit floating-point
statistics, saving two alignment bytes per series per bucket. The number
of series, bucket capacities and calculation precision stay the same.

| Allocation | .342 | .343 |
| --- | ---: | ---: |
| Daily (288 × 64) | 301,528 | 264,664 |
| Weekly (336 × 64) | 351,256 | 308,248 |
| Monthly (720 × 64) | 749,080 | 656,920 |
| Live sample ages | 15,360 | 15,360 |
| Total | 1,417,224 | 1,245,192 |

The complete Founder host suite passed, including weighted means, missing
measurements, ring rollover, slot reuse, partial PSRAM allocation and full
monthly HTTP output. Both full-width capture benchmarks (aligned and reversed
slots) completed. The S3 build and application image check passed. The
172,032-byte difference measures allocation sizes. Physical free-block
sizes and capture latency under sustained load still require board evidence.

## Founder .342 history recipe storage

Each compiled node uses one byte for each child index, the subtree height,
median width and operator. A signed index retains the compiler's failure
sentinel. The compile-time bounds still permit 32 nodes, eight definitions
and depth eight. Constants and per-sample arithmetic retain double precision.

| S3 target measurement (bytes) | .341 | .342 |
| --- | ---: | ---: |
| One compiled node | 40 | 24 |
| Storage for 32 nodes | 1,280 | 768 |
| Complete recipe object | 1,464 | 952 |
| Recursive compiler visit frame | 176 | 160 |
| Per-sample evaluation frame | 320 | 320 |

Object sizes come from target debug types. Frame sizes come from the Xtensa
`entry` instructions. The single allocation per preview shrank by 512 bytes.
Whole-request stack usage, allocator overhead and timings on a running board
remain unmeasured.

At clean commit `b92e97a`, all three PlatformIO targets, the Founder host
suite, 25 legacy lifecycle scenarios, 17 Wi-Fi scenarios and all 13 browser
suites passed. Python discovery passed 354 of 355 cases. Windows skipped the
symbolic-link package test because the test process lacks that privilege.
The JavaScript syntax check passed. The Founder S3 application was
1,822,736 bytes (SHA-256
`f3573a4186501ed6baf42665ec95e4136427b6ebb366b365384b576e7496ffb9`).
The package verifier matched that digest against the application inside the
1,888,272-byte first-flash image (SHA-256
`b668a44e7b3d724ae99ed8e739bf2e85bda60288866273287183b4bee995b09a`).

## Founder .341 offline qualification

On 10 December 2026 all three PlatformIO targets built at clean commit
`a2b7c0f`. The Founder host suite, 25 legacy lifecycle and 17 Wi-Fi
scenarios passed. Python discovery ran 354 cases, with one Windows
symlink-permission skip. All 13 browser suites passed using the compiled
dashboard gzip and a fresh blank fixture. The embedded JavaScript and five
HTTP route documentation checks passed.

| Verified artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Founder S3 application | 1,822,720 | `fa32b51501f9903c41b313b84f58370816d68f25c50019fd8d56c8177ccdbb07` |
| Combined first-flash image | 1,888,256 | `12495ff7c501024732fcb9678c7797e2c3296695c19ca9104e77189834cb6a83` |

The package verifier matched the application against its independently
computed digest. The linked S3 ELF reports a 1,464-byte recipe object,
including 1,280 bytes for 32 nodes and 160 bytes for eight definitions.
The Xtensa function entry frames are 176 bytes for `Recipe::visit`, 32 for
`resolve`, 144 for `compile` and 320 for `sample`. These per-function
sizes describe the compiled target. Peak stack across the request and
concurrent controller load still require bench measurements.

## Founder .339 offline qualification

On 10 December 2026, `grova_core_v1`, `grova_founder_s3_bringup` and
`grova_founder_s3` built locally. The application identifies itself as
`founder-dev.20261210.339`. Verification of the assembled first-flash
package used the SHA-256 of the standalone application as its expected digest.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Founder S3 application | 1,822,416 | `f8abce299daeb4dd13d5be20964a05e7cb73178b5b0d77c07afda6e560210729` |
| Combined first-flash image | 1,887,952 | `84608052ee2c5650d1e64adc38a25315d79488650fc2bc03e6939fa2abd81930` |

The Founder and V1 host runners passed. The hardware-free browser runner used
a newly generated blank fixture and the compiled dashboard gzip. All twelve
interface suites passed. The transport suite loaded 102,595 compressed bytes
in each of two concurrent clients, decoding to 372,538 bytes per client.
Python discovery completed 349 cases with one Windows symlink-permission skip
using the project test environment and a disposable loopback broker. Five
route documentation checks and the embedded JavaScript syntax check passed.
These measurements cover local software and package verification. Board
installation, physical backup recovery and output acceptance remain open.

## Combined signal capacity on Founder .336

Two existing full configurations included five devices, two fans, a full event log, eight named virtual sensors and four MQTT humidity inputs. Each external input used an 18-character ID and a fresh reading, including a valid zero. The host exercised the production Signals route and compared all four rows with the production MQTT reading serializer. Both Signals bodies were 6,880 bytes. The local status responses were 52,633 and 57,682 bytes. Virtual telemetry was 6,119 bytes and the compact MQTT status responses were 4,624 and 4,625 bytes. A simulated append failure one byte before the complete Signals length yielded HTTP 503. The next request recovered the complete original JSON. These are host response sizes. S3 low-water marks and fragmentation still require measurements.

## Interrupted local OTA bundle publication

A Windows subprocess exited after flushing the first ZIP member. The final name remained available for a successful retry. In a separate case another writer claimed that name during ZIP assembly. Its bytes survived the losing publisher's error and the orderly failure cleaned its staging directory. The actual .336 beta ZIP selected the expected application SHA-256 against Board 1's archived .251 observation. Of 56 package tests, 55 passed and the Windows symlink test skipped. All 36 capture/checker tests passed. These checks cover process interruption on the local filesystem. POSIX publication uses a no-replace hard link and was not exercised by this Windows run.

## First-flash package pinned to the selected application

The .336 first-flash package (1,886,224 bytes, SHA-256 `360923fa971bce9ce779819d03082ca6962a38eedb34475ce2c965c9d9c31cd8`) passed verification with the independently measured .336 application SHA-256. The intact .335 package failed the same pin. The CLI accepted uppercase hex and rejected incorrect, short, non-hex and whitespace-padded values. Of 54 package tests, 53 passed and the Windows symlink test skipped.

## Nested equipment fields in configuration archives

Thirteen saved Board 1 equipment exports passed the nested field checks, including the four-device .251 fixture. The host suite injected an unexpected field at nine positions in equipment, fan, plan, slot, interval, automation, condition, rule and curve records. It also rejected an object in a numeric field and oversized lists of devices, fans, slots, rules, curve points and condition nodes. Capture stopped before fetching another scope or replacing the existing archive. Offline verification also rejected the modified equipment after its manifest digest was recomputed. The 36 capture/checker and four update-comparison tests passed. The field checks cover archive content; controller preview still owns semantic compatibility.

## Equipment backup metadata on Founder .336

Host tests exercised extra fields at the export and configuration root, a negative creation timestamp, a non-text firmware version and a string revision. Preview returned 400 and restore rejected each request while retaining the same simulated 60% output, operating mode and NVS bytes. A backup without optional source firmware and timestamp still passed preview. An existing compatibility test confirmed that the legacy start_plans hint is ignored and a successful restore pauses the system. The final Founder host run, five HTTP route tests, 35 capture/checker tests, four update comparisons and the Chromium backup suite passed. The verified Founder-S3 application measured 1,820,688 bytes (SHA-256 `43378774524c3fbb20217806564ca00ff02510c7956b74399affee237e14668a`). Physical storage interruption and cross-board restoration remain open.

## Offline release workflow round trip

The manual distribution workflow now invokes the same verifier a recipient uses on the final ZIP before its existing artifact-upload step. Local subprocess tests ran both CLI commands for synthetic stable and beta builds. Each selected image matched its original SHA-256 and the other channel was unavailable. The actual isolated .335 build produced a beta ZIP whose selected application SHA-256 was `2f2d169d8d8e00acd82b1034ae0208ed13ec60563a9f986c5823d5d30773afe4`. Of 53 package tests, 52 passed and the Windows symlink test skipped. The hosted workflow was not dispatched.

## Packaging the selected PlatformIO build directory

The package CLI assembled Founder .335 from the isolated build tree, and a separate CLI invocation verified the package. The merged image was 1,885,856 bytes (SHA-256 `e4993cc31ea4aa7cd8c52bcf2092d8e9ad3154c7b0ddc2849af9f6942832a79c`). Its standalone application matched the .335 build fingerprint. Tests covered absolute and relative overrides, a missing selected tree and the default tree. Of 52 package tests, 51 passed and the Windows symlink test skipped. This was local packaging and verification only.

## First-flash OTA boot initializer

The offline verifier matched the saved .319 package and the installed pinned framework's boot_app0.bin to SHA-256 `f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0`. Five modified packages changed bytes in the two OTA selection sectors or their padding. The component, merged image and manifest hashes were made consistent in each case. All five failed the initializer check. Of 51 package tests, 50 passed and the Windows symlink test skipped. The 35 OTA checker/backup tests passed.

## Founder dual-slot package check

Four synthetic first-flash packages added a non-overlapping factory, ota_2, ota_15 or test application beyond the required ota_0 and ota_1 slots. Each had a recomputed partition checksum, matching merged image and updated manifest digests. The verifier rejected all four. The saved Founder .319 first-flash package passed the same CLI check. Of 50 package tests, 49 passed and the Windows symlink case skipped. The 35 OTA checker and backup tests passed. Recovery after interruption still requires the bench.

## SQLite history export with a slow consumer

A 1,000-row snapshot exceeded the 64 KiB in-memory spool threshold. A second SQLite connection with zero lock wait deleted the rows when the consumer received its first chunk. The consumer still received all 1,000 original timestamps in order. A read-only replay of the Board 1 temperature archive produced the same 120 JSON Lines as the preceding exporter (SHA-256 `e8f4deffb872c2ca7bd82abcd989b8bcdaf354de0149f4d0b1d7a1dfe4828894`, UTF-8 with LF). The 19 actuation/history, eight baseline and ten history-pattern tests passed. The host temporary file is separate from the archive size limit.

## Pump reservation value bounds on Founder .335

The host injected six correctly checksummed records, one impossible date and one reservation over 86,400,000 ms for each of the three ports. Reload flagged each ledger and preserved the original NVS bytes. Local paused repair exhausted each budget and retained a later valid date on another port. Reload accepted the repaired record. The full Founder host suite and five HTTP route regressions passed. The Founder-S3 build and standalone image check passed (1,820,320 bytes, SHA-256 `2f2d169d8d8e00acd82b1034ae0208ed13ec60563a9f986c5823d5d30773afe4`). Physical cutoff and interrupted NVS writes still require bench measurements.

## Offline release selection from a saved boot

When `check_ota.py --application` supplied the receipt, its application SHA-256
identifies the local image compared with the controller's reported ELF and version.
Same-version selection now also checks those application bytes. The saved Board 1
.336 receipt and a local .336 bundle agreed on
`43378774524c3fbb20217806564ca00ff02510c7956b74399affee237e14668a`.
The .344 beta bundle still selected as an upgrade from that receipt.

The selector compared the existing Board 1 .251 preflight receipt (boot `3a585e02d0b44dc4`) with the local .334 beta bundle and reported an upgrade for the specified cube. This replay used the archived observation and performed no installation. The CLI accepted a matching same-version ELF from a manifest and from a ZIP. Both paths rejected a different same-version ELF, another cube, absent boot identity, non-boolean Pause, a downgrade and an unapproved channel switch. Of 49 package tests, 48 passed and the Windows filesystem symlink test skipped. All 35 OTA checker and backup tests passed. Hosted release publication and production trust remain open.

## Virtual sensor restore fields on Founder .334

One extra field at each of the export root, sensor row and CO₂ comparison levels caused the read-only preview to return HTTP 400 and the restore command to reject the backup with unchanged NVS bytes. The original export then restored and reloaded. The full Founder host suite passed, including the existing margin, leaf, reference, CO₂ and drying backup scenarios and both profile routes. Five HTTP route, 35 capture/checker and four update-comparison tests passed. The Chromium backup suite used the .334 host fixture. The isolated Founder-S3 build and standalone image check passed (1,820,192 bytes, SHA-256 `81505e4cabe285b53aae924605c00ee474feb36c88f525afde648eb688eecb6f`). Interrupted physical storage remains open.

## History export by controller and boot

A read-only export of the saved Board 1 temperature archive returned 120 SHT4x values for its recorded controller and boot and zero for another boot. A host migration fixture isolated two controllers with the same boot string, two boots of the same controller and an older unidentified point. An unchanged version-2 archive returned no rows with an identity filter. All 18 actuation/history, eight temperature baseline and ten history pattern tests passed. Controller retention and flash qualification remain open.

## Configuration archive identity and equipment metadata

On the host, offline verification accepted synchronized 32-bit equipment timestamps, null and omitted timestamps, the legacy undeclared schema and supported schema endpoints 1 and 7. Boolean, nested, negative or oversized timestamps failed before preview initiated a request. Invalid schema values failed with the configuration digest recomputed; an invalid Founder ID failed even when the registry and digest agreed. The 35 capture/checker and four update-comparison tests passed.

## Virtual sensor backup field validation

The capture and offline verification tools checked the field sets for all six virtual sensor export versions. Cases covered margin, measured and estimated leaf VPD, comparison references, CO₂ and both drying pressure modes. Unknown fields, nested objects in scalar slots, mismatched source tokens, duplicate IDs, oversized names and excess rows were rejected. A simulated capture with an unexpected password field left the previous archive byte-identical. Offline verification also rejected that field with a matching recomputed manifest digest. All 35 capture/checker and four update-comparison tests passed. Cross-board restore remains open.

## External signal rows on Founder .333

The Founder signals endpoint serialized all four configured MQTT inputs with the same fields, order, timestamp and quality as the full MQTT status serializer. The fixture combined a valid zero reading with missing samples and verified that later rows did not inherit its timestamp. A failed append on the fourth row produced HTTP 503 with the documented error. The next GET recovered all four rows. The implementation reuses one temporary JSON document across inputs. These checks do not measure S3 heap or fragmentation. The five route checks passed. The isolated Founder-S3 build verified at 1,819,648 bytes (SHA-256 `506806c7980cc19e9ac32fed3b589d62fd25f41a44f43480d3d79388c0d8c427`).

## Checked climate source selection on Founder .332

The Founder host suite loaded the 84-byte version-1 selection, confirmed the same pair without writing, and migrated it on a changed selection. A rejected write preserved the original pair. The suite flipped one bit in each of the 88 bytes of a version-2 fixed pair, including the channel IDs, and truncated the record to the old length. Each damaged record failed the optional settings check on reload. All 88 single-byte cases selected automatic pairing and preserved the stored evidence. The five HTTP route checks passed. The isolated Founder-S3 build produced a verified 1,819,520-byte application (SHA-256 `73c6921a798cb27d109968df2fe54bd1746361f1c3229bb70f3d33968216d307`). Physical interruption during NVS writes remains open.

## Climate target backup and preview

Two loopback HTTP endpoints exercised capture, archive verification and preview through their CLIs, with and without the optional timezone. The source's 24.5 °C and 0% targets were compared with the simulated target's 23 °C and 65%. Both used the same controller identity. Each capture made five reads; preview used two status reads and two read-only scope previews. The tests also rejected incorrect types, an unsupported field, out-of-range targets, unavailable settings, a changed target during capture and an altered archive digest. The 34 OTA checker/backup tests and four offline update-comparison tests passed, including format 1 and 2 regressions. Physical cross-board acceptance and coordinated restoration remain open.

## Checked climate targets on Founder .331

The Founder host suite loaded the original 12-byte target record without a write. An explicit save upgraded it to 16 bytes. A failed upgrade preserved the original bytes and active targets. Each of 16 one-bit changes in the new record and truncation to the legacy length produced the default 23 °C and 65% targets and a failed optional target check. Startup preserved the damaged bytes for diagnosis. The shared host suite passed 25 lifecycle and 17 Wi-Fi scenarios. The isolated Founder-S3 application built and verified (1,819,872 bytes, SHA-256 `0c898d644992ece1ae35d50c5e5f502e2156cb47a50de15a092145780d0b80e9`). Physical interruption during NVS updates remains open.

## MQTT inputs in portable profile previews

Founder .330 offered a configured MQTT temperature source with `MISSING`, `OK` (a fresh zero) and `STALE` at successive preview times. A humidity input never appeared for that role. Import preview translated the selected input into a draft rule bound to `mqtt/room`; removing the binding rejected the same request. Pause and simulated NVS contents stayed unchanged. The full Founder host suite, 19 portable profile tests, four examples, catalog digests and the mocked backup/import browser suite passed. The isolated Founder-S3 build and standalone image verification passed (1,819,680 bytes, SHA-256 `50ad5c4412439e7f544c35fb03610138a0128c626bc2618cb1f639d4c4ba0504`). Physical installation and loss checks remain open.

## Direct OTA bundle selection

The ZIP selector verified the .329 application directly from a beta-only bundle, reported an upgrade from .328 and wrote no files. Default stable selection refused that bundle. The package suite compared signed and unsigned receipts with the loose-file selector, checked channel switching and downgrades, and rejected missing, extra, duplicated, oversized and mismatched members. Signed ZIPs required an independent publisher key. Of 48 package tests, 47 passed and the Windows symbolic-link case skipped. All 33 OTA status checks passed. The check verifies the selected artifact locally.

## Signed Founder OTA distribution bundle

The local builder packaged the .329 application with a detached catalog signature verified against a temporary Ed25519 test key. After extraction, an independent CLI invocation required the embedded beta version and verified both the signature and image digest `e04f9717ab51c6b136d96a32aeb69b486ff011bd754126cee24af7d53c526757`. A stable-channel fixture rejected a changed application under the earlier signature before creating an output ZIP. Of 47 package tests, 46 passed and Windows skipped the symbolic-link case due to missing privileges. All 33 OTA receipt tests passed. Production publisher identity, hosted distribution and device-side enforcement remain open.

## Runtime diagnostics in the bench receipt

The opt-in reset-cause check passed with a simulated status, dashboard export and final status. The receipt retained the later task count and heap reading. Changed or missing boot identity, missing ELF, incorrect reset cause and missing or malformed measurements prevented a receipt. All 33 OTA checker tests and three update-comparison tests passed. Offline replay of Board 1’s archived .248 status (boot `9d2a5d1d34a5eccf`) accepted the existing identity checks and withheld the new receipt because `task_count` was missing. An observed same-boot S3 diagnostic comparison remains open.

## Short pump budget records on Founder .329

The native Founder suite exercised repair with a newer version tag at lengths 4, 17, 31, 32 and 48 bytes. Every repair was refused and the NVS snapshot stayed byte-identical. An existing key with a zero length also stayed intact. Read failures at lengths 1, 3, 4 and 31 preserved the data. After reads recovered, explicit paused repair reserved the day and left the simulated pump off. The isolated Founder-S3 build passed and its standalone image verified as `.329` (1,819,520 bytes, SHA-256 `e04f9717ab51c6b136d96a32aeb69b486ff011bd754126cee24af7d53c526757`). Physical flash interruption and cutoff under load remain open.

## Bounded host history database

The 9 December host suite reopened a page-limited archive twice. Both imports reached `SQLITE_FULL`, preserved the byte ceiling and left zero partial points. Changing retention alone preserved the limit. Removing the limit allowed the batch to commit and repeat imports deduplicated it. A smaller-than-current ceiling left the earlier retention untouched. A separate CLI check made a temporary SQLite backup of Board 1's format-3 temperature archive, configured a 1,024 KiB ceiling, and exported all 120 points byte-identically after reopening. All 18 history/actuation and eight temperature tests passed. This result covers host database pages only. Controller PSRAM under sustained load and physical flash wear remain open.

## Invalid SQLite history retention

On 9 December the offline archive tests reopened a populated database with five malformed retention values (0, −1, 367, 0.5 and text). Prune and ingest refused each archive without removing its sample, and export produced no bytes. Explicitly configuring two days with the original controller label restored access and replay deduplicated the original sample. All 17 actuation/history tests and eight temperature baseline/review tests passed. The archive suite also covers abrupt process exit and a full SQLite database. Physical controller flash persistence remains open.

## Founder .328 task-count diagnostics

System and the diagnostics download read the FreeRTOS task count from the current status sample. Edge verified a count of 17 in both places. Missing, zero, negative, fractional, string and overflowing values were omitted. The Founder host suite, embedded JavaScript check and all 13 browser suites passed, including two simultaneous clients loading the compiled dashboard. The isolated Founder-S3 build produced a 1,819,520-byte application with embedded version `founder-dev.20261209.328` and verified SHA-256 `cebaf24f6aa431f6559dd47b0ae38c2105cd99c494ce4a3f8b52aae5938697a6`. Board 1's archived .248 startup status contains `reset_reason: SOFTWARE` and resource readings. It predates the task count. Comparing all three on an S3 remains open.

## Concurrent Founder API reads on Board 1

On 9 December an offline replay of `parallel.jsonl` from the
[5 December .248 run](board-bringup.md#perf-002-fix-and-hardware-acceptance-on-founder-248)
checked all 21 numbered groups. In every group the latest start preceded
the earliest completion, using monotonic start times and measured request
durations. All 63 responses returned HTTP 200 and a nonempty body.
The Board 1 boot was `9d2a5d1d34a5eccf`.

| Concurrent request | Reads | Peak elapsed |
| --- | ---: | ---: |
| Status | 21 | 188.39 ms |
| History (live, daily, weekly, monthly, summary) | 21 | 110.71 ms |
| Snapshot (events, signals, equipment or virtual-sensor configuration) | 21 | 126.44 ms |

Each read met the 1,000 ms limit. The current Founder host suite passed the
v1 compatibility fixture and alias and bounded-response cases. All five HTTP
route documentation tests passed. This closes API-001 for the measured
three-client read workload. Long-run workload coverage has its own PERF-003 gate.

## Unreadable release during equipment repair on Founder .391

With truncated equipment JSON, a transient read failure on either
`founder-app/operation` or `vgrow-rest/enabled` concealed a valid release.
Before the fix the host accepted a replacement without a start request
and resumed after the next cold start. Both ordinary saves now return
`PAUSE_REQUIRED` without modifying NVS. The operation case recovered via
`stop_all`, the Rest case via `pause_before_save` with revision 0.

The full Founder host suite passed, including all six repair cases,
four intermediate write states, both stale record directions and the
matched control. The repaired snapshots kept the simulated light and
pump off through the due slot until explicit release. Physical power
loss and pin timing remain unverified.

The S3 application built with 132,412 bytes of static RAM. The image
verifier read `founder-dev.20261215.391`, and the first-flash package
verifier matched the independent application digest.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Founder .391 application | 1,863,024 | `08464c9b36b8576703d94ce39524a80fb9bcd203205242e61be9c66cc8e84311` |
| Merged first-flash image | 1,928,560 | `152b9672e767b3ccc7450841fa81bd797806020a9a6cae6deb20265754d1e807` |

## Equipment repair before schedule restart on Founder .390

The previous host build drove a simulated output after a truncated
assignment was saved again with `start_plans: false`. The repair recreated
revision 1 and its original fingerprint. A missing record gave the same
result when the repair arrived before the first control pass. A separate
fault injection showed that losing both Pause writes could leave the old
release usable on the next cold start.

The Founder controller host suite passed with the following repairs.

| Initial condition | Check |
| --- | --- |
| Truncated equipment JSON | Release refused while invalid. Saving the same assignment kept Pause. |
| Missing equipment record | A save before the first control pass kept Pause. |
| Missing record with eight-byte legacy Run | A stale revision request changed no stored bytes. A valid repair persisted Pause. |
| Truncated JSON with both Pause writes failing | A further failed Rest write blocked the repair and preserved the damaged bytes. Saving after storage recovery persisted both Pause records. |

Each repaired snapshot was loaded in a fresh host process. Neither assigned
pin received a HIGH write through the 08:01 pump slot, and explicit release
started the light. The matched control resumed automatically. The host
cannot establish physical output levels during reset or flash failure.

The `grova_founder_s3` build used 132,412 bytes of static RAM. Offline
image inspection found `founder-dev.20261215.390` in the 1,862,960-byte
application (SHA-256 `7c2b621e69f070cec0f720b804c82f363fab38e0a0ae0b3f97a90e48c398f664`).
The first-flash package passed verification against that digest. The
merged image was 1,928,496 bytes (SHA-256
`3fa04664a492c03101580af69d30afec06bf293655c51875969c1c08138612a8`).

## Equipment change and release write boundaries

The Founder host fixture starts with a released light and pump, changes the
light window using `pause_before_save` and explicitly releases revision 2.
The NVS write hook captures each relevant write. Each row starts a fresh
process with the stored bytes at that point.

| Last write | Equipment revision | Operation | Rest | Observed startup |
| --- | --- | --- | --- | --- |
| Close Rest gate | 1 | Run 1 | 1 | Paused |
| Revoke operation | 1 | Pause | 1 | Paused |
| Save equipment | 2 | Pause | 1 | Paused |
| Save release | 2 | Run 2 | 1 | Paused |
| Open Rest gate | 2 | Run 2 | 0 | Light and pump active at 08:01 |

### Complete two-revision restart matrix

On 15 December the .406 host runner also inverted only the Rest byte
in the two revoked snapshots and the two rolled-back snapshots. It
loaded the original released revision in another process as a control.
Together the cases cover all 12 combinations below. The five write
boundaries above are a subset of this table.

| Equipment | Operation | Rest 0 | Rest 1 |
| --- | --- | --- | --- |
| 1 | Run 1 | Resumed | Paused |
| 1 | Run 2 | Revoked | Paused |
| 1 | Pause | Paused | Paused |
| 2 | Run 1 | Revoked | Paused |
| 2 | Run 2 | Resumed | Paused |
| 2 | Pause | Paused | Paused |

Both matching releases started the light and pump. In all ten other
cases the two simulated pins recorded zero HIGH writes through the
due slot, and the light ran after explicit release. The full controller
suite passed. This matrix covers the selected intact records. Missing
keys and damaged bytes are separate fault cases.

With Rest open, replacing just the release or just the equipment with the
previous valid record produced a resume error and persisted both Pause
records. Each repaired snapshot started paused in a separate process.
For every paused case the GPIO counters recorded zero HIGH writes on both
assigned pins through the 08:01 pump slot. The light ran after explicit
release. These are simulated storage states. Physical power interruption
and electrical output timing remain unverified.

### Blocked boot recovery on Founder .425

On 15 December 2026 the controller host suite passed with Zig 0.15.2
(`python tests/controller/run_tests.py --compiler <zig-path> --zig`).
Each of the 12 equipment, operation and Rest combinations above faced
five simulated faults on its first boot. Brownout missed both lookups,
missed only Rest or failed the Rest read. Watchdog failed to open Rest
storage. Pending OTA failed to read Rest.

In all 60 cases the first process refused release, left the Rest byte
unchanged and saved a Pause operation. It made no OTA confirmation and
recorded no HIGH on the pump or light. A fresh process read the resulting
snapshot with working storage. Both pins stayed low through the 08:01
slot and the light ran after explicit release. This includes the 20
open-Rest Run cases from `46d005d`.

Bench acceptance still requires interrupting real flash writes, reading
back the stored state and measuring both loaded pins from reset through
the due slot. Simulated write counters cannot exclude brief pulses.

## Interrupted schedule release record on the host

On 9 December the Founder host suite saved a released schedule using the
production command. Each subsequent process booted from the same snapshot
with one change to its 40-byte operation record. All 40 shorter prefixes
(including the lengths of the older formats), one extra trailing byte and a
single-bit change at each of the 40 byte positions held Pause with no pending
schedule resume. All five auxiliary ports stayed at zero after the loop.
A release request failed until an explicit Pause repaired the record. The
existing valid legacy-record and unchanged-release restart cases also passed.
The shared host runner passed 25 lifecycle and 17 Wi-Fi scenarios.
CFG-001 still needs physical interruption during persistence and upgrade.

## Distinct OTA channel artifacts

On 15 December 2026 the offline package suite passed 62 of 63 tests
(`python tests/controller/package_firmware_test.py -v`). Windows denied
symlink creation and that test skipped. The original selector accepted a
stable entry when the beta entry claimed the same digest. A legacy image
can lack an embedded version, so the selector now rejects ambiguous
catalogs before selecting either channel.

For both requested channels, a loose catalog failed with an identical
filename, a case-only filename difference or a shared application digest,
even with switching allowed. A ZIP containing the same versioned stable
image under both channel names also failed default selection. Existing
separate-channel, opt-in, downgrade and receipt checks passed. These
local tests establish neither publisher identity nor device enforcement.

## Founder OTA channel bundle

On 9 December the local publisher packaged the existing .327 Founder application
in a beta-only ZIP. After extraction the selector verified the embedded version,
reported an upgrade from .326 and returned SHA-256
`d1f52fa9955e91e8bcc592b5c75b7391c8c19d1b81c2bd63b6d259177be2d878`
for the 1,819,264-byte image. Default stable selection exited 2 because the
catalog had no stable entry. The package suite passed 45 tests with one skip.
The two-channel fixture packaged separate builds named `firmware.bin`,
reopened both, checked both hashes, refused a mislabeled build and preserved
an existing ZIP. All 32 OTA status checks passed. The GitHub workflow was
not dispatched. Production distribution and device-side channel enforcement
remain open under OTA-002 and its security prerequisites.

## Founder .326 software checkpoint

The Founder S3, Core V1 and S3 bring-up PlatformIO environments compiled on
9 December 2026. PlatformIO reported 1,818,681 of 6,553,600 flash bytes
and 130,536 of 327,680 static RAM bytes for the Founder S3. The standalone
application file was 1,819,040 bytes. Offline image verification found
`founder-dev.20261209.326` and an embedded ELF fingerprint matching the
compiled ELF (SHA-256
`80a426ab2ffef78df0f68c3e815c26764b8beb69ce005a8b8ccbb03dd4d1569c`).
These figures describe the build. Runtime memory and latency under physical
sensor and network load still require bench measurements.

The native Founder suite passed, including exclusive pump arbitration and
recovery, eight days of simulated temperature history, failed PSRAM
allocations and multi-zone profile preview. A separate host runner passed
25 lifecycle and 17 Wi-Fi setup scenarios. The four portable examples and
their catalog digests validated. All 13 Chromium suites passed.
Two independent browser contexts concurrently loaded the compiled dashboard
from a loopback HTTP fixture. Each received 102,207 gzip bytes, decoded
371,221 bytes and read status. The Python controller suite ran 319 tests.
318 passed and one firmware-package symlink test was skipped because the
Windows account lacked symlink creation privileges. The event webhook CLI
also recovered from a refused connection across process restarts and
delivered warning and recovery events after the real retry delay.

See the [host and browser test commands](../tests/README.md). Physical
pump behavior, installed sensor calibration, S3 network concurrency and a
representative multi-day temperature baseline remain open. No firmware was
installed for this checkpoint.

## Founder .299 SHT4x reference comparison

The sensor view reads the existing local descriptor endpoint on demand. A
second read checks the same serial, source, controller and boot before pairing
a reference with the latest valid SHT4x measurement. Cache age plus browser
request time must be below the controller freshness bound. Unit choices match
the Founder validated input ranges (−40 to 85 °C or 0 to 100 %RH). The browser
fixture paired 21.5 °C with 22.25 °C, yielding a proposed +0.75 °C offset.
Stale samples, out-of-range references and a replaced serial were rejected.
No control request or physical calibration was performed.

## Founder .298 cached sensor serials

SHT4x identification uses the four data bytes of the existing CRC-checked
serial command. SCD4x uses the existing six-byte Sensirion serial response.
The local descriptor GET formats each serial at its native width. The host
checked leading zeroes, no extra bus reads on GET and an SCD swap on the
same mux lane. After the new serial was read, CO₂ remained missing until
the replacement produced a valid sample. A transient failure with the same
serial retained the previous sample under its existing freshness bound.
Hardware hot replacement and EEPROM-backed modules remain open.

## Founder .294 status encoder evidence

On the host, a simulated 26,000 µs codec slice returned identity with the
deadline reason. Each PSRAM allocation can fail independently, and the
no-progress case reports a codec error. The recorder drains a fallback body
before marking the compression requirement failed, preserving the original
socket behavior. A truncated fallback also retains the advertised and received
lengths and the measured encoding outcome. Unknown or malformed header values
are excluded from telemetry. The 103 recorder and eight comparison tests passed.

## Founder .293 dashboard restore preview

The host checks the current layout revision, malformed backup versions and
invalid dashboard identifiers while the controller is operating. Each case
preserves the NVS image and driver-write count. The browser selects a saved
layout and explicitly checks it at revision 1 before applying it locally.
The archive CLI checks the layout digest before and after the controller
preview. Revision changes invalidate the result. An unset archived layout
skips the layout request. Bench restore remains open.

## Founder .292 optional status transfer

The host exercises both status aliases, the explicit request token, binary NUL
framing, no-progress and time-limit fallback, and unavailable PSRAM. The host
codec fixture tests integration. The Founder image links the ESP32-S3 ROM codec.
The recorder validates a real zlib stream, checksum, full consumption and the
1 MiB decoded-size bound. Its 102 tests and eight soak comparison tests passed.
On the next bench run use `--status-deflate` to require the encoding on every
status sample. Encoding contributes to build time. It uses up to 8 KiB of wire
buffer in external RAM, must halve the document, and checks a 25 ms budget
between chunks of at most 1 KiB. The shared 250 ms socket deadline still applies.
Physical latency and wire sizes await the next Board 2 flash.

## Board 2 status timing replay

All 100 recorder tests passed. The report counts matched windows separately
from short bodies since only the last write's timing survives.
[Physical recordings](board-bringup.md#board-2-sensor-soak)

## Founder .291 read-only restore preflight

While a host controller was operating, both native backup files passed the new
route; a stale revision, the wrong target and an unknown format failed.
Driver writes, operation and NVS were unchanged across each call. The route
also passed the shared media-type, origin, framing and byte-limit tests.
Chromium explicitly requested both preflights and kept the separate restore
flows. Linux CI and physical results are tracked separately.

## Three-scope local backup

The 28-test OTA checker suite recorded both a never-saved dashboard and a
saved layout. It verified the native files, pinning, scope hashes and absence
of the status IP from the manifest. A changed boot or a failed atomic replace
preserved the preceding archive. Offline checks rejected an altered registry,
an extra member, a foreign scope key and an oversized equipment document.

## Founder .290 pump budget recovery

The host recovered a valid reservation after an injected write fault without
changing NVS. A subsequent read failure, remote request, stale revision,
active operation, missing time and failed replacement write could not repair
the budget. The missing-record repair changed only the pump budget key and
reserved all three switch ports for the full UTC day. The reservation survived
reinitialization; the next UTC day admitted the test pulse. Larger and
newer-version records stayed intact. The Chromium fixture checked loss of time,
Pause, cancellation, one confirmed command and the recovered view.

## Equipment digest coverage in the rotating workload

The 99 recorder, 8 comparison and 27 OTA checker tests passed. The capture fixture covered the matching export, a same-revision content change, a different reported revision and a different firmware version. Replays rejected missing evidence. Old unpinned captures remain readable.

## Founder complex configuration capacity

A paused host configured all five auxiliary ports and both fans with six rules
each, maximum-width 15-node conditions and 39-character names. The thirteenth
six-knot demand curve left 34 bytes below the 12,288-byte persisted limit.
The fourteenth curve failed before a revision or NVS change. A full 64-event
ring and all 42 rule diagnostics survived both status aliases; their response
bodies measured 48,046 and 48,233 bytes. The test also exercised the compact
MQTT fallback, a full MQTT status and a packet budget too small for either.
These are host byte counts. Board-specific heap and fragmentation evidence
requires a populated hardware fixture.

## Founder .289 calendar-dependent automation preview

The Friday overnight fixture changes at 22:00, ends on Saturday at 06:00,
and has no further change in the following 24 hours. The suite covers a
midnight date-range entry, missing clock, a sensor-only predicate and a time
predicate masked by a true sensor branch. Both the configured and trial
conditions in the draft endpoint changed at the next minute boundary. The
host checked driver writes, settings and live state around the request.
The browser labels the fixed-input assumption and resulting condition.

## Founder .288 regular preview across local time changes

The schedule suite verifies skip and catch-up at the spring boundary, both
sides of the repeated autumn hour, a consumed token, a startup lock, continuous
level changes and a two-date horizon. A synthetic timezone supplies the
same transitions on both host platforms. POSIX hosts additionally check the
production Berlin timezone rules for 29 March and 25 October 2026. The lookup
uses two local-time conversions on a stable day and at most fifteen on a
transition day, shared across scheduled ports within each preview.

## Founder .287 status write diagnostics

The host forced a deadline after eight body bytes and a socket error before the first header byte. The browser displayed and downloaded a body deadline, accepted an older record without a phase and filtered unknown reasons or impossible byte counts. All 97 recorder tests passed. The offline UI regression holds the status route unavailable through both warning assertions, then verifies recovery.

## Fixed-rate digital consumption estimates

A CLI fixture with 1,800 s of commanded on-time, a 4 W rating and flow of 0.5 mL/s yielded 2 Wh and 900 mL. The four test groups cover unit conversion, subsecond and zero usage, missing rates, oversized inputs, changed assignments and boot identity, invalid counters and unsupported ports. No load was energized.

## Status short-read correlation

The recorder suite passed 98 tests after adding coverage for RSSI around missing status samples. Existing logs have zero RSSI observations. Tests include equal and unequal counts, repeated reads in a window, missing endpoints, saturation, stale reasons and changes of controller or boot. The reporter keeps aggregate counts in bounded memory and retains the original pass criteria.

## Founder .286 diagnostic port counters

The diagnostics browser test downloads all seven counters with runtimes above 32-bit milliseconds. It checks older status data, duplicate and unknown IDs, invalid counters, private fields and the 4,096-byte export limit.

## Founder .285 seven-port command usage

The host digital driver held one steady start across repeated writes and
counted a 10,000 ms timer-controlled service pulse. During a separate blocked
HTTP reply, a 500 ms pump pulse stopped in the timer callback. The later
status read still reported 500 ms and one start. A 0.01% analog request
rounded to zero; 0.02% and then 80% formed one 22 ms interval. Pause stopped
the counter and restored zero volts. The ELF symbol table placed the timer
callback in `.iram0.text` and its channel state in `.dram0.bss`.

The Founder host suite and all three builds passed; the final Founder image
and first-flash package verified offline. Application SHA-256 was
`6ef06069a7ffd983de21c7b67b1dae0fb01373eb248f6740f2b85b63e9b4758a`.
The 96-test recorder suite included activity between samples, missing and
saturated counters, a changed fixture and a changed boot. Electrical cutoff
and measured actuator runtime remain bench items.

## Founder .284 commanded fan usage

The host exercised sub-millisecond PWM intervals (350 and 750 µs),
positive-to-positive changes, repeated emergency stops, independent fan
channels and an active interval exceeding 32-bit milliseconds. Runtime
remained stable after stop and initialization cleared both counters. Status
serialized a value greater than `UINT32_MAX`. Chromium displayed runtime
and starts for the configured fan. All twelve Chromium suites, Founder
host tests and three PlatformIO builds passed. Offline verification passed
for the application (SHA-256
`01909150aeef29a8097dc8003a593b5b837029cf257bf96a499de54f160d228c`) and
its first-flash package. The bench firmware stays pinned to .279 for its
current 24-hour measurement.

## Founder .283 fan ramp and tacho clock

The real fan driver under the host GPIO adapter reached 12 PWM counts in
steps of 10 then two, held 12, and descended directly to seven for the next
target. A startup boost ending exactly at 32-bit timestamp zero reached full
PWM and then returned to the requested duty. A silent tachometer supervised
from uptime zero remained clear at 19 ms and cut PWM at the 20 ms fixture
deadline. The Founder suite, 25 legacy lifecycle and 17 WLAN scenarios,
all three builds and offline image and first-flash verification passed.
Electrical duty and physical tacho acceptance remain open. The Windows
legacy runner now retries Python's wrapped file-lock cleanup error after
the test process exits.

## Founder .282 history capacity counters

The Founder host suite filled 64 live series and submitted a 65th. The
next capture reported zero omissions while the boot total retained one.
An independent aggregate fixture retained its old series after live slot
reassignment, counted the unrecordable replacement, and saturated at the
32-bit limit. All 95 recorder tests passed. Offline report fixtures covered
missed overloaded captures, independent tier outcomes, missing, decreasing
and saturated counters, idle windows and older firmware. The Founder build,
standalone application and first-flash verification passed. The application
SHA-256 was `5c43b919755d56491043a6b2b11bf7982a0ec452f4372366b7ec7ccf8c832188`.

## Founder .281 revocation and startup boundaries

A mixed named-sensor registry triggered a simulated failure of the Rest
Pause write in one run and the intent Pause write in another. The host
verified each stored record, restored the original registry and restarted
in a fresh process. The fan remained off until explicit release in both
cases. In the pump preview, a 07:59:30 read with 30,001 ms of startup lock
remaining skipped the 08:00 boundary. At 30,000 ms remaining the read
showed 08:00, leaving storage and output unchanged. The simulated pump
started at 08:00 upon lock expiry. All Founder host cases and three builds
passed. The standalone application SHA-256 was
`7aa3be6bc61cba73ab55b2d33f40ab06aa24216b0ecc098dc67d33d866cb3074`;
the first-flash package passed offline verification.

## Founder .280 incomplete status writes

The status-send host case accepted eight body bytes before the 250 ms
deadline and zero header bytes on a broken socket. A later successful
read retained the socket failure record. The complete Founder host suite,
legacy host suite, twelve Chromium suites and all three PlatformIO targets
passed. The recorder suite passed 93 tests, and the OTA receipt suite
passed 27 including dashboard identifier and capacity boundaries. Offline
verification passed for the standalone 1,504,016-byte image (SHA-256
`bf010839be76e0ebf9c7e0240e1fd5c59b65141260c8c92e9e6aeca2b6acb927`) and
first-flash package. Board 2 is running the independently pinned .279 soak.

## Board 2 recorder and CI follow-up

The streaming report counts HTTP body-length failures per route and reports
the largest measured byte shortfall. Older records remain countable with no
measured shortfall. All 92 recorder tests passed, including mixed old and new
records, empty responses and malformed measurement fields.

The Ubuntu runner failed to open the disposable Mosquitto configuration in
the MQTT permissions step on commit `b77ffe0`. The workflow now runs that
same suite as an unprivileged user in a disposable Debian container with a
read-only checkout. The broker listens on the container loopback interface.

## Founder .279 release and restart

The Founder host suite saved a released named VPD fan rule and started a fresh process with each storage variant. An unchanged registry resumed. Changing only the temperature channel at the same sensor identity and revision left the fan off and wrote Pause. A 32-byte legacy release with the named rule also required a new release. The plan-only migration fixtures covered 8, 16, 24 and 32 bytes. All three PlatformIO targets and twelve Chromium suites passed. The standalone image (1,503,584 bytes, SHA-256 `4f23fa43f953153bc34bfffaeddbea8633e639c8fa576f1388bdcef095edbbef`) and first-flash package passed offline verification. Physical output timing under interrupted writes remains open.

## Founder .278 offline qualification on 6 December 2026

The complete Founder host runner and all twelve Chromium suites passed. The
legacy suite passed 25 lifecycle and 17 Wi-Fi scenarios. PlatformIO built
`grova_core_v1`, `grova_founder_s3_bringup` and `grova_founder_s3`.
The standalone Founder image contained `founder-dev.20261206.278` and
measured 1,503,232 bytes. Its SHA-256 was
`46e625149b8745ce31f9cbb4189dc87a9cafecb0aa9465d993bf13dddd3ce285`.
The offline first-flash package verified at 1,568,768 bytes with SHA-256
`8cb17c456a13ab2c9def571648a987c0ed520d741f92bb6340d983169382eda7`.

Offline tool tests passed for the route inventory (5), profile format (19),
actuation history (6), OTA image checks (26), recorder (91) and comparison
reports (7). The package suite passed 44 cases and skipped its real symlink
case because this Windows account could not create the link. No physical
device, broker on the board network or 24-hour recording was accessed.
The [master roadmap](MASTER_ROADMAP.md) lists software milestones and the
remaining hardware checks.

## Founder shared dashboard layout reset

Founder `.232` restores the shared dashboard defaults through a
separate local command. The browser checks cancellation and confirmed
reset, and the host checks stale-revision rejection and isolation from
the other persisted settings and equipment.

## Founder live-history median overlay

Founder `.231` offers a three- or five-sample trailing median in the
live chart. The browser test exercises the overlay controls, rejection
of an isolated outlier by the median, missing samples and uptime wrap.
The filter is computed in the browser from the retained measurements.

## Offline Founder OTA channel selection

The host selector validates the manifest target, stable and beta
version labels, local artifact paths and binary integrity. Tests
exercise the stable default, explicit beta selection, an absent
stable channel, channel switches, downgrades and damaged artifacts.

## Founder preview socket write budget

Founder `.230` applies the same bounded socket send to read-only
automation, climate score and portable profile previews. The
controller host test exercises an interrupted profile preview and
the subsequent successful response while checking the independent
route counters. The offline recorder also preserves preview send
failures when their counters are present.

## Founder history and snapshot socket write budget

Founder `.229` uses the existing 250 ms header-and-body budget for
history and snapshot reads. The incomplete send count is recorded per
route and separately from intended HTTP 503 responses. Host fixtures
simulate partial writes and a temporarily busy socket for history and
events. They verify that the send stops at the shared budget, the next
read succeeds and the status alias counter stays independent.
The offline recorder retains the new counters. A qualified report
requires evidence in every sample, an observed response and zero
new failures on each selected route.

## Founder dashboard layout backup

Founder `.228` exports a bounded versioned layout file from the
browser. The host-free browser suite verifies the exact exported
fields, preview without applying, rejection of the wrong backup scope
and oversized files, and explicit restore to browser preferences.
The controller revision stays unchanged during preview and restore.

## Founder shared dashboard layout

Founder `.227` saves an optional versioned card layout in controller
storage. The host test covers first use, restart, stale revisions,
rejected data, write failure and an unreadable optional record.
The browser exercises explicit local-to-controller save and reload,
including a conflicting revision. Real controller memory and
latency measurements remain open.

## Portable profile revision comparison

The host validator compares two valid packages for the same profile.
Tests check metadata and rule changes, added and removed roles,
different IDs and invalid packages. The report contains field names
and IDs without copying profile values.

The offline library tests clone a profile, archive two versions
and restore the older one byte for byte. They check rejection of
untrusted extra fields, mismatched archive identities, escaping paths
and writes over existing versions or destination files.

## Founder event snapshot pagination

The production event route supports an optional bounded page size
and exclusive sequence cursor. The host fixture checks requests made
while new events overwrite older entries, the final partial page,
an expired cursor and invalid parameters. The unpaged response and
the event snapshot embedded in status keep their existing shape.

## Wi-Fi setup HTTP request errors

The shared Wi-Fi routes return stable identifiers for rejected
authorization, throttling, setup trials, scans and direct access.
The Founder and legacy host runners exercise the HTTP responses.
The browser wizard still completes scan, retry, connection and
paused direct setup using the existing response messages.

## Founder sustained illuminance changes

Founder `.224` reports sustained changes across a configured light
threshold in the recent history window. The host tests cover upward
and downward changes, capture gaps, isolated spikes, near-threshold
noise, missing readings and monotonic time wrap. The browser shows
the direction, age and readings before and after the latest change.

### Offline opening and watering patterns

Run the following commands on a full exported Founder live-history snapshot.
Select the installed sensors by their exact source IDs and identify the
digital output wired to the pump. The example thresholds are in lux, ppm
and relative-humidity percentage points. Choose values for the installation.

```sh
python tools/analyze_history_patterns.py watering history.json --pump-output OUT12_1 --humidity-source SHT4x@ch0/0x44 --minimum-rise-pp 3
python tools/analyze_history_patterns.py opening history.json --light-source BH1750@ch1/0x23 --co2-source SCD41@ch2/0x62 --threshold-lux 100 --minimum-drop-ppm 50
```

The JSON lists the observed pulse or brightening, its sample uptimes and
the readings used to assess it. Watering requires two off samples, one
or more on samples and two off samples. Both later humidity readings
must exceed both baseline readings by the selected margin. With
`watering --sensor-history humidity.json`, both exports must carry the
same Core and boot identity. A cached humidity value predating the
first observed off command moves the comparison to the next pair of
readings. All outputs are checked through the later pair. The report
retains the four measured uptimes and labels legacy capture-only timing.
Opening
requires two dark samples followed by two bright samples, with both
later CO2 readings below both earlier readings by the selected margin.
Use `opening --light-history light.json --co2-history co2.json` with the
identified sensor exports from the same Core and boot. When either series
supplies ages, all four readings of both series need measured times. The
last baseline CO2 reading must be at or before the last dark measurement,
and the first later CO2 reading at or after the first bright measurement.
The CO2 trend uses measured intervals. The journal onset window rounds
the light transition inward to whole seconds.
Each inference requires 27–45 seconds between adjacent captures and
complete, stable readings for every other output in the evidence window.
If continuing the pre-event humidity rise or CO2 decline at its observed
rate already explains both later readings, the report flags that prior trend.
A separate assessment identifies missing evidence or a competing output
change. The optional capture identity follows the source snapshot.
The report includes the evidence window in Unix seconds when its wall
clock agrees with elapsed uptime to within one second at every sample.

Both matches are indirect evidence. A 30-second history can miss short
pulses or door openings between captures. Air humidity cannot establish
water delivery, and light and CO2 cannot establish door position.
Eight synthetic tests cover matching events, threshold equality, isolated
spikes, missing readings, output changes, timing gaps, truncated pulses
and uptime wrap. Both CLI modes also ran against the archived 120-sample
Board 1 .190 actuation reference. With OUT12_1 and SHT4x on channel 3,
the watering pass saw no complete sampled pulse. At 100 lx and a 50 ppm
drop, the VEML7700 on channel 2 and SCD41 on channel 1 yielded no opening
candidate. This checks compatibility with an actual legacy export.
Physical validation requires independently observed events with
corresponding captures.

## Founder sampled calendar-day illuminance exposure

Founder `.223` estimates illuminance exposure for yesterday and the
preceding local day from retained and clock-consistent half-hour
buckets. The host fixture checks the 75% threshold, the sampled
interval and result with missing readings, and suppression at 50%.
The browser checks the lux-hour result and the insufficient-data state.

## Founder idle OLED carousel

Founder `.222` offers an optional carousel in the OLED idle settings.
The host display test exercises the previous idle modes, all four
carousel pages, the fault overlay and its dismissal, wake without
menu navigation and persistence across restart. Physical encoder
interaction and appearance on the supported panels remain open.

## Client HTTP read limits in bench reports

The offline report caps client-observed read time for status and each
history or snapshot route. It requires a valid client timing in every
record of the selected route. Fixtures cover the exact limit,
over-limit reads, absent and malformed timings and older logs that
lack firmware response counters. The retained Board 2 log qualified
4,032 ms for status, 2,454 ms for weekly history and 656 ms for events.

## Founder first-flash manifest bounds

The offline verifier reads at most 16 KiB of manifest JSON and rejects
duplicate fields at any object level. The package tests cover the exact
size limit, one byte over it and duplicate root and component fields.

## Founder bootloader segment and checksum verification

The first-flash verifier applies the ESP image segment and checksum
checks to the standalone bootloader. It rejects an invalid segment
count, an overlong segment and a wrong payload checksum even when the
manifest, the embedded digest and the merged bootloader agree. The
actual Founder .221 bootloader passed.

The verifier also rejects partitions that start in the reserved
bootloader or partition-table sectors. The pinned Founder layout begins
its first data partition at 0x9000.

## Founder first-flash partition checksum and padding

The packager requires the partition table checksum and erased padding
after the end marker. The offline fixtures reject a missing checksum
and bytes appended after the end marker even when the manifest hashes
and the merged image agree. The actual Founder .221 first-flash
package passed the stricter verifier.

## Founder HTTP request error codes

Founder `.220` adds stable error identifiers to operational HTTP
request checks. The host fixture exercises provisioning isolation,
foreign origins, the direct control header, JSON framing and size
limits, media type and automation slot validation. The checks preserve
existing HTTP statuses, messages and the control acknowledgment fields.

Founder `.221` adds stable errors to both application profile previews.
The host tests cover invalid input, incompatible firmware, stale
equipment revision, size limits and recovery from response memory
pressure. The fixed HTTP 503 replies carry the same error code when
the dynamic reply cannot be built.

## Founder MQTT session coverage in workload reports

The offline report can require an active MQTT session in every
recorded status sample. A simulated connection that drops and recovers
passes the minimum-one-session check and fails the new coverage check.
Missing or malformed connection values also fail the coverage check.

## Founder bundled profile catalog

Founder `.219` generates the local catalog from checksum-verified
curated example files. The host test checks the production response,
metadata agreement and role preview for each included profile, and
verifies the setup-network restriction and unchanged storage in Pause.
The browser tests optional loading, oversized or mismatched bundles,
an unavailable library, incompatible firmware and the existing review
and explicit paused save with a selected example.

## Founder keyboard skip link

The first Tab stop on the Founder dashboard reveals a link to the
content region after the main navigation. Enter moves focus to the
region and the next Tab goes to a control in that region. The browser
fixture checks that the active view stays selected while skipping the
navigation. Text areas use the same visible focus style as other
form controls.

The dashboard browser test checks a minimum text contrast ratio of
4.5:1 for active and inactive navigation, the pause heading and its
explanation, and a shared warning in both light and dark themes.

## Founder HTTP status send diagnostics

Founder `.217` exposes the since-boot incomplete HTTP status send
count in System and the bounded diagnostics download. The browser
fixture covers zero, positive counts, absent fields on earlier builds
and invalid or out-of-range values.

## Founder weighted climate score

Founder `.216` evaluates selected climate series in one retained window
and exposes the weighted contribution for each series. The host test
uses 45 observed seconds in a 60-second window, an exact inclusive
temperature bound, a half-covered target range for humidity and weights
of 3 and 1. It verifies the 75% coverage boundary and the resulting
87.5-point score. Missing and stale series withhold the total. Invalid
weights, duplicate series, unsupported output metrics, inverted ranges
and oversized requests are rejected. The preview leaves storage and
output drive untouched.

The browser suite checks explicit calculation, exact source selection,
duplicate rejection, displaying normalized weights and points, and
the insufficient-data state. The tests use simulated data.

## Founder portable profile conformance

The host profile validator and the controller runner share the same
raw profile cases. They check version rejection, an explicit firmware
match, byte and role limits, Unicode, duplicate keys, portable integer
fields, unknown role references and rule ranges. The controller checks
both production preview routes and verifies that successful previews
leave stored configuration and paused output state intact. The import
envelope has a separate byte limit from the standalone file. The backup
browser suite covers invalid file encoding and the paused import flow.

## Founder profile catalog

The repository catalog indexes the four curated profiles with their
license, version, category and the SHA-256 of the exact profile file.
The catalog validator reuses package validation and rejects mismatched
metadata and profiles omitted from the index. CI runs both validators.
Tests exercise the checked-in catalog, a second version from the library,
an invalid digest, a missing license, an invalid schema, duplicate
versions and a path outside the managed profile folders.

## Founder status socket write budget

Founder `.215` gives both status aliases one 250 ms budget for the
HTTP header and body. The bounded writer uses nonblocking socket
writes and closes the connection on an incomplete send. The status
timing data counts incomplete sends separately from HTTP 503 replies.

The host fixture exercises the production routes through the
WebServer write hooks. It advances time across millisecond wrap,
uses most of the budget on the header, sends part of the body and
then stalls. It also covers a fatal header error, the complete
program-memory HTTP 503 fallback and a subsequent complete JSON
reply. Physical backpressure and concurrent workload timing remain
open on the current build.

The recorder preserves the typed status send-failure counter.
`--require-no-status-send-failures` requires an unchanged counter over
the sampled interval and evidence in every sample. The tests accept
historical failures and reject a new failure, missing, malformed,
decreasing or saturated counters. The active Board 2 `.156` recording
continues to pass its existing interim limits and rejects the new
qualification because the counter was added in `.215`.

## Founder HTTP response limits in bench reports

Offline reports can cap selected firmware build, send and byte peaks
on status and each recorded history or snapshot route. The simulated
fixtures verify exact limits, missing or invalid telemetry, counter
decreases, a zero baseline before the first response and workload
reads for the selected routes.

The open Board 2 `.156` recording exercised the checks at 55,440.11
seconds and 1,849 status samples. It recorded a status build peak of
17,811 µs, a status send peak of 3,936,481 µs, a weekly history send
peak of 2,404,101 µs and a Signals response peak of 1,086 bytes.
A test limit of 4,000,000 µs passed for the status send and
3,900,000 µs rejected it. These thresholds exercise the report
against retained evidence. Timing acceptance for the current
populated configuration remains open.

## Founder operation intent repair

Founder `.214` keeps an invalid operation record a required settings
fault and offers the existing Pause save action to repair it. A
successful Pause writes a valid Pause intent to the same record.
Release still goes through its separate checks and confirmation.

The host test injects a full-length intent with a damaged complement.
The scheduled load stays off during restart, a failed Pause repair
and the successful repair. A second restart confirms that the repair
survived, the equipment revision and climate targets were retained,
and the controller stays paused until an explicit release. The
browser test verifies that a settings fault with the Pause save
warning enables only the Pause action on the operation button.

## Founder timed reservation readback

The .383 host tests changed a stored event byte, blocked the budget read
and removed one schedule journal byte after writes reported full lengths.
Earlier code accepted both manual commands and continued the automatic
schedule. The new checks rejected both commands and paused the schedule.
The GPIO adapter counted no rising command, including within a single pass.
The event ledger became unavailable on a mismatch. A failed budget check
reported that repair was needed. Retry did not start a pulse.

The verifier allocates one record-sized buffer before the write and
releases it after comparison. A failed allocation blocks saving. This
avoids an extra journal-sized buffer on the loop stack. Physical flash
latency, heap margin, interrupted writes and loaded cutoff remain open.

## Founder Pause and release write order

Founder .382 checks the saved intent length and bytes immediately after
the write. It reads the Rest byte back even when Pause was cached.
The host fixture changed each of the 40 release bytes in turn, simulated
a failed intent read, truncated a Pause record and changed the cached
Rest value in storage. None of the affected releases succeeded.
A failed readback of the final Rest byte triggered a separate Pause intent.
A simulated reboot stayed paused after that intent was saved.

When both the final readback and the compensating write failed, the
running controller held Pause and reported `pause_save_failed`. The host
test explicitly saved Pause again before restarting. This double fault
does not establish durable Pause across an immediate power cut.

Founder `.213` closes the stored Rest gate before a fresh release can
replace a Pause intent. It saves both zero fan requests before writing
Run intent and opens the Rest gate last. Pause stops drive immediately
and attempts both independent Pause writes before saving the fan requests.

The controller host test restarts a configured controller during an
active schedule after a failed Rest write on Pause and after a failed
final Rest write on release. It verifies that the surviving Pause
record blocks automatic operation, that a fan save failure blocks
release, and that a separate successful release restores eligibility
on restart. A full-length intent record with a damaged complement
keeps the controller paused and reports an application settings fault.
Physical interrupted-write validation remains open.

## Founder loop stage limits in bench reports

Offline reports can cap selected since-boot loop-stage peaks with
`--max-loop-stage-us STAGE MICROSECONDS`. Every selected stage must have
a typed value in every status sample. Host fixtures cover missing,
invalid and over-limit readings and reject invalid or duplicate limits.
A Board 2 interim report reproduced the recorded web peak of
2,444,585 microseconds and rejected a one-microsecond lower limit. This
exercises the report boundary on the existing sensor workload.

## Founder compact MQTT status diagnostics

Founder `.212` shows the number of compact MQTT status sends in System
and includes the typed count in the diagnostics download. The browser
fixture verifies the count next to total sends and hides a malformed or
inconsistent count.

## Founder incomplete Pause persistence warning

Founder `.211` reports an incomplete Pause save as a health warning while
the live outputs remain off. The controller host test energizes a configured
switch, fails the operation intent write and verifies zero drive, runtime
Pause and the warning after Stop all. A subsequent successful explicit
Pause clears the warning. The browser fixture records the typed warning in
diagnostics and verifies that the retry sends a Pause request while the
release confirmation stays closed.

## Founder full MQTT status qualification in offline reports

The offline broker report can require evidence of full status publishes.
It needs complete typed status and compact counters, a positive total
publish delta and a zero compact delta. Fixtures cover a historical
compact publish before recording, a new compact publish, no progress,
and missing, decreasing or inconsistent counters.

## Founder compact MQTT status under the packet budget

The Founder host fixture builds a status with seven configured slots,
42 rules and a full event ring. Full HTTP status retains all the detail.
With the MQTT packet budget, the same configuration produces a marked
summary retaining board and boot IDs, the current equipment revision,
Pause and selected signals. The summary fits the payload allowance.
Another fixture checks the full MQTT payload when it fits and an error
when even the summary cannot fit. Simulated transport verifies that a
successful summary is counted as both a compact and a status publish.

## Founder virtual sensor OTA receipt

The OTA checker can hash the named virtual-sensor export and require a
previous digest. It keeps the virtual settings revision, controller
identity, boot and Pause stable across the export window. Mocked tests
cover changed contents, a wrong board and a revision or health change.
A read-only Board 1 check on `.190` compared both equipment and virtual
sensor digests on the same paused boot. The virtual-sensor revision
was 44 and the export had no named sensors.

## Founder named virtual signal evaluation time

Founder `.209` evaluates all inputs to a named virtual sensor with one
monotonic clock sample. Status, Signals and history likewise give their
physical and virtual snapshots the same timestamp. The host advances the
clock during serialization at the freshness limit of two physical inputs
on separate sources. The selected physical input and named VPD stay
available together, then both become stale when the next response starts.

## Founder shared timestamp for status signal quality

Founder `.208` uses the same monotonic timestamp for selected signal
aliases, the climate preview and detailed physical devices in a status
response. A selected sample that crosses the freshness boundary between
sensor passes retains its source and age but the response marks its value
unavailable. The environment shorthand and legacy temperature and
humidity fields follow the same gate. The host checks both sides of the
boundary and confirms that status does not change the underlying cached
sample.

## Founder consistent physical signal freshness snapshots

Founder `.207` uses one monotonic timestamp when serializing physical
measurement rows. Device validity, age, individual quantities and derived
air VPD use the same freshness boundary. The history capture passes its
own timestamp to both the physical signal and air VPD visitors. The
device host fixture moves the clock across the ten-second boundary while
serializing and then reads both history visitors with the original capture
time. The next ordinary device read reports the sample as stale.

## Founder secondary OTA slot in first-flash packages

The offline first-flash verifier requires a single secondary application
slot after ota_0. The slot must start on a 64 KiB boundary, cover whole
flash sectors, fit the checked application and stay within the board's
flash capacity. Synthetic packages exercise missing and duplicate slots,
alignment, size and overlap. The real package uses the platform's
default 16 MiB table and passed offline verification.

## Founder MQTT snapshot failure checks in offline reports

The offline bench report can require zero new status and virtual-signal
build, oversize or send failures. It requires both counter sets for each
recorded status. The recorder can capture a zero virtual counter baseline
when firmware reports the explicit successful-send count at zero and has
yet to attempt a virtual snapshot. Tests cover unchanged pre-existing
failures, a new failure, a counter decrease and incomplete samples.
Combine the failure option with the separate send limits to prove that
both streams sent snapshots during the recording.

## Founder MQTT publish diagnostics in System

Founder `.206` shows independent status and virtual-signal build and send
timings, failures and successful send totals. The diagnostic download
preserves both sets of unsigned counters, including a valid zero, while
excluding private or unrecognized fields. Browser fixtures cover absent
legacy metrics, valid timing and counts, malformed values and an injected
private field.

## Founder post-update boot and health checks

The read-only OTA checker can require a valid boot ID different from the
preflight ID and verify health and settings status. The tests cover a new
boot, a missing ID, an unchanged boot, invalid health fields, and a health
change during the equipment export. Board 1 on `.190` passed the health
and equipment check in Pause. Its existing boot ID was rejected when used
as preflight evidence for a requested new boot.

## Founder first-flash OTA metadata layout

The first-flash verifier requires a single OTA data partition of exactly
two sectors at the address where the package places `boot_app0.bin`.
That standalone component must occupy both sectors. Tests rebuild the
matching merged table and manifest fingerprints, then reject absent,
wrong-type, misplaced, undersized and duplicate OTA data partitions.
A truncated component also fails with its updated manifest fingerprint.
The local Founder first-flash package is verified with the same code.

## Founder explicit Pause during output interlocks

Founder `.205` accepts explicit global Pause and Stop all at the dispatcher
while WLAN setup, a connection trial or OTA has already parked the outputs.
The host starts a schedule, parks it during a connection trial, proves
that release remains blocked, persists a local Pause and clears the trial.
A separate phase persists a deadline-bound MQTT Stop all while the OTA
inhibit is latched and verifies Pause and zero drive after a simulated
restart. HTTP setup-interface and direct AP authorization tests still run.

## Founder MQTT output replay window

Founder `.204` reserves boot-bound MQTT command IDs until their deadlines.
The controller host test energizes a configured switch, stops it and
evicts the old ID from the ordinary recent-ID cache with separate stop
requests. The same MQTT packet still fails before an output write. The
test fills all 16 reservations, verifies that a new output command fails
while an explicit remote stop still succeeds, and retries that output
command after expiry with a fresh deadline. It checks the 60-second
boundary and confirms that a backward correction cannot reopen an expired
deadline. The durable timed-device event journal remains active.

## Founder operational POST origin checks

Founder .381 checks a nonempty `Sec-Fetch-Site` independently of Origin.
The host tests rejected `cross-site`, `same-site`, `none` and an unknown
value both with a matching Origin and without Origin. A foreign Origin
still failed with `same-origin` metadata. All four operational POST routes
returned 403 before the application read any body argument. The test also
verified unchanged Pause, output counters and stored bytes. Matching
headers and native requests without either header still worked. This
browser check provides no operator identity. Real network timing is open.

From `.203`, Founder validates a nonempty browser Origin on control and
the three JSON POST previews before copying the body. The host test sends
opaque, foreign and lookalike origins, a mismatched scheme or port and a
path-bearing value to each route. The rejected requests leave Pause,
outputs and stored settings unchanged. The controller accepts the same
command ID with the matching HTTP origin, accepts default-port and
hostname case differences, and accepts a stop from a native client with
no Origin header. The separate direct AP tests cover its local header
and setup-interface checks.

The .389 host regression reads the entire operational POST route map.
It covers eight handlers, including climate score, history recipes, sensor
redundancy and configuration restore previews. Each foreign origin or
site policy rejection returned 403, non-JSON media returned 415 and
a declared 65,536 bytes returned 400 for control or 413 for the other
routes. All rejected requests avoided application body reads. The host
adapter does not measure time spent parsing the request in WebServer.

## Founder MQTT status privacy

Founder `.202` keeps the board IP and broker hostname, port and username
in local status. The MQTT network test checks which status view the
publisher requests and verifies the broker-field filter with a configured
session. The application suite checks the serialized local and MQTT views
and verifies that the MQTT snapshot still carries the same controller ID,
boot ID, equipment revision and connection state.

## Founder MQTT publish qualification

Founder `.201` exposes separate counters for successful status and
virtual-signal MQTT client sends, including a zero baseline. The host
transport fixture verifies that failed builds, oversize skips and socket
write failures leave the corresponding count unchanged. A subsequent
successful send increments only that stream's count.

The recorder's offline `--max-mqtt-status-send-us` and
`--max-mqtt-virtual-send-us` checks each require a positive observed
counter delta and a since-boot send peak within the configured cap.
Fixtures cover both passing streams, missing or stationary counters,
counter decrease or saturation, and missing or over-limit send peaks.
An older recording stays readable without the new options. QoS 0 send
success is measured at the controller. Broker and subscriber acceptance
still requires a live test fixture.

## Founder required MQTT boot session

Founder build `founder-dev.20261204.200` rejects an unbound or stale MQTT
release, timed start, device setpoint, positive PWM fan demand or RTC
configuration before duplicate tracking. The controller host suite simulates
a reboot, tests missing and stale IDs with storage and output writes held
constant, and sends the same command ID with the current boot ID to exercise
the accepted path. Local HTTP release and deadline-bound MQTT stops still
work without the boot ID. A timed start still uses a single clock sample
and honors the 60-second deadline ceiling and durable pulse event reservation.

The sibling dashboard's `publish_and_wait` at `47ca083` still sends the
legacy command payload, `cmd_id` and expiry. It stores the Founder
telemetry, and already correlates ACKs by controller and command ID.
Its legacy release omits the boot ID and its fan override omits the
Founder fan channel. A Founder-aware client needs to capture the
observed ID when reviewing a command and use the Founder fields. The
[API contract](api.md#current-founder-esp32-s3-api) specifies the
migration. Live broker reconnect and broker policy qualification are pending.

## Founder reviewed operation release

Founder `.199` ties browser confirmation to the boot session and
equipment revision that the user reviewed. A changed status disables
an open confirmation. The actual command carries both values, so the
controller can reject a change between review and dispatch.

The browser fixture checks changed revisions and a changed boot
session at the same revision. Neither case sends a control request.
The controller host rejects stale boot IDs and stale or malformed
revisions before updating Pause, storage or command tracking. The
valid confirmation succeeds with the same command ID after rejection.
The Founder S3 build, controller host runner, embedded JavaScript
syntax and all ten browser suites passed.
The `.199` first-flash package from clean commit `2bbe219` passed
offline verification. Its merged image SHA-256 is
`dbd05f388a62476b226637013f077e7a16dc4708a5d63f195163151e01f2667d`.

## Founder recorder output evidence

The recorder stores the Pause flag and the seven named duties from each
successful read. The offline `--require-recorded-pause` check
requires explicit confirmation in every status sample. The report
checks numeric zero, all seven names and a boolean Pause value.
Existing recordings can still be analyzed with their previous criteria.

The simulated tests cover missing output evidence, wrong types and
nonzero duty. Board 1 supplied seven matching samples in a read-only
30.16-second run on the pinned `.190` boot. This records the controller's
reported output state. Electrical acceptance remains a separate bench measurement.
The 114 Python tests and four profile examples passed. The `.198`
checkpoint also passed all three PlatformIO builds, both host runners,
ten browser suites and the compile-only legacy pump job.

## Founder virtual MQTT telemetry acceptance

Founder `.198` reports virtual-signal snapshot build, size, send and
failure metrics separately from the full status snapshot. The host
fixtures cover a successful non-retained snapshot, unavailable
signals, packet caps, separate periodic passes, library publish
failure and recovery. The existing status topic and its counters
continue to pass their earlier fixtures.

Simulated recorder samples demonstrate separate peaks and counter
deltas for both topics. The recorder copies only typed timing and
failure fields. Live delivery through the test broker remains open.
The Founder build and image check, controller host runner, ten browser
suites, 113 Python tests and all four profiles passed.

## Founder exact sensor and virtual binding acceptance

The device fixture uses two SHT4x sensors at the same address on
separate mux lanes. It checks loss, stale detection, recovery and a
swap of the simulated readings between lanes. The existing source IDs
continue to resolve the respective lane.

The virtual sensor fixture restores two complete exact VPD input pairs
from a backup. Selecting a third physical source during a simulated
loss leaves the first definition unavailable and the independent
definition at its original value. Republishing the missing pair
restores its VPD. Bench acceptance with the two fitted pairs remains open.

## Founder curated profile examples

Four checked-in profiles pass JSON Schema v1 and the Founder HTTP
binding preview. The controller host fixture verifies that each
preview preserves Pause, all seven output duties, the equipment
revision and stored configuration. The two observation examples
declare sensor roles only. The temperature and humidity fan examples
declare explicit operating assumptions and fallback. Installation
qualification remains open. [Example guide](PROFILE_FORMAT.md#example-profiles)

## Full-width aggregate history capture

Founder .249 retains one byte per live series in each of the three PSRAM
aggregate tiers (192 bytes in total). Before writing, it checks the cached
slot against the current source and metric. A mismatch takes the existing
lookup and allocation path. The host regression reorders live slots while
aggregate series with similar identities still retain earlier measurements.

The [host benchmark](../tests/controller/history_capture_bench.cpp) measures
2,000 captures into all three production tiers with 64 valid series and
30-second simulated spacing. It verifies the final mean for every series in
every tier and zero omissions. The table shows median elapsed time over seven
runs on the Windows host, compiled with Zig 0.15.2 C++17 at `-O2`.

| Live series order | Before (.248) | After (.249) |
| --- | ---: | ---: |
| Stable | 128.277 ms | 3.298 ms |
| Reversed after the tiers were populated | 144.754 ms | 4.269 ms |

Compile with `zig c++ -std=c++17 -O2 -Isrc tests/controller/history_capture_bench.cpp -o history-bench.exe`.
Run once without arguments and once with `--reverse`. These measurements cover
aggregate capture only. The device's `history_capture_timing` includes sensor
and output collection and is the appropriate evidence for an ESP32-S3 result.

The `--with-live` mode also advances the live ring and submits all 64 source
IDs each time before capturing the three tiers. It uses preformatted IDs.
Using the same compiler, fixture and seven runs, .249 took 55.656 ms and .250
took 6.616 ms (medians for 2,000 captures). The live writer checks the next
expected slot's source and metric before falling back to its full lookup.
A regression writes all 64 metrics in reverse order, verifies each stored
value and retained count, and checks that a new source at capacity is omitted.

Founder .251 limits initialization of a newly assigned aggregate series to
the currently retained slots. Future slots are cleared when the ring advances.
The regression preloads stale values, resets the tier, adds a series, and
checks historical gaps, later empty buckets and ring wrap. In
`--first-capture` mode the host benchmark measures a single 64-series capture
after resetting all tiers. Median elapsed time across seven runs was 132 µs
on .250 and 100 µs on .251.

## MQTT and dashboard readback on Founder .388

The same bounded readback helper now checks equipment, broker, external
input and shared layout writes. It reserves a second buffer before changing
storage and clears the temporary broker bytes before returning. The extra
buffer is at most 512 bytes for input bindings and 8,206 bytes for layout.
The broker limit includes the optional 3,072-byte CA and its terminator.

Host injection of a stale broker record left the prior session connected
with no new publication. Truncated TLS settings preserved the prior host.
An unreadable binding update kept the prior input bank, marked it uncertain
and allowed an explicit save of the same bindings. Layout save and reset
both reported failure on stale bytes. The prior revision remained readable.
An uncertain write may still reach storage. Check the saved settings on
reload. The tests do not establish physical durability or target heap margin.

## Small settings on Founder .387

The host originally accepted a time zone change even when the new record
was unreadable. The fixed-record helper compares the exact bytes on save.
An unreadable, shortened or different record (including a valid complement
for another value) keeps clock readiness false. An uncertain RTC policy
disables calendar access until repair or successful reload. The test also
covers failure while disabling a previously enabled RTC.

An unverified climate target, source pair or panel setting leaves its prior
RAM value in place. Climate checks report the failed save. A new explicit
save can repair it, including reselecting automatic inputs. No persistent
format changed. These tests exercise simulated storage only.

## Equipment readback on Founder .386

A simulated store returning the requested length used to let a configuration
with `start_plans` succeed even when its bytes could no longer be read.
The assignment and first-clock baseline paths now reserve a verification
buffer before writing, up to 12,288 bytes. They compare length and contents
before accepting the write. The stored JSON and backup formats are unchanged.

The host rejected an unreadable record, truncation and a same-length name
change that still parsed. The running revision stayed unchanged in Pause.
An explicit clean save succeeded. Loss of readback when establishing the
initial clock baseline also held Pause and prevented a simulated pulse.
The failed comparison cannot undo a write already accepted by NVS.
Physical persistence, power cuts and the extra heap peak need bench evidence.

## Founder dashboard transfer

Founder .384 retains two client handles, response headers and offsets.
Only operational dashboard GETs use this path. The loop advances one
response per pass with a single nonblocking write of at most 16 KiB,
alternating clients. Each response has five seconds from dispatch.
A third simultaneous download receives HTTP 503 with `DASHBOARD_BUSY`
and `Retry-After: 1`. A browser may require a manual reload.

The host socket adapter reproduced both the 385,103-byte identity body
and 106,124-byte gzip body under partial writes and temporary backpressure.
A stalled first transfer allowed status and the second download to finish.
Deadline expiry across millisecond wrap and a broken socket both released
their slots. The browser suites ran on the same byte-verified fixture.
On-device socket lifetime, throughput and loop latency remain unverified.
The framework still parses incoming requests synchronously.

Since .385 local status includes `dashboard_http_timing`. The two slots
share an `active` gauge. Saturating counters count bodies accepted by the
local socket (`completed`), expired slots (`timeouts`), header or socket
failures (`errors`) and requests refused for lack of a slot (`busy`).
Socket acceptance cannot prove receipt by a browser. The boot peaks cover
time from admission through close (`max_elapsed_ms`, including waiting)
and one call advancing a slot (`max_step_us`, including close on exit).
MQTT omits this object. The .389 host fixture also injects an interrupt
after three header bytes and a zero-byte send after seven body bytes.
The interrupted response and the download following the disconnect both
match the original header and gzip payload byte for byte. Across the
fixture, 14 transfers completed, two failed, one expired and one was
refused. Both slots were free after recovery.

The recorder retains these seven numeric fields on status samples.
`dashboard_http_window` lists the first and last valid counters, the number
of valid samples and independent maxima. The active peak is sampled and
can miss short transfers. Timing peaks can predate the recording. Counter
deltas require two complete observations, consistent cube and boot IDs,
monotonic counts and no saturation. Older captures return a null window.
These optional observations do not change the qualification thresholds.

The Founder build generates a gzip representation of the operational dashboard.
Both representations are served directly from program memory. Clients offering
gzip in an unweighted encoding list receive the compressed representation, and
the route sends `Vary: Accept-Encoding`. Provisioning serves its existing
separate page. The host route test decompresses the actual HTTP response and
compares every byte with the identity response.

Generate a browser fixture and run the concurrent check locally:

```sh
python tests/controller/run_tests.py --blank-output blank.json --dashboard-gzip dashboard.html.gz
node tests/controller/check_dashboard_transport.cjs --blank blank.json --dashboard-gzip dashboard.html.gz
```

Two independent Chromium contexts requested the same compiled dashboard over
loopback and polled synthetic status. Each navigation reported matching encoded
and decoded body sizes. The event test also verifies that a closed log builds no
rows, navigation away releases them and reopening renders the current log.
Physical WLAN latency, simultaneous S3 requests and output cutoff timing under
load still require bench measurement.

## Founder fixed history allocation

Record with `--snapshot-route memory_blocks` and evaluate the log using
`python tools/record_soak.py --report LOG --require-full-history-storage`.
The gate requires at least one memory read, a complete diagnostic for every
read, and all four allocated objects adding up to the advertised PSRAM budget
in every snapshot. Older firmware without the fields cannot pass this gate.

For .344 add `--max-history-psram-bytes 1159176` to check its compiled
fixed allocation budget. This option checks the largest declared budget
across all memory reads. It requires complete evidence on each read. Use
both options to verify the budget and that the objects were fully allocated.
The .327 workload contained no memory-block reads, so replay reports zero
samples and a null maximum for this check.

On 9 December 2026 the S3 ELF type sizes were measured with the target
debugger offline. The live ring occupies 34,528 bytes. The daily, weekly,
monthly and sample-age objects request 301,528, 351,256, 749,080 and 15,360
bytes of PSRAM, totalling 1,417,224 bytes before allocator overhead. The
native test used 34,536 bytes for the live ring under the host ABI.

The host test called the production history allocation path with zero
through four successful allocations. The live route stayed available.
Each allocated tier served its catalog. Missing tiers reported
`available: false` and returned HTTP 503 for a selected series. Repeated
initialization reused existing blocks. The memory snapshot stayed under
512 bytes; replay also covered partial and older snapshots. These figures
measure fixed objects. Response-buffer peaks, allocator fragmentation and
sustained latency still need target measurements.

## Founder history capture timing

Founder `.197` measures the live capture and all available aggregate
updates separately from the history HTTP requests. The host fixture
checks two captures with different durations across the 32-bit
microsecond boundary. It also checks that intervening loops leave the
counters alone and that initialization resets them.

The recorder copies typed capture timing into the log. The optional
`--max-history-capture-us` report check applies the requested since-boot
peak cap and requires a capture during the recording. The simulated
cases cover equality, an excessive peak, a stalled or regressing count
and missing or malformed timing. The [populated Board 1 recording](board-bringup.md#board-1-history-capture-timing-on-founder-248)
later supplied four individually observed captures.
The Founder build and image check, controller host runner, ten browser
suites and 113 Python tests passed.

## Founder aggregate retention acceptance

All three aggregate recorders were tested across an uptime wrap and
a backwards wall-clock correction within the first bucket. Their
cadence, counts and completed rolling means followed uptime. Calendar
summaries excluded the inconsistent bucket, and the following bucket
used the corrected clock. Existing fixtures cover retention capacity,
gaps, expired series reuse and daylight-saving boundaries. Full-length
physical recordings remain open.

## Founder sensor dependency acceptance

Founder `.196` names the existing dependencies that lock a named
sensor. The editor lists directly bound rules and rules using the
affected comparison or dew point margin of a dependent sensor.
The deletion command stays unavailable while the controller reports
the reference as in use.

The browser fixture distinguishes a temperature comparison from air
VPD on the same dependent sensor and verifies that blocked removal
sends no command. Existing diagnostics fixtures distinguish readings
from two same-address physical sensors and retain the exact source
and its configured dependents when one sensor disappears.
The Founder build and standalone image check, embedded JavaScript
syntax and all ten browser suites passed.

## Founder startup diagnostics acceptance

Founder `.195` reports whether the saved climate preview inputs and
legacy target values are usable. A corrupt record falls back to defaults
and the warning links to System. The diagnostics export retains the
two typed results.

The host starts with a truncated climate record, a non-finite target,
no sensors, no OLED and no valid wall clock. It checks normal storage
and driver readiness, Pause on entry and a successful manual release of
the unassigned fixture. It checks a failed repair, a successful repair
and reload. Earlier storage, output and OTA fixtures still verify
blocked release when required prerequisites fail. The browser covers
the optional warning, unchanged release controls and export filtering.
Physical sensor and display removal and reset checks remain open.
The Founder host runner, ten browser suites, 112 Python tests, embedded
JavaScript syntax, Founder build and standalone image check passed.

## Founder CI acceptance

The branch workflow for `15760a3` passed the legacy V1, Founder S3
bring-up and Founder S3 application builds, the two host runners, all
ten browser suites, JavaScript syntax, routes, profiles, recorder, OTA
and package checks. The embedded pump job compiled the test program
with upload and execution disabled. [GitHub Actions](https://github.com/grovahome/grova-cube-firmware/actions/runs/47321873720)

The local Founder `.192` first-flash package was assembled with
PlatformIO's Python from the same clean commit. Offline verification
passed for the merged image and its components. The merged image
SHA-256 is
`efbeda364561e9eec56c734cb385855f13766cb398374bbe0e963d769b33cedc`.

## Founder nested condition editor acceptance

Founder `.194` keeps focus in the group when a condition is added or
removed. The browser test adds a condition with the keyboard and removes
it by touch at 390 px. It checks the focused operator, expression display,
branch verdicts, disabled writes during simulation, and the rejection
of a calendar condition combined with clock-independent automation.
After a valid save in Pause the fixture reloads the same group.
The Founder S3 build, JavaScript syntax and all ten browser suites
passed.

## Founder history ring pruning

Founder `.193` tracks the count of finite samples retained for each
live series. Advancing a capture checks the outgoing value once per
active series. Replacing a value within the same capture adjusts the
count for both the previous and the new value.

The ring suite covers finite replacement, non-finite replacement,
expiration of the last valid sample, immediate slot reuse and a full
120-capture series across rollover. The controller host runner also
checks the existing live history and aggregate APIs with the same policy.
The Founder build and image verifier passed. The build still reports
126,348 bytes of static RAM, matching `.192`. Hardware capture timing
remains open.

## Founder dashboard cards and chart acceptance

Founder `.192` exports the plotted aggregate means for one or two
selected series. The CSV names each source, signal and unit. A browser
fixture checks a comparison bucket with a different uptime, an unknown
or inconsistent clock, empty readings and an unavailable tier. The
existing tests cover compatible units, live range and CSV agreement,
keyboard point selection, gaps and rolling in-window event markers.

An open event timeline updates with new status data. Its two identical
sensor-loss records at the same uptime remain individually identifiable
by sequence number. Date-free events use the elapsed chart time.

The dashboard card fixture checks one column at 320 px, two columns
at 390 and 768 px and three columns at 1180 px. Age, exact source, stale
and offline states, keyboard navigation and the source-specific history
link have browser coverage.
All ten browser suites, the Founder host runner, 112 Python tests,
embedded JavaScript syntax, portable profile validation and the
Founder build and standalone image checks passed.

## Founder dashboard background polling

Founder .338 also defers building the System diagnostic rows while another
view is active or an enclosing disclosure is closed. Status acquisition and
the warning list continue. A Chromium mutation observer on the diagnostic
rows recorded zero changes during a status update under a closed disclosure.
Opening the panel displayed the current rule-input counts. Following a warning
from Overview displayed the updated missing-reference count and focused the
diagnostic rows. These browser checks use simulated controller responses.
All twelve UI suites passed. Two additional browser contexts loaded the gzip
dashboard from the successful Founder S3 build (102,501 bytes compressed,
372,538 bytes decoded). Loop timing on a physical Core remains to be measured.

Founder `.191` skips automatic status and history requests while the
dashboard tab is hidden. Returning to the tab gates the controls until
a fresh status response arrives. When a previous status read is still
pending, the page waits for it to settle before starting the new one.
It also detects a changed boot session when the reported uptime is
larger than on the last visible update.

The mocked browser holds a status reply across a visibility change
and checks that control stays gated until the follow-up response. It
also checks hidden status, live history and aggregate timers, history
reset after the simulated restart and the absence of control writes.
All ten browser suites, both host runners, embedded JavaScript syntax,
all three PlatformIO builds and the standalone Founder image check passed.

Founder `.246` also gates follow-on live, summary and daily history reads
when a pending status or catalog response arrives while the tab is hidden.
An interrupted aggregate refresh becomes eligible again on return. The
mocked browser completes an in-flight status read reporting a new boot
session while hidden, checks zero additional history requests, then
verifies that live and daily reads resume when the tab becomes visible.
The history suite also holds a weekly catalog response, checks zero
series reads while hidden, and checks that both series load on return.
All ten browser suites, embedded JavaScript syntax, the Founder build
and standalone image verification passed.

## Founder paused digital timer counter

Founder `.247` reports a zero `timed_digital_cutoff` baseline before the
first timer expiry. The recorder keeps the counter and treats lag as
measured only after an expiry. The separate `--require-no-timed-cutoffs`
offline check requires a complete counter series and zero observed count
increase over the samples. This catches an unexpected expiration between
ordinary paused status reads. The firmware counter covers timer expiry;
the electrical cutoff and other stop paths still need physical evidence.

The controller host test checks the zero baseline while an HTTP send is
in flight and the increment after the timed output expires. The recorder
fixtures cover an idle counter, a previous expiry, a new expiry, missing
and contradictory data, a decrease, and saturation. The retained Board 1
`.190` reference correctly failed this optional check because none of its
61 samples contains a timer counter. The Founder build, controller host
suite, 80 recorder tests, diagnostics browser test, HTTP route checks and
local first-flash package verification passed.

## Founder bench I2C root scan continuity

The recorder retains root scan completion, root-scope and probe transport
counts from status. `--require-clean-i2c-root-scans` requires valid counters
in every sample, the same `available` or `absent` mux state, a rising scan
completion count and no new failures. Missing, decreasing and saturated
counters cannot qualify this check. Sensor-level qualification remains
available through the recorded exact source checks.

The 81 recorder tests passed. Fixtures include normal scans on a mux and
a direct bus, stalled scanning, a changed mux state, both failure counters,
a counter reset and incomplete data. Board 1 `.190` supplied all 10
counter samples over 45.17 seconds with five new completed scans and
zero new root-scope or transport failures. Board 2 `.156` supplied all 19
samples over 90.12 seconds with nine new completed scans and zero new
failures after power was restored.

## Founder interim soak checks

The offline recorder accepts `--interim` for open recordings. It uses
the latest complete row as the end of coverage for monotonic status,
wall-clock status and workload-route gaps. A checked open recording
reports interim status health separately from completed status acceptance.
Aborted and short finished recordings still fail qualification.

The simulated tests cover healthy and unhealthy samples, status read
errors, late workload reads and missing workload coverage near the end
of the recorded portion. The interim check passed on the running Board 2
sensor recording after 617 healthy samples. The 86,400-second duration
check correctly failed while the recording was open.

## Founder aggregate ranges in the measurement chart

Founder `.190` adds diagram ranges of up to 24 hours, seven days and
30 days using the existing mean buckets. A second series of the same
quantity aligns on bucket uptime. Invalid buckets remain gaps, and a
late reply for a previously selected range cannot replace the chart.
The live evaluation and target controls between Events and Outliers
are now collapsible under **Auswertung und Zielbereich**.

The browser tests switch between all four data sources, compare two
sensors with gaps, change the range during a pending request and handle
an unavailable monthly tier. The read-only Board 1 endpoints confirmed
the five-minute, half-hour and hourly bucket contracts. A mobile-width
browser running the new page read and plotted genuine Board 1 values
in all three aggregate ranges and collapsed the analysis controls.

The controller host suite, all ten browser suites, 111 Python tests,
JavaScript syntax, portable profile validation and the Founder build
passed. The verified application image contains ELF SHA-256
`60ed9d692d3beeeb66006228e452b4bbac97adc0fed28bd5b426b8dd460bcd3f`.

## Founder explicit manual hardware time

Founder `.189` can store confirmed browser time in the enabled RV-3032
while paused and without valid NTP. Temporary manual time remains the
default. An explicit hardware write is verified before changing the
running manual source. A failed verification attempts to reassert the
RTC STOP bit. A later NTP update replaces the manual source.

Host tests cover an absent or disabled RTC, the calendar range, a failed
write with the old time preserved, a successful write, NTP takeover,
and a readback failure through the production driver. App and browser
checks verify the Pause and local command gates and the confirmation
for the hardware write. Physical power-loss retention remains open.

The controller host suite, all ten browser suites, JavaScript syntax
and Founder PlatformIO build passed. The verified image contains ELF
SHA-256 `7dd362b2f3ba74993c441e46bec38b361573231ea2554071267c6c43850b721b`.

## Founder exact stored equipment JSON

Founder `.188` allocates only the stored equipment record length
and validates all its bytes with the same strict object reader used
by HTTP intake. Duplicate keys, appended data and embedded zero bytes
fail the equipment readiness check. The record is preserved for
recovery and the outputs stay in Pause with their assignments cleared.

The controller host suite reloaded valid equipment across all existing
fixtures. It also injected each invalid record into an installation
with a configured fan, checked Pause and zero outputs, then restored
the original record and verified the fan configuration.

The Founder PlatformIO build and application image verification
passed with ELF SHA-256
`27c67062b4333e6c760231e8440e59276b597e694f77e5886e44f339f5c42487`.

## Founder recorder wall-clock coverage

The offline report can verify wall-clock gaps between status captures
alongside the monotonic elapsed-time check. It includes the boundaries
of completed captures and rejects missing or backward timestamps.
Host tests simulate a gap visible only in the wall clock and both
boundaries of the measurement. All 111 Python controller tests passed.

An interim report of Board 2's active capture checked 86 healthy
samples through 2,550.81 seconds in boot session `9eee1c5b831ae75f`.
The largest elapsed and wall-clock gaps were 30.02 and 30.88 seconds.
Both passed the 45-second limits. The 24-hour duration remained open.

## Founder MQTT publishes at most one periodic snapshot per pass

Founder `.187` schedules the compact virtual-sensor publication for the
next loop pass after the status publication attempt. Each pass services
the connected session first. Skipped or oversized status leaves the
virtual snapshot eligible while the session stays active. Disconnection
clears pending work.

The Founder controller host suite verified the separate passes, unchanged
topic and cadence, snapshot build failures, status size limits, persistently
lost connections, and fresh publication after reconnect. The Founder
PlatformIO build and application image verification passed with ELF
SHA-256 `10b40773783351109e1c6f8c5269a4a4a7d0b38a9016aa8cca33969decf9e785`.
Board 1 needs a configured test broker for live timing.

## Founder first-flash application integrity and erased gaps

First-flash verification applies the standalone OTA application checks to
the packaged application bytes. The component and merged-image hashes
remain required. The merged image also checks for erased bytes outside
the declared components. The packager stages and verifies files
before replacing an existing output package.

All 110 Python controller tests passed. The test fixtures cover
invalid application checksums or digests with matching manifest hashes,
unexpected bytes between components and after the application, and
preserving an existing package when staging fails. Real packages
for the `.182` checkpoint and `.186` passed offline verification.
The `.186` merged image SHA-256 is
`c197682e3928e59c275c49e9a29703ec4e1a008ec10d26e88582830514efce14`.

## Founder guided setup handoff

Founder `.186` opens the existing device wizard from either first-time
network choice. Once an assignment is visible in status, the guide
offers the existing profile file input and operation review. The
user can also open the overview for passive monitoring. The guide only
shows while the controller reports Pause and never saves a setting
by navigation alone.

The mocked device and Wi-Fi browser suites cover the direct-mode link,
an empty installation, assignment wizard navigation, focus on the
optional profile input, review cancellation, returning to the overview
and the absence of control writes during this flow. The hardware
first-time onboarding check remains open.

All three PlatformIO targets, all ten browser suites, JavaScript
syntax, 107 Python tests and portable profile validation passed.
The Founder image verified with ELF SHA-256
`d7f091c173f5cda68abf2ebeb80ab0723be7d0795dc03399c76cbf0a0cf4717b`.

## Founder direct access commissioning

Founder `.185` persists direct access after a successful Pause write.
A single versioned Wi-Fi record holds either the direct choice or
validated station credentials. The AP stays available through failed
network trials and restarts in direct mode. On successful station handover
it serves provisioning during the existing five-second address notice,
then closes. The older Wi-Fi record continues through the station path.

Host integration covers failed Pause and Wi-Fi writes, reboot, corrupt
records, requests on the wrong interface or HTTP authority, station
handover, direct status and history, and paused control. The OLED host
suite opens its ordinary menu in direct mode and displays network
credentials on the Network page. An active direct AP supports existing
clock-loss automation rules after prior time qualification.
Browser tests confirm the direct choice, the pause message and the
local link. The physical first-time phone and radio checks remain open.

All three PlatformIO targets, both firmware host suites, all ten
browser suites, JavaScript syntax and 107 Python tests passed.
The Founder application image verified with ELF SHA-256
`28e030b5dc2b35a19aa904351f8c51c5740921fc8797670c55a41101fe94e6d9`.

## Founder profile preview memory

Founder `.184` reads candidate IDs and quality directly from the physical
and named measurement caches at a shared observation time. Candidate
ordering, unavailable physical VPD and the 12 KiB candidate limit are
preserved. Import releases the candidate document after validating
bindings and builds the proposed equipment in the response document.
The usual read-only equipment validator checks that same object.

Host tests cover stale physical candidates, unavailable air VPD,
same-quantity sensors on separate mux lanes, eight named candidates
against the Signals snapshot, a 48-source preview and candidate cap
rejection. Import tests verify Pause, durable settings and the existing
draft and error response contracts.

The Founder PlatformIO build, controller host suite, 107 Python tests,
profile validation, JavaScript syntax and ten browser suites passed.
The Founder application image verified with ELF SHA-256
`79e54ae7b636543177d87554bdb044f7fcad0c6841be324d3acd311b5248160e`.

## Founder bench recording boundaries

The paused recorder requires a boolean health flag and a string warning
before accepting a status sample. Invalid first health data ends
preflight before any workload request. The offline report accepts an
open or interrupted log for interim analysis and rejects a second start
or records following a terminal entry in the same file.

All 107 Python controller tests passed. The report read Board 2's
active recording through 870.08 seconds with 30 samples, nine successful
workload routes, zero status errors and the pinned boot session. The
report marked the recording incomplete while the recorder continued.

## Founder compact virtual-sensor snapshot memory

Founder `.183` builds the compact virtual-sensor snapshot for Signals
and MQTT with the same reusable JSON row as the detailed status view.
The compact output retains its 16 KiB cap and measures each row before
appending it. At eight configured virtual sensors the host suite compares
the Signals response to MQTT telemetry and checks a failed write in
the last row. The HTTP handler returns 503 and recovers on the next read.
Standalone telemetry preserves the previous output when construction fails.

All three PlatformIO targets, both firmware host suites, the embedded
JavaScript syntax check and all ten browser suites passed. The Founder
application image verified with embedded ELF SHA-256
`7d4465ae08028a83ca3ac0b9a9973e7a1ef1f63e80e4b582fc2e92078179c049`.
The physical memory comparison remains open.

## Founder broker bench report limits

The offline reporter checks separate TCP dial and protocol handshake
peaks since boot and the lowest sampled connection worker stack margin.
It can also require a sample with an active MQTT session. Simulated
coverage includes boundary values, a zero-duration handshake, missing and
malformed metrics, a saturated duration and an unobserved session.
An empty history or snapshot response now fails the workload at capture
time and in reports of earlier recordings, even if a previous request to
the same route succeeded.

All 105 Python controller tests and portable profile validation passed.
A read-only Board 1 preflight on `.182` completed three healthy status
samples, with three valid sensors and the expected boot ID. The MQTT
qualification report correctly failed all four checks because no broker
was configured or observed. [Hardware record](board-bringup.md#bench-availability-on-4-december-2026)

## Founder zero baseline for untouched HTTP routes

Founder `.182` explicitly declares that routes with no recorded responses
have no timing entry. The recorder captures that baseline for selected
history and snapshot workloads and can confirm a positive counter delta
after the first read. Older statuses and a malformed timing entry supply
no zero baseline. Simulated coverage includes all cases.

The Founder host suite, 50 recorder tests and five route checks passed.
The PlatformIO build passed and image verification matched the
embedded ELF SHA-256
`6eedaf9b629ace610bd379bbc37cc567551ba83b4abdcf5f2cc8c6746b28f2cc`.

## Founder roadmap checkpoint on 3 December 2026

All three PlatformIO targets built successfully. The legacy pump
bench suite compiled, with execution reserved for the hardware bench.
Both firmware host suites, all ten browser suites, the embedded
JavaScript syntax check, 103 Python controller tests and portable
profile validation passed.

The standalone application and the first-flash package built from
clean source at `b3cf2d5ad0b8cac48f5820e31d51f0ce5d3938bb`
passed their offline verifiers. The merged first-flash image SHA-256
was `9328038d0f1e73c44e1150c1e4a86ecb47df2f8b879d0abc76d1b85d13177e31`.

Board 1 accepted the separate verified `.182` application via the
normal OTA path, with matching equipment and all outputs paused.
Its 50.08-second smoke passed all nine route-counter checks. Manual
clock behavior without NTP and live MQTT broker timing retain
software evidence. The sensor-only soak continues on board 2.
[Hardware record](board-bringup.md#board-1-routine-hardware-checks)

## Founder browser time while paused

Founder `.181` shows a browser-time action in System when the clock
accepts a manual source. The action requires Pause and a known boot
session, shows the proposed time in the controller timezone and
submits the UTC epoch only after confirmation. The diagnostics export
recognizes the manual clock source.

All ten browser suites, JavaScript syntax, both firmware host suites,
102 Python controller tests and the Founder build passed. The browser
fixture checks cancellation, explicit confirmation and NTP availability.
Image verification matched the embedded ELF SHA-256
`ea130231686079ad5ca05f59acddf92e195f6f85f598bd4c2eea8c603cc49cc9`.

## Founder paused manual time

Founder `.180` accepts a bounded UTC epoch through the local API while
operation is paused and valid NTP time is unavailable. It advances
using the monotonic timer and a valid NTP update takes over. The
clock tests verify both calendar boundaries, monotonic progression,
preservation of the system and hardware clocks, and NTP takeover.
Application tests verify local Pause and remote policy with no output
changes or storage writes. The Founder host suite passed.
The PlatformIO build passed and image verification matched the
embedded ELF SHA-256
`1a27ddaaed8c5f05a7e0a49ec23252d06c073d9b5fe5e5f229e2532d765b64ed`.

## Founder MQTT rejected frame diagnostics

Founder `.179` displays rejected receive frames separately from
receive deadlines and includes the typed field in downloaded
diagnostics. The recorder keeps an independent counter window so
existing recordings still report their receive deadline deltas.
The browser fixture covers present, malformed and absent fields.

The diagnostics browser suite, JavaScript syntax, 49 recorder
tests, five HTTP route tests and Founder build passed. Image
verification matched the embedded ELF SHA-256
`49c203067ffa59377c3339d2f008559686f537fdf570a60d3066f98a5d29f6a7`.

## Founder incremental MQTT receive

Founder `.178` assembles connected MQTT frames in a bounded buffer
allocated for configured sessions. At most 512 bytes are read per
control-loop pass and an incomplete frame expires one second after
its first byte. The connection worker assembles the broker response
before passing it to the handshake parser. Status distinguishes a
connected receive deadline from a rejected frame.

The Founder controller host suite covers a fragmented handshake,
connected fragments, the per-pass byte budget, two queued frames,
deadline rollover, reconnection, a rejected out-of-scope topic and
the existing acknowledgment and write budgets. The Founder build
passed and image verification matched the embedded ELF SHA-256
`7d463cdc49ac4e268d7ab4adb0961ce79695cdaf3787089fa333b83485063262`.
The latest routine hardware result covers `.177`. Live broker timing
for the new receiver remains open.

## Founder direct equipment backup construction

Founder `.177` builds the portable equipment configuration directly
in a JSON object shared by equipment backup and profile import preview.
It keeps the configuration and response size checks and strips runtime
fields from the backup. Profile import still runs the normal storage
size and write-preflight validation on the translated equipment draft.

The host suite verifies that backup succeeds with temporary canonical
output disabled and that profile import succeeds with a temporary
serialized backup disabled. Existing tests cover backup response
failure, complete recovery and the valid restore workflow.
The PlatformIO build passed and image verification matched the
embedded ELF SHA-256
`e20e1d1ee4e615d8958d9e9a2aec57e60219671177ad1ba16396a8cba664a776`.

## Founder single-pass MQTT command decoding

Founder `.176` uses the application command decoder once for each
live MQTT command. It returns the validated correlation ID through a
fixed-size receipt. Host tests check that valid IDs remain available
on rejection, that malformed and ambiguous IDs are omitted and that
the network acknowledgment still preserves the outcome when the
detail response cannot be built.

The full Founder controller host suite and PlatformIO build passed.
Application image verification matched the embedded ELF SHA-256
`c81de2bb5233d7707bac4974d4698e863388ed61bc61a311197b1eff5773c93f`.

## Founder OTA equipment read and boot session

The read-only OTA checker can require a specific boot session. An
equipment digest is reported only after two safe status checks agree
on the controller and build, equipment revision and available boot
identity. Unit tests simulate a changed boot session, slot, build,
revision or Pause state during the read.

All 102 Python controller tests passed. A live read-only check
pinned Board 1's `.172` ELF, session `bf73f70086de5575`,
`ota_1`, revision 16 and accepted OTA status. Both status reads
confirmed Pause and seven zero outputs. The equipment digest
matched the earlier paused update checkpoint.

## Founder equipment identity and draft validation

Founder `.175` checks complete equipment identities in configuration
and restore requests and validates the complete manual device and
timed event IDs. The automation draft route uses the strict JSON reader.
The host tests verify that malformed backup identities preserve active
outputs, the revision and NVS, that duplicate draft fields return HTTP
400 without side effects and that an invalid timed identifier leaves
the valid event available.

The full Founder controller host suite and PlatformIO build passed.
Application image verification matched the embedded ELF SHA-256
`5653805193885b04b18e5462821ef8f7dfe88917910ad87520d24563cef10a84`.
These validation cases ran on the host.

## Founder MQTT settings text validation

Founder `.174` validates the byte length and contents of the decoded
host, user and password before writing MQTT settings. The host scenario
checks the length boundaries, embedded zero and other control bytes,
that invalid requests preserve the active connection and stored bytes,
and that accepted settings keep the password out of status.

The Founder controller host suite and build passed. Application image
verification matched the embedded ELF SHA-256
`94a938c0fd9a76034caaf6656852c5c3b518fca4ddca672cf8b95f5a3e99af04`.
The scenario uses a simulated broker and storage.

## Founder shared strict JSON intake

Founder `.173` shares the profile preview reader with HTTP and MQTT
commands. It validates syntax, UTF-8 and escaped Unicode before dispatch
and rejects duplicate object members after decoding. Host cases cover
duplicate command and nested keys, escaped equal keys, invalid numbers
and escapes, and reuse of the same command ID after rejection. The MQTT
acknowledgment test verifies that an ambiguous command ID is omitted.

The full Founder controller host suite and PlatformIO build passed.
Application image verification matched the embedded ELF SHA-256
`1ff474ad9a566065cbf21cc88cfedc8bfc8ea6a61c76dc3b9ae3fe28a3c34384`.
The routine hardware result covers `.172`; see the [board 1 record](board-bringup.md#board-1-routine-hardware-checks).

## Founder MQTT connection-phase diagnostics

### Founder .320 private-CA TLS acceptance

An isolated loopback Mosquitto accepted the production Founder network
module and pinned PubSubClient 2.8 compiled for Linux with an ESP socket
adapter and simulated controller time. Status and virtual readings crossed
TLS, the retained Will followed transport loss, and renewal of both the
broker leaf and its key under the same CA succeeded. A different CA,
wrong DNS name, unavailable clock, expired leaf and future-dated leaf
prevented MQTT connection. The permanent native TLS regression also
checks a 24 KiB encrypted round trip, expiry of the CA while the leaf
is still valid and rejection of leaf certificates and private keys as
trust anchors. The pinned S3 SDK has built-in certificate date checking
disabled. The backend adds date flags for every verified chain depth.

Home Assistant 2026.12.1 and a separate Mosquitto 2.0.11 ran on an
internal Docker network. Home Assistant and both simulated Founders
verified the broker with the private CA. The existing Discovery tool
provisioned five sensors per Core. Updating A left B's values and update
timestamps intact. Provisioning A again preserved the entity count.
Removing A and restarting both services left A absent from the entity
registry and state machine. B kept its unique IDs, entity IDs and device
ID and received five fresh readings.

The Linux transport harness also exercised 32 reconnect cycles, a
24 KiB encrypted payload and a disconnect during a partial publication.
The next session delivered a fresh message. AddressSanitizer,
UndefinedBehaviorSanitizer and leak checks passed in that harness.

Founder host tests cover settings reuse, persistence, rejected downgrades,
write failure and waiting for time. The Chromium System fixture checks
the default TLS port, initial CA entry, reuse and private-key rejection.
ESP32-S3 heap, task stack and maximum control-loop latency during TLS
negotiation and backpressure still require an instrumented physical run.

Founder .320 recordings can be checked with `python tools/record_soak.py
--report RECORDING --require-mqtt-tls-throughout --max-mqtt-tls-handshake-ms LIMIT`
on one command line. Select the limit in milliseconds before the test.
The first check requires an active TLS MQTT session in every status sample.
The second compares the largest reported handshake peak since boot to
the limit. Either check fails when its required evidence is absent.
Keep this check alongside the existing worker stack, heap and loop limits.

### Founder Core-to-Core sharing

The [relay setup](api.md#share-a-physical-reading-between-two-cores) uses
the existing Founder telemetry and external-input contracts. The isolated
Linux test ran two compiled Founder network modules, their exact-source
resolver and local rule evaluator, a Python relay and Mosquitto on loopback
with a private CA. The source fixture supplied simulated humidity via the
Founder publish path. The target received 60%. Disconnecting the source
and advancing the target's local test clock through expiry left the target
connected with a 35% rule fallback. Reconnecting the source delivered a
fresh 82% reading and the rule resumed. The source's own input stayed empty.

Seven broker/relay tests passed on Windows and Linux. They cover ACL
isolation, conflicting publishers, invalid or duplicate readings, retained
replay filtering and resubscription after a broker restart. All three Linux
Founder interoperability scenarios passed. Hardware acceptance still needs
two boards, a physical sensor and observation of the actual freshness gaps
at the ten-second telemetry cadence.

### Founder .322 external MQTT readings

A Mosquitto 2.0.11 broker and the production Founder receive, exact-source
and rule evaluation code ran inside a disposable Linux container on its
loopback interface. The Founder client used PubSubClient 2.8 and Mbed TLS
with a private CA. ESP sockets, time and board I/O used host adapters.
The test sent a retained publication before subscription, valid zero,
same-timestamp duplicate and fresh humidity values. After measurement
expiry, Wi-Fi interruption and an actual broker process stop, the
configured rule used its local fallback of 35%. Restarting the broker and
sending a new reading restored the expected 0% demand. These were software
demand decisions. Physical fallback and cutoff latency remain open.

Two concurrent Founder host processes also subscribed on the same broker.
Both configured the same sensor name under distinct Core credentials.
Each received its own readings. Interrupting and restoring one client's
Wi-Fi preserved the other client's readings and rule decisions.

Two Core accounts and two publisher accounts verified the per-input ACL
on Mosquitto. The host network suite additionally rejected wrong topics,
future and old timestamps, oversized input, duplicate keys, invalid
numbers and wrong types. Reconfiguring an identical list preserved the
subscription and sample. Failed storage and stale expected bindings
preserved the active list. The test stored four inputs, rejected a fifth
and restored all four after a simulated restart. After corruption the receiver loaded zero
bindings. Chromium covered input creation, duplicate rejection, rule
source selection and removal. The [API and ACL example](api.md#external-mqtt-sensor-inputs)
gives the exact payload format and supported units.

External readings carry a whole-second publisher timestamp. They supply
a conservative age bound for ordinary rule freshness. The exact-signal
API leaves the millisecond sample time unknown. Captured external values
remain available in history, with null measured sample ages. Operations
requiring known cross-source sample timing exclude these readings.
The compiled HTTP history test captured a valid external zero followed
by an expired reading. It returned values `[0,null]` and measured ages
`[null,null]`.

### Typed virtual-signal recipes

In Founder .321 open **Verlauf → Eigene Messgröße**. The editor starts
with the selected series. Edit the JSON and choose **Verlauf auswerten**.
The result shows the latest retained sample, valid count and extrema.
The controller evaluates the original in-memory samples. Exported history
stores three fractional digits, which can affect offline results near zero.

Run `python tools/evaluate_history_recipe.py recipe.json history.json`
with a saved live-history JSON export. This example computes the temperature
difference in kelvin above a 20 °C reference for the selected sensor.
Use the exact source and signal IDs from the export.

```json
{
  "schema": 1,
  "definitions": {
    "temperature": {"source": "SHT4x@ch3/0x44", "signal": "climate.temperature_c"},
    "offset": {"op": "difference", "args": [{"ref": "temperature"}, {"value": 20, "unit": "C"}]}
  },
  "result": "offset"
}
```

The result carries each original uptime, a value or null at each capture,
the output unit and any recorded controller/boot identity. Supported units
are `C`, `K`, `%`, `lx`, `ppm`, `hPa`, `kPa`, `g/m³` and dimensionless `1`.
Founder .546 adds [pp and g/kg](#founder-546-climate-recipes).
Binary min, max, mean, difference and ratio require identical units. A
Celsius difference yields kelvin. Ratios yield a dimensionless value.
Scale accepts a dimensionless second operand. Ratios and scaling reject
Celsius inputs. Missing readings propagate as null. A zero divisor in a
measured pair or an out-of-range result rejects the evaluation.

The reader limits a recipe to 8 KiB, eight named definitions, 32 nodes in
total and eight levels including expanded references. Every definition is
validated. Tests cover each operator, referenced depth, cycles, malformed
JSON, gaps, identity, wrapped uptimes and numeric limits.

The production HTTP preview and the offline tool agreed on acceptance
and rejection for 203 requests. The comparison checked the result
metadata and gaps exactly, and numeric values to JSON serialization
precision. The browser fixture exercised an unknown latest value,
a genuine zero minimum, a zero-divisor error and the 8192-byte limit.
The compiled host route evaluated a 32-node recipe against a full ring
of 64 series and 120 captures. The response was 2633 bytes. A forced
short response buffer produced HTTP 503 and a subsequent retry succeeded.

### Local cycle journal

A new cycle can optionally track one to sixteen ordered phases. Start with
a validated `--phase-profile` or specify each phase and minimum active time
on the command line. For example:

```sh
python tools/cycle_journal.py start cycle.sqlite --title "Trial" --epoch 100 --phase observe 60 --phase review 0
python tools/cycle_journal.py phase cycle.sqlite pause --epoch 130 --expected-revision 0
python tools/cycle_journal.py phase cycle.sqlite resume --epoch 1000 --expected-revision 1
python tools/cycle_journal.py phase-status cycle.sqlite --epoch 1030
python tools/cycle_journal.py phase cycle.sqlite next --epoch 1030 --expected-revision 2
```

At epoch 1030 this example has 60 active seconds. Pause excludes 870 seconds.
At 1029 the [phase status](cycle-pilot.md#eine-geplante-phase-prüfen)
reports one second remaining, the next phase `review`, and 1030 as the
earliest possible switch. At 1030, `can_advance` becomes true. A pause,
closed cycle, last phase or unrepresentable next change suppresses
the projected switch time.
Only an explicit `next` advances one phase; the last phase ends with the
existing `finish` command. Repeating an identical change with the same
revision and timestamp returns its original receipt. A competing change or
a backwards timestamp fails. Private summaries include the plan and cursor
history. Shared summaries retain the existing anonymous counts and duration.
CLI regressions cover process restarts, simultaneous changes, a failed
database write, legacy journals and a phase profile removed after import.
These are host operations. No controller action is issued.


Run the following commands from the repository on the operator's computer.
Each SQLite file holds one cycle. Use a private local directory on a
filesystem supporting hard links, such as NTFS or ext4. Times are UTC
Unix seconds. Supply the time of the observation for a later entry.

```sh
python tools/cycle_journal.py start cycle.sqlite --title "December pilot" --epoch 1796688000 --cube-id grova-core-001122334455
python tools/cycle_journal.py observe cycle.sqlite opening --epoch 1796688300 --note "Door opened"
python tools/cycle_journal.py observe cycle.sqlite watering --epoch 1796688600 --attachment "local/photo.jpg" --event-id watering-42
python tools/cycle_journal.py summary cycle.sqlite
python tools/cycle_journal.py finish cycle.sqlite --epoch 1796774400
python tools/cycle_journal.py summary cycle.sqlite --share
```

The optional event ID belongs to one journal. Retrying the same observation
with its original ID succeeds even after the cycle closes. Reusing the ID
with changed content fails. Without an ID, each entry counts separately.
The private JSON includes the title, times, chronological notes and
attachment references. The tool stores the reference as text and leaves
the referenced file with the operator. The share command prints only
schema version, open/closed state, elapsed seconds for a completed
cycle and counts by observation kind. The operator chooses whether to
send that output. CLI regressions cover partial and empty cycles,
same-time observations, rejected edits to closed cycles, repeat exports,
foreign files and the exact shared field set. A pilot cycle with
independently recorded observations is still outstanding.

To compare a saved history with the observations, add `--journal cycle.sqlite`
to the opening or watering command in `tools/analyze_history_patterns.py`.
The journal and capture must identify the same Core. For opening, the comparison
looks after the last dark sample through the first bright sample. For watering,
it looks after the previous off sample through the first subsequent off sample.
The report counts matching entries of the same kind as zero, one or multiple.
It includes the observed time when a single entry belongs to one transition
window. If a clock rollback repeats an observation time across two capture
spans, the comparison reports `ambiguous_capture_time` even when only one
span contains a candidate. The entire evidence window must admit
one offset between monotonic milliseconds and the whole-second clock.
Missing or incompatible times yield `unqualified_clock`. Windows
outside the cycle are flagged separately.

### Reconnect and availability

The reconnect host scenario checks failure cooldowns of 30, 60, 120, 240
and 300 seconds through uptime wrap. It tests the millisecond before each
deadline, a failed subscription at the cap, a successful complete session
and replacement broker settings. The DNS and TCP scenarios cover discarded
asynchronous results and failures before the MQTT handshake.
After minutes of simulated outage the first complete session published
one retained online message, current status and the current virtual
snapshot. It generated no backlog of missed telemetry intervals.
In .320, connected service writes share a 100 ms socket budget per pass.
The host exercised a successful 75 ms write followed by backpressure at
clock wrap and observed the short write at 100 ms total.
The Chromium System fixture checks the rounded remaining wait and its
millisecond diagnostic field. A separate authenticated loopback Mosquitto
test uses an MQTT 3.1.1 clean session with the Founder's Will and command
subscription settings. Closing TCP delivered the live offline Will at
QoS 1. A new reader saw the retained offline value. After reconnect the
subscriber received only the new non-retained command sentinel, and
readers received the replacement online value. The C++ host regression
checks the firmware's Will arguments and raw close on loss of usable Wi-Fi.

Founder `.172` displays DNS, TCP dialing and broker handshake as
distinct states in System. The diagnostics export and soak recorder
retain the TCP timings and failure count and the worker stack margin.
Older recordings and status responses remain readable. The diagnostics
browser suite checks the phase transition and the typed export.

The JavaScript syntax check, diagnostics browser suite, 49 recorder
tests, five route checks and Founder build passed. Standalone image
verification matched the embedded ELF SHA-256
`f453db4f73fd27f920bb7ebb6143a62d5197c662a5007096152e5f029f22cacd`.

## Founder MQTT handshake worker

Founder `.171` runs the MQTT handshake after TCP in the connection
worker. The loop can report TCP or handshake progress without calling
the MQTT client while the worker owns it. The loop publishes
availability and subscribes after taking ownership of a valid
completed session. Status reports the lowest observed worker stack
margin. The host scenario verifies that the connected state stays
false until handoff and that obsolete sessions publish no availability
or telemetry. Physical broker checks remain open.

The Founder controller host suite, build and standalone image
verification passed. The embedded ELF SHA-256 matched
`a2353da4e38373d499745cbea143b31356b01adc342f4bee12be18ae819b9987`.

## Founder MQTT TCP dialing

Founder `.170` moves TCP dialing to a single short-lived FreeRTOS
worker using the Arduino TCP client and its one-second timeout. MQTT
authentication and session processing run in the control loop. The
host fixture holds and completes the worker across millis wrap,
checks cancellation after WLAN loss or broker changes and simulates
worker launch and socket failures. Retry resumes after the usual
interval.

The Founder controller host suite and Founder build passed.
Application image verification matched the built ELF SHA-256
`a4e108c639ad0a06d8f158a99ce827a7bcd1b8e1fe4cfbd9b5a9541db86e8abf`.
Live broker timing and worker stack measurements are open.

## Founder setup interface data boundary

`founder-dev.20261203.169` rejects operational status, history,
snapshot, preview and control requests received through the setup
interface. The HTTP host fixture exercises both status aliases,
all five history routes, all four snapshot routes and the saved
automation preview against the simulated setup interface. It checks
the 403 responses, no-store caching and that the requests leave
operational timing counters untouched. Normal LAN requests follow
the existing paths.

The complete Founder controller host suite, five HTTP route checks
and the Founder build passed. Application image verification matched
the embedded ELF SHA-256
`f674d605a16e22bb4ea59070a9fcf7c81b08063348c41f7ac4febe1eb2376657`.
Board 1 stayed on `.162` and board 2 continued the soak on `.156`.

## Founder command boot binding

`founder-dev.20261203.168` accepts an optional `boot_session_id`
on HTTP and MQTT commands. A stale or malformed supplied value
rejects the command before deduplication or any state change.
The simulated restart test submits a command with a still-valid
deadline and the previous boot ID. Operation stays paused and
storage remains intact. Retrying the reviewed command with the
current boot ID and the same command ID succeeds.

The Founder controller host suite and the Founder build passed.
Application image verification matched the embedded ELF SHA-256
`996e4b45e5119b98814a172bd3e8f03df0504fc857b46206ed17bd9593e4ca5a`.

## Founder retained MQTT frame rejection

`founder-dev.20261203.167` checks the MQTT fixed header before
dispatching a command. A retained PUBLISH or a packet lacking a
verified PUBLISH header increments the drop count and produces
no acknowledgment. Valid live frames still use the existing
payload, expiry and duplicate checks. PubSubClient is fixed to
2.8 for the packet-per-service and byte-reader behavior.

The controller and legacy host suites passed. The MQTT fixture
verifies that retained and unverified frames do not reach the
command callback and that a subsequent live command is processed.
All three PlatformIO targets compiled. Standalone Founder image
verification matched the embedded ELF SHA-256
`b7646baf96b423e82da2c4705df1d08d8500d70959be877b6b593818f445da56`.
Physical broker reconnect checks remain open.

## Founder pinned bench boot session

`--expect-boot-session` accepts the qualified 16-digit boot ID
for recording and reporting. Missing or different boot IDs fail
verification. The report checks each status sample independently
of the recorded run's start metadata.

All 48 recorder tests and five HTTP route checks passed. At 30.5
minutes of the active board 2 recording, all 62 samples matched
`9eee1c5b831ae75f` and the nine-route cadence remained within its
limit. The 24-hour criterion remained open.

## Founder RTC calendar boundary and timing

`founder-dev.20261203.166` skips RTC writes beyond the RV-3032
calendar range and retains the result of the most recent valid
hardware read. Status reports a missing time source when its
captured epoch is invalid and exposes RTC read success separately.
The clock fixture round-trips the last supported calendar second,
rejects the following second for RTC writeback, and verifies the
30-second probe and six-hour write intervals across millisecond wrap.

The Founder controller host suite, build and standalone image
verification passed. The embedded ELF SHA-256 matched
`61c0988e67981b356b43f38bbdf61bd7cc5dc05cd76e1d825fed5ff8d4a7081c`.
Board 1 continued on `.162` and board 2 continued its soak on `.156`.

## Founder mini history warm-up

`founder-dev.20261203.165` shows sample progress on measurement
cards as the RAM history fills after restart. The mocked browser
fixture verifies zero and four valid points and the switch to the
five-minute sparkline at eleven consecutive valid points. Gaps
continue to suppress the line.

The embedded JavaScript syntax check, all ten browser suites and
the Founder build passed. Standalone image verification matched
the embedded ELF SHA-256
`9693014cce3e1420470ad8fa92e44a965fdd3d8a31516c3b1cbd90315501ee2d`.

## Founder workload route cadence in offline reports

`--max-workload-route-gap-s` checks each history and snapshot
route's longest gap between successful reads. The calculation
includes recording start and, for completed recordings, the time
after the last successful read. The report can require particular
routes independently of the recording's route list.

All 48 recorder tests and five HTTP route checks passed. The
20.12-second board 1 reference passed an 11-second per-route cap
for live history and signals. Requiring weekly history rejected
the same recording. In a 21-minute interim view, board 2 had all
nine routes below 271 seconds with zero status errors. The recorder
was still running and the 24-hour requirement remained open.

## Founder portable examples through HTTP

The controller host suite reads the original files in
`profiles/examples` and submits each to the production Founder
bindings preview route in a paused simulation. It requires a valid
response with both role catalogs, unchanged settings and revision,
and zero reported output levels. The portable temperature ventilation
example passed through HTTP and through the versioned Python schema
check. Both checks run in CI.

## Founder portable profile integer compatibility

`founder-dev.20261203.164` accepts numerically integral profile
schema versions, fallback percentages, pulse durations, cooldowns
and rule delays expressed using decimal points or exponents.
The preview translates them to integer fields before validating
the local equipment draft. Fractional values, booleans and values
outside the existing limits are rejected. The exchange schema also
rejects line breaks after profile IDs, versions and role names.

The Founder controller host suite, the provided portable profile and
eight Python contract tests passed. The Founder build and standalone
image verification passed. The embedded ELF SHA-256 matched
`31296495164e560fd4dab5642d229e3c3373facdaf4277676464ad803d7ba01e`.
Board 1 continued on `.162` and board 2 continued its soak on `.156`.

## Founder digital cutoff diagnostics in System

`founder-dev.20261203.163` displays the number of timed digital
expirations and the latest and maximum firmware timer lag in System.
The export retains the same three validated fields under
`timed_digital_cutoff`. The browser fixture verifies that a zero
delay is displayed, inconsistent timing is excluded and unexpected
fields stay out of the download.

The embedded JavaScript syntax check, the diagnostics browser suite
and the Founder build passed. Standalone image verification matched
the embedded ELF SHA-256
`fa5ece025c98fec3e6d51a8d24afdf09d5ce0ea3ae2289cd5556dab10f783c7a`.
The firmware timer measurements remain distinct from physical cutoff
latency, which requires the supervised hardware trace.

## Founder pending resume diagnostics

`founder-dev.20261203.162` reports the first unmet prerequisite
while a previously released schedule waits to resume. The loop and
status use the same check. The saved-release host scenario verifies
waiting for a valid clock and WLAN setup before automatic resume.
A saved manual Pause keeps the new field absent.

The controller host suite, embedded JavaScript syntax check and the
mocked diagnostics browser suite passed. The Founder build and image
verification passed with the embedded ELF SHA-256 matching
`51a154e8659d87203b522ad4a6c179ac4e5ffca2f15667e5be4d5294c0b7ce55`.
Board 1 subsequently accepted `.162` and completed the 50.14-second
routine smoke check. Board 2 continued the sensor soak on `.156`.
[Board 1 verification](board-bringup.md#board-1-routine-hardware-checks)

## Founder comparison of paused bench captures

The offline comparison accepts two completed read-only captures with
recorded Pause, zero duty and uptime evidence. It requires the same
controller ID, equipment revision, valid sensor sources, sampling
interval and configured workload. It reports the builds, duration
and sample counts beside client timing, body sizes and memory readings.

The tests cover different firmware and OTA slots, an incompatible
workload, inventory changes and missing evidence. The two Board 1
`.190` references compared successfully. Both recorded the same three
sensor sources. The status client peak was 172 ms in the 50-second
recording and 203 ms in the five-minute recording.

## Received HTTP body limits in bench reports

The offline report can cap the size of received status, history and
snapshot bodies per route. It checks that every read for a selected
route has a valid byte count and applies the limit to the largest one.
This records the receiver's observed body size independently of the
firmware's response-size counter.

The tests cover exceeded limits and incomplete or mistyped byte counts.
The five-minute Board 1 reference supplied all counts and measured a
40,821-byte peak for the daily route. The report accepted a 45,000-byte
limit and rejected a 40,000-byte limit for that route.

## Founder live history JSON download

Founder `.245` can download the full current RAM history snapshot from
the dashboard as compact JSON. It uses the cached live history with its
exact series IDs, uptime stamps and null gaps. The download is available
after samples arrive and is cleared on a new boot.

The browser test exports the full snapshot while the chart is zoomed,
checks the size and retained values and verifies that the download
triggers no network request. It also covers clearing a stale snapshot
after a reboot.

## Offline comparison around an observed actuator change

The offline tool accepts a bounded Founder live history snapshot. It
selects the latest qualifying change of one output, then compares sensor
medians in equal windows before and after the first changed sample.
The output includes the two uptime readings that bound the observed
transition. It withholds the difference when the windows have gaps,
insufficient evidence or overlapping output changes.

For offline comparisons, every output command series must use percent.
The comparison also checks that consecutive captures inside the window are
at least 30 seconds apart, matching the Founder's capture scheduler. Faster
samples would overweight a short interval in the median and coverage count.

If the selected series includes measurement ages, the offline tool counts
a reading only when its capture and measurement both fall in that window.
A missing age or a reading cached before the window reduces coverage.
Older snapshots without the age array report `sensor_timing: capture_only`.

To use the normal dashboard exports, enable controller and boot identity
for both JSON downloads. Pass the full live history as the positional
argument and the selected sensor export as `--sensor-history FILE`.
The shared samples must have the same ordering, timestamps and readings.
Samples outside the overlap contribute no measurement-age evidence.

The fixture suite covers uptime wrap, insufficient and malformed data,
additional changes on the selected output and changes on another
output. A live paused Board 1 snapshot returned
`no_observed_transition` for the selected switch. Environmental
acceptance with controlled actuations remains open.

Founder .313 also compares the selected sensor and output in the browser.
Across uptime wrap the fixture showed a 3.5 degree difference and a 0 to
50 percent command change. The browser checked a sampling gap, another
change on the same port, an overlapping fan change, missing duty evidence,
sparse sensor readings and switching to aggregate history. All checks used
the normal history view and issued zero control commands.

## Founder OTA failure receipts

Founder `.244` counts ArduinoOTA error callbacks per boot. The read-only
OTA checker records the count and phase and can require an increase from a
previous receipt while pinning the same boot session. The existing status,
Pause, configuration and output checks apply to that receipt.

The host tests exercise repeated errors in one phase and a reset at boot.
The OTA checker fixtures cover increased, unchanged and missing counts,
an unexpected phase and a boot mismatch. The supervised physical transfer
interruption remains open.

## Founder OTA hostname in local status

Founder `.243` exposes the configured OTA mDNS label in local status
when the station-only listener is available. System shows the label
with the `.local` suffix. The host suite covers readiness and MQTT
privacy, and the browser checks visibility, invalid labels and the
diagnostic download.

On 5 December Windows resolved both recorded names after Board 2 power
was restored. A read-only request through each name returned its own
controller ID and active OTA readiness. This exercised discovery on
the installed `.190` and `.156` builds. [Bench record](board-bringup.md#paused-board-1-read-only-reference-on-5-december-2026)

## Founder boot session checks for event pages

Founder `.241` includes the current boot session in paged event
responses. A client can send that ID with the next cursor and receive
HTTP 409 when a reboot invalidates the sequence. Clients can still
request the original full snapshot.

The host test follows a cursor as a new event arrives and rejects the
same session requirement after a simulated reboot. It also checks
malformed session metadata and reads the first page in the new boot.

## Founder event severity and warning filter

Founder `.242` adds category metadata to status and event snapshots.
The browser can combine a category selection with the warning filter.
Host tests check category output on configuration, input loss and boot
events. Browser checks cover combined filters, empty results, reboot
replacement and complete export.

Founder `.240` attaches the same event severity to status and to the
paged or full event snapshot. The browser displays warnings in text
and can filter the list while retaining the complete JSON export.

The controller host tests exercise severity for fallback, missing input
and configuration events and compare status with the standalone
snapshot. The browser checks keyboard operation, focus across polling,
the empty filtered state after a reboot and a full export while the
warning filter is active. Physical correlation of sensor and operator
events remains open.

## Founder OTA catalog creation

The catalog builder checks each local application, derives its version
and digest and writes a new catalog beside the images. It checks that
the version belongs to the requested stable or beta channel. The
fixture suite round-trips both channels through the selector and covers
a legacy image, a channel mismatch, a path outside the catalog directory
and an existing destination.

## Offline Founder first-flash manifest signature verification

The first-flash verifier accepts a detached Ed25519 signature and an
independently trusted publisher key. A first-flash signature uses its own
namespace. It covers the manifest that binds every standalone component
and the merged image to the Founder target. The package suite accepts a
valid package signature and rejects both an OTA-namespace signature and
a change to the signed manifest bytes.
The first-flash verifier also rejects non-file or linked entries before
reading package data. The fixtures cover a directory in place of an
application and a linked application with a matching digest.

## Offline Founder OTA catalog signature verification

The release selector verifies a detached OpenSSH Ed25519 signature
against a separately supplied trusted publisher key. It verifies the
same bounded bytes that it parses and still checks the target, channel,
version and image digest. When signature inputs are supplied, verification
must succeed before the selector opens the application.

The package suite exercises a valid signature, an unrelated public key,
changed catalog bytes and incomplete signature inputs. It uses
temporary test keys. Production key custody, rotation and controller
enforcement remain open.

## Founder dashboard layout command errors

Founder `.239` adds stable error codes for rejected shared layout
saves and resets. Existing HTTP status codes and acknowledgment fields
remain available. The host cases cover stale saves and resets, invalid
layout data, oversized records, failed writes, revision exhaustion and
corrupt storage. Successful saves and resets continue through the same
revision checks.

## Founder OTA station-only listener

Founder `.238` ends ArduinoOTA before opening the setup access point
and after a WLAN disconnect. The listener starts again once the radio
reports station-only mode with a valid address. A failed transition
leaves OTA unavailable and the normal access-point close timer retries.

The host adapters exercise the initial WLAN handover, a failed mode
transition followed by retry, explicit setup reopening, and station
disconnect and reconnection. They verify that OTA begins and handles
requests again after station recovery. Over-the-air validation on the
current hardware remains open.
All three PlatformIO environments, both host runners and all ten browser
suites passed with this change.

## Founder MQTT session continuity in bench reports

Founder `.237` counts initialized sessions after the command subscription
and retained availability write succeed. The counter is available in
status, System and the bounded diagnostics download. Tests cover a failed
subscribe, a failed availability write and a subsequent successful connection.

The recorder retains the counter. An offline report can require complete
connection and counter evidence for one unchanged session. Simulated
cases detect a reconnect between connected samples and reject missing,
decreasing, zero or saturated counters. The current-build broker
measurement remains open.

## Founder embedded OTA version

Founder `.236` stores the version used by status in a dedicated string
record inside the application image. The offline verifier reads it from
the verified first segment. The release selector compares it with the
catalog entry, and the OTA status checker compares it with the running
version alongside the ELF fingerprint. The build workflow requires a
version record on fresh Founder artifacts. Legacy images remain
readable unless the caller explicitly requires the record.

The offline tests cover matching and mismatched versions, malformed and
duplicate records and old artifacts. Publisher trust remains tied to the
source of the manifest and image.
The local `.236` Founder build passed the required-version check and
first-flash package verification. A local beta catalog selected that
application as an upgrade from `.235`.

## Founder shared dashboard layout download timing

Founder `.235` reports build time, send time, size and response counters
for the shared dashboard layout in `snapshot_http_timing.dashboard_layout`.
The route retains the same 250 ms send budget and no-store behavior.
The recorder can exercise it as an optional read-only workload. System and
the diagnostic download include its incomplete sends in the snapshot total.

The host tests cover setup rejection, a partial send followed by recovery
and the storage-error fallback. The simulated recorder checks rotation
and retains only the response status, size and read time. Live timing
on a board running this build remains open.

## Shared dashboard layout in Founder OTA receipts

The read-only OTA checker can collect the shared dashboard layout from
Founder `.227` or later between status checks. It includes the revision
and SHA-256 of the canonical versioned record, which covers both saved
settings and the unset state. The follow-up command can compare that
digest with the preflight receipt.

Simulated HTTP tests cover unset and saved records, malformed schemas,
changes to the layout or revision, and a changed boot session across the
read. A before/after comparison on a physical board remains open.

## Founder keyboard focus during port and device updates

Founder `.234` preserves focus on a port or device button when the
status refresh replaces its list. If the focused device disappears,
focus moves to the control for editing all ports. A refresh leaves
focus elsewhere on the page alone. The I²C shortcut moves focus to
the Sensors view when it opens that view.

The mocked browser checks exercise a sensor inventory change, an
external device rename and removal, and a subsequent refresh while
focus is on the fallback control. These interactions send no commands.

## Founder HTTP route send diagnostics

Founder `.233` shows aggregate incomplete send counts for history,
preview and snapshot routes in System. The existing diagnostics download
includes the same three optional counts in `http_route_send_failures`.
The route names are fixed and each observed route must expose a valid
failure count no greater than its response count. The export keeps its
4 KiB limit and contains group totals only.

The browser diagnostics suite covers aggregation across routes, an
observed zero, missing or malformed counters, omitted unknown routes and
the bounded JSON download. The current-build display and download remain
open for a physical board check.

## Founder preview response checks in bench reports

Offline reports accept preview route limits for build time, send time and
response size, plus a separate check for zero new incomplete sends.
The checks require valid controller counters in every status sample and
an increase in the response count during the observed window. Preview
requests come from an independent test client.

The simulated climate-score samples cover accepted limits, exceeded send
time, increased or missing send failures, malformed timings and no route
activity. The CLI rejects client read limits for preview routes. Live
preview measurements on the current Founder build remain open.

The recorder also retains the zero-response marker for untouched previews.
The report uses recorded untouched-route evidence as a zero baseline for
history, snapshot and preview sends. Simulated preview and snapshot runs
cover the first successful send and rejection when the first send fails,
its counter is missing, or its baseline is unavailable.

## Founder analog setpoints in paused bench reports

The recorder retains both reported 0–10 V setpoints in each status
sample. The optional zero-setpoint check can stop a capture before
workload reads and can require complete zero evidence in an offline
report. The fixtures cover a nonzero setpoint, a missing or mistyped
value, and missing evidence in an existing log. Physical voltage
acceptance still requires the instrumented bench.
The paired live Board 1 samples passed the setpoint and Pause report
checks on Founder `.190`.
[Bench record](board-bringup.md#paused-board-1-read-only-reference-on-5-december-2026)

## Soak recorder terminal record consistency

Offline reports can qualify a minimum controller uptime advance.
This requires typed uptime and the same valid boot ID in every
sample, with no backward uptime step. Simulated cases cover boot
changes, missing evidence and an insufficient advance.

The interim report can require a recent final record in an open file.
The check rejects stale, missing and future timestamps. It rejected the
retained 4 December Board 2 log at a 90-second threshold while still
reporting the retained samples as healthy.

The offline report rejects a finished record with an invalid elapsed
time or totals that disagree with the observed samples, read errors,
unhealthy statuses and uptime discontinuities. Legacy records can omit
terminal totals. Simulated reports exercise the successful case and
reject invalid duration types, nonfinite elapsed time and mismatched totals.

A simulated operator interrupt during a status request writes an abort
record and preserves the previous valid sample. The explicit final-report
check accepts healthy finished recordings with all selected routes and
fails open, interrupted or incomplete captures.

## MQTT transport counter checks in bench reports

The offline recorder report can require zero increases in MQTT transport write
failures, receive-budget disconnects and receive-frame disconnects. The simulated
recorder tests cover unchanged nonzero baselines, an increase, a decrease, a
missing field and a saturated counter. Pair the check with the connected-session
and publication requirements when qualifying a broker workload.

All three counters were present in every sample of the paused Board 1 reference
on 5 December and had zero deltas. The broker was disabled during that reference.
[Bench record](board-bringup.md#paused-board-1-read-only-reference-on-5-december-2026)

## Founder MQTT transport diagnostics in System

`founder-dev.20261203.161` shows active broker lookup, lookup
duration and transport counters in System. The diagnostics download
includes the same typed fields under `mqtt_transport`. The mocked
browser fixture checks zero-duration measurements, recovered and
older responses, malformed fields and the existing 4 KiB export cap.
The counter values can be shared without including broker details or
credentials in the JSON download.

The embedded JavaScript syntax check, all ten browser suites and the
Founder build passed. The standalone image passed verification and
its embedded ELF SHA-256 matched
`3cd612e84519344ca8d4963d4ca70272785df6cd71e89a408e2dc3d38ba76553`.
The boards remained on `.156`.

## Founder offline bench identity

The recorder's `--cube-id`, `--expect-elf-sha256`, `--expect-slot`
and `--expect-equipment-revision` options also apply to offline
reports. Each selected pin compares every sample. A missing or
changed value fails the report even if the first sample matched.
The check uses the requested values supplied to the report.

All 47 recorder tests and five HTTP route tests passed. Replaying the
.115 board's 20.12-second `.156` reference log matched the qualified
controller ID, ELF fingerprint, `ota_1` and revision 16 in all five
samples. The same log failed an independent report requiring `ota_0`.

## Founder exact sensor qualification

The recorder and offline report accept repeated `--require-sensor-source`
options. Each selected physical source must supply at least one valid
signal in every status sample. The simulated recording aborts before
further workload when a source goes invalid even if a replacement keeps
the valid-sensor count unchanged. The report rejects older or incomplete
logs when the requested source evidence is absent.

All 46 bench recorder tests and five HTTP route checks passed. The .118
board on `.156` stopped before workload when asked for
`SHT4x@ch3/0x44`. The .115 board completed a 20.12-second read-only
reference run with valid signals from `SHT4x@ch3/0x44`, `SCD41@ch1/0x62`
and `VEML7700@ch2/0x10` in all five samples. Status, live history and
signal snapshot counters advanced without new HTTP 503s. The qualified
populated bench and long soak remain open.

## Founder MQTT socket write budget

`founder-dev.20261203.160` uses nonblocking socket sends. A partial
write advances the buffer offset within the original 100 ms budget.
Temporary backpressure yields one millisecond between attempts.
A permanent socket error or an incomplete write closes the transport.
The failure counter is available through status and the bench report.

The host fixture checks completion after a partial send, an incomplete
send under backpressure across clock wrap, immediate closure on a
permanent socket error and reconnect. Both host suites, 44 recorder
tests and five HTTP route tests passed. The Founder build and
standalone image verification passed. The embedded ELF SHA-256 matched
`f0207d8a6f24a2fedd130399fb74ffc7706e636dc3076e7c2d55fd00d8e95c4f`.
The boards remained on `.156`. Real broker backpressure and GPIO
cutoff timing await the qualified bench.

## Founder MQTT connected receive budget

`founder-dev.20261203.159` closes the MQTT transport on a receive
poll at or beyond 1,000 ms from the start of connected-session service.
This stops further bytes from extending the receive wait. PubSubClient
can still wait for the remaining per-byte timeout before returning.
The transport continues to allow normal traffic before the deadline.
The controller exposes a disconnect counter, and the bench report
records its observed increase.

The complete controller host suite passed, including byte availability
at 999 and 1,000 ms across clock wrap, exactly one disconnect, and
session recovery. All 44 bench recorder and five HTTP route tests passed.
The Founder build and standalone image verification passed with the
embedded ELF SHA-256 matching
`f046c11a9c4d1d5af692e3814e309c551d5372385ec2748ab6343c17102a3f95`.
The boards remained on `.156`. End-to-end broker stalls, writes and
physical cutoff timing remain open.

## Founder MQTT lookup outside the control loop

`founder-dev.20261203.158` submits one broker address lookup to lwIP
and continues the control loop while the result is pending. The host
fixture exercises queue submission failure, a failed 31-second lookup
across clock wrap, a broker configuration change while a lookup is
queued, a WLAN loss during lookup and continuation using the resolved
IPv4 address and configured port. No connection is made from an
obsolete result. A failed lookup waits 30 seconds after completion
before another request.

The complete controller host suite, 44 bench recorder tests and five
HTTP route tests passed. The Founder application build and standalone
image verification passed. Its embedded ELF SHA-256 matched the ELF
`7f5c1b4369b7785bf9f202da42597aa207d794d9a0ba518711dd54e48d40200c`.
The boards remain on `.156`. Hardware address resolution, TCP and
MQTT service stalls and the electrical cutoff trace remain open.

## Founder MQTT retry after a slow failure

On `founder-dev.20261203.157`, a failed MQTT connection starts the
30-second retry interval when the attempt returns. In the pinned
Arduino ESP32 core, hostname lookup is synchronous and can wait for
resolver coordination and then for a DNS result before TCP connection.
The TCP and MQTT timeouts apply at their respective stages. The retry
delay leaves time for other loop work between failures.

The MQTT host fixture simulates a failed 31-second attempt crossing
the 32-bit millisecond wrap. It verifies the measured duration, no
immediate retry, no retry at 29,999 ms and successful reconnect at
30,000 ms. Physical loop latency during hostname lookup and broker
stalls remains open on a qualified bench.

The complete Founder controller host suite and the `grova_founder_s3`
build passed. The standalone application passed image verification
and its embedded ELF SHA-256 matched the built ELF
`aafa427357a8ee392a25b8d13cb45724517172b100b975ef53d35b4f5b3e0a04`.
Both boards continued running `.156`.

## Founder offline inventory and status coverage

The paused bench report accepts independent equipment, automatic rule
and valid sensor floors. For every selected floor, the report includes
the measured minimum and the number of samples that supplied a valid
count. It fails when a count is below the floor or when a sample lacks
that count. Reports without an inventory floor can still summarize
older recordings.

The status gap check covers the time from recording start to the first
sample and from the last sample to completion. Tests exercise both ends
of the window, out-of-order timestamps and inventory evidence with
missing, invalid and low counts. The read-only workload advances after
each eligible status sample. The regression test delays the first status
response and verifies that the next scheduled workload is still read.
All 43 recorder tests, five HTTP route checks, 15 OTA checker tests and
23 first-flash package tests passed.

## Founder VEML7700 pacing and soak duration

The VEML7700 driver issues each configuration write and readback in a
separate pass. The host fixture measures at most one register operation
per pass, rejects mismatched readback and verifies that lux acquisition
starts after the 200 ms integration interval. Other channels continue
sampling during initialization. Physical startup timing remains open.

Offline reports preserve the recording's UTC start and completion times.
`--min-recorded-duration-s` checks the completed duration independently
of the original recording request. All 41 recorder tests passed. The
.92 reference log reports 100.08 seconds and fails a 24-hour duration
requirement.

Both host suites, ten browser suites, all three PlatformIO targets,
the embedded JavaScript, route, OTA and portable profile checks, and
first-flash package verification passed for `founder-dev.20261203.156`.
The verified application image's ELF fingerprint is
`5a138e221e9e9b2586de6fad9f703c4f189c4f121288845044057499ab7244ed`.
The stored .92 reference log passed a combined offline check for its
100-second duration, five-second sample gap, 87,300 µs loop peak and
the presence of all five memory readings. Its equipment export digest
and paused status also matched on a final read-only check.

## Founder SCD41 polling and bench rule qualification

The host sensor fixture verifies the one-second SCD41 readiness poll
interval while data is pending. The previous sample retains its
timestamp, and SHT4x on another channel continues reporting. An injected
I²C error returns acquisition through stop and restart, after which a
fresh CO₂ reading appears on the original source.

The paused recorder can require a minimum number of rules on enabled
automatic PWM ports and automatic auxiliary devices. The full simulated
inventory reports 42 rules in seven slots. Seven slots with two PWM ports
in manual mode fail a 42-rule requirement before workload reads. A live
`.92` preflight with a one-rule requirement stopped with zero automatic
rules, zero equipment slots and three valid sensors.
The controller host suite, 40 recorder tests, route checks,
all three PlatformIO targets and first-flash verification passed for
`founder-dev.20261203.155`.

## Founder scan freshness and analog port tests

Every root discovery pass refreshes the selected signal aliases from the
existing cache with their original sample times. The sensor fixture
advances to the stale boundary while a root scan is active. The selected
alias expires alongside the exact physical reading, and subsequent
measurements restore the alias.

The existing port-test fixture now covers both 0–10 V channels through
the production test service and output driver. It checks exclusive
port ownership, percentage changes, the cooperative ten-second deadline
and immediate cancellation on the next service pass when network setup
starts. The expected PWM duty is verified in the fixture. Actual voltage
and the elapsed electrical cutoff under load still need bench evidence.

The read-only OTA checker bounds status reads to 1 MiB and equipment
exports to 16 KiB. It validates the advertised body length and applies
the same body deadline as the bench recorder. Fifteen OTA checker tests
passed, including oversized, truncated and delayed status responses.
A live read verified the .92 board and its equipment export in Pause.
The controller host and route suites, all three PlatformIO targets
and first-flash verification passed for `founder-dev.20261203.154`.

## Founder pulse cutoff and unknown reset handling

The GPIO host fixture arms two independent pulses, attempts steady ON
on one active channel and verifies the original cutoff and lag counters
when the timer fires. The OFF path still cancels the pulse immediately.
The application fixture reboots with an unknown reset and a durable
release, then verifies durable Pause, zero applied output and no
automatic resume. Recognized normal reset reasons remain eligible for
the existing resume checks. The controller host and route suites,
all three PlatformIO targets and first-flash verification passed for
`founder-dev.20261203.153`.

## Founder bench loop peak acceptance

`--max-loop-us` requires the firmware's since-boot loop peak in
every status sample. The report fails above the threshold or when a
peak is missing. All 40 recorder tests passed. An offline replay of the
.92 reference log reports 87,300 µs with all 21 samples and passes that
exact boundary.

## Founder BME280 cooperative initialization

The BME280 driver verifies the chip ID, polls the NVM-copy bit in
separate sensor passes and requires both calibration blocks before
enabling sampling. It confirms the configured measurement mode and
oversampling, then waits 120 ms across passes. The host fixture covers
signed calibration decoding, persistent busy, a short calibration read,
continued SHT4x acquisition and successful BME280 warm-up and recovery.
The controller host and route suites, all three PlatformIO targets and
first-flash package verification passed for `founder-dev.20261203.152`.
Physical BME280 initialization and timing remain open.

The readiness report includes available memory readings from the first
and last status samples alongside the run minima. A missing reading in
an endpoint sample is omitted there, even when another sample carries
it. All 39 recorder tests passed. Replaying the .92 reference log gives
190,928 bytes of internal heap at the first sample and 190,924 at the
last, with the reported 2,276-byte loop-stack low-water mark at both.

## Founder virtual sensor row status memory

The status writer releases its base document before writing named
virtual sensors. It builds one named-sensor row at a time and reuses
the temporary object. The full eight-sensor fixture retains matching
signal arrays across detailed status and compact telemetry. Both
status aliases return HTTP 503 and `STATUS_MEMORY` after an injected
write failure at row eight, then return the complete virtual-sensor
section on the following request. Blank status retains the same JSON
fields and values. The controller host suite, all ten browser suites,
three PlatformIO targets and first-flash package passed for
`founder-dev.20261203.151`. The populated hardware memory measurement
remains open.

## Founder bench HTTP unavailable counter acceptance

`--require-no-http-unavailable` checks firmware counters for status
and each selected history or snapshot workload route. It requires a
positive observed response delta and zero newly reported HTTP 503s.
The 39 recorder tests cover successful deltas, an increment, no
activity, absent observations, decreased counters and saturation.
The stored .92 run passes its status and workload checks and reports
unavailable counter evidence as missing.

## Founder I2C diagnostics and bench identity

System distinguishes unknown topology, direct bus, pending isolation and
an available mux. It shows when the first complete root scan is pending
and the age of the latest completed scan. The bounded diagnostics export
retains only the documented scan counters and mux states. Browser fixtures
exercise an isolation failure, recovery and malformed fields. The export
also retains the recognized `ntp` time source.

The recorder can pin the ELF fingerprint, running OTA slot and equipment
revision. Simulated mismatches stop before any workload request. Reports
retain the expected and observed identity. The 38 recorder and 14 OTA
checker tests passed. A 10.15-second read-only .92 run retained the
expected ELF fingerprint, slot `ota_0` and equipment revision 16.
All three status samples and the signal workload passed.

The controller host suite, ten browser suites, all PlatformIO targets
and first-flash package verification passed for
`founder-dev.20261203.150`.

## Founder SNTP and RTC writeback range

The host fixture exercises the production clock service with a simulated
wall clock and RTC. An RTC that becomes available after boot seeds the
system from one successful read. An invalid SNTP notification does not
authorize a write of the RTC-sourced time. A valid notification writes
the current wall-clock sample. A timestamp above the API range leaves
the RTC intact and makes calendar time unavailable to scheduling. The
next valid synchronization writes once and restores calendar eligibility.
The controller host suite and route checks passed. All three PlatformIO
targets and the first-flash package passed for `founder-dev.20261203.149`.

## Founder soak sample gap acceptance

Offline reports accept `--max-sample-gap-s` to limit the observed time
between consecutive successful status reads. The boundary passes, a
larger gap fails, and fewer than two samples leave the check unsatisfied.
The report also requires the existing run and workload checks when a
gap limit is selected. All 37 recorder tests passed. The .92 reference
recording reports a 5.0-second maximum gap and passes a 5-second limit.

## Founder initial I2C isolation and discovery

The host bus fixture starts with a selected channel retained by the mux
and injects a timeout into the first mux probe. Root and downstream
transactions stay gated. An explicit address NACK before mux detection
permits direct root access. A later ACK and successful deselect establish
mux isolation. After a deselect fault on a known mux, a successful root
deselect restores downstream access.

The sensor fixture times out during its first root scan and verifies
that SHT4x, VEML7700 and SCD41 downstream commands begin after a complete
retry. Once a root inventory exists, a later incomplete scan leaves the
previous committed inventory in use. Physical bus fault recovery remains
open.

The controller host and route suites passed. The blank browser fixture
matches the one verified for .147 byte-for-byte. The three PlatformIO
targets and the offline first-flash package passed for
`founder-dev.20261203.148`.

## Founder AHT20 cooperative acquisition

The Founder implementation issues AHT20 reset, calibration and conversion
across loop passes. A failed or persistently busy phase yields to the
normal reprobe interval. The host fixture verifies 25 C and 50% RH from
the reference frame, continued SHT4x sampling during an AHT20 busy fault,
expiry of the last successful AHT20 sample, preservation across a short
read and recovery on the original source. Each simulated pass completes
without advancing the clock through a delay. Both host suites, ten browser
suites, the three PlatformIO targets and first-flash package verification
passed for `founder-dev.20261203.147`. Physical AHT20 startup, hot-plug
and fault timing remain open.

## Founder equipment row status memory

The status builder serializes one configured auxiliary equipment row at
a time and reuses the document's allocation for the next row. Both
status aliases returned the full fixture with seven equipment slots,
42 rules and 64 events in 38,819 and 39,006 bytes. The blank status
fixture was byte-identical to the previous host build. Forcing a write
failure at the fifth auxiliary device returned HTTP 503 and
`STATUS_MEMORY` on both aliases. The next request on each alias
returned the same equipment array as the full fixture.

All three PlatformIO targets, both host suites, ten browser suites,
the embedded JavaScript and route checks, and offline image and
first-flash package verification passed. Physical memory margin on
`founder-dev.20261203.146` still requires
the [populated bench run](board-bringup.md#pending-acceptance).

## Founder populated bench qualification

The paused recorder can pin the expected controller ID and require
minimum counts of configured equipment and physical sensors in every
status sample. Equipment counts include the five auxiliary device slots
and two enabled PWM ports. The inventory check stops before the next
workload read if the equipment settings or counts fail the requirements.
The report retains the requested and measured counts.

Offline reports include client-observed status and workload body sizes.
With any acceptance limit configured, the report requires a successful
nonempty read from every selected route and a sample for every selected
memory floor at every successful status read. The summary workload now
sends the documented 15-minute history window explicitly, after the
first .92 reference run returned HTTP 400 without the window.

The 36 recorder tests and five route-contract tests passed. The live
inventory rejection and the remaining hardware gate are recorded in
the [bring-up log](board-bringup.md#memory-margin-bench-availability-on-3-december-2026).

## Founder bench route contract

The CI route checker compares the bench recorder's status, history and
snapshot workload paths against documented Founder GET routes. All five
route tests and 31 recorder tests passed.

The final software checkpoint `founder-dev.20261202.145` passed all
three PlatformIO builds, both host suites, ten browser suites, embedded
JavaScript and portable profile checks, and offline Founder image and
first-flash package verification. The legacy pump bench suite compiled.
Physical evidence remains at the recorded bench checkpoints.

## Founder bench identity and uptime validation

The simulated recorder rejects absent, empty and malformed identities
before taking a baseline or accepting a sample. Boolean and negative
uptime fields are recorded as sample errors. The offline report marks
the affected run incomplete or unsuccessful. All 31 recorder tests
passed.

## Founder bench client read timing

The recorder measures status body reads and optional workload reads
with the client's monotonic clock. The offline report keeps their
peaks separate from device measurements. Simulated reports verify
route isolation, error durations and omission of malformed or absent
timings. All 30 recorder tests passed.

## Founder equipment status JSON lifetime

The status builder releases the temporary ArduinoJson allocation
between the fan, catalog and equipment groups. A failed write in
any of the three groups returns the complete HTTP 503 response on
both aliases. The next request returns all groups. The blank host
status fixture is byte-identical to the previous build, and both
aliases still return the full seven-slot, 42-rule, 64-event fixture.
The full fixture retains its 38,819 and 39,006-byte body sizes. The
Founder host suite, route and JavaScript checks, Founder build
`founder-dev.20261202.145`, and offline image and package verification
passed. Physical heap and fragmentation measurements remain open.

## Founder boot session in soak reports

The simulated recorder accepts a stable boot ID and rejects malformed,
changed or disappearing IDs even if uptime increases. Responses from
older firmware without the optional field still use uptime checks.
All 29 recorder tests passed.

## Founder boot session identifier

The Founder host fixture verifies the 16-digit lowercase hexadecimal
format, stability across status requests and a changed identifier
after simulated boot initialization. The browser export fixture
confirms the identifier is omitted from diagnostic downloads. The
Founder host suite, ten browser suites, route and JavaScript checks,
all three PlatformIO builds, and offline image and package verification
passed for the software checkpoint `founder-dev.20261202.144`.

## Founder snapshot download bench workload

The simulated paused recorder rotates live history and the four
snapshot downloads at one additional read per interval. It records
the response status, byte count or error, keeps the final status
sample and omits all download contents. The offline report separates
snapshot workload errors from history and status. All 28 recorder
tests passed.

## Founder cutoff lag in soak reports

Simulated samples preserve cutoff counts and measured lag values.
The offline report gives the observed counter delta and the lifetime
lag peak. A configured `--max-cutoff-lag-us` accepts the boundary and
fails on a higher, missing or saturated peak. The recorder continues
to require a paused controller and zero reported duty throughout the
recording. All 27 recorder tests passed.

## Founder profile request UTF-8

Both preview fixtures reject stray continuation bytes, overlong
encodings, raw surrogate encodings, code points above U+10FFFF and
incomplete multibyte sequences before processing the profile.
Boundary Unicode scalars and existing escaped strings pass. The
request reader and the profile text-length validator share the same
UTF-8 scalar check. The Founder host suite, portable profile schema
and validator tests, Founder build `founder-dev.20261202.143`, and
offline image verification passed.

## Founder control body limit before copy

The HTTP fixture submits a padded command one byte above the 16 KiB
limit. The handler returns the existing HTTP 400 JSON using zero
body-argument reads. Settings and dispatch counters stay unchanged,
and the same command ID at exactly 16 KiB reaches the command handler
and updates the test settings. The Founder host suite, route and
JavaScript checks, Founder build `founder-dev.20261202.142`, and
offline image and package verification passed.

## Founder preview body limits before copy

The Founder HTTP fixture sends the exact existing body limit to each
POST preview and confirms dispatch to the builder. One byte over the
limit returns a complete HTTP 413 with zero indexed body-argument reads
and no change to timing counters. The check runs at the application
boundary after the HTTP server has framed the request.
Both host suites, the HTTP route checks, Founder build
`founder-dev.20261202.141`, and offline image verification passed.

## Founder timed digital deadline lag

The driver fixture covers an exact deadline and two outputs expiring on
one delayed tick. The interrupt clears both outputs and counts them
separately. The latest and peak lag are 3,000 µs for that tick, and a
manual stop leaves the count unchanged. During a simulated blocked
status send, the next status after the cutoff reports one expiration
with zero lag. These fixtures exercise the software clock and GPIO
adapter. The Founder host suite, build `founder-dev.20261202.140`, and
offline image and package verification passed. The application ELF
places the callback in IRAM and the counters in DRAM. Its callback
calls remain limited to clock and critical-section functions. Physical
cutoff and jitter measurements remain open.

## Founder MQTT status in System diagnostics

The browser fixture checks localized build and send timings, a send
peak on a skipped cycle and the three MQTT status failure counts.
The diagnostics download retains typed measurements and skips malformed
values, unexpected fields and broker credentials. Older status responses
continue to work without MQTT status timing. The ten browser suites,
JavaScript and route checks and Founder build `founder-dev.20261202.139`
passed.

## Founder HTTP snapshot download timing in soak reports

The simulated recorder retains timings only for the four documented
snapshot download routes. The offline report keeps their timing and
body-size peaks and the observed response and unavailable count deltas
separate. All 26 recorder tests passed.

## Founder HTTP snapshot download timing

The host fixture serves the event, signal and both configuration
downloads through their registered handlers. It injects independent
build, header and send delays across the microsecond timer wrap.
The event fallback counts the complete HTTP 503 body and only changes
that route's counter and send peak. The setup-network rejection of
virtual-sensor configuration leaves the download timing unchanged.

The Founder host suite, route and JavaScript checks, Founder build
`founder-dev.20261202.138`, and offline image and package verification
passed. Physical timings remain open.

## Founder MQTT status timing in soak reports

The simulated recorder preserves MQTT status build time, payload size,
available send time and failure counters. The offline report calculates
peaks independently of connected-session service and reports observed
changes in construction, oversize and transport failures. The fixture
covers missing fields on older firmware and rejects invalid values.
All 25 recorder tests passed.

## Founder MQTT status timing

The MQTT fixture injects independent delays into snapshot construction
and the publish call across the 32-bit microsecond wrap. An oversized
snapshot updates its measured bytes and build time and leaves the send
peak intact. A failed in-budget publish records the send duration.
Connected-session service timing remains independent.

The Founder host suite, ten browser suites, route and JavaScript checks,
Founder build `founder-dev.20261202.137` and offline image and package
verification passed. Physical MQTT timing remains open.

## Founder MQTT status packet budget

The production network loop sends a packet that fits the 32 KiB buffer
exactly, skips the next snapshot one byte above the limit and still
publishes virtual signals. The fixture distinguishes an empty status
build from the size skip and from a failed in-budget transport write.
The transport failure closes the connection and a subsequent connection
resumes publishing. The Founder host suite, route and JavaScript checks,
Founder build `founder-dev.20261202.136` and offline image and package
verification passed. Broker and controller measurements remain open.

## Founder event snapshot row allocation

The status and events routes share a buffered serializer that constructs
one reusable event object. Its JSON slot pool holds the fields of one
record even when the ring is full. The final response remains buffered
so a failed write can return a complete HTTP 503.

The Founder host suite passed with the original full-ring sizes and
with mixed events that include escaped names, optional details and a
configuration row without sensor fields. The embedded and standalone
event objects matched, and the short-write fixtures confirmed HTTP 503
and recovery. All ten browser suites, the three PlatformIO builds and
offline image and package verification passed for
`founder-dev.20261202.135`. Physical heap and runtime measurements remain
open.

## Founder timed cutoff during HTTP send

The registered status route starts sending a snapshot while the scheduled
pump pulse is active. During a simulated 1.5-second synchronous send,
the timer callback leaves the pin high at 499 ms and drops it at 500 ms.
Only after the send returns does the control pass update the durable
ledger to `COMPLETED` with 500 ms recorded. The in-flight snapshot still
shows its captured state, and another control pass leaves the output off
and the completion record intact. The Founder host suite passed.
Physical cutoff timing under a slow client remains open.

## Founder full equipment status capacity

The host fixture saves five auxiliary profiles and two PWM fans in Pause,
with six temperature rules per slot and 39-character names. The persisted
configuration occupies 7,211 bytes. A full ring contributes 64 configuration
events. Both status aliases return HTTP 200 with equivalent equipment, event
and output data. The observed bodies are 38,782 and 38,969 bytes, including
the prior HTTP timing in the second reply. All 42 rules and diagnostic rows
are present, and the complete Founder host suite passed.

These sizes describe this configuration with the host sensor fixture.
Sensor inventory, complex rules, runtime heap fragmentation and physical
heap and stack margins remain to be measured.

## Founder preview timing in soak reports

The simulated recorder retains independent preview route timings, and the
offline report summarizes the size, build and send peaks and observed
HTTP response and 503 deltas. The fixture covers an unknown route,
invalid timings, invalid counters and status from older firmware without
the preview timing group. All 24 recorder tests passed.

## Founder HTTP preview timing

The host fixture exercises the saved and draft automation previews,
profile bindings and profile import through the registered HTTP handlers.
It crosses the microsecond timer wrap, injects separate build, header and
send delays, and verifies per-route peaks and the complete HTTP 503 fallback.
Preflight rejections leave the preview counters untouched. The existing
`outputs` short-write fixture also passed on both status aliases.

Founder and legacy host suites, ten browser suites, the HTTP route and
embedded JavaScript checks, the Founder build `founder-dev.20261202.134`,
and offline image and first-flash package verification passed.
Physical timing and memory samples remain open.

## Founder timed runs at Berlin daylight-saving transitions

The host fixture supplies the Berlin schedule times around the skipped
and repeated hour. The 02:30 spring occurrence is recorded as skipped
with a 29-minute catch-up limit and runs at 03:00 with a 30-minute limit.
The first autumn 02:30 occurrence completes its monotonic 500 ms pulse.
The second 02:30 leaves the output off and the durable ledger unchanged.
The Founder and legacy host suites, ten browser suites, recorder and
route checks, Founder application image and offline first-flash package
verification passed at this software checkpoint.

## Founder decoded command identity validation

The command fixture rejects embedded zero bytes in decoded names and
IDs, a non-string ID and an ID beyond 47 bytes. Rejected requests leave
settings and NVS unchanged. A valid ID still works once and is then
rejected as a duplicate. The MQTT fixture also omits an invalid ID from
the acknowledgment. The Founder host suite passed.

## Founder HTTP control timing in soak reports

The simulated recorder retains dispatch timings and fixed acknowledgment
counts when available. The report computes the build, send and size
peaks and the observed count deltas. The fixture covers a malformed
fallback count and firmware responses without the optional timing
object. All 23 recorder tests passed.

## Founder HTTP control timing

The control fixture crosses the 32-bit microsecond boundary while
injecting delays into a preferences write and the response send. The
status report preserves independent processing and send peaks and
counts both fixed acknowledgments. A rejected media type leaves the
dispatched command counters intact. The Founder host suite and HTTP
route check passed.

## Founder MQTT acknowledgment construction and writes

The network fixture covers accepted and rejected outcomes with no
detailed response. Both retain the command ID. A short JSON write
counts as a failed acknowledgment without publishing a partial packet.
A failed publish also increments the counter and closes the transport.
The Founder host suite passed.

## Founder HTTP command acknowledgment under memory pressure

The cold-boot HTTP fixture injects a short acknowledgment write after
a committed target change and after a failed preferences write. The
fixed response preserves HTTP 200 with `ok: true` and HTTP 400 with
`ok: false` respectively. The latter leaves the targets intact. A
subsequent request returns a complete detailed acknowledgment.
The Founder host suite passed.

## Founder browser clock-loss setting

The automation browser fixture checks the default off setting, save and
reload for a PWM fan, and the live rule diagnosis. It rejects saving a
date condition with opt-in and verifies that timed pumps have no
checkbox. Switching to manual mode removes the opt-in. The browser
suite and route check passed.

## Founder clock-loss operation with explicit opt-in

The production equipment fixture starts without calendar time, observes
valid time while released, and then loses the clock. Continuous PWM and
analog demand continue with usable readings and apply the configured
fallback when readings age out. A timed pulse is interrupted, and the
daily fan plan stays off until the clock returns. The pulse ledger prevents
replay. The fixture verifies that a tachometer fault, an active override,
the setup portal, Pause and the OTA inhibit clear permission. The
default configuration still blocks automatic demand during clock loss.
The Founder host suite passed. Physical validation remains open.

## Founder clock-loss opt-in storage

The configuration fixture rejects opt-in on the timed pump, a scheduled
fan and a calendar-dependent rule. Invalid types and ineligible settings
leave NVS and the configuration revision intact. Opt-in for continuous
automatic PWM and analog outputs survives a reload and a schema 6 backup
restore. The restore leaves operation paused. The Founder host suite,
HTTP route check and ten browser suites passed.

## Founder clock-loss configuration candidates

The production fixture identifies the sensor-only PWM fan as a candidate.
The mixed calendar condition and timed pump are ineligible, and the
scheduled fan has no automatic decision. The fixture verifies that the
existing clock-loss block applies to all affected outputs. The Founder
host suite passed.

## Founder OLED home clock snapshot

The display fixture checks the unsynchronized clock placeholder. A
valid frame samples the clock once and renders 11:59 together with
the 12:00 next action. Next-action selection receives the same epoch,
minute and day key used for the displayed clock. The Founder host suite
passed.

## Founder I²C root scan diagnostics

The driver fixture checks separate counters for scope and probe failures.
Both failures preserve the last successful scan timestamp. A complete
retry advances the timestamp and the success counter. The status fixture
checks null inventory age before the first complete scan and the
four numeric fields after a scan. The Founder host suite passed.

## Founder command deadline clock sample

The command fixture still rejects a deadline at the current second and
requests issued without a usable clock. A remote timed start with an
expiry 61 seconds away is rejected, while the 60-second boundary passes
with one validated clock sample. The Founder host suite passed.

## Founder command body completion

The shared command parser rejects a second object, an array, text and a
zero byte after the command object. The fixture confirms that none
changes the settings or writes NVS. JSON whitespace after the object
is accepted. The Founder host suite passed.

## Founder MQTT command payload copy

The network fixture injects a copy failure and checks that command
dispatch and acknowledgment are skipped. An embedded zero byte and a
4097-byte payload also skip dispatch. A 4096-byte payload reaches the
shared handler in full and produces an acknowledgment with its command
ID. The Founder host suite passed.

## Founder RTC backup reconfiguration

The production driver fixture distinguishes an I²C timeout from an
address NACK. After a timeout, a successful read retains the verified
backup configuration. After a NACK, the driver reports it unverified
until the backup registers are successfully written and read back.
The fixture covers a failed reconfiguration and a successful retry.
The Founder host suite passed.

## Founder status clock snapshot

The pump fixture checks that an entire status response samples the
calendar once and reports a next action on the following day at 23:59.
The clock-loss fixture checks that the same single sample produces an
unknown status time and matching execution blocks. The Founder host
suite passed.

## Founder timed-run timestamp across a clock correction

The scheduled pump fixture steps the clock back immediately after the
reservation write. The start and completion records retain the reservation
timestamp as their floor. The monotonic 500 ms cutoff still completes,
the consumed occurrence stays blocked, and a later occurrence starts.
The Founder host suite passed.

## Founder MQTT session setup write failures

The network fixture injects a failed subscription write and a failed
availability write on successive connection attempts. Each failure closes
the transport and increments the setup counter. Service and telemetry wait
for a successful attempt at the existing retry interval. The Founder host
suite passed.

## Founder MQTT service timing

The network fixture injects independent delays into connection attempts
and connected service calls, including a timer crossing the 32-bit
microsecond boundary. A failed connection updates its own measurements
and leaves the previous service sample intact. The soak fixture checks
independent maxima, zero-duration samples and missing values on older
status responses. The Founder host suite and 22 soak tests passed.

## Founder I²C root scan transport failures

The device fixture stages a root ACK, injects a timeout on the next
address and confirms that both downstream sensors remain available.
The sensor on the staged address publishes a new sample, and the next
scan interval completes successfully. The fixture also retains coverage
of address NACKs and lost bus scope. The Founder host suite passed.

## Founder JSON request body framing

The production route fixture covers missing, shorter and longer bodies
against the declared length. A validly framed body reaches the command
or preview even when a URL argument has the same name as the framework's
body argument. The Founder host suite and HTTP route check passed.
Arduino WebServer handles socket reads before these checks.

## Founder JSON media types

The production route fixture checks the control endpoint and three POST
preview endpoints. The exact JSON type reaches body validation with
mixed case, boundary whitespace, or parameters. Missing, unrelated and
look-alike types return HTTP 415. The Founder host suite and HTTP route
check passed.

## Founder interruption on sensor loss

The host fixture invalidates the input of an active automatic pump. The
pin is low when the interruption journal entry is written in that same
pass. The following pass performs no duplicate journal write. The Founder
host suite, `.112` application build and offline image verification passed.

## Founder condition calendar dependence

The host suite checks pure sensor conditions, an empty condition and a
date range nested under a mixed OR tree. During clock loss, the status
fixture marks the mixed time-window condition as calendar-dependent and
the sensor-only fan condition as independent. Both retain the existing
`WAIT_TIME` execution gate. The `.111` Founder build, offline application
verification and HTTP route check passed.

## Founder clock loss and recovery

The Founder host suite ran the equipment controller with continuous PWM
and analog demand, a mixed sensor and calendar condition, a periodic fan
and an active sensor-triggered pump pulse. Losing the clock blocked the
automatic outputs and recorded the pulse as interrupted. Recovering the
clock with stale readings restored the periodic fan and the eligible
sensor fallback. Fresh readings restored continuous demand. The pump
occurrence stayed consumed during the same minute.

On `founder-dev.20261202.110`, the host journal write hook observes
both zero applied duty and a low pump pin when the interruption record
is written. The Founder S3 build, route checks and offline application
verification passed.

## Founder next-action midnight label

The host fixture reports an 08:00 action as today at 07:30 and as tomorrow
at 23:59. The reported minute and day label come from the same calendar
selection. The Founder host suite, route checks, `grova_founder_s3` build
for `founder-dev.20261202.109` and offline image verification passed.

## Founder baseline and next-action calendar snapshots

Host fixtures confirm one clock sample for a configuration save and one
for a next-action lookup. The stored pump baseline matches the sampled
calendar, and the preview is unavailable without valid time. Existing
backward-clock-step tests still verify the monotonic cutoff and the
durable no-replay guard.

Founder host suite, route checks, the Founder build for
`founder-dev.20261202.108` and offline image verification passed.

## Founder equipment calendar snapshot

The equipment pass now uses one epoch for its local calendar, timed
schedule selection, sensor pulse cooldown and reservation timestamp.
The physical pulse still uses the independent monotonic cutoff. The host
calendar fixture crosses midnight and New Year and verifies minute, weekday
and both calendar date representations. The application fixtures cover
clock loss, backward clock steps, pump cutoff and no replay.

Founder host suite, route checks, the Founder build for
`founder-dev.20261202.107` and offline application verification passed.

## Founder bench HTTP counter windows

All 22 recorder fixtures passed. The report keeps the first and last valid
response and HTTP 503 counts for status and each history route. A delta
requires at least two valid samples and counters that neither decreased nor
reached saturation. Older logs and malformed optional fields still provide
their timing peaks. Status counts represent responses completed before the
sample's own HTTP request finished.

## Founder HTTP response and 503 counters

The status timing fixture checks previous-response counts across the two
status aliases and injects an HTTP 503 into each. Direct status generation
leaves the counts alone. History check fixtures confirm that a live-route
503 increments its own count while the daily route retains its own values.
The firmware counters saturate at the 32-bit maximum.

Founder host suite, route checks, the Founder build for
`founder-dev.20261202.106` and offline image verification passed.

## Checked Founder automation previews

Saved, draft and replay previews now verify JSON completion within a 32 KiB
response budget. Denied writes returned complete HTTP 503 errors for all
three paths without output-driver calls, NVS writes or changes to the
observed status snapshot. Existing invalid and stale draft checks continued
to return their validation errors.

Founder host suite, route checks, the Founder build for
`founder-dev.20261202.105` and offline application verification passed.

## Checked Founder profile previews

Both profile preview routes returned complete HTTP 503 errors when their
final buffer write was denied. Denying all writes also denied the normal
error builder, so the endpoints used a fixed JSON body from program
memory. Both recovered with the original response on the next request.
The equipment revision and NVS contents remained unchanged. Existing
48-source and 12 KiB candidate-limit coverage passed.

Founder host suite, route checks, the Founder build for
`founder-dev.20261202.104` and offline application verification passed.

## Checked Founder configuration persistence

A denied final configuration write leaves the previous NVS bytes, revision
and running output untouched during a regular save. A denied timed baseline
write on clock recovery preserves the stored configuration, enters Pause,
blocks another release and holds the scheduled pump off. Both failures
were injected in the production equipment code through the host adapter.

Both host suites, route checks, the Founder build for
`founder-dev.20261202.103` and offline application verification passed.

## Checked Founder configuration exports

The equipment and virtual-sensor export fixtures deny each response's final
buffer write. Each route returns HTTP 503 and the complete `Configuration
unavailable` JSON. The next request returns the original complete export.
An oversize document is rejected before any reservation and the same
document succeeds at its exact size limit. The configured outputs and NVS
snapshot were unchanged by the export checks.

Both host suites, route checks, the `grova_founder_s3` build for
`founder-dev.20261202.102` and offline image verification passed.

## Windows host test cleanup

The Windows host runner twice passed the test executables and then hit an
access error while removing `wifi_web_tests.exe`. It now retries temporary
cleanup for Windows access and sharing errors. A fault injection passed
after one sharing violation and propagated an error after persistent
locking. An unrelated permission error propagated immediately. The full
Windows host suite passed with the cleanup change.

## Checked Founder history metadata writes

History metadata and summaries use the same checked buffered JSON writer
as status. Buffer sources passed to ESP32 string concatenation have space
for the terminating byte copied by the Arduino core. When a metadata
write fails, the HTTP handler serves the full `HISTORY_MEMORY` body
directly from program memory. Host injections covered an initial
reservation failure and denied buffered writes in live and summary
responses. Both recovered on the next request.

Both host suites and route checks passed. The maximum live and monthly
host responses remained within their existing caps. The Founder build for
`founder-dev.20261202.101` and offline image verification passed.

## Bounded Founder recorder reads

All 21 recorder fixtures and 14 OTA-check fixtures passed. The recorder
rejects status bodies over 1 MiB, a mismatch with the advertised length
and a body that crosses the ten-second deadline checked between reads.
It declines HTTP redirects for both status and history work. The paused
`.92` reference completed a 5.16 s read-only run with two valid samples and
no errors. The 1 MiB limit belongs to the host recorder.

## Founder browser status timeout check

In [PR run #269](https://github.com/grovahome/grova-cube-firmware/actions/runs/46863725605),
all firmware builds and host suites passed. The browser suite found the
status lock held at its separate assertion after a timeout. The fixture
now pauses periodic polling for that scenario and samples the refresh
result, connection and lock in one browser task. It verifies that
activation remains disabled while offline and that a successful request
reconnects before periodic polling resumes. All ten browser suites passed
locally with Playwright Chromium.

## Founder bench output identity checks

The recorder and OTA status fixtures reject duplicated, absent and unknown
auxiliary output IDs. Each of the five expected IDs must occur once, in any
order, and both PWM fans must report numeric zero duty. All 19 recorder and
14 OTA fixtures passed. A read-only check on the `.92` bench confirmed Pause,
the expected ELF fingerprint, revision 16, `ota_0` in the valid/accepted
state and all seven reported outputs off.

## Streamed Founder bench reports

All 19 recorder fixtures passed, including an offline report while the
last JSON Lines record is still being written. A synthetic 30-day recording
with 43,201 one-minute samples produced identical report values before and
after the change. On this host, traced Python allocations peaked at
83,281,883 bytes for the previous report and 161,263 bytes for the streamed
report. The sample values and durations were simulated.

## Founder bench memory floors

All 18 recorder fixtures passed. A floor equal to the recorded minimum
passes, while absent telemetry and values below the floor fail. A recording
that aborted can still show the measured minima and returns a failure exit
code when evaluated against a floor. On the `.92` reference file, 179,120 bytes
of internal heap low-water and 2,276 bytes of loop stack low-water passed
at those floors. An internal heap floor of 179,121 bytes failed. These
thresholds exercised the CLI against known observations.

## Founder bench status timing recording

All 15 recorder fixtures passed, including missing and malformed status
timing values, independent peaks and legacy reports. A read-only 15.09 s
run at five-second intervals collected four healthy samples on
`founder-dev.20261202.92` with equipment revision 16 and no uptime
discontinuities. The status peaks observed since boot were 17,852 µs to
build, 25,983 µs in the send call and 13,883 bytes. The minimum reported
internal heap low-water mark was 179,120 bytes, the smallest sampled free
block was 180,212 bytes and the loop stack low-water mark was 2,276 bytes.
These are reference readings for the installed build and include peaks
reached before recording began. The run used regular status polling on
the paused bench board.

## Founder status document lifetime

The root status document now releases its allocations before equipment and
event documents are populated. The response keeps the existing field order
and bounded reservation hint. The host fixture verified byte-identical
repeated responses, denied-reserve fallback and a valid response above the
32 KiB reservation ceiling. The route checks, Founder build for
`founder-dev.20261202.100` and offline image verification passed. The target
heap low-water mark for this change remains to be measured on the board.

## Founder compact signal snapshot write failures

The compact telemetry fixture denies the final buffered write and verifies
that the caller keeps its previous output. The signals route returns the
documented 503 on a virtual snapshot write failure. Its next successful
response contains the same compact snapshot as the MQTT builder. The
16 KiB compact payload limit still applies.

Both host suites, route checks, the `grova_founder_s3` build for
`founder-dev.20261202.99` and offline image verification passed.
Physical memory pressure remains open.

## Founder fan status write failures

The production fan writer rejects every too-short append limit with the
default configuration for both fans, including nested rules, intervals and
schedules. The status fixture checks rejection of the final JSON delimiter
and confirms that both aliases return `STATUS_MEMORY` and recover after a
fan section write failure.

Both host suites, route checks, all three firmware builds and offline image
verification for Founder `founder-dev.20261202.98` passed. The V1 firmware
build verifies its two shared fan writer call sites. Physical memory pressure
remains open.

## Founder event log write failures

The app fixture denies the final buffered write of the standalone snapshot
and verifies that the partial snapshot is discarded. A denied event log
write returns HTTP 503 with the documented JSON on both status aliases and
the events route. The following request returns a complete event log.

Both host suites, the HTTP route checks, the `grova_founder_s3` build for
`founder-dev.20261202.97` and offline application verification passed.
Physical memory pressure remains open.

## Founder equipment status write failures

The shared JSON writer rejects an overflowed document built with a denied
allocator. The equipment fixture rejects the first, middle and final buffer
writes. Incomplete equipment status returns HTTP 503 with `STATUS_MEMORY`
on both aliases. Both recover with complete `equipment` and `fan_ports`
arrays on the following request.

Both host suites, the HTTP route checks, the `grova_founder_s3` build for
`founder-dev.20261202.96` and offline application verification passed.
Physical memory pressure remains open.

## Founder device and signal snapshot write failures

The physical device fixture exercises every byte limit below the complete
populated `devices` section. The app fixture rejects the `devices` write
on both status aliases and `/api/v1/signals`. Each route returns its
documented HTTP 503 JSON and recovers on the next request. Fixed-decimal
output and sensor fields now use stack buffers. The ESP32 formatter keeps
the Arduino precision used before this change.

Both host suites, the HTTP route checks, the `grova_founder_s3` build for
`founder-dev.20261202.95` and offline application verification passed.
Physical memory pressure remains open.

## Founder outputs status memory failure

The output writer rejects every simulated append limit below the complete
section length. A forced write failure within `outputs` returns HTTP 503
and the complete `STATUS_MEMORY` JSON on both Founder status aliases.
The next request returns valid JSON with all five generic output rows
and reports the previous error in HTTP timing.

Both host suites and the route checks passed. The `grova_founder_s3` build
for `founder-dev.20261202.94` and offline image verification passed.
Physical memory pressure remains open.

## Founder root status memory failure

Both host suites and the HTTP route checks passed. The Founder HTTP
fixture rejected the first buffered root write on `/api/v1/status` and
a later buffered write on `/api/status`. Both returned HTTP 503 and the
complete `STATUS_MEMORY` JSON. After each injection, the next request
returned valid status and recorded the error response's code and body size
in HTTP timing. The MQTT fixture skipped a failed status snapshot,
published virtual signals independently and resumed status at the next
interval. The status reservation fixture still verified byte-identical
output and fallback after a denied reserve.

The `grova_founder_s3` build for `founder-dev.20261202.93` and offline
application verification passed. The tests inject application write failures
in the host adapter. Physical heap pressure and failures in separately
appended status sections remain open. This step used no board test or OTA.

## Founder status buffer reservation

Both host suites and the HTTP route checks passed. In the status fixture,
the 8,266-byte response took nine output capacity increases on the first
call and one on the next. The output was byte-identical. A denied initial
reservation fell back to ordinary growth, and a synthetic 36 KiB field
verified both the 32 KiB reservation ceiling and an intact larger response.
The hint returned to the smaller size after the large field was removed.
These capacity counts are from the host adapter.

The `grova_founder_s3` build passed (124,800 bytes of RAM and 1,402,853
bytes of flash), and the application image verified offline. On 2 December
2026, application-only ArduinoOTA updated `grova-core-7C4FADB7F060` from
`founder-dev.20261202.91` in `ota_1` to `founder-dev.20261202.92` in
`ota_0`. The new build matched the application and reported SDK state
`valid` and application acceptance `accepted`. The Founder profile, OTA
readiness, Pause, seven reported zero duties, equipment revision 16 and
the equipment payload digest were confirmed before and after the update.

- Application SHA-256 `5744eb4c84af2c1ae3c1d40cd024a60a65b446c9b72c3349bef54a79e2d1b36a`
- Matching image and running ELF SHA-256 `c9ae7701df9e30a91b698378c396d197ff9a5c02e8ea98eecea7fb068a748d26`

The same LAN client made 17 status GETs at roughly half-second intervals
on each build. All returned HTTP 200 and matching Content-Length. The
16 previous-response records per build matched the received body sizes.
This was a short comparison on the same paused board at different
uptimes (258 s on .91 and 8 s on .92 at the first recorded pair).

| Firmware | Median build (µs) | Maximum build (µs) | Median send call (µs) | Median body bytes |
| --- | ---: | ---: | ---: | ---: |
| `.91` | 17,738.5 | 18,354 | 15,089 | 13,853 |
| `.92` | 15,104.5 | 15,241 | 15,323.5 | 13,840 |

Local evidence is `.cache/perf002-status-reservation-91.jsonl` and
`.cache/perf002-status-reservation-92.jsonl`. Heap exhaustion during final
assembly and electrical cutoff under load remain open.

## Founder status HTTP timing

Both host suites and the HTTP route checks passed. The production HTTP
fixture exercised both status aliases across the 32-bit microsecond
boundary. It checked that the first reply omits the counters, each
subsequent reply describes the previous response and the three peaks are
independent. Simulated cache-header setup was excluded. A direct status
serialization left the HTTP counters alone. The same timing path passed
the five history route regressions, including a 503 retaining earlier peaks.

The `grova_founder_s3` build passed (124,792 bytes of RAM and 1,401,513
bytes of flash). Offline application verification passed. On 2 December
2026 application-only ArduinoOTA updated `grova-core-7C4FADB7F060` from
`founder-dev.20261202.90` in `ota_0` to `founder-dev.20261202.91` in
`ota_1`. The new build matched the image and reported SDK state `valid`
and application acceptance `accepted`. Founder profile, OTA readiness,
Pause, seven zero duties, revision 16 and the equipment payload digest
were verified before and after OTA. The same post-check passed after
the measurement.

- Application SHA-256 `50db8a568edc21d67e589f6d53bfbb9dc9a5a57698e46e71148e5c25fb2bbb06`
- Matching image and running ELF SHA-256 `421ec8c9be714aa0e187655b82e86dff362e2c6e22c5762653a7192b7d1e1616`

Twelve paused GETs alternated between the two aliases at roughly
one-second intervals. All returned HTTP 200 and matching Content-Length.
All eleven consecutive pairs matched the previous response size, and
the sampled status remained healthy without an uptime decrease. The
largest observed build time was 17,871 µs, send-call time was 20,629 µs
and body size was 13,849 bytes. The `web` stage peak since boot was
41,710 µs. The phase peaks are independent. The run used one LAN client
and did not measure slow clients, maximum configurations or electrical
cutoff latency. Local recording `.cache/perf002-status-http-91.jsonl`
has SHA-256 `45571c7c59a2c110201f9b2fbe56ddc1fe9ae17c72ccc2469a2d2e0add90bd64`.

## Founder OLED page budget

The production driver and display fixtures passed for 16 × 64-byte and
8 × 128-byte page layouts. The tests checked the two-page limit, continuation
without rendering again, zero writes for an unchanged canvas and a complete
refresh after an injected write failure. They also checked that runtime
initialization clears the display in bounded passes before powering it on,
and exercised hot-plug, wake and the local menus. Both host suites and the
HTTP route checks passed. The Founder application build passed (124,768
bytes RAM and 1,401,245 bytes flash), the standalone image verified offline
and the separate Founder bring-up build passed.

On 2 December 2026, application-only ArduinoOTA updated
`grova-core-7C4FADB7F060` from `founder-dev.20261202.89` in `ota_1` to
`founder-dev.20261202.90` in `ota_0`. The board reported SDK state `valid`
and application status `accepted`. Before and after the update it reported
the Founder profile, OTA readiness, Pause, seven zero duties and revision 16.
The equipment payload digest matched, including after the recording.

- Application SHA-256 `207ab5d72a715084fed0d41ad686b7c43eb6488ac44e78c3a41488d48cc81e92`
- Matching image and running ELF SHA-256 `aed45b7b7c08e904bd1a0562cde060b8cfcc170a0a58e45d3733076430cb5190`

The detected SH1107 produced 11 healthy samples in a 10.08 s paused
status recording with successful flush results, no errors and no uptime
discontinuities. Observed since-boot peaks on the same board were:

| Firmware | OLED flush (µs) | Regular `display_input` stage (µs) | `web` stage (µs) |
| --- | ---: | ---: | ---: |
| `.89` | 87,482 | 89,422 | 40,632 |
| `.90` | 16,254 | 13,252 | 38,831 |

The OLED flush counter includes the initial synchronous welcome frame.
The stage peaks cover regular loop passes. The local `.90` recording is
`.cache/perf002-oled-budget-90.jsonl` (SHA-256
`cdb461845cbef3f641d0f56b90e6628651b514ef65999bed8fb832191e506fe8`).
Visual checks of partially updated frames and electrical cutoff under load
remain open. The page cap bounds the transfer work per pass. Bus fault timing
still depends on controller timeouts and needs bench validation.

## Founder OLED frame timing

Both host suites passed. The production display fixture injected separate
canvas and Wire delays across the 32-bit microsecond boundary. It checked
both measured phases and verified that a throttled redraw and a missing
OLED leave the recorded frame alone. The status fixture checked omission
before the first attempt, independent peaks and a failed flush result.
The HTTP route check and embedded JavaScript syntax check passed.

The `grova_founder_s3` build passed (124,768 bytes of RAM and 1,401,005
bytes of flash), and the standalone image passed offline verification.
On 2 December 2026 ArduinoOTA updated `grova-core-7C4FADB7F060` from
`founder-dev.20261201.88` in `ota_0` to `founder-dev.20261202.89` in
`ota_1`. The read-only checks confirmed the Founder profile, OTA readiness,
Pause, seven reported zero duties, equipment revision 16 and the same
equipment payload digest. The new build matched the image and reported
SDK state `valid` and application acceptance `accepted`.

- Application SHA-256 `f5c1087dc8508576d61834133fe7ae780f7c8e0310fcce71835e5c427723d353`
- Matching image and running ELF SHA-256 `d791ef06c38399056f1aeb82112ab029f55c8ed6d48034a1061bb46a867b8306`

The board detected its SH1107. A paused recording ran for 10.14 s and
returned 11 healthy samples with no errors or uptime discontinuities.
All samples reported successful flushes, distinct latest timing pairs and
nondecreasing peaks. The since-boot peaks were 1,899 µs for rendering,
87,482 µs for the flush and 89,422 µs for the full `display_input` stage.
The phase peaks are independent and may come from different loops. The
flush includes page processing and I²C writes. No external cutoff or
electrical timing was measured. The local recording is
`.cache/perf002-oled-89.jsonl` (SHA-256
`54f5ea79a53d8f01a13147adbff82e434adb61136743c93fd3063a711575c8b7`).

## Founder bench history workload

On 2 December 2026, the `grova_founder_s3` build at `9737763` passed
(124,744 bytes of RAM and 1,400,453 bytes of flash). Offline application
verification, 14 recorder tests, 14 OTA checker tests and four HTTP route
checks passed.

Application-only ArduinoOTA updated `grova-core-7C4FADB7F060` from
`founder-dev.20261201.87` in `ota_1` to `founder-dev.20261201.88` in
`ota_0`. After restart the expected Founder profile and ELF fingerprint
matched. The SDK state was `valid` and application acceptance was
`accepted`. OTA readiness, Pause, seven reported zero duties, revision 16
and the equipment payload digest were confirmed before and after the update.
The same post-check passed after the workload.

- Application SHA-256 `5020043d893154d9bfb5f03693617e31bc3227fdf0c84e08c32352b8c4e48271`
- Matching image and running ELF SHA-256 `a74f08fd73e96a95e416f56a0c363d860aed865f9f27e19d2854968b44da011b`

The paused recording ran for 60.14 s with a five-second interval. It
completed with 13 healthy status samples, five live GETs and four monthly
GETs of one SCD41 temperature series. There were no errors or uptime
discontinuities. The shortest interval between history requests was 5.01 s.
For every request the next status row reported HTTP 200, the same response
size as the client counted and nonzero timings for both server phases.

| Route | JSON build peak (µs) | HTTP send-call peak (µs) | Response peak (bytes) |
| --- | ---: | ---: | ---: |
| Live | 5,414 | 2,999 | 1,889 |
| Monthly | 3,388 | 2,777 | 1,344 |

These counters are since boot and can include catalog reads before the
recording. The sampled main-loop peak since boot was 92,300 µs, with its
largest stage `display_input` at 89,323 µs. The sampled `web` stage peak
was 45,157 µs. The local recording is
`.cache/perf002-history-88-9737763.jsonl` (SHA-256
`a74f109d6081e1ab22c7ceab5b0b976970b4a3fc5814bb2dd50b484fada09386`).

This checkpoint verifies both routes and recorder telemetry on the S3
with a freshly populated history and a single client. Full buffers, slow
or concurrent clients and external cutoff timing remain open. The electrical
cutoff check requires a logic analyzer and a supervised representative load.

## Read-only history workload

All 14 recorder tests passed. Mocked status and history responses verified
route rotation, encoded series selection, the five-second cadence, the
final status sample, HTTP 503 recording, aborts on changed Pause or
equipment revision, bounded response size and detection of a short body.
A loopback HTTP server confirmed GET, complete body reads and rejection
of a redirect without contacting its destination. See the later
[Founder bench run](#founder-bench-history-workload) for board measurements.

## History HTTP timing in bench recordings

All ten recorder tests passed with mocked status responses. The history
test checked a 503 after a successful live response, independent maxima
for build time, send time and body size, zero timings in the monthly route,
and omission of unrecognized or malformed rows. The legacy JSON Lines
fixture still reports status and memory with an empty history peak object.
This change affected the host recorder and report. Real board timings and
cutoff latency remain open.

## History HTTP timing

The Founder host fixture exercised the five production history HTTP
handlers and read their counters through the production status handler.
The simulated clock crossed the 32-bit microsecond boundary. JSON
construction and simulated send delays were recorded independently.
A separate delay when queueing the cache header was excluded. The body
length and status matched each response. A later 503 replaced the latest
live sample while preserving the earlier peaks. Unrequested routes were
omitted.

Both host suites, the mocked history browser suite, the HTTP route check
and the `grova_founder_s3` build passed. Offline image verification passed.
This instrumentation change had no OTA or board test. See the later
[Founder bench run](#founder-bench-history-workload) for board measurements.

## Bounded history response construction

The Founder app host fixture filled the live ring with 120 captures and
64 series and the hourly ring with 720 buckets. With wide finite float
values it parsed a 326,030-byte live response and a 183,445-byte monthly
response. The largest requested String reservations were 336,327 and
196,608 bytes respectively. Injected initial reserve and late append
failures returned HTTP status 503 and the complete HISTORY_MEMORY body
from both serializers. Requested reservation sizes are host evidence.
Runtime heap and control loop timing on the actual board remain open.

Both host suites, the mocked history browser suite, the HTTP route check
and the `grova_founder_s3` build passed. The standalone application passed
offline image verification. No board test or OTA was performed.

## Completed calendar-month report

The production history response was tested for a 28-day February, a
29-day leap February, and a 31-day December ending at the new year. The
last case retained 719 completed hours out of 744 at the month boundary.
The full-month sample denominator stayed at 89,280. Sparse sample data
withheld the statistics, and an unavailable controller clock returned null.
The host bucket fixture verified that a retained interval with uncorroborated
time is excluded from the statistics.

All ten mocked browser suites passed. The history suite checked retained
and usable hours, partial sample coverage, available metrics, and missing
clock or insufficient samples. JavaScript syntax and HTTP route checks
passed. The `grova_founder_s3` build and offline image verification passed.
No OTA or board test was performed.

## Completed calendar-week report

The Founder host suite checked the production month-tier response for a
completed Monday-to-Monday week crossing New Year. At the next Monday's
midnight and a day later, the reported week remained the same and excluded
samples from the new week. A missing controller clock produced a null
report. Hourly bucket fixtures covered 167-, 168- and 169-hour weeks,
including excluded boundary buckets and inconsistent timestamps.

The mocked history browser suite checked the period label and valid coverage,
available statistics, insufficient coverage and missing clock states. All ten
mocked browser suites, embedded JavaScript syntax and the HTTP route check
passed. The `grova_founder_s3` build and offline image verification passed.
No board test or OTA was performed.

## Completed calendar-day comparison

The Founder host suite verified the consecutive local midnight boundaries,
zero prior-day coverage when only yesterday was retained, and a +2 °C difference
between measured daily means of 21 °C and 23 °C. The browser history suite
checked separate coverage for a 24-hour and a 25-hour day and withheld the
difference when either day lacked sufficient data. All ten mocked browser
suites passed, as did embedded JavaScript syntax and the HTTP route check.

The `grova_founder_s3` build passed with 124,608 bytes of RAM and 1,396,849
bytes of flash. The application image passed offline verification. No board
test or OTA was performed.

## Previous local calendar-day report

Host fixtures exercised actual 23-, 24- and 25-hour UTC spans for a civil
day, bucket boundaries crossing midnight, inconsistent or displaced UTC
timestamps and uptime wrap. The production weekly response used local
midnight boundaries, reported the expected sample count and returned null
when the controller clock became unavailable.

All ten mocked browser suites passed. The history suite also verified
coverage, available statistics, withheld statistics at low coverage and
missing controller time. Embedded JavaScript syntax and the Founder route
check passed. The `grova_founder_s3` build and offline application
verification passed. No OTA or board test was performed.

## Aggregate history clock consistency

The Founder host suite checked initially unknown time, missing time during a
bucket, one-second rounding tolerance, a clock step, empty buckets, recovery
in the following bucket and uptime wrap. The production history response
retained the original epoch and distinguished a consistent bucket, a
corrected bucket and an empty bucket.

The mocked history browser suite passed with the additive API field. The
`grova_founder_s3` build passed with 124,608 bytes of RAM and 1,392,493 bytes
of flash. No OTA or board test was performed.

## Short-horizon air temperature estimate

The Founder host suite checked a steady series, a gradual rise, a fast
trend, a step, a spike and missing or delayed captures. The production
summary API returned the expected 21.9 °C estimate for a synthetic rise,
omitted the estimate on unsupported windows, and returned null for stale
history. All ten mocked browser suites passed, including the estimate label
and unavailable state. JavaScript syntax and the Founder route check passed.

The `grova_founder_s3` build passed with 124,608 bytes of RAM and 1,392,157
bytes of flash. The standalone image passed offline verification. Accuracy
against later real measurements remains open. No board test or OTA was
performed.

## Isolated history spike check

The Founder host suite checked positive and negative spikes, the minimum
deviation boundary, steady drift, steps, missing samples, long capture gaps
and uptime wrap. The production summary API returned the suspect value and
baseline, rejected invalid thresholds and output series, and returned zero
checked points for a stale recorder.

All ten mocked browser suites, JavaScript syntax and HTTP route checks
passed. The history suite exercised threshold input, the suspect result,
stale data and selection changes. The `grova_founder_s3` build passed with
124,608 bytes of RAM and 1,390,973 bytes of flash. The standalone image
passed offline verification. No OTA or board test was performed.

## Configured history warning range

The mocked history browser suite checked stored automatic rules from a PWM
fan and an equipment device, exact source and measurement matching, disabled
and manual-mode devices, one-sided limits, identical pairs and conflicting
pairs. With a conflict the summary request omitted both bounds. An explicit
browser range took precedence and clearing it restored the agreed pair.
The suite also checked configuration revision changes, unavailable equipment
settings and reconnect. The workflow sent zero control requests.

Embedded JavaScript syntax, the Founder HTTP route check and all ten mocked
browser suites passed. The `grova_founder_s3` build passed with 124,608 bytes
of RAM and 1,387,885 bytes of flash. Offline verification passed for the
standalone application. No board test or OTA was performed.

## Linear history trend

The Founder host suite checked a rising series with gaps and uptime wrap, a
falling series with 31-second capture spacing, and a series with a single
interior spike. It checked unavailable results for incomplete windows and
invalid endpoints. The production summary API returned the expected slope
for a five-minute series and null for a two-point window or stale recorder.

The embedded JavaScript syntax and all ten mocked browser suites passed.
The history suite checked a signed rate with coverage, the sparse and
stale messages, and continued display of the endpoint rate. The Founder
HTTP route check passed.

The `grova_founder_s3` build passed (124,608 bytes of RAM and 1,386,221 bytes
of flash). The standalone application passed offline image verification.
No board test or OTA was performed.

## History aggregate and target range acceptance

The Founder host suite checked daily, weekly and monthly aggregates with
missing values, and short-window dwell with clipped boundaries, irregular
intervals, missing readings and uptime wrap. Captures more than 45 seconds
apart contributed no dwell. The production summary tests verified unknown
time and rejected invalid target bounds. The mocked history browser suite
verified separate inside, outside and unknown durations and the chart gap.
Both suites passed. This acceptance of existing behavior used no firmware
build, board test or OTA.

## Founder PWM port test stall regression

The Founder controller host regression withheld tachometer pulses during a
paused port test on each PWM channel. PWM stayed active one millisecond
before the 8,000 ms stall delay elapsed. On the next simulated update, the
production fan device latched the fault and wrote zero while time remained
on the ten-second test. The test service then cleared the active port and
rejected a new test on the faulted channel. The second channel could still
start its own test after the first channel had latched its fault.

Both host runners passed with Zig 0.13.0. Two temporary builds failed the
expected assertions when the stall PWM write was removed or a start was
allowed with a latched fault. No firmware build, board test or OTA was
performed. Physical tachometer behavior and stop latency remain open.

## Founder PWM port test regression

The Founder controller host suite ran the production output-test service, fan
arbiter, fan device and hardware driver against a simulated clock, LEDC calls
and healthy tachometer pulses. It exercised FAN1 and FAN2 separately. Each
test rejected a second start and kept its own demand despite nonzero normal
requests for both fans. Only the selected channel wrote nonzero duty. The
channel was active at 9,999 ms and received zero from the test service at
10,000 ms. Later fan-loop updates in Pause kept all channels at zero.

Both host runners passed with Zig 0.13.0. Temporary builds with the test routed
always to FAN1 or with the deadline stop bypassed failed the expected
assertions. The controller runner also executes the regression in CI.
The [stall regression](#founder-pwm-port-test-stall-regression) adds simulated
tachometer fault coverage. Measurements of physical PWM, tachometer feedback
and stop latency remain open. No firmware build, OTA or board test was performed.

## Founder PWM output authority review

Reviewed production call paths from the application and OLED through equipment,
the port-test service, the shared fan stack and the LEDC driver. The
[architecture record](architecture.md#founder-pwm-fan-output-authority)
describes ownership of FAN1/FAN2, test precedence, cancellation and the
cooperative ten-second PWM test deadline.

Both host runners passed with Zig 0.13.0. The Founder application fixture
checked setpoint requests for daily plans, local override and cancellation,
clock loss, sensor fallback and Pause using a fan adapter. The OLED fixture
ran the production port-test service against a simulated driver and checked
Fan 2 selection, level changes, timeout and cancellation on a WLAN trial.
The WLAN fixture checked that the registered OTA start callback invokes fan
force-off and holds Pause and output inhibition after a transfer error.

The review traced shared fan arbitration and LEDC writes in source. The
[subsequent host regression](#founder-pwm-port-test-regression)
exercises that path through the LEDC call. Physical PWM/tachometer behavior
and measured stop latency remain open. No firmware build, OTA or board test
was performed for the review.

## Founder HTTP route CI check

`python tests/controller/http_routes_test.py` passed four tests locally.
The Founder API table matched all 22 explicit method/path registrations,
including the status alias, both HTML pages and the shared Wi-Fi API. The
fixtures detected undocumented and stale pairs, duplicate entries and
unsupported registration forms. The extractor ignored comments and embedded
page text. In temporary copies, removing the documented status alias, changing
the registered Wi-Fi scan method and duplicating a documented route each made
the command exit with code 1 and identify the affected pairs. The PlatformIO
workflow runs the same command before the builds.

`python tests/controller/check_web.py` passed the embedded JavaScript syntax
check. The change concerns CI and documentation. No firmware build, OTA or
board test was performed for this check.

## Interrupted OTA bench preparation

Read-only checks confirmed both Founder boards on .87 in `ota_1`, in
Pause with seven zero reported outputs. Their ELF fingerprints and
equipment digests matched the .87 checkpoint at revisions 16 and 0.
COM7 enumerated with hardware serial `7C:4F:AD:B7:F0:60`, matching the
.115 board. The .118 board stayed reserved for later soak work.

The existing .88 application passed the standalone image verifier.
A separate Founder S3 recovery build from commit `266eae0` (.87)
compiled and passed the verifier. The local Git-ignored copy was
rechecked after copying.

- .88 application SHA-256 `0a12fb37e24e314e1f1a63dfd0c6bcd4a13b4096512f7782edf654ac473bea60`
- Rebuilt .87 application SHA-256 `68a321dcfaacb3145b375aa2870f107a348d4a44e79b53285b63072c302187d8`
- Rebuilt .87 ELF SHA-256 `3b20a732779655e3e88def564c8bb1a3f7e50b6818eb4e87f681f45fa4ab9e4d`

The .87 rebuild has a different ELF fingerprint from the installed .87
image. USB recovery entry and physical load disconnection were not
verified. No board reset, flash or transfer interruption was performed.
The [bench procedure](board-bringup.md#interrupted-ota-bench-check) is
ready for later hardware qualification.

## Founder OTA transfer error status

The Founder Wi-Fi host fixture invoked all five ArduinoOTA error callbacks.
Authentication and begin errors before start reported their codes without
changing operation. Connection, receive and end errors after start left
Pause, output inhibition, forced fan stop and saved settings intact. The
last error was replaced by the next error and cleared at initialization.
The status host fixture verified field omission before a failure and the
reported code after a failure.

The Founder and shared host suites and the `grova_founder_s3` build
passed (124,608 bytes of RAM and 1,385,661 bytes of flash). No OTA was
performed. Both boards remain on .87. Deliberate
transfer interruption and rollback still need physical acceptance.

## Founder OTA slot and acceptance check

Fourteen OTA checker tests passed on Python 3.11 and 3.14. They verify
matching slot and acceptance, a routine boot with slot metadata only,
and rejection of missing metadata, wrong slot, pending or failed
application acceptance and an inconsistent SDK state. The existing
preflight remains usable with older firmware. All nine recorder
regressions passed.

The read-only checker confirmed `ota_1`, SDK state `valid` and
application status `accepted` on both paused Founder boards running
`founder-dev.20261201.87`. The ELF fingerprint and the two saved equipment
digests matched at revisions 16 and 0. Both reported zero duty on all
seven outputs. No new firmware build, OTA or soak run was performed.

## Founder navigation and shared banners

The mocked Founder UI suite used Tab, Enter and Space to move through
Overview, Devices, Sensors and System at 320, 390 and 1180 pixels. It
verified one current navigation item, one visible view, retained
keyboard focus and visible Pause and settings-warning banners without
horizontal overflow.

The warning action opened System diagnostics and focused its content.
The next status refresh retained focus. An offline view switch retained
the unknown output and warning states and disabled release. Reconnect
restored the current Pause state and cleared the resolved warning.
This sequence sent no control requests.

The UI and diagnostics browser suites passed. This test and
documentation change used no new firmware build, OTA or board test.

## Automation preview isolation acceptance

The Founder host suite instrumented digital, PWM and fan driver writes
and NVS writes around each production preview call. It compared the
complete status before and after, including outputs, timed-run state,
equipment revision and the event ring. Saved automatic fan and timed
pump previews, live-input drafts, synthetic readings, missing input,
historical replay and rejected requests left both status and storage
unchanged and made no driver or storage writes.

The mocked automation and diagnostics browser suites passed. On the paused
`founder-dev.20261201.87` board, test readings of 35 and 20 °C produced
100% and 0% simulated demand. A five-minute replay returned ten captures.
The read-only checks matched equipment revision 16, the equipment payload,
the event log, Pause and all seven reported zero duties before and after.
Earlier live wizard checks cover [draft preview](#automation-draft-preview-checkpoint)
and [historical replay](#historical-automation-preview-checkpoint).

This test and documentation change used no new firmware build or OTA.
The 24-hour soak remains deferred.

## Founder diagnostics export acceptance

A mocked malformed status reproduced a download error. The corrected
download omits malformed fields, rejects arbitrary text in metadata
fields and exports only aggregate sensor and rule counts. The golden
file excludes private values even when injected into normally known
fields. The size guard uses UTF-8 bytes, including multibyte text.
Embedded JavaScript syntax and all ten mocked browser suites passed.

The `grova_founder_s3` build passed (124,600 bytes of RAM and 1,385,165
bytes of flash). Offline application verification passed.

Both paused Founder boards accepted `founder-dev.20261201.87` via
application-only ArduinoOTA. After reboot both reported `ota_1`,
`valid`, `accepted`, OTA readiness and seven zero output setpoints.
The board at .115 (`grova-core-7C4FADB7F060`) retained revision 16
and the same equipment payload. The board at .118
(`grova-core-7C4FADB7F400`) updated from `founder-dev.20261125.1`,
retained revision 0 and the same equipment payload, and detected no sensors.

A read-only live browser check downloaded valid v1 diagnostics files
of 1,719 bytes on .115 and 1,741 bytes on .118. The latter reported
zero detected or ready physical sensors and zero configured virtual
sensors. Both downloads
included the matching ELF fingerprint and excluded board identity,
network addresses, raw configuration and events.

- Application SHA-256 `0880a996e4525e47a7dc807b306610236d64e48cddc862206a6a69d9ef45a056`
- Matching image and running ELF SHA-256 `666b85a577f31a7324844585038364b6f077c6045b42c04c497ef3a3a3585e52`

No load measurements or long-duration recording were performed.

## Founder API documentation acceptance

Compared the Founder HTTP method and route inventory with `web.cpp` and
the shared Wi-Fi handlers. Grouped the Founder diagnostics with the Founder
reference. The setup-only and write contracts were checked against the code.

On paused `founder-dev.20261201.86`, checked both status routes, signals,
events, both backups, raw history, all three aggregate catalogs and a
per-series response from each tier, a 15-minute summary, an invalid preview
slot, profile binding candidates from the checked-in example and a stale
profile import revision. The read-only requests and preview calls returned
the documented status codes and JSON headers. Equipment revision 16, the
configuration payload, Pause and seven reported zero duties were unchanged.
No new build or OTA.

## Acceptance of bounded automation conditions

The Founder host suite passed every AND/OR operand combination with
true, false and unknown inputs, and all three NOT cases. Traced and
untraced AND/OR evaluation returned the same results. A four-level
tree and a 15-node tree were accepted. A fifth level, a sixteenth node,
invalid operand counts and malformed children were rejected.

A nested AND/NOT expression survived serialization into equipment
storage and the backup export. A malformed replacement left the
equipment revision and NVS unchanged. The saved condition blocked
normal demand while the existing limit action and missing-input
fallback retained precedence. The mocked automation browser suite
passed its preview, paused save, reopen and removal checks.

The existing [paused board checkpoint](#saved-automation-conditions-checkpoint)
covers a nested save, a live-sensor preview and reopening the editor.
No actuator behavior was measured. This test and documentation change
used no new firmware build or OTA.

## Founder OTA equipment payload comparison

Ten OTA tests passed on Python 3.11 and 3.14. The equipment digest stayed
stable when JSON key order, export time and firmware label changed. A
payload change at the same revision was detected. Stale revisions, an
incompatible export envelope, missing payload and oversized response
were rejected, and the receipt contained no equipment details.

On the paused `founder-dev.20261201.86` board, the checker read the
status and equipment export at revision 16. A second run matched both
the equipment digest and the verified application image. No new build
or OTA was needed.

## Founder application OTA boot acceptance

The Founder host suite confirmed a pending image after local startup
without a valid time source. It refused on equipment storage failure,
output driver failure, a failed durable Pause write, an SDK confirmation
error and an unreadable SDK state. The prior release did not resume.
Failure kept outputs inhibited. Repeated finish calls did not repeat
SDK confirmation. The mocked browser displayed the OTA boot warning.

The `grova_founder_s3` build passed (124,600 bytes of RAM and 1,383,965
bytes of flash). Embedded JavaScript syntax, the standalone application
check and the linked Founder rollback hook were verified.

The paused `grova-core-7C4FADB7F060` moved from
`founder-dev.20261201.85` in `ota_1` to
`founder-dev.20261201.86` in `ota_0` via application-only ArduinoOTA.
A status GET at six seconds uptime returned `valid` and `accepted`.
Board identity, profile, OTA readiness, health, Pause, revision 16,
the equipment configuration payload and seven reported zero duties
matched the expected state.

- Application SHA-256 `d041a2162cc47b506ed2acd1071ee2ecfe97956a0ad06bfd29c38380018aa947`
- Matching image and running ELF SHA-256 `a91495d7a756f8f75ab0571a2a63ecd106dbed6a8db83a3af40f0aa77e67a113`

Failure-triggered rollback and electrical output behavior still require
physical qualification. See [boot acceptance](architecture.md#founder-ota-boot-acceptance).

## Founder OTA boot state matrix

The .389 host runner restores equipment with a saved release for each of
eleven independent application starts. In addition to the six existing
acceptance and failure cases it injects a missing running partition and
SDK states `new`, `invalid`, `aborted` and an unknown numeric value.
Each of these five cases reports `state_unavailable` for acceptance,
keeps the distinct SDK state where known and omits slot and state when
the partition is missing. Two calls to finish initialization produce zero
SDK confirmations. Pause persists, the five auxiliary demands stay at
zero after clock recovery and explicit Resume is refused. These synthetic
states exercise application decisions only. Bootloader selection,
rollback and electrical behavior remain bench checks.

## Founder OTA acceptance design review

Reviewed the pinned Arduino `initArduino()` implementation and the Founder
startup order. Arduino can mark a pending image valid before GROVA setup.
The documented gate waits for critical local initialization and a safe
Pause before the first operator-input or control loop. The review also
identified that the OLED output-test path is available while normally
paused, so refusal must retain the separate driver inhibit.

Documentation only. No new build, OTA or recovery test.

## Founder OTA slot and boot state

The Founder host suite checked both slot names, all SDK states, missing
boot metadata, SDK failure and omission for a factory or unknown slot.
The `grova_founder_s3` build passed (124,592 bytes of RAM and 1,383,561
bytes of flash). The standalone application passed offline verification.

The preflight confirmed `grova-core-7C4FADB7F060`, Founder S3,
`founder-dev.20261201.84`, OTA ready, Pause, revision 16 and all seven
reported duties at zero. ArduinoOTA installed `founder-dev.20261201.85`.
After six seconds uptime, the healthy board reported `ota_1` and
`valid`. The ELF fingerprint, Pause, equipment revision 16, equipment
configuration export and zero reported duties all matched expectations.

- Application SHA-256 `ecf3ea6cc67e521169bb0cf0aeaf4bbc795c53f9a2a0dda70f9b40da2f5a4f0c`
- Matching image and running ELF SHA-256 `21e325d95864bb0066005b3335f998b5f55dee635442043838d17b5f95728afa`

This was a normal OTA boot. The pinned Arduino core can mark the
image valid before application initialization. Failure-triggered
rollback remains a separate validation.

## Founder OTA application verification

Eight OTA checks passed on Python 3.11 and 3.14. A multi-segment fixture
was accepted. Wrong chip, malformed segment lengths, missing descriptor
or ELF digest, invalid checksum, altered image hash, trailing data and
oversize were rejected. The status command did not contact the mocked
controller when the application file was invalid.

All 23 first-flash package tests passed on Python 3.11. A first-flash
package from the existing .84 build passed. The standalone .84 image
passed verification and its ELF fingerprint matched a live read-only
status response from the paused Founder board at revision 16.
CI now checks the standalone application after the Founder build.
No new firmware build or OTA was needed for this host-tool change.

## Founder OTA fingerprint checkpoint

The first application-only OTA from `founder-dev.20261201.82` to
`founder-dev.20261201.83` succeeded. Status confirmed .83, Pause and
equipment revision 16, but the fingerprint check failed. The linked
ESP32 SDK formatted only 16 hexadecimal digits, so the status code
omitted the field. The controller now encodes all 32 bytes in its
running application's descriptor.

The corrected `grova_founder_s3` build used 124,592 bytes of RAM and
1,383,073 bytes of flash. The Founder host and OTA status suites,
mocked diagnostics browser check and package verification passed.
Embedded JavaScript syntax and all ten mocked browser suites passed
on .83 before the status-only correction.

Before the second OTA, `grova-core-7C4FADB7F060` reported .83,
Founder S3, OTA readiness, Pause, revision 16 and zero duty on all
seven outputs. After a successful ArduinoOTA transfer, a status GET
at six seconds uptime confirmed `founder-dev.20261201.84`, health,
OTA readiness, Pause, revision 16 and seven zero duties. The equipment
configuration export's payload matched before and after.

- Application SHA-256 `e83b4903781c903789d0a9b45a3170014d02fcddec5b62d4588d37f6d8ac5885`
- Matching image and running ELF SHA-256 `b1d9fd840577c7c8bd08b5fd8ea4ff06fa26689807cbd7084d6c461cd51e5cfe`

The test covered a successful paused update and reboot. Electrical
output measurements, interrupted updates and rollback remain open.

## Founder OTA status check

Five mocked tests passed. They cover a ready paused board, a specific ELF
fingerprint despite an unchanged version label, an older status with no
fingerprint, unsafe or mismatched status, and a redirect. Nine existing
bench recorder tests also passed.

A live status GET found `grova-core-7C4FADB7F060` on
`founder-dev.20261201.82` with the Founder S3 hardware and firmware profiles.
The board reported OTA readiness, Pause, zero duty for all seven outputs
and equipment revision 16. The installed image did not report an ELF
fingerprint. Esptool reported the ELF digest of the existing local
application image. No new build or OTA occurred in this step.

## Firmware release trust review

Compared the documented first-flash and OTA guarantees with the package
verifier, Founder Wi-Fi coordinator and locally installed ArduinoOTA and
Update sources. The package manifest is unsigned. The coordinator sets
no OTA password and the framework applies the sender's transfer MD5.
The board record distinguishes automatic USB entry from unqualified manual
BOOT/RESET recovery. The architecture now records the production release
decisions and hardware acceptance still needed.

Documentation only. No new build, OTA or board test.

## First-flash bootloader consistency

The previous verifier accepted a changed bootloader payload, flash
header or embedded SHA-256 when the manifest hash matched. The verifier
now rejects those changes and checks a declared digest on the standalone
image. It accepts `esptool merge_bin`'s DIO, 16 MiB and 80 MHz flash
parameter update and the corresponding digest refresh.

All 23 package tests passed under Python 3.11 and 3.14. A temporary
package assembled from the existing Founder S3 build also passed.
This host-tool change used no new firmware build, OTA or board test.

## First-flash boot_app0 consistency

The previous verifier accepted a changed byte at `0xe000` when the
merged image matched its manifest hash. The verifier now compares the
merged bytes at that offset with the standalone `boot_app0.bin`.

All 20 package tests passed under Python 3.11 and 3.14. A temporary
package assembled from the existing Founder S3 build also passed.
This host-tool change used no new firmware build, OTA or board test.

## First-flash partition overlaps

The verifier previously accepted non-ota_0 ranges with a common start,
with one range contained in another, or with a one-byte overlap. It
now rejects all three. Adjacent ranges still pass when the table lists
them in reverse order.

All 19 package tests passed under Python 3.11 and 3.14. A temporary
package assembled from the existing Founder S3 build also passed.
This host-tool change used no new firmware build, OTA or board test.

## First-flash partition ranges

The previous verifier accepted a partition ending one byte beyond the
16 MiB flash, one starting at the flash limit, and one with zero size.
The test packages had matching hashes and identical standalone and merged
partition tables. The verifier now rejects all three cases and accepts a
partition ending exactly at the flash limit. The existing out-of-flash
`ota_0` test also checks the new range error.

All 17 package tests passed on Python 3.11 and 3.14. A temporary package
assembled from the existing `grova_founder_s3` build with `--skip-build`
also passed verification. This host-tool change used no new firmware build,
OTA or board test.

## First-flash ota_0 overlap

The previous verifier accepted a one-byte overlap at either end of
`ota_0` and a data partition contained within the unused part of the
app slot. The new check rejects all three cases. Partitions touching
the slot boundaries still pass.

All 15 package tests passed on Python 3.11 and 3.14. A package assembled
from the existing Founder S3 build also passed. No firmware changes,
OTA or board tests.

## First-flash application partition fit

The verifier compares the merged partition table with `partitions.bin`
and checks the `ota_0` entry at the application offset. The package
tests accept an exact fit and reject a partition one byte too small,
an entry outside flash, a wrong offset or subtype, a bad table
checksum and a different table in the merged image.

All 13 offline package tests passed on Python 3.11 and 3.14. A package
assembled from the existing Founder S3 build also passed. No firmware
changes, OTA or board tests.

## First-flash package read bounds

The offline fixture matched the manifest hashes of a standalone binary
and a merged image that were each one byte beyond the 16 MiB capacity.
The verifier previously accepted both. It now reads at most the capacity
plus one byte per binary and rejects both oversized cases. The exact
capacity remains valid.

All ten package tests passed on Python 3.11 and 3.14. The verifier also
accepted a temporary package from the current Founder build. No firmware
changes, OTA or board tests.

## Real first-flash package in CI

The CI workflow now assembles a temporary first-flash package after
the Founder S3 build and runs the offline verifier. The same commands
passed locally against the latest compiled S3 binaries, and the eight
synthetic package tests passed on Python 3.14.

This change updates CI and documentation. No OTA or physical tests.

## MQTT connect timing in System diagnostics

The mocked System view displayed 0 ms for the latest MQTT connection
attempt and 125 ms for the maximum. The diagnostics download preserved
both numbers and omitted the MQTT configuration object. Missing timings
omitted the row and export fields.

The `grova_founder_s3` build passed (124,592 bytes of RAM and 1,382,897
bytes of flash). Embedded JavaScript syntax and all ten mocked browser
suites passed. No OTA or broker timing measurements.

## Application consistency in the first-flash package

The offline verifier now compares the standalone application with the
bytes at its offset in the merged image. The previous verifier accepted
shortened, changed and shifted applications when the merged file's
separate hash matched. The new cases reject all three.

All eight package tests passed on Python 3.11 and 3.14. A temporary package
from the real Founder build also passed. No firmware changes, OTA or
physical tests.

## Founder application image chip ID

The offline package fixture supplied a matching manifest hash for three
incompatible binaries: an ESP32 chip ID, a truncated header and invalid
image magic. The previous verifier accepted all three. It now rejects
them using the same application bytes that it hashes.

All seven package tests passed on Python 3.11 and 3.14. The verifier also
accepted a temporary package assembled from the real Founder S3 build.
No firmware changes, OTA or hardware tests.

## Offline Founder package verification

Six offline tests accepted a complete package and rejected incorrect
target metadata or offsets, missing and duplicate components, altered
standalone or merged binaries, and an absent file. They passed on
Python 3.11 and 3.14. The packager also assembled a real first-flash image
from the previously compiled Founder S3 files in a temporary directory.
The new verification command accepted that package.

This tooling change used an existing build. No OTA or physical tests.
Signed provenance and board compatibility acceptance remain open.

## Scheduled pump after a backward clock step

The Founder host suite moved the wall clock back an hour during a 500 ms
scheduled pulse. The simulated GPIO stayed high at 499 monotonic
milliseconds. The timer callback turned it off at 500 ms before the
next application loop, which recorded a completed 500 ms command.
Visiting the same scheduled minute again kept the output off. The next
scheduled minute started its own pulse.

All Founder host tests passed. This test-only change used no build, OTA
or electrical timing measurements.

## MQTT connection timing in bench reports

The offline fixture supplied populated, zero and absent MQTT timings.
The recorder kept the latest and maximum fields in the sample and
retained 125 ms as the largest reported boot-to-date maximum. Older logs
without the fields returned a null aggregate.

All nine recorder tests passed on Python 3.11 and 3.14. This recorder
change used no firmware build, OTA or broker measurements.

## MQTT connection attempt timing

The Founder host adapter advanced its clock by 17 ms for a successful
connection, 125 ms for a failed connection and 25 ms for recovery.
The status showed each latest value and retained 125 ms as the maximum.
Both fields were absent before the first attempt.

The `grova_founder_s3` build passed (124,592 bytes of RAM and 1,382,337
bytes of flash). All Founder host tests passed. The durations came from
the simulated clock. No OTA, network or control-loop timing measurements.

## Optional MQTT settings diagnostics

Founder host fixtures covered a blank MQTT namespace, a truncated record
and a namespace that could not be opened. Only the blank namespace initially
reported healthy settings. Saving a valid replacement recovered the
truncated record. An unavailable namespace rejected the save.

The mocked System view distinguished the storage failure from disabled
MQTT. The download included the boolean health flag and omitted the MQTT
configuration object. The `grova_founder_s3` build passed (124,584 bytes
of RAM and 1,382,105 bytes of flash). Founder host tests, embedded JavaScript
syntax and the diagnostics browser suite passed. No OTA or physical tests.

## On-demand MQTT packet buffer

The Founder host adapter reproduced a 32 KiB allocation on an unconfigured
controller. It now retains the library's 256-byte default until a broker
connection is attempted. The fixture confirmed allocation before connecting,
shrink after disabling MQTT, and no connection or publishing when a growth
request fails. The next attempt at the 30-second boundary succeeded.

The `grova_founder_s3` build passed (124,584 bytes of static RAM and
1,381,733 bytes of flash). All Founder host tests passed. Runtime heap
measurements with a real broker remain open. No OTA or physical tests.

## Founder MQTT transport timeout

The Founder network host fixture captured the TCP transport and MQTT
protocol timeout arguments. It reproduced 1,000 seconds at the transport
before the change. The pinned ESP32 Wi-Fi client converts its seconds
argument into the TCP connection limit in milliseconds. Both settings now
receive one second. DNS resolution has a separate timeout.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,381,689
bytes of flash). All Founder host tests passed, including MQTT topic,
telemetry cadence and reconnect tests. No OTA or network timing measurements.

## In-flight status before a lost profile reply

The backup browser suite held a successful status response with the original
equipment revision while the simulated controller saved the profile and
dropped its acknowledgement. The browser applied the older status to its
general state and kept the import outcome pending. A new request eventually
reported the updated revision and Pause, with exactly one save command.
Serving a temporary script without the request-time check made the test
fail by reporting the old revision as the outcome.

The mocked backup and profile import suite passed. The change covers tests
and documentation. No build, OTA or board tests.

## Keyboard focus from rule warnings

The mocked browser pressed Enter on a central warning while viewing
Sensors. It opened the corresponding fan rule diagnosis in Overview and
focused the summary. The next status refresh retained that focus. Before
the change, the diagnosis opened but the focus assertion failed.
The browser sent no commands.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,381,689
bytes of flash). Embedded JavaScript syntax and all ten mocked browser
suites passed. No OTA or physical accessibility checks.

## Firmware fingerprint in System diagnostics

The mocked System view displayed the full 64-digit fingerprint and
exported it unchanged. It fit at 390 pixels without horizontal overflow.
A value containing a newline and a status without the field both omitted
the fingerprint. The browser sent no commands.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,381,609
bytes of flash). Embedded JavaScript syntax and all ten mocked browser
suites passed. No OTA or live S3 verification.

## Virtual sensor settings in the warning panel

The diagnostic browser fixture kept the general board status healthy
and operation released while the virtual-sensor settings were unavailable.
The UI showed a central warning and opened System diagnostics on Enter.
The operation banner continued to show the reported release. When
settings recovered or the field was absent, the warning cleared.
The browser sent no commands.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,381,209
bytes of flash). Embedded JavaScript syntax and all ten mocked browser
suites passed. No OTA or physical storage-fault tests.

## Failed settings checks in the warning panel

The diagnostics browser fixture reported failed clock and WLAN settings
checks with the equipment check healthy. The central warning named the
two failed checks. Pressing Enter on its link opened and focused System
diagnostics. A status without per-subsystem checks kept the generic
message. The warning cleared on recovery. The browser sent no commands.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,381,081
bytes of flash). Embedded JavaScript syntax and all ten mocked browser
suites passed. No OTA or physical storage-fault tests.

## Revision guard for paused saves

The Founder host test reproduced a successful pause-and-save command
without a revision. The dispatcher now rejects missing, null, boolean
and stale revisions before pausing or writing equipment. The host scenario
kept the simulated fan at 37%, with unchanged Pause, equipment revision
and stored bytes. A valid revision still exercised the storage-failure
and successful-save paths.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,380,793
bytes of flash). Founder host tests and the mocked backup and profile import
browser suite passed. No OTA or physical output measurements.

## Bench recorder uptime regression

The simulated recorder previously accepted uptime readings of 100, 99
and 100 seconds. It now records the drop as one discontinuity and exits
unsuccessfully after retaining the samples. Equal readings followed by a
rise still pass within the existing five-second progress tolerance.

All eight offline recorder tests passed on Python 3.11 and 3.14. No firmware
change, OTA or physical soak.

## Bench recorder firmware fingerprint

The Founder host status fixture returned the simulated full ELF fingerprint.
The SDK app image description in the compiled S3 binary contained the
same SHA-256 as an independent hash of the local ELF file. In the offline
recorder tests, a different or disappearing fingerprint aborted a run
whose version label stayed the same. An invalid field also aborted. The
report includes the fingerprint for stable runs and accepts older logs
without it.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,380,613
bytes of flash). Founder host tests and all seven offline recorder tests
passed. The recorder suite ran on Python 3.11 and 3.14. No OTA or board tests.

## Heap and stack low-water marks in bench reports

The offline recorder logged a loop stack low-water mark, a missing value
and zero from three simulated samples. Its report retained the zero-byte
minimum and used the controller's reported internal-heap low-water mark
independently of the lowest sampled free heap. Older logs with neither
low-water field produced null values for the new report fields.

All six offline recorder tests passed on Python 3.11 and 3.14. No firmware
change, OTA or hardware measurements.

## Founder loop stack diagnostics

The Founder host status fixture reported 4,096 bytes and then zero for the
loop task's simulated stack low-water mark. The diagnostics browser suite
displayed and exported 768 bytes from mocked status and omitted the value
when it was absent.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,380,665
bytes of flash). Founder host tests, embedded JavaScript syntax and all ten
mocked browser suites passed. No OTA. Measuring the stack reserve under
representative S3 load remains open.

## Bench recorder equipment revision

The simulated recorder previously completed despite a revision change from
0 to 1 while Pause and all seven zero-duty readings held. It now stops
before sampling the changed configuration and logs both revisions.
Missing, boolean and out-of-range revisions also abort. A stable revision
of zero permits recording and appears in the summary. Older logs continue
to summarize with a null revision.

All five offline recorder tests passed on Python 3.11 and 3.14. This
recorder-only change used no firmware build, OTA or physical soak.

## Profile firmware compatibility

The Founder host regression reproduced the old asymmetry: a valid but
unmatched firmware requirement returned role candidates and then failed
import preview. Both previews now return 400 for a mismatch before building
candidates. Omitting the requirement or stating the running version passed.
Null, empty and oversized declarations still fail. The host test verified
that the rejected import returned no configuration draft.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,380,353
bytes of flash). Founder host tests, the portable example and all six
profile format tests passed, as did the mocked backup and profile import
browser suite. No OTA or board tests.

## Missing profile save reply

The mocked browser dropped the reply after saving a reviewed profile and,
in a second run, after persisting Pause without saving the equipment.
Both attempts downloaded an equipment backup and issued exactly one paused
save. Settings held the missing-reply message through a failed status request.
The regular poll then showed the reported revision and Pause. The revision
advanced only after the simulated save. Both cases cleared the apply action.
The regression timed out on the missing-reply status before the UI change.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,380,445
bytes of flash). Founder host tests, embedded JavaScript syntax and all ten
mocked browser suites passed. No OTA or electrical measurements.

## Wi-Fi setup browser test synchronization

[GitHub Actions run 109](https://github.com/grovahome/grova-cube-firmware/actions/runs/46650173183)
passed all firmware builds and host tests. The Wi-Fi browser test sometimes
checked for the rejected login before the page had processed the status update.
The test now waits for the rendered trial status and lets the wizard's polling
deliver both the simulated rejection and the successful retry.

## Confirmed profile save rejection

The browser fixture rejected a paused profile write after setting Pause
and kept the equipment revision unchanged. With background polling held,
the old UI continued to show a running controller. Settings now requests
status after the confirmed rejection and displays the reported Pause state
and the save error. The backup was downloaded, exactly one save command was
sent, and the apply action required a new review. A reviewed retry succeeded.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,379,373
bytes of flash). Founder host tests, embedded JavaScript syntax and all ten
mocked browser suites passed. No OTA or electrical measurements.

## WLAN signal strength diagnostics

The Founder Wi-Fi host case covered a station with IP and a -62 dBm
reading, loss of IP and an unavailable SDK reading. The status host case
verified that the reading is optional and omitted while disconnected.
The mocked browser rendered the value in dBm, exported the signed number
and omitted it after the field disappeared.

The `grova_founder_s3` build used 124,584 bytes of RAM and 1,379,277 bytes of
flash. The `grova_core_v1` build used 56,216 bytes of RAM and 1,039,245 bytes
of flash. Both builds, Founder and shared host suites, embedded JavaScript
syntax and all ten browser suites passed. No OTA or board radio measurements.

## Bench recorder output-state gate

The mocked recorder previously completed when a paused status reported
nonzero PWM duty. The new regression checks both PWM fans and the five
auxiliary outputs. Nonzero duty, a missing fan value, a boolean fan value
or an incomplete auxiliary list produced a terminal `aborted` record and
an unsuccessful report after one valid sample. Fully reported numeric zero
allowed recording to finish. The offline recorder suite passed on Python
3.11 and 3.14. No physical soak or OTA.

## PSRAM in bench recorder reports

Two offline recorder tests passed on Python 3.11 and 3.14. A mocked run
logged PSRAM samples with populated fields, missing values and zero bytes.
Its summary preserved the first, last and minimum sampled free bytes and
the minimum low-water and largest-block values. An older log without
PSRAM fields still passed the status checks and reported `null` for the new
aggregates. The tests used simulated status and time. No board run or OTA.

## PSRAM diagnostics

Founder host status tests verified configured total, current free, minimum
free and largest-block PSRAM values. With simulated PSRAM absent, the status
reported zero total and omitted the three counters. The browser showed
the counters in KiB, preserved a zero low-water value, and exported the raw
byte counts. Absent counters were omitted from the System view and export.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,378,953
bytes of flash). Founder host tests, embedded JavaScript syntax and all ten
browser suites passed. No OTA or board measurements.

## Profile candidate response budget

With 48 simulated temperature sources across eight mux channels, a profile
received every candidate for its temperature role and produced a valid
import draft. A profile with 16 total sensor roles on the same catalog
received 503 from both previews, with neither a partial candidate report
nor an import draft. The equipment backup, revision and Pause were preserved.
The builder stops as soon as the serialized candidate rows alone exceed the
existing 12 KiB response limit. Peak heap and latency under load remain open.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,378,341
bytes of flash). Founder host tests and the browser suite for backup and
profile import passed. No OTA.

## Profile file encoding in Settings

The mocked browser regression showed that a file with a malformed multibyte
sequence reached the role preview before strict decoding was added. Settings
now rejects malformed UTF-8 and a UTF-8 byte order mark before sending a
preview request. A valid file with an umlaut, a literal U+FFFD replacement
character and a supplementary character reached the preview and displayed its
profile name unchanged. The backup, cancellation and paused save checks passed.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,378,153
bytes of flash). Founder host tests, six profile format tests, the example
validator, embedded JavaScript syntax and all ten browser suites passed. No OTA.

## String escapes in portable profiles

Founder host tests and the host package validator reproduced acceptance
of a lone surrogate before the change. Both previews now return 400 for
lone or mismatched surrogate escapes, malformed hexadecimal escapes and
the non-JSON apostrophe escape. Valid surrogate pairs at both ends of the
supplementary range, a plain apostrophe and standard escapes passed. The
package validator rejects lone surrogates in keys and values and decodes
a valid pair to one Unicode character.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,377,785
bytes of flash). Founder host tests, six profile format tests, the example
validator and the backup and profile import browser suite passed. No OTA.

## Number syntax in profile previews

The Founder host regression reproduced acceptance of a leading plus sign
before validation was added. Both previews now reject leading plus signs,
leading zeroes, missing integer or fractional digits, missing exponent
digits and joined numbers. Zero, signed zero, negative fractions, valid
exponents and whitespace after a number passed. Invalid requests produced
no import draft.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,377,537
bytes of flash). Founder host tests, the example validator, five profile
format tests and the backup and profile import browser suite passed. No OTA.

## Control characters in profile JSON strings

Both preview endpoints returned 400 for each literal byte U+0000–U+001F in
a valid profile description. All 32 escaped Unicode forms passed, along
with the five named control escapes. The import preview returned no draft
for the invalid requests. The test preserved embedded NUL bytes in the
request and reproduced a failure before the reader check was added.

Founder host tests, all ten browser suites, the example validator and five
profile format tests passed. The `grova_founder_s3` build passed (124,584
bytes of RAM and 1,377,213 bytes of flash). No OTA.

## JSON quoting in profile previews

The new Founder host case reproduced acceptance of a single-quoted key
before the change. Both preview endpoints now return 400 for single-quoted
keys, unquoted keys and single-quoted string values. The import wrapper
also rejects an unquoted key. Standard whitespace before the key separator
and double-quoted text with an apostrophe, escaped quotes, colons and
backslashes still pass. Rejected profile requests produce no import draft.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,377,205
bytes of flash). Founder host tests, the example profile validator, five
profile format tests, embedded JavaScript syntax and ten browser suites
passed. No OTA.

## Canceling profile import during backup

The browser suite held the equipment backup response while the user either
selected a replacement profile or cleared the file input. After the response
arrived, the original import issued neither a download nor a control request.
The replacement preview or empty selection stayed visible, and the simulated
equipment revision and Pause state were preserved. A subsequent fresh review
downloaded the backup and saved the profile while paused. Temporarily omitting
the final preview check in the served HTML reproduced the unwanted control
request and failed the regression.

The Founder host suite, embedded JavaScript syntax and all ten browser suites
passed. The step changed only tests and documentation and used no OTA. Physical
acceptance still requires a supervised import with loads disconnected and
electrical measurements at the outputs.

## Duplicate keys in profile preview requests

Founder host tests verified 400 for an escaped duplicate profile ID, a
duplicate key inside a rule, and a duplicate mapping field in the import
wrapper. Valid text containing colons, escaped quotes and backslashes
passed both previews.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,377,209
bytes of flash). Profile format, example validation, embedded JavaScript
syntax and all ten mocked browser suites passed. No OTA.

## Profile preview document reuse

The import preview passes its parsed profile to the same validator and
candidate builder as the binding preview. It uses the candidate document
directly. The previous intermediate profile and candidate JSON strings
and their reparsing are removed. No runtime heap measurements were taken.

Founder host tests passed, including 413 for a compact nested profile
above 12 KiB inside a request within the 14 KiB limit. The
`grova_founder_s3` build passed (124,584 bytes of RAM and 1,376,953 bytes
of flash). Profile format, example validation, embedded JavaScript syntax
and the simulated backup and paused import flow passed. No OTA.

## Paused profile save and rollback

The Founder host suite submitted a resolved profile draft through the
production app command dispatcher. A paused save with a start flag was
rejected while the simulated fan stayed at 37%. An injected equipment
storage write failure left operation paused, brought the simulated fan to
zero and preserved the equipment bytes and revision. A retry succeeded
while paused. Replaying the old revision was rejected. The production
restore command restored the previous equipment configuration with a new
revision, retained Pause and kept the simulated fan at zero.

All ten mocked browser suites passed, including the backup and paused
import flow. This test-only slice used no board or OTA.

## Single JSON object per profile preview

Founder host tests passed for both preview endpoints. A second object,
a second scalar, extra text and a vertical tab after a valid request
returned 400. A suffix of JSON whitespace was accepted.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,377,513
bytes of flash). Profile format, example validation, embedded JavaScript
syntax and the simulated backup and paused import flow passed. No OTA.

## Portable profile request limits

Founder host tests accepted an otherwise valid request at exactly 12 KiB
for binding preview and 14 KiB for import preview. One extra byte returned
413. The deepest supported rule structure passed. A nested target and
an import wrapper with an undeclared `start_plans` field returned 400.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,376,265
bytes of flash). Profile format, example validation, embedded JavaScript
syntax and the simulated backup and paused import flow passed. No OTA.

## Portable automation in both previews

Founder host tests exercised invalid portable options and rules through
both preview entry points. A rule referring to a declared optional sensor
was accepted by the binding preview. The import preview rejected it
for a mapped device until that sensor had a local assignment. Valid
unmapped optional entries could still be skipped and equipment backup,
revision and Pause remained unchanged.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,376,037
bytes of flash). Profile format, example validation, embedded JavaScript
syntax and the simulated backup and paused import flow passed. No OTA.

## Portable profile envelope and role labels

Founder host tests passed for both previews. Unknown top-level fields and
missing or non-object automation were rejected. The tests confirmed the
80-code-point role label limit and rejection of embedded NUL in role IDs,
quantities and capabilities. Equipment backup, revision and Pause were unchanged.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,375,845
bytes of flash). Profile format, example validation, embedded JavaScript
syntax and the simulated backup and paused import flow passed. No OTA.

## Portable profile text metadata

HUB-004 validates the required name, description, category, author and
license in both previews. Founder host tests covered absence, null, empty
text, invalid UTF-8 and both sides of the schema length boundaries. The
optional firmware requirement was tested as absent, null, empty, overlong,
well-formed but incompatible, and an exact match. Invalid input produced
no import draft. Equipment backup, revision and Pause were unchanged.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,375,977
bytes of flash). The five profile format tests, example profile validator,
embedded JavaScript syntax and all ten mocked browser suites passed. No OTA.

## Portable profile identity and version

HUB-004 checks the required profile ID and version in both controller
previews. The Founder host tests covered missing fields, numeric version
input, illegal ID and version characters, an embedded NUL and the 48- and
40-character boundaries. A numeric version with a valid suffix was
accepted. Rejected requests returned 400 without an import draft and the
equipment backup, revision and Pause remained unchanged.

The `grova_founder_s3` build passed (124,584 bytes of RAM and 1,375,545
bytes of flash). The five profile format tests, example profile validator,
embedded JavaScript syntax and ten mocked browser suites passed. No OTA.

## Portable profile safety notes

HUB-004 uses the same safety note checks in the role and import previews.
The Founder host suite exercised both entry points. Missing notes, a wrong
JSON type, an empty array or string, an invalid UTF-8 sequence, a ninth
note and a 401-code-point note returned 400 without an import draft.
Eight notes, including a 400-code-point note with four-byte characters,
were accepted. Equipment backup, revision and Pause remained unchanged.

The `grova_founder_s3` PlatformIO build passed (124,584 bytes of RAM and
1,375,005 bytes of flash). All five profile format tests, the example
profile validator, embedded JavaScript syntax and ten mocked browser
suites passed. Electrical acceptance of paused import remains open.

## Portable automation validation for unmapped roles

HUB-004 adds import-preview checks for portable automation entries with or
without a local device mapping. The production-controller host regression
reproduced acceptance of an invalid entry before the fix. Afterward, invalid
fallbacks, demand policies, pulse durations, cooldowns and sensor rules
returned 400 without a configuration draft. A valid optional entry without
a device or sensor assignment was skipped, including at the portable pulse
and cooldown boundaries. The existing fan draft, the stored equipment
backup, revision and Pause were checked for the expected state.

The `grova_founder_s3` PlatformIO build passed (124,584 bytes of RAM and
1,374,553 bytes of flash). The Founder and shared host suites, five profile
format tests, the example profile validator, embedded JavaScript syntax and
all ten mocked browser suites passed.

A read-only status check found the bench core `grova-core-7C4FADB7F060`
on `founder-dev.20261201.82`, paused at equipment revision 16. This test
slice had no OTA deployment. The paused import and the electrical
output state during it still need bench acceptance.

## 24-hour soak procedure

Run `python tools/record_soak.py http://<controller> --version <firmware> --output <new.jsonl>`
against a paused bench controller. Defaults are 24 hours and one status
request per minute. The JSON Lines log records completed duration, API
failures, uptime discontinuities, heap, PSRAM when available, loop timing
and valid sensor count. It also retains the controller's internal-heap
and loop-stack low-water marks, reported as `heap_low_water_min_bytes`
and `loop_stack_low_water_min_bytes`. The report includes the first, last and minimum
sampled free PSRAM and the minima for the PSRAM low-water mark and largest
free block. A `null` aggregate means the log contains no value for it.
A controller identity/version change or a released Pause aborts the run.
Use `--cube-id` to check the controller from the first response.
For a populated bench, use `--min-configured-equipment` and
`--min-valid-sensors` to require counts in every sample. Equipment means
configured auxiliary devices plus enabled PWM ports. A valid physical
sensor has at least one signal flagged valid.
When the status supplies `firmware_elf_sha256`, the recorder saves the
fingerprint and requires it to remain stable. Firmware without the field
can still be recorded using the required version label.
Available MQTT timing samples retain the last connection attempt and the
maximum since controller boot. The report summarizes that maximum as
`mqtt_connect_peak_since_boot_ms`.
The recorder retains `status_http_timing` when available. The report
summarizes independent build-time, send-call and body-size peaks in
`status_http_peaks_since_boot`. The status aliases share these counters.
The optional `control_http_timing` object supplies
`control_http_peaks_since_boot` and `control_http_counts`, including the
observed delta for fixed command acknowledgments. The recorder reads
these measurements from status while polling the paused controller.
When response counts are available, `status_http_counts` and
`history_http_counts` contain first and last observations, sample counts and
deltas. The delta is `null` when there is only one observation, a count
decreased or a count saturated. These deltas span the observed counter
snapshots, which can include requests made by other clients.
Each sample also retains available `history_http_timing` rows for `live`,
`daily`, `weekly`, `monthly` and `summary`, including the last HTTP status
and the latest and peak counters. The offline report aggregates the largest
observed `max_build_us`, `max_send_us` and `max_bytes` independently for
each route under `history_http_peaks_since_boot`. The counters can reflect
requests made before recording began. Logs without usable timings produce
an empty peak object. See the [status API](api.md) for counter semantics.
The equipment revision must be a stable unsigned 32-bit integer throughout
the run. The report includes the revision of the sampled configuration.
All five auxiliary outputs and both PWM fans must report numeric zero for
their current applied percentages. An absent, duplicated or unexpected
auxiliary ID or a missing or nonzero duty aborts the run. The recorder caps
each status body at 1 MiB, checks the advertised length and checks a ten-second
body deadline between reads. Requests stay on the selected origin. Run
`python tools/record_soak.py --report <run.jsonl>` to summarize a
running or completed file without contacting the board. Any decrease in
reported uptime records a discontinuity. A pass requires the
terminal record and a review of sensor and
memory trends. The paused run does not measure cutoff latency under load.

Add `--min-heap-low-water-bytes`, `--min-largest-heap-block-bytes`,
`--min-loop-stack-low-water-bytes`, `--min-psram-low-water-bytes` or
`--min-largest-psram-block-bytes` to
`--report` to check a minimum in bytes. The report includes the measured
minimum, required floor and sample count for every selected metric. A floor
check requires a value from every status sample. With an acceptance limit
specified, the report exits with code 1 for a failed limit, an incomplete or
unhealthy run, uptime discontinuities, a failed workload request or a
selected route without a successful nonempty response. Allow enough time for
the full route rotation. Standard offline reports remain available without
thresholds.

Use `--max-sample-gap-s` to set the longest acceptable interval between
two successful status reads. This check requires at least two samples.
The standard run and workload checks apply with this limit.

Use `--require-no-http-unavailable` on builds that expose firmware
response counters. Select enough workload rotations to observe at least
two counter snapshots and an increase in responses for every route.
The check fails when the firmware's observed HTTP 503 count increases.

Use `--max-loop-us` to cap the controller's reported peak since boot.
Every status sample must include a peak. Work before the recording can
contribute to this counter.

Use `--min-recorded-duration-s 86400` to require a completed 24-hour
soak. The report retains UTC start and completion times alongside the
monotonic recorded duration.

### Short history workload

Use a separate short recording to exercise history reads on a confirmed
paused bench controller. For example, run:

```text
python tools/record_soak.py http://<controller> --version <firmware> --output <new.jsonl> --duration 60 --interval 5 --history-route live --history-route monthly --history-series <source> <signal>
```

Select the source and signal from the controller's history catalog. The
recorder rotates through unique requested routes in order and starts at
most one history GET per interval of at least five seconds. Each request
follows a successful, healthy status sample. A final status read collects
the last counters. With history enabled, the client rejects redirects,
uses a five-second socket timeout and discards bodies in chunks with a
1 MiB ceiling and an elapsed-time check during body reads.

Without `--history-series`, aggregate routes exercise their catalogs. A
series is required for `summary`, which requests a 15-minute window.
The log stores each request's route, HTTP status and bytes read or error.
The report includes workload request and error counts and the largest
successful response per route alongside the board's separate since-boot
peaks. A history request failure makes the
recorder exit nonzero and is counted separately from status checks.

## Curve and demand policy checkpoint

Built and installed `founder-dev.20261201.82` via ArduinoOTA.
Application SHA-256:
`db1812b8fda443e767d39097eebc0d62a43d8d1f6c908f22c7b7c42ba1a2a427`.
On the paused bench core, a 390 px touch-enabled wizard preview converted
an entered 25 °C test sample to 50% using the configured curve. The
preview API combined three rules to 100%, 25%, and 50% under the highest,
lowest, and first-active policies respectively. An explicit upper limit
action requested 15% under all three. Only the preview endpoint accepted
POST during the browser check. Equipment revision 16, Pause, unassigned
devices and zero reported output setpoints were verified. Electrical
output and the physical rate of change remain unmeasured.

## Calendar automation conditions checkpoint

Built and installed `founder-dev.20261201.81` via ArduinoOTA.
Application SHA-256:
`25ba868a7ab028c57b07afd2fa5cb5d78d5d271bfdc775eda3fd23f7c562bf35`.
Against the board's Europe/Berlin clock, a draft preview with matching
time, weekday and one-day date range returned TRUE and 100% requested
demand for a synthetic reading. A different weekday or date returned
FALSE and 0%. Revision 16, active Pause, unassigned devices and zero
reported output setpoints were preserved. This used the simulation API
without saving or releasing Pause. All ten browser suites passed.

## Saved automation conditions checkpoint

Built and installed `founder-dev.20261201.80` via ArduinoOTA.
Application SHA-256:
`7fe44a40c418dd2170d618816331e9f9734e782fe7d3ed0ab13b1721808d5b4b`.
A touch-enabled 390 px session saved a temporary FAN1 assignment with
a nested AND/NOT condition while paused. Status and the schema 2 backup
retained the expression. A saved-rule preview using the live SHT4x
reported FALSE and 0% demand, and the editor reopened at revision 15
with the saved condition selected. The original configuration was
restored and matched the pretest backup apart from revision 16.
Pause, both disabled fan ports, no assignments and zero reported
output setpoints were confirmed afterward. The test never released
Pause and did not measure live actuator behavior.

## Historical automation preview checkpoint

Built and installed `founder-dev.20261201.79` via ArduinoOTA.
Application SHA-256:
`93fc4b40291c81caff42a1a9d1f2c3db5a391e009df2c0961e366c43aa0c5d00`.
The 390 px touch-enabled wizard replayed a five-minute request against
two retained captures after reboot. The SHT4x capture with a reading
matched by uptime and returned 100% at a 10 °C target and 0% at 35 °C.
The capture without a valid reading reported a missing input. The
per-capture list rendered both frames. Pause, revision 14, unassigned
outputs and zero output setpoints were preserved. This validates a
short live replay, with longer coverage bounds exercised in software.

## Simulated readings in the device wizard checkpoint

Built and installed `founder-dev.20261201.78` via ArduinoOTA.
Application SHA-256:
`9ebfa018e5f1d5034c9bacc52fbeecc474dd6a78e2b22fe29833672d57dd2ff6`.
At 390 px with touch enabled, a draft FAN1 rule with a 25 °C target
returned 100% for a 35 °C test reading without delay and 0% at 20 °C.
With a five-second delay, the 35 °C case returned 0% and the wizard
showed the waiting rule and five seconds. Only the preview route
accepted POST. Pause, revision 14, unassigned outputs and zero output
setpoints were confirmed after the test.

## Automation draft preview checkpoint

Built and installed `founder-dev.20261201.77` via ArduinoOTA.
Application SHA-256:
`e5d2f034259eb5350014a56b0c158552e9ef472968bf2012cf3d91b44f2229b5`.
A touch-enabled 390 px browser session drafted a FAN1 rule using live
SHT4x temperature (about 22 °C). A 10 °C target returned 0% with a
pending five-second delay and 100% with no delay. A 35 °C target
returned 0% without a delay. Only the preview route accepted POST.
The board remained paused and unassigned at revision 14 with zero
output setpoints. Host and all ten browser suites passed before the
version-only build. Saved-rule previews were covered by software tests.

## Live chart controls checkpoint

Built and installed `founder-dev.20261201.76` via ArduinoOTA.
Application SHA-256:
`774b7ca2b638e58c5b16148eb3609448dc7b03af181d0022815fbe1ab0271f08`.
After reboot the same board was healthy, paused, and OTA ready, with
equipment revision 14 retained and all output setpoints at zero.
A read-only, touch-enabled 390 px browser session compared live SHT4x
and SCD41 temperature in the one-minute window. It opened individual
capture details, set a browser-local 15–30 °C target, and downloaded
two captures with both series in the CSV. No page errors or controller
writes occurred. Electrical output behavior and long-duration retention
were outside the scope of this checkpoint.

## Live comparison and event overlay checkpoint

Built and installed `founder-dev.20261201.75` via ArduinoOTA.
Application SHA-256:
`d420a743c7d6a219e16bffe00aa91ee5f5198fdf878f1e53e29b5515cdf1b9f`.
The board returned healthy and OTA ready after reboot. Pause, equipment
revision 14 and zero output setpoints were preserved. At 390 px, a read-only
Playwright session compared live SHT4x and SCD41 temperature readings and
opened the event overlay without page errors or controller writes.
There were no retained events in the plotted live interval. Marker
placement, filtering and unknown time were verified with the browser fixture.
All ten browser suites passed before the version-only rebuild.

## Dashboard card search and sensor actions

Built and installed `founder-dev.20261201.74` via ArduinoOTA.
Application SHA-256:
`fca9fdc541b3850ab98c48d276a214c712e3e898fa87088030283bd0f1fe5c7e`.
All ten browser suites passed. On the healthy, paused bench controller
at revision 14, Playwright at 390 px verified adding and removing an
SHT4x temperature card from Sensors and finding the same card with a
multi-term search. There were no non-GET requests or page errors.
Virtual sensor actions and focus retention were checked in simulation.

## Additional physical-source cards

Built and installed `founder-dev.20261201.73` via ArduinoOTA.
Application SHA-256:
`ff9f81977c22ee0b69c774b0efcfc25404512827357226e9e8c9f412f6ba146e`.
All ten browser regression suites passed. On the healthy, paused bench
core at revision 14, Playwright verified that exact-source SHT4x
temperature and SCD41 CO2 cards persisted across reload at 390 px without
controller writes or JavaScript errors. Two sources of the same quantity,
source loss/recovery and migration from virtual-only preferences were
verified with simulated data.

## Named virtual dashboard cards

Built and installed `founder-dev.20261201.72` via ArduinoOTA.
Application SHA-256:
`27baf41bc88ac9479078efe4841979814b2bda506d893019549ac5733ebff0f5`.
The bench controller reported healthy and paused at equipment revision 14.
Playwright verified opt-in, reload persistence and a 390 px layout against
the live page. The browser supplied a named test series using the board's
actual climate VPD reading. No controller writes occurred. Independent
named sources, history selection and unavailable measurements were covered
by the simulated browser regression.

## Fixed dashboard measurement source

Built and installed `founder-dev.20261130.71` via ArduinoOTA.
Application SHA-256:
`2f95a42f91c4a2c654f361af46c6ca28d17560f78b2fff5bc355f6e64233b61d`.
On the healthy, paused bench core at revision 14, Playwright at 390 px
confirmed that selecting SHT4x channel 3 persisted across reload and that
restoring the default layout returned the card to automatic selection.
No controller writes or browser errors were observed. Source loss,
recovery and selection between equal sensor types were simulated.

## Missing physical sensors and connection status

Built and installed `founder-dev.20261130.70` via ArduinoOTA.
Application SHA-256:
`35f07ec2f9f8cee219d52eb4e91f2e21eac2c808e34eccdfeb7762d868d38645`.
The bench core restarted healthy and paused at equipment revision 14.
Playwright tested the live page at 390 px with three detected sensors.
A simulated HTTP status failure preserved the displayed cards and labeled
them cached. Reconnecting to the board cleared the notice. Sensor removal,
first detection after page load and controller switching passed in mocked
browser tests. A physical sensor disconnect remains open.

## Physical sensor readings and history links

Built and installed `founder-dev.20261130.69` via ArduinoOTA.
Application SHA-256:
`577af66a032dc2ab895c3205d8390ccbf4dbef2c07bc0728f8aa19dfe213d1a0`.
The bench core restarted healthy and paused at equipment revision 14.
Playwright at 390 px confirmed three detected sensors and two readings on
SHT4x channel 3. Its temperature link kept focus through a refresh and
selected the exact source and quantity when pressed. The page generated
no writes, JavaScript errors or horizontal overflow. Direct rule and
virtual sensor dependencies were tested with simulated data.

## Device backup input validation

Built and installed `founder-dev.20261130.68` via ArduinoOTA.
Application SHA-256:
`8c4146909220d191f176bef5a0c285c492120f7132132bf430e5d22d9543e4cd`.
The bench core restarted healthy and paused at equipment revision 14.
It rejected an equipment backup with an unsupported physical input for an
automatic fan rule with HTTP 400 and the expected validation message.
The re-exported equipment configuration and revision were unchanged.
The host regression also verified rejection while an output was running.

## Virtual backup input validation

Built and installed `founder-dev.20261130.67` via ArduinoOTA.
Application SHA-256:
`a2b0c68df8f131372e4e50dd7acfe36df1b1f16c748aa3a9c69aadfd0e5a31dc6`.
The testboard restarted healthy and paused at equipment revision 14.
Controller host tests verified that unsupported physical bindings are
rejected before pause or writes, and that a supported binding can be
restored with no current sample. Once physical signals returned, the
virtual signal recovered through its usual refresh path. A live restore
request with an unsupported channel was rejected with HTTP 400 and the
expected validation message. The backup export and both configuration
revisions (virtual 44, equipment 14) were identical afterward. The bench
controller remained healthy and paused.

## Physical and virtual rule reference checks

Built and installed `founder-dev.20261130.66` via ArduinoOTA.
Application SHA-256:
`c6291e67182040793ee80b3fcf821d914b8153148c1f1cf513562d64fdb913ea`.
The bench controller restarted healthy and paused at equipment revision 14.
The status endpoint reported zero missing virtual and zero unsupported
physical references with no configured outputs. Host tests covered a stored
unsupported physical binding and virtual configuration corruption and recovery.
The browser regression covered nonzero counts in System and the export.
A live browser check confirmed both zero counts matched the status API and
that the export issued no controller writes.

## Aggregate diagnostics

Built and installed `founder-dev.20261130.65` via ArduinoOTA.
Application SHA-256:
`327c26dfe58875383f4834638c1989ea802463217a83f303e0029e8c83b2797d`.
Playwright verified the diagnosis download against the live, healthy, paused
bench core at equipment revision 14. It exported three detected and ready
physical sensors, zero configured virtual sensors and zero automation inputs.
Sensor definitions, device configuration and controller identity were excluded.
No non-GET requests or page errors were observed. Nonzero rule-input counts
and virtual configuration failures were tested against simulated data.

## Configurable measurement cards

Built and installed `founder-dev.20261130.64` via ArduinoOTA.
Application SHA-256:
`3dfd54e24c89fa0639786df2e30d34546670ffe749c0739cf57b30e40684f02a`.
All ten browser regression suites passed before deployment. Playwright on
the healthy, paused bench controller at 390 px verified reordering, width,
visibility, persistence across page reload and restoration of the default
layout. No non-GET requests, JavaScript errors or horizontal overflow were
observed. Preferences are browser-local.

## Browser-local dashboard analysis ranges

Built and installed `founder-dev.20261130.63` via ArduinoOTA.
Application SHA-256:
`75eba6565646fc05f8c2ffdc397c42cc9bb3a229b9b892ecc8793d9aba50a089`.
On the healthy, paused bench core, Playwright at 390 px confirmed that
applying and removing a temperature range persisted across page reloads.
The browser issued only GET requests and reported no page errors.
Controller switching and invalid browser storage were covered by the
simulated dashboard regression.

## Dashboard analysis ranges

Built and installed `founder-dev.20261130.62` via ArduinoOTA.
Application SHA-256:
`bca5139afc165df72e34642c047e9fae677339e6413921bce9ddb5f139944673`.
The bench core booted healthy and paused at equipment revision 14.
Playwright at 390 px verified that a 0–60 °C range applied only to the
temperature card and was immediately removed by the clear button. No
non-GET requests, page errors or horizontal overflow were observed.

## Dashboard mini charts

Built and installed `founder-dev.20261130.61` via ArduinoOTA.
Application SHA-256:
`5397debe182f941f9b9e86539dbb489e4302571c8c7fbebed6806bb63f83bfa7`.
The bench controller reported healthy and paused after reboot.
All ten Playwright browser suites passed against the simulated controller.
The dashboard regression verified that the compact canvas draws a curve
from slightly uneven sample intervals and hides it when a point is missing.
The live Playwright test at 390 px confirmed that the temperature chart stayed
hidden during warm-up and drew a curve after a complete measurement window.
No JavaScript errors or horizontal overflow were observed.

## Dashboard five-minute change

Built and installed `founder-dev.20261130.60` via ArduinoOTA.
Application SHA-256:
`6c04fc94a244c4920ead559fbb49dfd6af016997a7906967c691a0b077193f5b`.
The controller reported healthy and paused at equipment revision 14 with
no assigned outputs and one history sample nine seconds after boot.
Browser regression tests covered a five-minute change, a missing sample,
recovery, disconnect and restart. The live Playwright check at 390 px
verified that the temperature trend was hidden during warm-up and appeared
after a full window of SHT4x measurements (0 °C change in this run). The
page had no JavaScript errors or horizontal overflow.

## Dashboard history links

Built and installed `founder-dev.20261130.58` via ArduinoOTA on the bench core.
Application SHA-256:
`fa1fcf358790a122ff7d4cd4895a8370bbc76a57a612c2ef9e921c2a6c757f21`.
The controller booted healthy and paused at equipment revision 14 with no
assigned outputs. Its embedded page contained the new link handler, and four
valid readings matched history by source and quantity. Playwright on the live
ESP32 at 390 px found four history links. Selecting Temperature focused the
series selector and selected SHT4x channel 3. No horizontal overflow or page
errors were observed. Physical phone performance remains open.

The subsequent local dashboard changes (sensor source label and keyboard
focus retention during polling) passed the controller host suite with Zig and
all ten browser suites with Edge using simulated controller data. These
changes were installed as `founder-dev.20261130.59` via ArduinoOTA.
Application SHA-256:
`5683948d8d646901c0876b25a9457230028b498563eecc5d556f03e1c5c213c7`.
On the healthy paused bench core at revision 14, Playwright at 390 px
verified the SHT4x channel 3 label, focus through refresh, and opening the
correct temperature series with Enter. Physical phone testing remains open.

## Local event snapshot checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.57` via ArduinoOTA.
Application SHA-256:
`47dd21563b044ce57a2f132648ebc3a8ecc710cd6481440f9f58a81c66af6221`.
The controller booted healthy and paused at equipment revision 14 with
all output setpoints at zero. `GET /api/v1/events` returned HTTP 200
with `Cache-Control: no-store`. Its two events and the buffer metadata
matched `event_log` in the full status response. The response used 278
bytes. Host tests also compare both response forms after configuration
changes. A full event buffer and allocation failure were outside the
live check.


## Local signal snapshot checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.56` via ArduinoOTA.
Application SHA-256:
`e5a3bc960396dae36287fa6a39a3e7f3abab0503cc1f715e2022d6536d25f06c`.
The controller booted healthy and paused at equipment revision 14 with
all output setpoints at zero. The signal endpoint returned HTTP 200 and
`Cache-Control: no-store`. Three physical sources and an empty virtual
inventory used 1,335 response bytes.

A temporary named sensor on the SHT4x produced six virtual signals,
including 1.466612 kPa air VPD. The signal endpoint matched the full
status response's source, signal IDs and virtual configuration revision.
The response used 2,143 bytes. The temporary sensor was removed and
Pause and equipment revision 14 were preserved.

A separate paused-board check sent ten pairs of concurrent status and
signal requests at 500 ms intervals after each pair completed. All 20
requests returned HTTP 200. Both routes had a median round-trip time of
101.5 ms and a maximum of 125.0 ms at the reported precision. The
since-boot web stage maximum was 58,776 µs. All auxiliary output setpoints
remained zero. Higher client counts and allocation failures remain open.


## Analog fan virtual climate rule checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.55` via ArduinoOTA.
Application SHA-256:
`40908cb0208b7aa724503d7499003719192a97aff3cfa3179dfcc23360100b39`.
After reboot the controller was healthy and paused with valid SCD41,
VEML7700 and SHT4x readings. Equipment revision remained 12.

A temporary 0–10 V fan rule on the paused board accepted named air VPD
from the SHT4x on channel 3 at 1.466787 kPa. The API marked the source as
in use and reported 0% applied. The temporary rule and sensor were removed
and the original assignments restored. Equipment revision advanced to 14.
Both PWM setpoints and all five auxiliary setpoints were zero throughout.

The host test separately checks 3.6 V and 2.5 V reported setpoints for a
drying-potential rule with valid and stale input respectively, followed by
0 V in Pause. The browser test covers saving and reopening a named VPD
rule. Actual output voltage and fan behavior under load remain open.


## Virtual sensor input locks checkpoint — 30 November 2026

Installed `founder-dev.20261130.54` via ArduinoOTA. Application SHA-256:
`23f5c8ec0a1929fcd2e4786f918c614346fa160388e1dbb17b9b55383cfa28b3`.
The controller booted healthy and paused with three valid sensor sources
and the OLED detected.

On the paused board a temporary standard-pressure drying-potential rule
locked the comparison reference and drying-pressure settings in the API.
The margin, leaf VPD and CO₂ settings stayed editable. Both fan setpoints
and all five auxiliary setpoints stayed at zero. The original fan
configuration was restored and the two temporary sensor definitions were
removed. Equipment revision advanced from 10 to 12. A browser test with
mocked API responses covers the matching editor controls.


## Differential climate PWM rules checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.53` via ArduinoOTA.
Application SHA-256:
`ba26496cf1533e5d88cd1ef21727f60789c3c3f30bbd5a1a315f8b01f172d169`.
After reboot the controller reported healthy and paused at equipment
revision 10 with all five auxiliary output setpoints at zero. The SCD41,
VEML7700 and SHT4x were valid. Host and browser tests cover temperature
and humidity differences and both drying-potential pressure modes,
signed targets, stale fallback and input protection. Physical validation
under PWM load remains open.

A paused live check compared SHT4x temperature and humidity on channel 3
with an SCD41 reference on channel 1. The status API reported valid values
of -1.375219 K, +7.869305 percentage points and +0.775720 g/kg of estimated
drying potential at standard pressure. Both temporary definitions were
removed. Equipment revision 10 and Pause were preserved, and the check
left all five auxiliary setpoints at zero. Measured-pressure operation
and PWM output under load remain open.


The .52 soak was interrupted by the OTA before its 24-hour target.
The interim log contained nine samples and one request error at the
nine-minute mark. It contained no unhealthy samples or uptime
discontinuities, with at least three valid sensors per successful sample.


## VEML7700 configuration readback checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.52` via ArduinoOTA.
Application SHA-256:
`959eb7bb0194282181a09660574ccbaf5bef4d793c181f833bb0794c26690041`.
At eight seconds uptime, the controller was healthy and paused at equipment
revision 10 with all five auxiliary output setpoints at zero. All three
sensors reported valid measurements. The VEML7700 configuration readback
succeeded and the sensor reported 46.541 lx on channel 2. The peak sensor
stage took 5,706 µs. Lux accuracy against a reference meter remains open.


## VEML7700 startup timing checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.51` for `grova_founder_s3` via
ArduinoOTA. Application SHA-256:
`034da3f1632467a29792540513f200383a2320d7034ba0c760a6d9f8b95387c5`.
After reboot, the controller remained paused at equipment revision 10, with
all five auxiliary output setpoints at zero and three valid physical sensors.

At eight seconds uptime, the sensor stage peak was 5,712 µs. The .50 boot
check had reported 114,537 µs. The VEML7700 on channel 2 returned fresh
0 lx readings, consistent with the lighting confirmed at the test bench.
A measured response under nonzero illumination remains open.

Subsequent host tests verify startup configuration readback, rejection
when the shutdown bit remains set, and recovery after a correct readback.
This additional check has not yet been exercised on the installed binary.


## Deferred SHT4x responses checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.50` via ArduinoOTA.
Application SHA-256:
`4c3c8a6197158d554d844b92de826f3db2fcd9c5ec334e208a096be0a920c4e8`.
The board remained paused at equipment revision 10 with five zero auxiliary
output setpoints. The SCD41, VEML7700 and SHT4x all reported valid values.

Six subsequent status reads over about ten seconds found four distinct
SHT4x temperature sample timestamps on channel 3. The observed successive
sample intervals were 3,015, 3,078 and 3,015 ms. The sensor stage peaked
at 114,537 µs, so the approximately 115 ms peak persists after this change.
Host tests verify that SHT4x commands release the mux channel and responses
are read on the same channel after the minimum wait. Multi-sensor validation
on physical hardware remains open.


## OLED changed-column updates checkpoint — 30 November 2026

Installed `founder-dev.20261130.49` via ArduinoOTA. Application SHA-256:
`139ee7429eaade687aaf65f88663060490e8d22a33bd6aecc2deb1ee110aca53`.
The board remained paused at equipment revision 10, and all five auxiliary
output setpoints remained zero through the reboot.

The status captured at 17 seconds uptime reported healthy and OLED ready
with SH1107 rotation 2 and offset 96. The display and input peak was
89,828 µs and the longest loop was 131,353 µs. These are short since-boot
observations. The host transport test checks one-byte updates at nonzero
column addresses, unchanged-frame suppression and full replay after a
transfer failure. A visual check on the physical panel remains open.


## Deferred OLED power-on checkpoint — 30 November 2026

Installed `founder-dev.20261130.48` via ArduinoOTA. Application SHA-256:
`05e7e47362b7e1ffddbef6f2bdf98738eb9079eded29c63176191dc19f67e765`.
After reboot the paused controller reported a healthy status and a ready
OLED. Equipment revision was 10 and all five auxiliary output setpoints
were zero.

At about 55 seconds uptime, a local HTTP request reapplied the existing
OLED rotation and offset. The SH1107 was ready again on the status read
after a 350 ms wait. Rotation 2, offset 96, Pause and equipment revision
were preserved, with no observed reboot. The since-boot display and input
peak was 107,499 µs before the request and 108,271 µs afterwards. The
stage includes both input and display work. This check confirms availability
after reconfiguration. Isolated reconfiguration latency, physical hot-plug
and visual verification remain open.


## OLED transfer batching checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.47` via ArduinoOTA.
Application SHA-256:
`e962a8ba7915b546a007d5151848eab2bd2142c0bb357714e97144ff3d58b215`.
After reboot the API reported healthy with the OLED detected, Pause active,
equipment revision 10 and zero setpoints on all five auxiliary outputs.

The 30-second status recording completed with seven samples, three valid
physical sensors and no errors or uptime discontinuities. Since-boot peaks
were 157,247 µs for the whole loop and 107,765 µs for display and input,
versus 162,245 µs and 119,711 µs respectively on .45. These are observed
maxima from separate boots. The display stage includes initialization,
which still contains a synchronous 100 ms wait before turning the OLED on.
The host transfer test checks that a full SH1107 frame uses 16 data
transactions and a changed page uses one. Visual verification remains open.


## System timing diagnostics checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.46` via ArduinoOTA.
Application SHA-256:
`e91a31e49ec3e6d0953f1164833a02bf2206bd7d9414e99e9247479671ed50d2`.
After reboot the controller reported healthy and paused at equipment
revision 10, with all five auxiliary output setpoints at zero. All ten
browser suites passed against the production HTML and mocked responses.
A subsequent live, GET-only browser check found the highest-stage row in
System and downloaded a diagnostic report with all eight stage peaks.
The live check recorded no JavaScript errors or write requests.

On the preceding .45 build, a 30-second read-only recording at five-second
intervals finished with seven samples, no request errors, no unhealthy
samples and no uptime discontinuities. Three physical sensors remained
valid. The diagnostic report preserved all eight per-stage maxima seen in
the sampled API responses. The 24-hour run remains open.


## Per-stage loop timing checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.45` via ArduinoOTA.
Application SHA-256:
`a445331bf9790749a43c6bda8cc27da317c1bd4e5837a031ceb3be5bda068d21`.
The board remained paused at equipment revision 10, with all five auxiliary
output setpoints at zero.

At 42 seconds uptime, the longest completed loop was 162,245 µs. The
independent stage peaks were 119,711 µs for display and input, 114,414 µs
for sensors, 67,832 µs for the web server and 276 µs for USB serial.
The 239,737 µs combined web and serial peak recorded on .39 did not recur
within this brief observation. A longer comparison under matched conditions
and hardware cutoff latency under load remain open.


## CO₂ difference PWM rule checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.44` for `grova_founder_s3` via
ArduinoOTA. Application SHA-256:
`b73b926389dfe4cce957004d124482c46e2ece6f3dd8347e4799016e39471869`.
PlatformIO reported 119,776 bytes of static RAM and 1,257,513 application bytes.

After reboot the API confirmed healthy, OTA ready and OLED present. Pause
persisted, equipment revision remained 10 and the five auxiliary output
setpoints remained zero. Host and browser tests cover the signed CO₂ target,
persisted source, stale fallback and protection against rebinding through
edits or backup restore. Validation with two physical CO₂ sensors and
a suitable PWM load is pending.


## OLED vapor pressure checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.43` for `grova_founder_s3` via
ArduinoOTA. Application SHA-256:
`9457b85aecd55ede9017474e266333a3f7115f0fb0b8ec2c5e6857b04aff67cb`.
The application uses 1,257,117 bytes and static RAM remains at 119,776 bytes.

The status API confirmed the new version, healthy status, OLED detection
and OTA readiness. Pause persisted, all five auxiliary outputs reported
zero setpoints and equipment revision remained 10. The host integration
test matches both OLED vapor pressure values to the status API for the
same virtual sensor. The physical display still needs a visual check.


## OLED leaf VPD and dew point margin checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.42` for `grova_founder_s3` via
ArduinoOTA. Application SHA-256:
`dd4440871789acb58044643174e63d1b78f594f53a255ca12a05165c938d2f1f`.
PlatformIO reported 119,776 bytes of static RAM and 1,256,829 application
bytes (19.2% of the app partition).

After reboot, the status API reported healthy, OLED present and OTA ready.
Pause persisted. Equipment revision remained 10 and all five auxiliary
output setpoints were zero. Host OLED tests cover navigating to the named
sensor detail page, its estimated leaf VPD marker and a negative dew point
margin. Visual verification on the physical panel remains pending.


## Leaf VPD PWM rules build and OTA checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.41` for `grova_founder_s3` via
ArduinoOTA from the local worktree. Application SHA-256:
`c1850e89ad04573a9ebdeec7512f9abe1b136e5d8b6328a1e059d6e9f6b78937`.
PlatformIO reported 119,776 bytes of static RAM and 1,256,213 application
bytes (19.2% of the app partition).

After reboot the status API confirmed the new version, healthy status,
OTA readiness, persistent Pause, equipment revision 10 and zero setpoints
on all five auxiliary outputs. Host tests confirmed stale measured leaf VPD
fallback, estimated leaf VPD demand and protection of configured inputs.
The automation browser test confirmed the separate signal choices and saved
targets. No PWM load was exercised during OTA acceptance.


## Virtual climate build and OTA checkpoint — 30 November 2026

Built and installed `founder-dev.20261130.40` for `grova_founder_s3` over
ArduinoOTA from the local worktree based on `4fa7c7a`.
Application SHA-256: `bcb99249f38868f8a9f5cb9c8072b135caad5ad807c37d4aa6c02b14d06f671b`.
PlatformIO reported 119,776 bytes of static RAM and a 1,255,705-byte
application (19.2% of the app partition).

After reboot, the status API confirmed the new version, healthy status,
OTA readiness, three valid physical sensors, persistent Pause, equipment
revision 10 and zero setpoints for all five outputs. No named virtual
sensor was configured on the board. Virtual PWM behavior remains covered by
host tests and requires a separate board test under a suitable load.

A read-only live check of the automatic preview on .40 selected temperature
and humidity from the same SHT4x on multiplexer channel 3. With Pause active,
the API reported OK quality. The reported VPD matched saturation pressure
minus vapor pressure within 0.001 kPa. The pressure ratio reproduced the
physical relative humidity within 0.001 percentage points.

The preceding .39 run was interrupted for this OTA. The interim report
captured 310 samples over 5 h 9 min with zero request errors, unhealthy
samples or uptime discontinuities. Minimum sampled free heap was 196,716
bytes. The 24-hour run remains open.


## OLED page caching checkpoint — 30 November 2026

Installed `founder-dev.20261130.39` via ArduinoOTA. At 18 seconds uptime,
the status API detected the SH1107 at rotation 2 and offset 96, and the three
previously detected sensors had valid signals. Pause and equipment revision
were preserved and all five output setpoints reported zero. The longest
recorded loop was 162237 µs, of which 114414 µs occurred in the sensor stage.
The previous build reported 310291 µs after 249 seconds uptime. The observation
windows differ. The host test confirmed unchanged-page suppression, a 64-byte
single-page transfer, and a full 1024-byte repaint after a bus error.
Physical pixel inspection and logic-analyzer measurements remain open.

At 63 seconds uptime, a four-client LAN probe completed 48 read requests
covering status, raw history, a daily series and a monthly series. Response
medians were 93–94 ms and the longest response was 145 ms. The recorded
main-loop maximum stayed at 162237 µs, and free internal heap moved from
196744 to 196804 bytes. The board stayed healthy and paused with zero
output setpoints. This brief run used partially populated buffers.

Installed application SHA-256
`2e97925fedd8744c75579d01a98a595574b0c995d0b319582bad70296ad212e4`.

## Deferred VEML7700 integration checkpoint — 30 November 2026

Installed `founder-dev.20261130.38` via ArduinoOTA on the paused test board.
VEML7700 on channel 2 returned a valid 0.0 lx at the 18-second check.
The longest completed loop was 157952 µs, with 119598 µs in
`display_input`. Before updating, .37 reported a 437422 µs maximum,
including 316125 µs in the sensor stage, after 11878 seconds uptime.
Observation windows differed. Illuminated lux accuracy, repeated starts and
soak measurements remain open. The controller was healthy and paused,
with equipment revision unchanged and five zero output setpoints.

Installed application SHA-256
`a237fae9c61c98ffcff26aec8d672f6a8db9039da3394e30a608157020acbc06`.

## Separate sensor and clock timing checkpoint — 29 November 2026

Installed `founder-dev.20261129.37` via ArduinoOTA. At 15 seconds uptime,
the longest completed loop was 437422 µs. The standalone `sensors` stage
accounted for 316125 µs. The controller stayed healthy and paused with
revision 10, the mux detected and all five output setpoints at zero.
The trace identifies the sensor stage. Per-driver attribution remains open.

Installed application SHA-256
`31ff34425f443f958c26f42df25b542f78aef11abb62c0d2f0bfdd171d5cfb2a`.

## Staggered I²C root discovery checkpoint — 29 November 2026

Installed `founder-dev.20261129.36` via ArduinoOTA. At 13 seconds uptime,
the SCD41, VEML7700 and SHT4x all reported valid signals. Equipment revision
was preserved and the controller remained healthy and paused with five
zero output setpoints. The observed peak was 439300 µs, including 316886 µs
in `sensors_clock`. Before the update, .35 reported 437419 and 316139 µs
respectively. This run did not demonstrate a reduction in the overall peak.
Host tests confirmed that each loop probes at most one root sensor address
during discovery.

Installed application SHA-256
`09a684a0ef3f463acf9ec1042d50fc412d5cffbbc2305eaa92e3a95b28cf549f`.

## Deferred SCD41 startup checkpoint — 29 November 2026

Installed `founder-dev.20261129.35` via ArduinoOTA on the paused controller.
The SCD41 at `ch1/0x62` provided a valid 525 ppm CO₂ reading at the 11-second
check. The recorded main-loop maximum was 437419 µs, of which the
`sensors_clock` section accounted for 316139 µs. The earlier .34 maximum
was 1127418 µs, including 1005685 µs in that section. These are observed
maxima from separate boots and observation windows. Soak and worst-case
stress measurements remain open. The controller stayed healthy and paused,
with equipment revision preserved and all five output setpoints at zero.

Installed application SHA-256
`dd1c5bc56ce6c9daa688af2d2f404b8951e6755b90447a5b8716795226363995`.

## Main-loop section timing checkpoint — 29 November 2026

Installed `founder-dev.20261129.34` via ArduinoOTA. On the paused controller
at equipment revision 10, the longest completed loop recorded before the
30-request LAN probe was 1127418 µs; `sensors_clock` accounted for 1005685 µs
of that loop. The maximum was unchanged by these requests. The probe
confirmed consistent attribution and healthy paused operation. It did not
reproduce the 2.17 s peak from the previous firmware or distinguish sensor
work from clock work within the measured section.

Installed application SHA-256
`a074be6408134424f3389ddc16a5c63100cbeae2d0306dcfdbf8f4fa9c745138`.

## Main-loop timing checkpoint — 29 November 2026

Installed `founder-dev.20261129.33` via ArduinoOTA. The controller was
healthy and paused with equipment revision 10 and zero output setpoints
after update. In 30 sequential LAN status requests, reported last-loop
times ranged from 3346 to 165085 microseconds. The recorded maximum
increased from 1172851 to 2169857 microseconds during the probe. This
measures total completed loop time. The responsible subsystem and the
independent output cutoff latency were not measured in this run.

Installed application SHA-256
`67f9b9264b0b6936fd96990569528e975b74d0d78773252ad17a9d5f8ed05184`.

## I²C root-bus checkpoint — 29 November 2026

Installed `founder-dev.20261129.32` via ArduinoOTA. The controller reported
the OLED and multiplexer present. VEML7700 on channel 2 and SHT4x on channel 3
returned valid signals. At the post-update check the clock source was NTP.
The controller remained healthy and paused at revision 10, with five zero
output setpoints. The host suite verifies transaction counts. Electrical
bus-lock recovery and logic-analyzer measurements remain open.

Installed application SHA-256
`46e43da3eace3006d27626d22b261d53074daea09f4cb91ba5129ce356af1beb`.

## I²C multiplexer isolation checkpoint — 29 November 2026

Installed `founder-dev.20261129.31` via ArduinoOTA on the paused controller.
The mux reported available and the clock synchronized from the RTC.
The VEML7700 on channel 2 and SHT4x on channel 3 delivered valid signals.
The controller remained healthy and paused at equipment revision 10, with
zero on all five output setpoints.

The ESP32-S3 build and host suite passed. The host tests injected failed
mux selection and deselection, verified refusal to use a potentially
connected root bus, and restored service after a successful refresh.
An electrical bus lock and recovery are still open on the physical board.

A subsequent host test counted one mux write for a root-bus scope and two
for a downstream scope, confirming that the redundant root-bus deselect
was removed while downstream isolation still clears the channel.

Installed application SHA-256
`cf2168cf4df8e5238b7f750e797d20b24fe3464dc5fe8d117eed8196d378278a`.

## Schedule fault recovery checkpoint — 29 November 2026

Installed `founder-dev.20261129.30` via ArduinoOTA on the paused controller.
The regular software restart preserved Pause and equipment revision 10.
The controller reported healthy operation, five zero output setpoints and
neither a pending schedule resume nor a resume error.

The ESP32-S3 build and full host suite passed. Host cases covered brownout
with durable Pause, a watchdog reset with a failed Pause write and successful
operation-record revocation, and a subsequent ordinary reboot. The board
check covered an ordinary restart. Actual fault resets and simultaneous
storage failures still require controlled hardware validation.

Installed application SHA-256
`9d0897fd6dafbd61cb169ac3700715410ad1d81b466beac394624015e6684bc7`.

## Configuration readiness checkpoint — 29 November 2026

Installed `founder-dev.20261129.29` via ArduinoOTA. The paused controller
reported healthy operation, equipment revision 10 and zero on all five
output setpoints. Application, equipment, pause, clock, fan and Wi-Fi
configuration all reported ready. The live Edge download matched the six
status booleans exactly, omitted controller ID and IP, and the System view
displayed no configuration warning. Only same-origin read requests were
allowed during the browser probe.

Host tests exercised distinct application storage and output driver failures.
The browser test exercised failed subsystem labels and discarded an extra
private field. Fault injection on the physical controller remains open.

Installed application SHA-256
`4294fac97a1350d4c5ee089f41e9bb93e9b2e59f5104391686b8de73047f5857`.

## Diagnostic export checkpoint — 29 November 2026

Installed `founder-dev.20261129.28` via ArduinoOTA. A live Edge session opened
System, expanded the diagnostics panel and downloaded the version 1 report.
Its 26 fields included 17 s uptime, 198976 bytes free internal heap and a
largest free block of 188404 bytes. The report omitted the controller ID, IP,
MQTT configuration, equipment, sensor data and event payloads. The browser
allowed only same-origin GET requests. The controller remained healthy and
paused at revision 10, with all five output setpoints at zero.

Installed application SHA-256
`dbb10db68a2174b837172bfab82c9e9277d91939b6f29d9223b5877aa47561a3`.

## Boot event checkpoint — 29 November 2026

Installed `founder-dev.20261129.27` via ArduinoOTA on the paused test controller.
The status API and the first event (`BOOT`, sequence 1) both reported
`SOFTWARE`. The event was recorded 739 ms after boot. The controller remained
healthy and paused, equipment revision stayed at 10 and all five output
setpoints reported zero.

The S3 build passed. The event and history browser checks verified the
localized label and JSON export with test data. Hardware classification of
brownout, watchdog and panic resets remains open.

Installed application SHA-256
`77b95e7d60be5f593e03808ddc8ebc6fc438b0d6fa1c71f1296d75c08e10bfcc`.

## Reset and heap diagnostics checkpoint — 29 November 2026

Installed `founder-dev.20261129.26` via ArduinoOTA on the paused test controller.
The status API reported `SOFTWARE` after restart, 199964 bytes of free internal
heap and a low-water mark of 188176 bytes. The running controller served the
new System entries. It reported healthy operation, Pause enabled, equipment
revision 10 and zero on all five output setpoints.

The ESP32-S3 build, host and browser suites passed. The browser regression
covered heap formatting and the Brownout label with mocked status data.
Physical brownout, panic and watchdog reset classification remain open.

Installed application SHA-256
`bcf6b9841540b2ee4ffe8fc90032a85619cb1f56e2933ea7cc519bae981cf916`.

## CSV and history coverage checkpoint — 29 November 2026

Installed `founder-dev.20261129.25` via ArduinoOTA on the paused test controller.
The live page served the CSV control. Live daily, weekly and monthly API
responses included the expected and required sample counts (720/360,
2880/1440 and 20160/10080 respectively) and returned null statistics during
startup. The controller reported healthy operation, equipment revision 10
and Pause enabled, with all five output setpoints at zero.

The S3 build, host suite and ten browser suites passed. The browser test
verified the generated CSV contents using a mocked controller response.
A live Edge session downloaded the daily CSV for `SCD41@ch1/0x62` temperature.
The header and the one data row with two valid readings matched all seven
fields from the exact API response used by the page. The browser probe
allowed only same-origin GET requests. Completed-window coverage remains
open for hardware validation.

Installed application SHA-256
`a55d3a5b3ad1baf2b1a8601e89047a2f0ad5100e7f1bdcbc1731d1796f1fb0fc`.

## History window summary checkpoint — 29 November 2026

Installed `founder-dev.20261129.24` via ArduinoOTA on the paused test controller.
The running firmware served the updated history page and returned the expected
6 h, 24 h and 168 h windows with 72, 48 and 168 required buckets respectively.
Immediately after reboot, each window reported zero completed buckets and null
minimum, maximum and mean. The five output setpoints remained zero. The
controller reported healthy operation, Pause enabled and equipment revision 10.

The ESP32-S3 build, full host suite and ten browser suites passed. Completed
windows and weighting were verified in the host tests. The hardware check
covered startup responses and delivery of the UI. Completed windows on the
physical board remain open.

Installed application SHA-256
`14ce426fc749f8741850758acc50ae8e6f51e1322a6b21fd27c3665e77fc656a`.

## Monthly history checkpoint — 29 November 2026

Installed `founder-dev.20261129.23` via ArduinoOTA on the paused test controller.
The daily, weekly and monthly endpoints all reported availability. The monthly
endpoint reported 720 one-hour intervals and up to 64 series. Its first bucket
for `SCD41@ch1/0x62` had one valid reading out of two captures. The raw history
contained one missing reading and 24.65 °C, matching the bucket minimum,
maximum and mean of 24.65 °C.

The controller was healthy after restart. Pause remained enabled, equipment
revision stayed at 10, and all five output setpoints reported zero. PlatformIO,
the host suite and all ten browser suites passed. The host tests cover the
monthly API contract and missing readings. A simulated 721-hour run exercises
rollover and parses the production JSON response, verifying all 720 retained
buckets in chronological order. The recorder test fills all 64 series slots,
checks the omission count and retained values when a new series arrives, and
verifies that an expired slot can be reused.
A LAN probe issued 40 sequential requests for one series with one hourly
bucket and 15 catalog entries. Response times were 15–142 ms with a 23 ms lower
median. Free heap was 198044 bytes before and 198036 after. Uptime advanced and
the controller stayed healthy and paused with zero on all five output
setpoints.

A separate four-client LAN probe mixed 60 monthly-series requests with 20
status requests while the monthly series contained one hourly bucket.
All completed: monthly 66–212 ms (lower median 90 ms), status 84–209 ms
(lower median 91 ms). Status checks reported healthy, paused operation
and all five output setpoints at zero. Uptime advanced from 164 to 166 s
and free heap moved from 198044 to 198084 bytes.
Thirty-day hardware retention and concurrent requests against full monthly
buffers remain open.

Installed application SHA-256
`540c05ef4e74462ddc6bf5896e1670a4ee655e0b213164d9558336b2bc2cb5e1`.

## Weekly history checkpoint — 29 November 2026

Installed `founder-dev.20261129.22` via ArduinoOTA on the paused test controller.
Both aggregate tiers answered from PSRAM after restart. The initial half-hour
bucket for `SHT4x@ch3/0x44` contained 2 valid readings
from 3 captures. Its mean was 22.753 °C,
with minimum 22.704 °C and maximum 22.802 °C.
The retained 30-second readings independently confirmed these values.

Equipment, display and virtual sensor configuration were preserved. The S3
build, complete host suite and all ten browser suites passed. The weekly
retention and missing-data paths passed simulated rollover. Seven-day
hardware retention and max-series performance remain open.

Installed application SHA-256
`d778a28a4c599ee9fb18e04822b1a02f0ce5328cc189085fb738f17be7fad759`.

## Daily history checkpoint — 29 November 2026

Installed `founder-dev.20261129.21` via ArduinoOTA on the paused test controller.
The daily tier was available on the device with 8385815 bytes
of PSRAM. The first five-minute bucket for `SHT4x@ch3/0x44` contained
2 valid readings from 3 captures, with a mean of
22.523 °C, minimum 22.517 °C and maximum 22.530 °C.
The existing raw history independently confirmed the bucket values.

Equipment, display and named-sensor configuration were preserved. The S3
build, complete host suite and ten browser suites passed. Ring rollover,
missing buckets and uptime wrap were tested in software. The real board test
covered initial allocation and capture. A full 24-hour soak and maximum
traffic/series benchmark remain open.

Installed application SHA-256
`27292ed9bb54046d6fbaf1bc2bf49a4085edd346ee883ce7cda2eef6f3a96dae`.

## History rate checkpoint — 29 November 2026

Installed `founder-dev.20261129.20` via ArduinoOTA on the paused controller.
The one-minute window for `SHT4x@ch3/0x44` had two valid captures
30.001 seconds apart. It returned a signed change of
-0.0294 °C and a rate of -0.0587 °C/min.
Both the rate and the distribution statistics were checked against the
retained raw history. The one-hour request expected 120 points and was
still warming up. A full one-hour window passed the host test.

Equipment, display and named-sensor settings were preserved and all output
commands stayed at zero. The S3 build, controller host tests and all ten
browser suites passed.

Installed application SHA-256
`14e02df00099704b54c72d32e4323668e8d99295b05df5c5aef6d99d61144c2e`.

## History distribution development build — 29 November 2026

`founder-dev.20261129.19` passed the ESP32-S3 build, controller host suite
and all ten browser suites. Host cases covered odd and even sample counts,
a large baseline with a single outlier, missing points, and null statistics
when the window was incomplete. The browser displays the median and
population standard deviation in the series unit. This development build was
tested locally.

## History target range checkpoint — 29 November 2026

Installed `founder-dev.20261129.18` via ArduinoOTA on the paused controller.
The five-minute target-window summary used real measurements from
`SHT4x@ch3/0x44`. It reported 30.003 seconds inside 0–60 °C
and zero outside. Evaluating the same samples against 100–101 °C reported
zero inside and 30.003 seconds outside. Both results reported
269.997 seconds as unobserved after the restart. The observed
duration matched the timestamps of the adjacent valid raw captures.

The controller remained paused with all output commands at zero. Equipment,
display and named-sensor settings were preserved. The S3 build, controller
host tests and all ten browser suites passed. Crossings, long gaps and
clock wrap were exercised with controlled host samples.

Installed application SHA-256
`bd0012da40b23b482f3f92521dce0deb6e617ce93313a312ed83ed7b58156c9e`.

## History summary checkpoint — 29 November 2026

Installed `founder-dev.20261129.17` via ArduinoOTA on the paused test controller.
The history summary for `SHT4x@ch3/0x44` was unavailable during warmup
(1 of 11 expected readings). The five-minute window
then reported 10 of 11 expected readings.

| Statistic | Temperature |
| --- | --- |
| Mean | 22.282 °C |
| Minimum | 22.255 °C |
| Maximum | 22.306 °C |
| Change | +0.027 °C |

A separate calculation from the same retained HTTP history confirmed each
statistic within 0.003 °C. The 15-minute window was still warming up.
The controller remained paused with zero output commands and preserved
equipment, display and virtual-sensor settings.

The S3 build, controller host suite and all ten browser suites passed.
The shorter live verification did not cover a mature 15- or 30-minute
window or time-in-range reporting.

Installed application SHA-256
`a79607aec57ad12d66b5d3b5a9da2026fda7dcc5d1ce320954ac88e549100a74`.

## OLED climate navigation checkpoint — 29 November 2026

Installed `founder-dev.20261129.16` via ArduinoOTA on the paused test controller.
The controller detected the SH1107 OLED after restart and kept
rotation 2 along with its existing display and equipment settings.
The four climate quantities were valid for a temporary named sensor using
`SHT4x@ch3/0x44`. The temporary definition was removed. The controller
remained paused with output commands at zero.

The S3 build, controller host suite and all ten browser suites passed.
Host OLED checks covered 64×128 and 128×64 rendering, turning through
the Climate pages, labels and units, missing values and removal of a named
source. Readability on the physical OLED and encoder operation were outside
the remote check.

Installed application SHA-256
`12de9cd716c3e952d345723a5fd64cb8ff6e0cda1dccdf978a55d479abed31d9`.

## Named climate MQTT development build — 29 November 2026

`founder-dev.20261129.15` passed the S3 build, controller host suite and
all ten browser suites. The host test generated the compact snapshot with
eight named sensors and optional signals, checked it against the HTTP
signal arrays and verified the 16 KiB cap, deletion and unhealthy settings.
A simulated transport test checked the topic, non-retained publish,
ten-second cadence and reconnect. The test controller had no configured
MQTT broker when this transport test was recorded. Live broker
delivery and interoperability remain open.

## Named climate PWM rules development build — 29 November 2026

`founder-dev.20261129.14` passed the S3 build, controller host suite and all
ten browser suites. The host integration path saved a PWM rule for each new
quantity and verified the measured value, unit, proportional demand, blocked
deletion, target bounds and rejection of a physical binding for a named-only
quantity. When the physical temperature sample reached ten seconds of age,
the simulated fan request returned to the configured 25% fallback. A fresh
sample restored proportional control. Browser checks covered selecting both
quantities and clearing an old target when the quantity changed.

This build was tested locally. A PWM fan and tachometer
under real load were outside this software test.

## Named climate signal development build — 29 November 2026

`founder-dev.20261129.13` passed the local S3 build, controller host suite
and all ten browser suites. The status API and history share quantity IDs
and units. The host suite checked the estimated and measured-pressure
variants, equality with the established flat status value, the sample
timestamp and age, a stale pressure value with usable temperature, and
existing named air VPD rule behavior. The browser suite verified that the
new signal records drive the displayed value and stale indication.

This development build was tested locally.

## Ventilation drying potential checkpoint — 29 November 2026

Installed `founder-dev.20261129.12` via ArduinoOTA on the paused controller.
The standard-pressure ventilation estimate used two real temperature and
humidity pairs. The sensors were compared as test inputs without designating
them as indoor and outdoor installations.

| Role | Source | Temperature | Relative humidity |
| --- | --- | --- | --- |
| Local | `SHT4x@ch3/0x44` | 23.099 °C | 41.042% |
| Reference | `SCD41@ch1/0x62` | 24.578 °C | 32.274% |

The firmware returned +1.020 g/kg with 1013.25 hPa assumed. A separate
calculation from the reported inputs gave +1.020 g/kg. The history
API recorded the estimated series and the backup used version 6.
The temporary definitions were removed. Equipment and display settings
were preserved and the controller remained paused with all output commands
zero. The existing virtual-sensor configuration revision survived OTA.

The S3 build, all controller host tests and all ten browser suites passed.
The measured-pressure mode and missing pressure behavior were verified in
software. No pressure sensor was detected on this test board, so a live
measured-pressure comparison remains open.

Installed application SHA-256
`f77d9cbd31a671c025893d423184c950197b807021afcaca6ab6760e1b452908`.

## CO₂ comparison development build — 29 November 2026

`founder-dev.20261129.11` passed the local S3 build, controller host tests and
all ten browser suites. The host scenario supplied 535 and 720 ppm from two
simulated sources at the same address on different multiplexer channels.
It verified −185 ppm, time alignment, stale and disconnected input handling,
post-recovery values, RAM history gaps, format-5 backup restore and migration
of the previous stored layout. Browser checks covered source availability,
distinct CO₂ selections, display in ppm and removing the pair.

The paused test controller reports one physical CO₂ source, SCD41 on mux
channel 1 during this checkpoint. The live comparison with two physical
CO₂ sensors remains open.

## Climate comparison checkpoint — 29 November 2026

Installed `founder-dev.20261129.10` via ArduinoOTA on the paused test controller.
Compared `SHT4x@ch3/0x44` against `SCD41@ch1/0x62` using two
named climate sensors. Checked the subtraction against both physical
input values and confirmed both history series:

| Quantity | Local | Reference | Difference |
| --- | --- | --- | --- |
| Temperature | 22.922 °C | 24.538 °C | -1.616 K |
| Relative humidity | 41.217% | 32.290% | +8.922 percentage points |

The virtual sensor export reported version 4. The test
definitions were removed and equipment and display settings were preserved.
The controller stayed paused with output commands at zero. The S3 build,
Controller host tests and all ten browser suites passed. The live comparison
checks the data path using two real sensors and uses their reported values
as inputs.

Installed application SHA-256
`ce58867004acac82c07c6d1278472c0241edbabb51d0c275d81267e767a93b70`.

## Wet-bulb estimate checkpoint — 29 November 2026

Installed `founder-dev.20261129.9` via ArduinoOTA on the paused ESP32-S3 test
controller. The live input from `SHT4x@ch3/0x44` supplied
22.82 °C and 41.31% RH.
The firmware reported an estimated wet-bulb temperature of
14.82 °C. The result matched an independent
calculation within 0.15 °C, and the named sensor history contained the
expected estimated-temperature series. An independent wet-bulb instrument
was not used.

The test entry was removed. The equipment and display configuration survived
the update. The controller stayed paused with output commands at zero. The
versioned S3 build, controller host tests and all ten browser suites passed.

Installed application SHA-256
`5bce4fbb749af3ebbe7a04d990464422c40c2b9e3c5b488f646d1cd9073284ce`.

## Leaf VPD checkpoint — 29 November 2026

Installed `founder-dev.20261129.8` via ArduinoOTA on the paused ESP32-S3 test
controller. Using the same live temperature source for the measured-input
mode and the air reference produced 1.612 kPa
in the measured-input path. Using a −2 K offset produced
1.296 kPa in the estimated path. The history
API contained two distinct source quantities, and the scoped backup used
version 3. This exercise verified the two data paths using the existing air
sensor. Independent leaf temperature instrumentation remains open.

Both test entries were removed. The prior display and equipment configuration
survived the update, and output commands remained zero. The S3 build, controller
host suite and all ten browser suites passed.

Installed application SHA-256
`294f89a59e3ce629e896a895b5d699da0128e739dea94083ceaadb5fb98e20e3`.

## Dew point margin checkpoint — 29 November 2026

Installed `founder-dev.20261129.7` via ArduinoOTA on the paused ESP32-S3 test
controller. A temporary named sensor consumed the calculated dew point of
another named entry. The real temperature input from `SHT4x@ch3/0x44`
produced 13.89 K in status and a Kelvin series in
the history API. The scoped backup reported version 2 and included the dependency.
Both temporary entries were removed. Virtual settings revision, display and
equipment configuration survived the update, and output commands remained zero.

The S3 build, controller host tests and all ten browser suites passed.
Host tests covered cycles, depth, input quantity, stale or misaligned samples,
older storage records and backup restore. The board check used the existing
air sensor as the physical temperature input. An independently instrumented
surface and dependency load testing remain open.

Installed application SHA-256
`ab30ba9caf310110db65852f5420994c9f21ce08b8b53fc27c698b05d411502c`.

## Virtual sensor recovery checkpoint — 29 November 2026

Installed `founder-dev.20261129.6` via ArduinoOTA on the paused ESP32-S3 test
controller. The prior virtual settings revision 8
survived the update. A temporary named sensor was exported, removed, restored
with the same identity and inputs, then removed again. Equipment configuration
matched the pre-update snapshot, and all output and fan demands stayed at zero.

The versioned S3 build, controller host suite and all ten browser suites
passed. Host checks cover migration with existing definitions, simulated erase
without rebinding, guarded restore and failed writes. Full flash erase and
physical fan actuation were not performed on the board.

Installed application SHA-256
`f47ce64701f91e848e6c5243729121c8d0ef1b6248d6b7c5a35ad074a7e38060`.

## Named history and rule checkpoint — 29 November 2026

Installed `founder-dev.20261129.5` via ArduinoOTA on the paused ESP32-S3 test
controller. A temporary named virtual sensor based on `SHT4x@ch3/0x44`
produced air VPD, dew point and absolute humidity in the RAM history API.
Renaming preserved the source key. The test entry was removed and equipment
configuration matched the pre-update snapshot. Output and fan demands stayed
at zero throughout the board check.

The S3 build, controller host suite and all ten browser suites passed.
Host checks cover the fan rule, foreign-key rejection, stale-input fallback,
recovery, data gaps and protection of referenced definitions. Physical fan
operation remains open. No fan rule was changed during this OTA check.

Installed application SHA-256
`3d833cc57c035d9726f2c7d3773d7675ed2e63e3c748923551ee499894698696`.

## Named virtual sensor checkpoint — 29 November 2026

Installed `founder-dev.20261129.4` via ArduinoOTA on the paused ESP32-S3 test
controller. Two temporary named virtual climate sensors reported valid air
VPD using the physical SCD41 and SHT4x inputs on separate ports. Renaming
retained the assigned ID. Both entries were removed after verification.
The equipment configuration matched the pre-update snapshot, and the
controller reported no output or fan commands during verification.

The S3 build, controller host suite and all ten browser suites passed.
Host coverage also exercises missing and stale inputs, failed storage
commit, reboot reload, concurrent edits and non-reuse of deleted IDs.
On-board persistence through another power cycle has not been measured.

Installed application SHA-256
`7f04e778a5a89eb0dcf1a11feced967ddcb7d931c30e74d968c320e1b4fda91a`.

## VPD rule and history checkpoint — 29 November 2026

Installed `founder-dev.20261129.3` via ArduinoOTA on the paused ESP32-S3 test
controller. The controller reported air VPD from `SHT4x@ch3/0x44` in
both live status and the RAM history. Equipment configuration and display
settings matched the pre-update state. The controller detected the OLED
and reported zero output and fan commands throughout verification.

The S3 build, controller host suite and all ten browser suites passed.
The host suite covers PWM fan demand, stale-input fallback, recovery, Pause,
history gaps and OLED rendering in portrait and landscape. The OTA check
used read-only requests. Electrical fan output and visual OLED acceptance
on the panel remain open.

Installed application SHA-256
`f1d85935feb3e0d8a3d754735653985187c7dce16cfc9c06d33142b39ce16567`.

## Virtual climate preview checkpoint — 29 November 2026

Installed `founder-dev.20261129.2` via ArduinoOTA on the paused GROVA Core
ESP32-S3 test controller. The S3 build, controller host suite and all ten
browser suites passed. A live SHT4x pair supplied air VPD, dew point and
absolute humidity. The reported VPD matched an independent calculation
from the measured inputs within 0.01 kPa.

The controller also accepted separate SCD41 temperature and SHT4x humidity
assignments and produced a valid cross-port reading. Automatic source
selection was restored after verification. The controller reported zero
output and fan commands before and after the update. The normalized
equipment configuration matched the pre-update snapshot. This checkpoint
does not validate electrical outputs, actuator behavior or sensor accuracy
against reference instrumentation.

Installed application SHA-256
`de64001ca1758db0c2c8df1c36c91aaf3834b19faefb104d99c85c241d63617f`.

## OLED operation checkpoint — 25 November 2026

Installed `founder-dev.20261125.1` via ArduinoOTA on the GROVA Core ESP32-S3
(`grova_founder_s3`). The build, controller and browser tests passed.
Simulated checks covered OLED pause and confirmed resume, a stale resume
review, temporary light and fan overrides, timed-device start denial,
brightness persistence and the next scheduled action.

After reboot the board reported OLED I²C, valid RV-3032 time and OTA readiness.
The saved SH1107 configuration, equipment revision **9** and
paused state matched the pre-update snapshot. The Core reported valid measurements from SHT4x on port 3 (0x44).
All outputs remained at zero during OTA verification. The OLED controls and
connected loads still require physical verification on this build.

Installed application SHA-256:
`90782b3a8edc52248e7302ec9c44f0fc0e6604c7b8e76c806d0c3da784bd6b7d`.

## OLED diagnostics checkpoint — 24 November 2026

Installed `founder-dev.20261124.5` via ArduinoOTA on the GROVA Core ESP32-S3
(`grova_founder_s3`). The build, controller and shared host tests passed.
The controller tests exercise the OLED idle options, wake behavior, sensor
status and timed output tests with simulated hardware.

After reboot the board reported OLED I²C, valid RV-3032 time and OTA readiness.
The saved SH1107 configuration, equipment revision **9** and
paused state matched the pre-update snapshot. The Core also reported valid measurements from SHT4x on port 3 (0x44).
All output setpoints were zero during OTA verification. Physical OLED idle
behavior and output tests on the connected hardware remain to be checked.

Installed application SHA-256:
`6959393aab711922361d5cfd0a33cc1cf5f13433c7bd86e83ebb27b5411f8df3`.

## Encoder detent checkpoint — 24 November 2026

Installed `founder-dev.20261124.4` via ArduinoOTA on the GROVA Core ESP32-S3
(`grova_founder_s3`). The build and controller tests passed, including encoder
bounce, reversal, fast turns, short presses and holds.

After reboot the board reported OLED I²C, valid RV-3032 time and OTA readiness.
The exported configuration matched the pre-update snapshot at revision
**9**. The SH1107 profile and paused state were retained.
The feel of the physical rotary encoder remains to be checked on the board.

Installed application SHA-256:
`ae251ee3814c25fbcc20f61a683bc1a72ba44ce8ad5f9e18de0c09e62fc3e884`.

## OLED menu checkpoint — 24 November 2026

Installed `founder-dev.20261124.3` via ArduinoOTA on the GROVA Core ESP32-S3
(`grova_founder_s3`). The build and controller host tests passed, including
display profile persistence, SH1107 page mapping and menu navigation.

After reboot the board reported an active OLED I²C connection and valid RV-3032
time. Equipment revision **9**, the exported configuration and the paused state
matched the pre-update snapshot. The saved SH1107 profile kept its 180° rotation
and line offset of 96. Visual alignment and operation of the physical encoder
with this build remain to be confirmed.

Installed application SHA-256:
`9dda6a59c8c50815cba7d7768d60e85715555f814e947e4cce1a4f23e6d0b410`.

## WLAN and web UI checkpoint — 18 November 2026

Installed `founder-dev.20261118.2` on the GROVA Core ESP32-S3 via ArduinoOTA.
Build target: `grova_founder_s3`. Development branch: `main`.

- The overview includes the live measurement history and enclosure diagram.
  Device setup uses a guided flow with only free outputs offered for new assignments.
  Daily schedules support up to eight entries. The WLAN page guides network
  selection, connection testing and return to the Core.
- Saving a configuration leaves the outputs paused. Resume is a separate
  confirmation. New 0–10 V assignments use one signal output and external power.
- OTA verification confirmed the same board, equipment revision **8**,
  matching exported configuration and zero output setpoints. Pause remained active.
  WLAN, OTA readiness, valid RV-3032 time and the SHT4x on mux channel 3 were confirmed.
- The live browser matched the installed HTML to the source. It checked the
  overview, chart, port selection, a local multi-window draft and cancellation,
  narrow layout and the Wi-Fi entry screen. Browser requests were restricted to
  GET. Schedule saves and WLAN retries were checked separately with simulated data.
- The S3 build, controller and legacy host tests, JavaScript check and ten browser
  suites passed. A live check of the first OTA found an early history callback.
  Version `founder-dev.20261118.2` fixes the loading order, with a browser regression check.

Installed application SHA-256:
`d3368e7d5a3f7228b8314dc3aa34b9becbc086f822c046803f5ea678789951ad`.

Physical sensor fault/recovery, long-term RTC and electrical/load acceptance
remain open.

## Previous checkpoint — 16 November 2026

Recorded installed release: `founder-dev.20261116.1`, source `4c04eaf`,
documentation checkpoint `de6633c`, build `grova_founder_s3`, branch
`main`. Installation and physical acceptance are separate.

The 16 November checkpoint adds a 10-second grace period for failed sensor
measurements from the same source, preserving the original timestamp. At expiry,
the source becomes invalid and warning/loss/fallback behavior applies. Recovery is
automatic. Event rows show time and text; diagnostics links remain with warnings.
Recorded checks passed: controller host regressions, JavaScript, browser checks,
S3 build, application OTA and read-only live verification. GitHub Actions run
43948366159 passed all three firmware builds and host/JavaScript checks.

Installed firmware SHA-256:
`18b985ecf8467c0fd1309e975cf7d9d8307281f454a1e073662586126ef3ddc1`.

Physical sensor disconnection/limit/recovery, long-term RTC and electrical/load
acceptance remain open. Current photographs show an assembly snapshot and do not
certify those checks. The repository reorganization does not update a device.

## Historical engineering record

### Founder software acceptance — 2026-11-12

## Installed checkpoint — 2026-11-12

Daily plans, configurable pulse recovery and version-2 execution journal are
installed from `6dde7cb` on the new Founder board at `192.168.1.115`.
Post-flash HTTP: healthy/settings OK, Wi-Fi/RTC/NTP working, Rest on, no device
assignments and all setpoints zero. Flash hash verified; no physical output
acceptance. See [first start](board-bringup.md) for exact SHA and limits.
Dated "prepared/not installed" sections below describe earlier checkpoints.


Scope: software-only acceptance before the new PCB arrives. Founder branch,
`grova_founder_s3`; no deployment, OTA, hardware actuation or changes to the
internal GROVA worktree. Installed versions are still documented separately in
the internal `docs/software-validation.md`. This page does not certify hardware.

## Live hardware checkpoint — 2026-11-12

The pre-arrival software scope above is historical. The Founder application has
now been flashed to the new ESP32-S3 N16R8 board; full observations are in
[First start](board-bringup.md). Confirmed: real phone Wi-Fi setup and
persistence, restart reconnect, RTC valid boot time after a short battery-backed
power interruption, and visually correct RGB sequence/status. A reproducible
unsigned timestamp underflow in queued Wi-Fi trials was fixed and regression
covered with nonzero radio startup time.

Setup AP uses an eight-character password; no duplicate entry on its AP page.
It closes five seconds after successful save. The setup links now point to the
actual home-LAN app address. SSD1306/SSD1317 profiles are explicitly selectable;
SSD1306 worked, the supplied SSD1317 modules did not ACK. Display/encoder are
currently deferred. No output tests: WAGO connectors are not yet soldered.
Sensors, output electrical limits/cutoffs, long-term RTC retention, power-path
rework and manual recovery remain open. Internal Cube 001/002 deployments are
unchanged.

## Verified behavior

| Area | Verification and result |
| --- | --- |
| Empty first start | Production boot safety routine forces GPIO/fan preinit off and Rest on. Fresh host process with empty NVS has no devices, no occupied output and no enabled PWM fan port. |
| Startup readiness | Missing app/equipment storage, empty corrupt configuration/event records and failed output initialization prevent release. Explicitly saving a valid configuration can repair the corrupt configuration case; corrupt event history remains blocked. |
| Device catalog | All seven profiles exercise their real manual start/set and stop paths. Pump/valve require timed commands; timer cutoff is tested without the app loop. Assigned raw-channel bypass is rejected. |
| Voltage / ownership | Fixed 5/12 V metadata is transmitted by the UI and validated independently by firmware; incompatible types and duplicate power/output assignments are rejected. |
| Persistence / rename | Two separate host processes share only an exported fake-NVS byte snapshot. Save and rename, start pump/light, terminate without graceful stop, then restart: names/assignments persist, outputs remain zero/locked, previous pulse event remains consumed. |
| Removal | Requires lock, removes the saved device from overview and rejects further commands for its removed ID. Reopening the UI retains the empty configuration. |
| Save errors | Failed NVS writes preserve old mapping. UI preserves the unsaved draft and old overview on rejected saves. |
| Concurrent editors | UI submits `expected_revision`; firmware rejects stale/non-integer supplied revisions before writing. UI blocks outdated drafts until the user reloads the current mapping. Legacy API requests omitting the field are still supported. |
| Lost response | No automatic POST retries. Unknown command execution is reported explicitly; a pending configuration is reconciled from subsequent status. A failed status read after a successful ACK never rebuilds the editor from stale state. |
| Browser offline / timeout | Requests abort after 5 seconds, overlapping status polls are suppressed, output state is marked unknown and controls are gated. A later successful poll restores operation without erasing the draft. This does not imply physical loads stop on browser disconnection. |
| Interface / layout | Fixed connector editor, read-only enclosure selection, future-interface placeholders, keyboard selection and mobile width remain covered by browser checks. |
| Preview | Starts with a verified empty-board fixture and a visible no-hardware banner. Example pump/light assignments load only through an explicit preview preset; no demo data is compiled into production device defaults. |

The host runs use the production app, equipment registry, output/timer and Rest
sources with deterministic adapters. Separate bus/RTC/sensor/WLAN tests remain
part of the Founder test runner. Hardware drivers, radio behavior, actual NVS
power-loss atomicity and cutoff timing still need validation on the board.

## Profile protection boundaries

All configured devices inherit exclusive output ownership, fixed output type /
voltage checks and Rest/setup/OTA inhibition. After boot, requests are not resumed.

| Profile | Additional implemented behavior | Not provided / physically unverified |
| --- | --- | --- |
| DC pump | Hardware-timer pulse cutoff, max 10 s configurable lower; 10 min boot lock; last 16 slot/event IDs reserved before energizing | No dry-run, flow, water-level, current or temperature monitoring; no total-volume/daily-budget limit. Actual cutoff must be measured. |
| Normally closed pulse valve | Timer pulse cutoff, max 10 s configurable lower; bounded durable event history | No position/flow/current/temperature feedback; actual fail-closed behavior depends on the real valve. |
| Switched light | Boolean switching | No current/temperature monitoring or physical light feedback. |
| 0-10 V light | Bounded 0..100% setpoint; optional exclusively owned power companion, power-on-before-setpoint and setpoint-zero-before-power-off | No voltage/current/temperature measurement. Dim-to-off depends on external driver. |
| Switched DC fan | Boolean switching | No tacho, current or temperature feedback. |
| 0-10 V fan | Bounded 0..100% setpoint | No tacho/current/temperature feedback. A zero signal may mean minimum speed on the real fan. |
| General switch | Boolean switching | No load-specific pump/thermal protection; must not be used as a bypass profile. |

Dedicated PWM/tacho fan connectors use the existing fan service and fault logic;
they are distinct from the generic switched/0-10 V profiles. No new fan driver
or feedback channel is introduced here. Output current ratings remain unknown.
The catalog exposes `missing_protections` and `physical_acceptance: OPEN`; the
selected profile's UI displays these limits instead of promising all protections.

## Reproduce

After building `grova_founder_s3` (for the real ArduinoJson dependency):

```sh
python tests/controller/run_tests.py --status-output /tmp/founder-example.json --blank-output /tmp/founder-blank.json
python tests/controller/check_web.py
node tests/controller/check_ui.cjs --blank /tmp/founder-blank.json --playwright /path/to/playwright --browser /path/to/browser
python tools/preview_web.py --blank-status /tmp/founder-blank.json --example-status /tmp/founder-example.json --output /tmp/founder-preview.html
```

Paths above are command examples. On Windows, use actual temp paths and the
installed compiler/browser; host runner accepts `--compiler ... --zig`.
`check_ui.cjs` uses an existing Playwright installation and a headless browser;
when `--browser` is omitted it uses Playwright's installed Chromium. Add
`--preview /path/to/founder-preview.html` to also check the separated presets.
No npm dependency or browser is silently installed by this script.

Existing CI invokes the expanded C++ host runner and JS syntax check. The new
browser runner has been verified locally, not as a remotely executed CI job.
Hardware acceptance and the first-board checklist remain OPEN.

Final local results: all three PlatformIO environments passed, including frozen
V1 (no production behavior changes in that target). Existing 25 lifecycle and
16 Wi-Fi scenarios plus production Wi-Fi HTTP checks passed with the extended
test adapter. Founder driver/app, all seven profiles, fresh-process restart and
new browser acceptance checks passed. S3 RAM: 63,384 bytes; flash: 1,018,985 bytes.
No remote CI run or hardware installation was performed.


## Daily plans — prepared after hardware disconnect

See [daily plan contract](scheduling.md). New code is NOT installed.
The user requested automatic continuation after power loss for scheduled devices;
boot now temporarily inhibits in RAM and restores only previously enabled plans
once time/storage/drivers/interlocks permit. Explicit Pause persists.

Added production-host, fresh-process persistence and browser acceptance tests
for multiple light windows, validated pulse events, durable high-water marks,
manual-stop persistence, clock loss, write failure and retained UI drafts.
This supersedes the old software-only assertion that no automation is supported;
manual requests still do not resume. Native PWM fan policy UI remains separate.
No physical outputs have been tested or switched for these offline checks.


### Configurable watering recovery and durable planned-run evidence

Pulse plans can skip or catch up the latest missed occurrence within 5/15/30/60
minutes. The old no-catch-up-only checkpoint is superseded. A version-2 journal
records the last planned event's actual software command phases; a reserved or
started event found on reboot is explicitly uncertain and is never rerun.
Completion is recorded only after software cutoff observation and a successful
NVS write; water delivery remains unmeasured. Creation baselines exclude events
from before the plan existed. Extra process-restart/fault-injection and browser
tests cover these contracts. Installation and exact binary/commit are recorded
in the subsequent first-start entry and internal software-validation record.


## OTA acceptance — 2026-11-13

Installed source `8f90329`, version `founder-dev.20261113.1`, target
`grova_founder_s3`, via ArduinoOTA/espota to `192.168.1.115` (UDP 3232,
TCP callback). Upload reached 100% and succeeded; no USB flash fallback.
Application SHA-256: `fa59ce4c6db9cfb4def1844f3aebbb07aa05e13302ca464978cd46960126614e`.

Overview now shows plan details and the next regular event only for assigned
devices with enabled plans. Planned pulse history is hidden for manual devices;
disabled ports disappear. Firmware/build and live OTA readiness are in Settings.

After reboot the same board reported the new version, healthy, WLAN connected,
OTA ready and valid RV-3032 time used at boot. Equipment revision 2, empty device
list, disabled native fan ports and persistent Pause matched the pre-OTA snapshot;
all five output setpoints remained zero. Populated plan persistence was covered
by host/browser tests, not by writing test assignments to the live board.

Founder host/fault-injection tests, 25 lifecycle and 17 Wi-Fi scenarios, JavaScript
syntax, both browser suites/mobile layouts and S3 build passed. Read-only browser
check of the actual LAN page passed without JS errors; writes were blocked.
Physical loads, sensor acceptance, SSD1317/encoder and power-path/recovery remain
open. This OTA acceptance supersedes older not-installed statements above.


## Independent fan operation — 2026-11-13

Every assigned PWM or 0–10 V fan independently selects `manual` or `automatic`;
there are no fixed intake/exhaust/circulation roles. A switched 5/12 V fan offers
the same mode choice but only on/off windows, never a fake speed percentage.

Manual operation offers a visible 0–100% slider on speed-capable ports or an
optional daily plan with up to eight windows and individual 1–100% demand.
Outside windows the fan is off; windows can cross midnight. One fan can provide
periodic circulation while another is reserved for future climate regulation.
Mode and plan are saved in the existing revisioned equipment configuration.
Old assignments without these fields migrate to manual without an active plan.
A disabled native port clears its plan when saved from the UI.

Automatic mode is a stored selection for future sensor rules. It currently
commands OFF and shows "not configured"; no inherited climate/interval policy
is silently enabled. The old policy editor and Founder policy commands are
retired. Future rules must use the same per-device demand/coordinator boundary.
The PWM driver still owns ramps, limits and latched tacho protection; periodic
demand updates do not acknowledge/reset faults and do not write NVS.

Native PWM daily plans join the existing explicit operation intent and valid-time
restart gates. Pause persists, loss of valid time stops scheduled demand, and
manual one-off demands are volatile and never replayed after a cold restart.
Direct manual commands cannot override an active plan or pending automation;
a stop request for such a fan persistently pauses automatic operation.

Host integration covers percent windows, midnight, fresh-process restart,
clock loss, Pause, invalid/overlapping modes/plans and failed configuration writes.
`check_fan_ui.cjs` covers both native connectors, independent roles, save/reload,
sliders, pending automatic mode, 0–10 V, switch limitations, removal and mobile
layout. Browser tests use fixtures; no physical fan or output was activated.


## Simple automation supersedes pending fan automation

See [simple automation](automation.md) for the current device-based
manual/time/sensor contract, exact-source rules, target and optional warning
limits, priorities, fallback, fan roles, intervals and bounded sensor watering.
Earlier statements that Founder sensor automation is not implemented are historical.
Installation is recorded separately after OTA verification.


Rule diagnostics / central warnings are covered by the additive evaluator/API tests
and tests/controller/check_diagnostics_ui.cjs. See automation.md.
No new output mode or authorization workflow; installed source recorded separately.


RAM event history: see event-log.md. Pure ring tests, no-NVS/output-side-effect
API checks and check_events_ui.cjs cover bounded history and JSON download.
Existing five browser workflows remain unchanged. Installation is recorded separately.


RAM plot and equipment/rule backup: see history-backup.md. Additional pure
history, production dry-validation/paused-restore/fresh-process tests and browser
check_history_ui.cjs / check_backup_ui.cjs cover these paths. No per-sample flash
writes; real board restoration is not part of read-only acceptance.

## Founder .310 roadmap checkpoint

The 7 December offline checkpoint built Core V1, Founder S3 bring-up and the
Founder S3 application. The full Founder controller host suite, 25 lifecycle
and 17 Wi-Fi scenarios, all twelve Chromium suites, the portable profile catalog
and the embedded JavaScript check passed. Python discovery ran 241 tests on the final tooling checkpoint with
one Windows symlink skip. The loopback MQTT ACL test used an isolated broker.
Board 2 continued its separate .279 workload.

| Verified local artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Founder .310 application | 1,561,152 | `8733f5ca2cc4edd651f3c2043201ffa76a9ce60e4618b7803b9e44e725c2ae36` |
| First-flash image | 1,626,688 | `d4521b76a685f801b9c08174899a8147d041ef255c72a68c45cdc89a3559b75a` |

The application embeds `founder-dev.20261207.310` and ELF fingerprint
`1b147f06336e297c73888391f1a95f218b4691d0048fb969946eff04271b0420`.
The standalone image check and package manifest verification both passed.

## Founder .312 dashboard status transport

The complete Founder host runner exercised both status aliases, a browser list
with deflate between other tokens, mixed case, whitespace, unsupported offers,
weighted offers and encoder fallback. All twelve mocked Chromium suites passed.
A loopback HTTP server served the production page and compressed a 9,556-byte
status fixture to 2,444 bytes. Chromium and WebKit each advertised an unweighted
deflate token, requested the compression query and rendered the decoded board
identity. The Founder S3 application built and passed standalone image checks
(1,569,360 bytes, SHA-256
`693485be0e457ddfa10a2121a87383722a01f3c3d526130c6faa91c1510fb614`).
The detached Board 2 transport experiment uses the preceding dashboard build.

## Founder .314 qualification on 8 December 2026

At source commit `4eee262`, all three PlatformIO environments built. The Founder
host runner, 25 V1 lifecycle scenarios, 17 Wi-Fi setup scenarios and all twelve
Chromium suites passed. Chromium used the blank fixture freshly generated by the
.314 host runner. Python discovery completed 245 tests with one Windows symlink
skip, including the isolated MQTT broker check. The targeted tests also covered
acknowledgement, conflicting evidence and expiry for sensor reference suggestions.

| Verified image | Bytes | SHA-256 |
| --- | ---: | --- |
| Founder application | 1,575,216 | `2f13a8b4e852179b362c044d86a9d2ffcff8bb3aa5f7a835e9814a71a81e3e82` |
| First-flash image | 1,640,752 | `51418d6e0aa40e414c2e69fe70b3266cb2fbe330dfc584a4a76451e66d5c79af` |

The application identifies as `founder-dev.20261208.314` with ELF fingerprint
`9bc96ee8fad09fd48fd619b41a1068cb52ecceaeb60171639c696357959f3620`.
The independently verified package is in the local bench cache at
`.cache/first-flash-314`. Board 2 was recording on .310 during these checks.

## Founder .317 qualification on 8 December 2026

The Founder application, Founder bring-up and V1 targets built. The Founder
host suite generated a fresh blank status fixture for all twelve Chromium suites,
which passed. The V1 host runner passed 25 lifecycle and 17 Wi-Fi scenarios.
Python discovery ran 247 tests with one Windows symlink skip. After the
equipment digest comparison change, all nine soak comparison tests passed again.

| Verified image | Bytes | SHA-256 |
| --- | ---: | --- |
| Founder application | 1,577,536 | `da1befd7c377a92c3c68d330c4ea99855247464205777e82d94dbb49ed22a1d9` |
| First-flash image | 1,643,072 | `ca27a4756d10af890c5be15bbabceecd16ad5ae23ee705cdac402bdcacff2df0` |

The application identifies as `founder-dev.20261208.317` with ELF fingerprint
`b1d88548fc26260ef14d33f28341dd1e893fdc1f8a898a397262359b6b9a92ab`.
The independently verified package is in `.cache/first-flash-317/`. Board 2
continues its .310 recording. Before the next run use the newest qualified
application and verify the board identity, accepted OTA slot, Pause, outputs
and all three configuration digests against preflight.

## Prospective Board 1 temperature estimates on 8 December 2026

Offline replay cross-checks every capture of the selected source that both
snapshots share up to the forecast origin. Relative uptime aligns the
captures across counter rollover. Both the value and measured age must
agree, including missing values. The archived SHT4x pair matched at 109
captures and the SCD41 pair at 110. A repeated origin uptime in the later
snapshot is ambiguous and stops the comparison.

Board 1 (.310, boot `a00ed3fb7a3bfa4c`) produced the following five-minute
estimates before the target measurements were available. Each summary was read
with its selected physical series history. A second identified history read
after the horizon provided the measurement. The time offset accounts for the
reported age of the physical reading. Differences are estimate minus measurement.

| Physical source | Origin uptime (ms) | Origin (C) | Estimate (C) | Later measurement (C) | Difference (C) | Measurement offset (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| SHT4x@ch2/0x44 | 41,525,681 | 22.143 | 22.1416 | 22.169 | -0.0274 | -95 |
| SCD41@ch3/0x62 | 41,555,681 | 22.343 | 22.3498 | 22.402 | -0.0522 | -1,947 |

Holding the initial reading constant would have given differences of -0.026 C
and -0.059 C respectively. These two nearby windows validate the physical
comparison path under stable room conditions. They do not establish a general
accuracy bound or superiority over persistence.

To repeat, save a five-minute `/api/v1/history/summary` and a live history for
the same source and signal from the same board in the same 30-second capture
interval. Request `identity=1&sample_ages=1` on both history reads. After five
minutes save the later history. On .319 and newer also request `identity=1` on the summary and pass `--require-summary-identity` to require all three files to identify the same board and boot. For the .310 evidence run `python tools/check_temperature_estimate.py
summary.json original.json later.json`. The tool requires the same board,
boot, series and matching origin reading, handles uptime wrap and accepts a
physical reading within five seconds of the target. Local evidence is in
`.cache/board1-ins007/`.

For a summary with sample counts, replay checks the five-minute fit window
against the original history. Both Board 1 summaries had ten temperature
values in that window. Missing values, an interval over 45 seconds or an
inconsistent count prevent scoring. Older summary inputs without coverage
fields report `verified_fit_samples: null`.

For repeated observations from one Core and temperature source, append
`--also SUMMARY ORIGINAL LATER` for each additional forecast. Each triple
undergoes the same identity and physical sample checks. Within one boot the
forecast horizons must be disjoint, accounting for uptime rollover and any
measurement taken after the nominal endpoint. The report retains each
comparison and gives the signed mean error and mean absolute error in °C
for the forecast and for holding the origin reading constant. The two Board 1
observations above came from different sources and are evaluated separately.

### Retrospective replay of the archived Board 1 temperatures

On 10 December, the host replayed the 120 recorded values and uptime ticks
in each origin snapshot through the .340 production `founderHistory::Recorder`.
At each tick it called `summarize(series, ShortEstimateMs)` and
`temperatureEstimate` before feeding in the next reading. For each source,
six consecutive blocks of 20 captures defined the test windows. Capture 10
in each block was the forecast origin and capture 20 contained the target
measurement. All twelve forecasts were available. The existing physical-time
comparison used the recorded sample age and its five-second tolerance.

| Source | Measured range (°C) | Horizons | Forecast bias / mean absolute error (°C) | Persistence bias / mean absolute error (°C) | Target measurement offset (ms) |
| --- | --- | ---: | --- | --- | --- |
| SHT4x@ch2/0x44 | 22.121–22.172 | 6 | +0.00166 / 0.01084 | −0.00133 / 0.01200 | −2,111 to −66 |
| SCD41@ch3/0x62 | 22.335–22.402 | 6 | −0.00232 / 0.01842 | −0.00433 / 0.01767 | −4,232 to −1,396 |

The sensors observed nearly the same hour on boot `a00ed3fb7a3bfa4c`.
The replay uses exported temperature values rounded to three decimals.
At the last tick the reconstructed estimates differed from the recorded
on-board summaries by +0.00068 °C (SHT4x) and −0.00020 °C (SCD41).
The forecast had lower mean absolute error on SHT4x and higher mean
absolute error on SCD41 in this stable room. Performance under larger
temperature changes and across more installations remains open.

| Replay input | SHA-256 |
| --- | --- |
| `forecast-history.json` | `b01cf7bad232f30aa10b2886798b0197512cf2e16678173d900584282c945144` |
| `scd-origin.json` | `cf4814c9451048fb27fa84c7356add3157d4b92e3859a193de30e3a3f97c9ee9` |

## Founder .318 qualification on 8 December 2026

Commit `efe6763` passed all three PlatformIO builds, Founder host checks, the
25 V1 lifecycle scenarios and 17 Wi-Fi scenarios. All twelve Chromium suites
passed with the freshly generated .318 blank fixture. Python discovery ran
259 tests with one Windows symlink skip. The chart regression verified the
one-minute window across uptime wrap, with three visible five-point medians
of 23, 24 and 24 C and the matching point-inspection value.

| Verified image | Bytes | SHA-256 |
| --- | ---: | --- |
| Founder application | 1,577,824 | `d13efcfccafde4ef00dfb36fde95b00482e9447fe7b22b573a845573478c0761` |
| First-flash image | 1,643,360 | `0ca2141e52921c51fee27b57a2473334b28a10814a7f1195fd2f448269b301bb` |

The application identifies as `founder-dev.20261208.318`, ELF
`fe63758bd01da08711bf4dd4dd96051782c8a3120ea4b6b8b90cd2be14c4604e`.
The verified package is in `.cache/first-flash-318/`. Use the standalone
`firmware.bin` for OTA. Board 2 is still recording the .310 comparison.

## Founder .319 qualification on 8 December 2026

Firmware source commit `2f5e96b` passed all three PlatformIO builds, Founder
host checks, 25 V1 lifecycle and 17 Wi-Fi scenarios. All twelve Chromium suites
passed with the .319 blank fixture. Python discovery ran 263 tests with one
Windows symlink skip. The production route returned identity only when requested.
The forecast comparison rejected unknown or mismatched origins in strict mode.

| Verified image | Bytes | SHA-256 |
| --- | ---: | --- |
| Founder application | 1,578,224 | `635ebe0f8307d9b2e0f4611a4869e1c4bd6ca7ede6bbe32b260f53e279fd29e5` |
| First-flash image | 1,643,760 | `533c919048ec2c4a9da94c15cf347c162c8df69c06757b2ff04cd7e9660f6520` |

The verified package is in `.cache/first-flash-319/`. The OTA application is
`firmware.bin` with ELF fingerprint
`eb489e62453271cc684cfca3f974141ede6090384164b6a5456992e4301638fe`.
Board 2 continues its detached .310 measurement.
