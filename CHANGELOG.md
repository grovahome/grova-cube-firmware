# Changelog

Notable firmware and repository changes. Development checkpoints are not production
releases; installed versions and physical acceptance are tracked in
[software validation](docs/software-validation.md).

## Unreleased

- Founder .596 · Read Soil identity and calibration from the module,
  show Climate memory diagnostics, and offer guided dry and wet
  reference capture from either Soil card. The original profile stays
  intact. [Calibration and storage](docs/soil-calibration.md)

- Founder .595 · Show readings and controls on separate sensor cards.
  Review a replacement at the same port from the detection banner and
  choose the overview source for each reading in this browser. Show
  four uncalibrated Soil capacitances on isolated ports and reserve the
  paired EEPROM addresses during profile detection and sampling.
  [Software checks and pending hardware work](docs/software-validation.md#founder-595-sensors)

- Founder .594 · Require fresh status before starting an output or
  releasing Pause in the dashboard. Reject incomplete rule identifiers
  and failed I²C port selections. Reduce repeated writes for stable
  0–10 V demand, unnecessary BH1750 port selections and browser work
  when matching monitor samples. [Validation notes](docs/software-validation.md#founder-594-maintenance)
- Founder .593 · Group I²C scan results by port and address. Explain
  missing replacement candidates. Combine the [system backup](docs/system-backup.md)
  and guided recovery in one view. Add a simple interface, rule checks,
  [undo and post-update checks](docs/configuration-review.md). Record a
  [24-hour log](docs/system-monitor.md) in PSRAM even when the dashboard
  is closed. [Validation notes](docs/software-validation.md#founder-593-configuration-and-monitoring)
- Founder .592 · Store one compressed dashboard in flash. Guide
  [sensor replacement](docs/sensor-replacement.md) in Pause, back up the
  [personal library](docs/sensor-library.md) and review up to 24 hours of
  [system history](docs/system-monitor.md). CI checks firmware size,
  dashboard delivery, simulated load and existing profiles.
  [Validation notes](docs/software-validation.md#founder-592-dashboard-and-sensors)
- Founder .591 · The [local system monitor](docs/system-monitor.md) shows
  estimated load on both cores, chip temperature, memory use, firmware slot
  capacity and response times. Browser notices flag low memory and sustained
  load. [Validation notes](docs/software-validation.md#founder-591-system-monitor)

- Founder .590 · Find and share local [sensor templates](docs/sensor-library.md),
  [set up by goal and simulate a day](docs/goal-setup.md), and track
  [tank consumption and daily climate](docs/daily-report.md).
  [Automation blocks](docs/rule-blocks.md) support separate then, else
  and missing-sensor actions. Equipment containing branches requires
  schema 10. Keep a compatible backup before switching to older firmware.
  [Validation notes](docs/software-validation.md#founder-590-local-setup-and-automation)

- Founder .589 · [Back up all custom I²C profiles in one file](docs/sensor-profiles.md#alle-sensorprofile-sichern-und-wieder-einrichten).
  Review ports and test each sensor before restoring it. Continue to the
  next scanned sensor after saving. Preserve calibration and allow safe
  profile startup during an unrelated probe timeout. Filtered layout
  edits respect hidden cards. History follows source and timezone changes.
  [Validation notes](docs/software-validation.md#founder-589-sensor-profile-backups)

- Founder .588 · [Find and reuse installed I²C profiles](docs/sensor-profiles.md).
  Change the suggested chip while keeping the scanned port and address.
  Unrelated readings survive profile changes. An unreadable table blocks
  release and the warning opens recovery. Update checks now compare saved
  profiles. History tabs share target ranges and light references while
  protecting unfinished edits.
  [Validation notes](docs/software-validation.md#founder-588-sensor-and-history-reliability)

- Founder .587 · [Install I²C profiles directly on the Core](docs/sensor-profiles.md).
  Scan the eight ports, test a reading and save up to four additional sensors.
  Choose BH1750, TMP102 or MCP9808, import a `.grovasensor` file or define a
  one- or two-byte register. The profile follows the port across restarts.
  [Validation notes](docs/software-validation.md#founder-587-runtime-sensor-profiles)

- Founder .586 · Open **Sensors → Add your own sensor** to find a
  connected chip or prepare a [driver draft](docs/sensor-driver-kit.md)
  for a new I²C sensor. Try an example, check the address, choose a
  measurement and review the file before downloading it locally.
  [Validation notes](docs/software-validation.md#founder-586-custom-sensor-wizard)

- Founder .585 · Find live readings by name, model, address, port or
  quantity. Undo pinning directly after setup. The dashboard detects
  changes saved by another tab. Tank calibration points to the fields
  to correct. For a new single-value I²C chip, try
  [the guided driver setup](docs/sensor-driver-kit.md) with
  `python tools/new_sensor.py --wizard`.
  [Validation notes](docs/software-validation.md#founder-585-reading-selection-and-local-layouts)

- Founder .584 · Set up several sensors together. Choose a local dashboard
  for room climate, lighting or a water tank. Sensor cards give recovery
  guidance and group advanced tools. Build the card editor on demand.
  [Try three simulated sensors](docs/sensor-commissioning.md) or see the
  [validation notes](docs/software-validation.md#founder-584-multi-sensor-setup).
- Founder .583 · Search connected sensors by name and port. Show one card
  when an automatic and a pinned reading have the same source and quantity.
  Transfer local distance settings with review. Try a tank example and a
  missing distance sample in the offline demo. Browse supported signals,
  units, addresses and limits with `python tools/new_sensor.py --list`.
  [Validation notes](docs/software-validation.md#founder-583-sensor-settings-and-overview).
- Founder .582 · Jump from a driver search result to a connected sensor.
  Keep two-digit I²C addresses throughout setup. Expire readings between
  polls and add optional low-level warnings and volume estimates to the
  local distance monitor. Try the SHT4x and VL53L0X together in the
  [offline demo](tests/README.md#dashboard-assembly-and-history-load).
  Check new driver proposals with `tools/new_sensor.py --check`.
  [Validation notes](docs/software-validation.md#founder-582-live-sensor-selection).
- Founder .581 · Show a suggested next step for detected sensors, pin
  multiple readings together and search accessible settings. Keep focus
  and trends on live cards. Add a [driver kit](docs/sensor-driver-kit.md)
  and a [repeatable recovery scenario](docs/virtual-core.md). Reduce
  sensor RAM use and run independent CI jobs concurrently. See the
  [capacity measurements](docs/software-validation.md#founder-581-sensor-setup-and-capacity).
- Founder .580 · Preserve sensor wizard drafts and verify Pause with a fresh
  readback. Require an explicit choice before reusing inactive rules. Use
  the Core's per-port schedule preview and prevent retroactive pump starts.
  Restart fan delays after lost readings. Validate sample timing and sensor
  bounds across rule sources. Check Bosch transfers, start both 280 variants
  in stages and retain SHT4x acquisition times. Reuse sensor cards, verify
  recorded history evidence and exercise a temporary add-on sensor. Run the
  paired HTTPS tests with both mbedTLS generations. See the
  [validation notes](docs/software-validation.md#founder-580-control-and-sensor-regressions).
- Founder .579 · [Set up a sensor](docs/i2c-discovery.md#set-up-a-reading)
  from its detection notice or card. Check recent readings, prepare a rule
  or compare a backup source. Calibrate fill height and a local minimum
  distance warning. The dashboard clears incompatible settings when the
  measurement changes, checks VL53L0X limits, avoids expired default
  sources and detects conflicting name edits across tabs. Firmware, browser
  and gateway share seven measurement definitions. The gateway supports
  explicit unit conversions. A [virtual Core](docs/virtual-core.md) and
  browser preview exercise sensor workflows without hardware.

- Founder .578 · Search the installed I²C drivers by chip, measurement
  or address. Use the [eight-port overview](docs/i2c-discovery.md#founder-esp32-s3)
  to open a sensor's readings. Transfer selected names between browsers
  for the same Core. External readings show connection and clock guidance,
  dependent rules, the gateway topic and a sample payload.

- Founder .577 · Name sensors in this browser and see what to check when
  a VL53L0X rejects a measurement. Add [external readings](docs/i2c-discovery.md#add-a-third-party-sensor)
  from a gateway description or by hand. MQTT inputs now accept UV index
  and distance and explain duplicate IDs and full input slots.

- Founder .576 · Detect VL53L0X modules and show [distance in millimetres](docs/i2c-discovery.md#founder-esp32-s3)
  in the dashboard, rules and history. Add an [external sensor](docs/i2c-discovery.md#add-a-third-party-sensor)
  from the Sensors page and pin its MQTT reading to the dashboard.
  New single-value I²C drivers share port selection and retry logic.

- Founder .575 · Show the sensor count, the source port for overlapping
  readings and a shortcut to a sensor that appeared or went missing.
  Distinguish initial detection, waiting for data and a blocked replacement.
  Use one [physical sensor catalogue](docs/architecture.md#adding-a-founder-sensor)
  for scanning, source matching and measurement selection.

- Host tools · Count distinct minutes with readings and print all rows
  of the selected [report](docs/history-reports.md). Save complete HTML
  and JSON files without replacing existing files. Check the phase timeline
  before journal updates and run selected [offline test suites](tests/README.md#offline-checks-and-local-test-commands).

- Founder .574 · Keep dashboard actions and readings visible on short
  screens. Check German and English captions and exercise layouts in
  Chromium, Firefox and WebKit. Detect long gaps in local history, back up
  and restore private journals and [compare cycles and phases](docs/history-reports.md).
  Collect bench issues by board and estimate storage for future runs.
  [Software checks](docs/software-validation.md#founder-574-local-reports-and-dashboard-checks)

- Host tools · [Inspect archived series and gaps](docs/history-backup.md#inspect-a-local-archive),
  export CSV and optionally replace the controller label and omit board
  and boot IDs in [all export formats](docs/history-backup.md#export-a-time-window).
  Temperature references skip invalid capture times. Private cycle journals
  show remaining active time and when the next phase can start.

- Founder .573 · Validate the full target of a device stop before
  looking up its plan. Report unconfirmed Pause writes consistently
  and show the recovery reason in German and English. Separate
  equipment configuration and journals from runtime control. Add
  native sanitizer checks, selectable browser suites and a settings
  comparison against the pinned .572 reference.
  [Software checks](docs/software-validation.md#founder-573-stop-commands-and-pause-diagnostics)

- Founder .572 · Retain a separate restart block if neither Pause record
  can be confirmed after a stop or a rejected release. Stop outputs before
  retrying storage. Invalidate older HTTP releases on fan policy repair.
  Separate bench recording from offline reporting and reject HTTP peaks
  contradicted by the latest measurement.
  [Software checks](docs/software-validation.md#founder-572-pause-recovery-and-bench-checks)

- Founder .571 · Preserve Arduino String length when growing large
  responses. Yield to the control loop when sending history to slow
  clients. Serialize dashboard history reads and retry a busy GET once.
  Validate bench recordings consistently and retain all HTTP route
  counters, including PID preview and sensor descriptors.
  [Software checks](docs/software-validation.md#founder-571-history-delivery-and-bench-records)

- Founder .570 · Split dashboard sources while preserving both HTTP
  representations. Separate command admission and dispatch. Centralize
  decoding for all five Run formats and Pause. Reduce the live history
  reservation for typical samples and test delayed stop requests.
  Check [profile boundaries](docs/founder-production.md) at build time
  and reject applications containing the lab device key before staging.
  [Software checks](docs/software-validation.md#founder-570-dashboard-and-command-processing)

- Founder .569 · Stop fan PWM before writing interrupted runs and persist
  Pause after a shared equipment journal fault. Validate LTR390 reads and
  recover from a lost UV mode. Confirm the submitted equipment state in
  the dashboard, discard stale fan settings and renew old time previews.
  Retry a blocked TLS shutdown within the dashboard send deadline.
  Roll back failed package replacements, use the same identity checks
  for soak capture and replay, and separate sensor and bus outages.
  [Software checks](docs/software-validation.md#founder-569-control-and-recovery)

- Founder .568 · Defer paired HTTPS allocations until the first byte and
  report session, handshake and stack measurements to administrators.
  Add a [two-session memory check](docs/founder-https.md#measure-two-concurrent-sessions),
  [bench worksheets and plan validation](docs/founder-bench-qualification.md#leeres-archiv-anlegen)
  and an [offline OTA rollback comparison](docs/founder-rollback.md).
  Keep ArduinoJson views alive while iterating and remove a narrowing
  conversion in the native device tests.

- Founder .567 · Require [board-specific HTTPS](docs/founder-https.md)
  for paired lab builds, including setup and station handover. The
  application and ELF contain a private key. Keep both out of distribution.
  The regular Founder LAN policy remains unchanged.
- Founder qualification · [Verify three signed release files](docs/founder-signing.md#qualify-one-release-offline)
  against an approved manifest and compare a USB security report with
  the running application. [Review nine bench observations](docs/founder-bench-qualification.md#gemeinsame-prüfung-der-werkbankdaten)
  as one archive. Physical acceptance remains open.

- Founder .566 · Add an [isolated access profile](docs/founder-access.md#paired-lab-profile)
  with USB pairing, three dashboard roles, revocation, offline recovery
  and signed MQTT commands over TLS. HTTP Basic requires an isolated
  network. The regular development profile keeps its LAN access.
- Founder qualification · Rehearse [publisher replacement](docs/founder-signing.md)
  with disposable keys, verify archived reset measurements and check the
  long-run prerequisites. The [acceptance list](docs/founder-acceptance.md)
  tracks every outstanding observation. No board was updated.

- Founder fan checks · Verify a paused fan test, measure PWM cutoff after
  tachometer feedback loss and match the trace to the original status files.
  The tools read local captures only. Firmware remains at .565.

- Founder .565 · Keep fan stall protection active after 49.7 days of
  continuous demand. Show paused output tests and latched stalls on each
  fan. Record the initial RV-3032 time separately from later recovery and
  compare saved readings with an independent interval offline.

- Founder bench tools · Check the time from an observed sensor loss to a
  fresh sample and compare an interrupted OTA transfer and recovery against
  one backup. CI checks the proposed command permissions for future devices.
  Founder access and firmware stay unchanged.

- Founder .564 · Each fault that wakes Screen Off or GROVA Saver gets
  its own minute. A brief second fault no longer prolongs the first warning.

- Founder .563 · A new active controller fault wakes a blank or sleeping
  OLED for up to one minute. Encoder confirmations expire after one minute
  and reject intervening operation or configuration changes. An expired
  service test requires a new level selection before it can run again.

- Founder .562 · Overview puts the next action and device states just below
  live readings. Details keeps memory and past log entries separate from
  active warnings. Rule descriptions lead with what each rule requests
  or warns about, followed by the source and control parameters.

- Founder .561 · Overview explains missing dew point inputs and links
  to the affected sensor. Setup identifies occupied supplies and offers
  a return to Overview after a confirmed paused save. Devices distinguish
  the deciding rule, requested output, applied command and fan speed.
  The resume dialog lists saved rules and schedules.

- Founder .560 · A fresh, unconfigured Core offers setup or a readings-only
  view on Overview. The device wizard starts with the device and filters
  free ports by the selected supply and control type. New lights require
  an explicit mode. A successful wizard save requires matching paused
  status from the Core. Device details link to recorded output history.

- Founder .559 · History now opens with the chart. Switching between an
  hour, a day, a week and 30 days keeps the selected source. The chart
  shows coverage, gaps and timestamped values. Comparisons with different
  units and recorded output samples use separate tracks. Events, tables,
  CSV and analysis open on demand. Retention moved to Settings.

- Founder .558 · The local dashboard groups warnings by device in a
  collapsible bar. Protection messages remain visible. After a connection
  loss the dashboard waits for a fresh status before displaying a count.

- Founder .556 · LED-001. Added a manual 12 V PWM LED profile with
  immediate cancellation and a bilingual brightness control. Both
  candidate ports remain disabled pending electrical and thermal checks.
- TEST-004. The offline OFF trace analyzer can flag gaps long enough
  to hide a specified pulse, including timestamp uncertainty.

- Founder .555 · UI-004. Named sensor cards show the actual leaf, air,
  dew point and pressure inputs alongside the current signal values.

- Founder .554 · CFG-001. The controller rejects a version 8 sensor
  record that lost all named air references and stays paused.

- Founder .553 · MQTT-005, UI-004, CFG-002. MQTT assignments show the
  rules and climate inputs affected by removal or replacement. The browser
  and offline plan flag the one-second time resolution for climate calculations.

- CFG-002. The offline restore planner blocks a replacement that keeps a
  virtual sensor ID but drops a quantity required by a saved rule.

- Founder .552 · CFG-002, UI-011. Equipment backup checks identify a
  missing virtual sensor or an unavailable quantity in German and English.
  The browser also recognizes both source ID formats from older Cores.

- Founder .551 · UI-004. Physical readings now list the automatic outputs
  and rule numbers that depend on them through named sensors. The list
  also includes directly assigned equipment and disconnected probes.

- Founder .550 · CFG-002. The browser downloads compact equipment and
  sensor backups and can reopen larger, indented files. It checks the full
  restore request against the controller's 16 KiB limit.

- Founder .549 · VS-003. Leaf VPD can use the exact vapor pressure from
  another named sensor. The editor, controller and offline backup checks
  enforce a shared three-level limit across dew point and leaf VPD links.

- Founder .548 · VS-003, VS-008. Reuse both named vapor pressures for
  drying potential. Leaf VPD, dew point margin and drying potential
  preserve the full sampling interval of their inputs.

- Founder .547 · PROF-002, VS-008. Portable profiles can select all
  14 named climate quantities. The change preview shows the target unit
  from the selected source and signal.

- Founder .546 · VS-003, VS-007. Reject a dew point margin when the three
  inputs span more than two seconds. History recipes now accept humidity
  differences in `pp` and both drying potential signals in `g/kg`.

- VS-008. Generate Home Assistant discovery entries for all 14 named
  climate quantities with `--virtual-signal`. Existing `--vpd` selections
  and default entities stay unchanged.

- Founder .545 · TEST-003. Discard status responses requested before
  a lost command acknowledgement. Keep the dashboard offline until
  a fresh status arrives. No automatic command retry.

- AI-003. Verify in the host application that running the temperature
  comparison during ordinary fan operation leaves the driver, settings
  and stale-input fallback unchanged. Predictive control stays disabled.

- Founder .544 · VS-003. Disable dew point choices that would create a
  cycle or a fourth named level, including through existing consumers.
  Reject an invalid chain in the browser before sending a restore.

- VS-008. Optionally expose named air and leaf VPD measurements through
  Home Assistant discovery. Select the exact source and quantity. The
  template reads the controller value and clears missing or stale samples.
  The new MQTT read permission is opt-in per controller.

- Founder .543 · SENS-003. Remember the first SHT4x or SCD4x serial at
  each connector and address. After a detected change, hold readings
  until local confirmation in Pause and a fresh sample. Keep display
  offsets tied to their original serial.

- Founder .542 · OTA-001. On a failed first boot, request one SDK
  rollback if the previous application, update and saved Pause can be
  verified. Show the result in the System panel. Require manual release
  after return. Both applications need compatible recovery support.

- Record the [13 Founder architecture decisions](docs/founder-decisions.md)
  approved on 18 December 2026. The roadmap retains the implementation
  and validation milestones for all 117 items.

- API-004. Resume the one-minute event delivery interval after a
  successful retry. Keep the longer delay for failed attempts.

- HIST-004. Reject conflicting capture uptimes at the same wall-clock
  second across separate identified imports from one boot, even when
  each pull selects a different series.

- TEST-004 and SENS-001. Validate the selected quantity and reported
  units against physical sensor capabilities during recovery comparison.
  Optionally match saved SHT4x and SCD41 serials and replacement counts
  to the selected readings.

- UI-007, UI-012 and TEST-003. Exercise touch navigation, keyboard focus
  and a selected gap while a full mobile history window advances.

- SEC-001. Document Founder access by interface and check the matrix
  against HTTP registrations. Keep individual roles disabled.

- HUB-006. Add a local pilot worksheet and `review-share` to check
  the proposed cycle summary against the private journal before sharing.

- OTA-001 and SEC-004. Check the complete transfer size for a signed
  receiver when comparing offline handoff and rejected boot records.

- Founder .541, SENS-001 and TEST-004. Keep expired physical readings
  unavailable across a full millisecond timer cycle. Reject backwards
  sample times in saved sensor recovery evidence.

- Founder .540, OTA-001 and SEC-004. Reject an incompatible chip ID,
  inconsistent segment count or entry point outside the loaded code
  before restoring the OTA header. Compare the full header on reinstall.

- Founder .539, OTA-001. Release the 16-byte image header with the
  sector buffer after an aborted update. Both Founder receivers use
  the same buffered header through the final progress callback.

- Founder .538, SEC-004 and OTA-001. Add an optional signed OTA build,
  verify the staged application against a pinned publisher before
  header restoration and check key continuity in offline receipts.
  Keep the developer build and USB recovery available.

- Founder .537, AI-003. Keep ordinary fan demand during a pending
  temperature limit in the forecast comparison. Test feedback and
  fallback with a simulated thermal load. Live fan control is unchanged.

- OTA-001. Test a rejected candidate between two runs of the previous
  application on the host. Check stored settings, Pause and journal retention.

- OTA-001. Optionally compare a saved failed boot and its candidate
  binary alongside the original and recovered applications. Keep the
  SDK state, application decision and return to the original slot distinct.

- Founder .536, OTA-001. Keep the previous application slot available
  for recovery by blocking new OTA transfers while boot acceptance is
  pending or has failed. Station networking remains available.

- Founder .535, OTA-001. Preserve the connection failure and zero-byte
  progress when ArduinoOTA closes an unwritten update. The observer
  receives one failure and the diagnostic counter still counts both callbacks.

- CORE-003 and TEST-004. Record all seven [Founder output checks](docs/board-bringup.md#founder-funktionstest-je-ausgang)
  as passed, including the 5 V pump and both analog returns to off.
  Timing, calibration and protection checks remain separate.

- Founder .534, UI-011. Set the page language, refresh the fan selector
  and translate the pump ledger confirmation and command outcomes. Keep
  the controller's own rejection details available on request. The browser
  suite checks both languages and placeholders across eleven catalogs.

- Founder .533, AUTO-011, AUTO-012 and UI-011. Validate replay frames
  against the draft, selected policy and condition. Translate simulation
  results and open diagnostics without making another request.

- Founder .532, CORE-003, AUTO-002 and UI-011. Preserve second-resolution
  pump cooldowns in the minutes editor. Translate source policies, curves,
  rule priorities and nested conditions without resubmitting a simulation.

- Founder .531, CFG-001 and UI-011. Reject obsolete assignment drafts and
  verify saved Pause before submitting the configuration. Translate the
  editor, protection information and wizard review in place.

- Founder .530, AUTO-005, CORE-003 and UI-011. Preserve imported watering
  catch-up times outside the presets. Reject sub-millisecond rounding and
  translate daily windows, intervals and validation messages.

- Founder .529, PROF-002 and UI-011. Cross-check profile candidates and
  changes against the selected file, bindings and local devices. Translate
  the library, role choices, import review and recovery messages.

- Founder .528, PROF-005 and UI-011. Check the reported phase, elapsed time
  and transition limits before proposing a change. Translate the phase
  plan, timer and confirmations.

- Founder .527, CFG-002, MQTT-005 and UI-011. Translate single-setting
  restores, display setup and MQTT controls. Reject malformed live input
  lists before backing up or replacing external measurements.

- Founder .526, VS-002 and UI-011. Translate the virtual climate sensor
  editor and dependency warnings. Block stale drafts even after a delayed
  reply reports the original controller state.

- Founder .525, SENS-004 and UI-011. Preserve valid saved references
  when a live reading is out of range. Check sensor and offset identity
  and translate comparisons, file review and offset confirmations.

- Founder .524, SENS-006 and UI-011. Cross-check the selected source,
  value and reason before offering to save a source policy. Translate
  results, serial changes and the recent checks without repeating reads.

- Founder .523, CFG-002 and UI-011. Keep a rejected backup blocked
  through failed retries. Translate file previews, storage checks,
  reset consequences and confirmation prompts in place.

- Founder .522, OTA-001. Reject contradictory progress and completion
  records in the web monitor. Keep the transfer result separate from
  confirmation of the next boot.

- Founder .521, UI-011 and INS-008. Translate history retention and
  consumption settings. Check the estimate and threshold against the
  reported rate and duration before saving or resuming a meter.

- Founder .520, UI-011 and INS-003. Translate the history expression,
  climate score and PID tools. Verify contributions and totals before
  showing a score and reject inconsistent sample sequences.

- Founder .519, UI-011. Translate sensor cards, the port diagram, clock
  confirmations and primary settings without clearing a selected backup.

- Founder .518, UI-011. Translate device cards and manual controls.
  Keep slider drafts and clear stale device status on disconnection.

- Founder .517, OTA-001 and SEC-004. Reject invalid staged S3 load
  ranges, duplicate flash pages and damaged alignment before finalization.

- Founder .516, INS-004 and INS-009. Check the evidence behind a sensor
  reference suggestion and distinguish small deviations from their
  thresholds in both browser languages.

- Founder .515, UI-011. Translate overview cards and dashboard layout
  controls while keeping the selected sensors and pending profile draft.

- AI-001. Replay the controller's weekly reference offline and compare
  it with the previous day on the same measured intervals.

- Founder .514, OTA-001 and SEC-004. Check the exact application length
  and compare all visible staged bytes with the running slot before
  allowing a same-version reinstall.

- Founder .513, UI-011. Choose German or English under System for
  navigation, onboarding, safety, history, diagnostics and the OLED
  guide. Existing section preferences remain active until changed.

- Founder .512, UI-011. The diagnostic language switch now covers
  system readings, the OTA hostname, fan recovery and output tests.
  Changing language preserves drafts and the diagnostic export.

- Founder .511, OTA-001 and SEC-004. Check the running slot before
  boot confirmation. Reject invalid or overlapping application slots
  before receiving an update and recheck the target before activation.

- TEST-004. Index dated physical results in the [bench matrix](docs/board-bringup.md#test-004-bench-matrix-on-18-december-2026).
  Compare three saved status files offline to distinguish sensor loss
  from a fresh observation after recovery.

- Founder .510, CORE-003. Keep the full sensor pump cooldown after a
  forward clock correction, Pause or reassignment. Include the remaining
  monotonic wait in the reported cooldown.

- Founder .509, UI-011. The OTA monitor follows the browser's boot
  language, including progress, errors and the accessible progress label.
  Switching languages keeps the transfer observation open.
- CORE-003 and TEST-004. Withhold the timer comparison when saved digital
  usage contradicts the expiration counters. Keep the electrical verdict separate.
- OTA-001 and SEC-004. Reject offline S3 images with out-of-range loads,
  overlapping instruction and data RAM aliases or duplicate flash pages.

- PERF-003 and TEST-004. The owner accepted the [Board 2 24-hour retry](docs/board-bringup.md#board-2-24-hour-retry-on-15-and-16-december-2026)
  on Founder .327 with two documented status timeouts. The auditor recorded FAIL.
  The [72-hour, 7-day and 30-day runs](docs/MASTER_ROADMAP.md#action-after-development)
  are planned for “Action” after development reaches 100%.

- AI-003 and INS-007. Compare supplied temperature summary statistics with the capture window used for forecast replay.

- Founder .508, UI-011 and CORE-003. Translate cutoff timing and schedule restart blockers with boot diagnostics and clear stale rows.

- Founder .507, INS-008 and OTA-001. Withhold impossible stored meter totals and check progress against its saved baseline.

- PERF-003 and TEST-004. Reject conflicting complete counters across overlapping paused windows on the same boot.

- INS-006 and HUB-006. Require one consistent clock offset across a history event before matching a journal observation.

- SEC-004 and OTA-001. Check alignment bytes before the checksum in Founder application and bootloader files.

- Founder .506, UI-011 and CORE-005. Localize the next scheduled action and suppress malformed or stale previews.

- PERF-003. Check per-port digital starts and the uptime gap between two paused windows in the same boot.

- Founder .505, DIAG-001 and CORE-003. Withhold contradictory usage and timer evidence in System and the diagnostics download.

- OTA-001, SEC-004. Reject malformed version and plan-reader metadata in partial-transfer candidate receipts.

- INS-008. Check exclusive ownership of a digital output before estimating or importing fixed-rate usage.

- INS-008 / CORE-003. Reject cumulative on-time without a recorded start in the boot across estimates, historical windows, paused comparisons and OTA or restore checks.

- UI-011 / CORE-005. Founder .504 translates output status and release review with the event language, marks unverified state as unknown and disables release controls after a Core change.

- CFG-001 / CORE-003. Compare reported usage, timer and pump records across the paused restore preview before creating the next local file.

- HIST-004 / INS-001 / INS-006. Founder .503 verifies units, counts, requested thresholds and duration totals before displaying live history analysis.

- TEST-003 / TEST-005. Align the layout and device wizard history fixtures with the live API and check that the layout suite loads every sample and series.

- UI-011 / INS-001 / INS-004 / INS-006. Founder .502 extends German and English chart labels to live statistics, range analysis, outlier review and light reference readings.

- PERF-003 / TEST-004. Validate the recorded status encoding of each completed comparison, including alternating order, read times and identity byte totals.

- CORE-006 / MQTT-002. Founder .501 validates pulse fields and continuous demand types before reserving an output command ID.

- OTA-001 / CORE-003. Add optional offline --require-idle-since-boot to check all seven postflight usage totals and timer expirations after a restart.

- HIST-004 / UI-008 / SEC-003. Founder .500 validates the live timeline and series before display and checks the requested identity and export scope.

- SEC-004 / OTA-001. Check S3 flash mapping boundaries and offsets within 64 KiB pages in standalone applications and first-flash packages.

- CORE-003 / PERF-003. Reject more timed expirations than digital starts in paused comparisons, including across disjoint windows from one boot.

- OTA-001 / DIAG-001. Reject positive write counts on a CONNECT error in OTA evidence and the Founder .499 System panel.

- CORE-003 / CORE-006. Founder .498 rejects explicit null and empty command IDs before output reservation. Existing Stop and Pause rules are preserved.

- OTA-001 / DIAG-001. Founder .497 flags contradictory OTA failure progress and uncertain slot confirmation in German and English.

- TEST-004 and OTA-001. The off-state trace CLI records the SHA-256 of the bytes it actually grades and can require an independent capture digest.

- OTA-001 and OTA-002. Strict postflight checks use the release selector's numeric version order even without a catalog. A channel switch needs the explicit option. Recovery keeps its own original-image check.

- PERF-003 and TEST-004. Saved workload comparisons check observed configuration fingerprints even without a predeclared digest and report the two forms of evidence separately.

- UI-011 and UI-008. Founder .496 shares the period language with the chart and the event language with its overlay. Output comparisons now show changes between percentages in percentage points.

- UI-007, UI-008 and UI-013. Founder .495 checks aggregate history before displaying or exporting it and withholds inconsistent calendar timestamps in both CSV views.

- SEC-004 and OTA-001. Verify segment load ranges, alignment data and entry point coverage in local application and first-flash bootloader images.

- CORE-003, CORE-006 and MQTT-002. Founder .494 rejects explicit null and zero deadlines before reserving command and pulse IDs. Local calls may still omit an optional deadline.

- AI-003 and INS-007. Adjacent forecast windows must agree on the value, measurement age and wall time of a shared capture.

- OTA-001 and CORE-003. An archived boot change with a known schema 3 pump journal now requires reader evidence from the local binary or an identical recovery image even without a catalog.

- OTA-001 and SEC-004. Match the interrupted sender's application header to the observed silicon independently of the installed image during capture and offline review.

- OTA-001 and CORE-003. The offline verifier can require unchanged output and timer counters in the original boot even when both archived snapshots lack them.

- OTA-001. Reject a receipt-only SDK marker in checked board status and contradictory boot confirmations in a single archived session.

- UI-011. Founder .493 extends the event language preference to the warning panel, including storage recovery and pump blocks. Changing language preserves receipt time and offline state.

- Founder .492 labels inconsistent timer evidence as unverifiable and withholds incomplete per-port breakdowns from diagnostic exports.

- Optionally compare seven usage counters and independent timer totals around OTA exports and within a paused boot.

- Reject observed output activity within a paused workload comparison and optionally require complete counters in both windows.

- Check observed status transport against a fixed encoding in strict offline workload comparisons and report the byte totals for each window.

- Founder .491 binds browser device starts and setpoints to the displayed boot and assignment. HTTP and MQTT reject stale equipment revisions when supplied.

- Recheck local temperature review receipts against their proposal digest, journal identity and UTC decision interval before reuse.

- Founder .490 checks the five-minute temperature comparison against capture time as well as physical measurement spacing. Offline scoring requires one unambiguous origin and target.

- Keep variable-load meter review tolerances independent of the cumulative meter baseline and reject lossy reading conversions.

- Allow OTA selection to require a verified snapshot of both pump journals and the daily budget before application export.

- Founder .489 adds English to history by period, retains the CSV format and clears obsolete rows during loading and connection loss.

- Check archived boot metrics before OTA export and require consistent saved progress across an interrupted transfer in the same paused boot.

- Founder .488 keeps Pause when a scheduled run names an analog port or its timing contradicts the persisted run state.

- Founder .487 shows the pump journal schemas and flags schema 3 recovery requirements in both boot diagnostic languages.

- CORE-006 / CORE-003 / MQTT-002. Founder .486 rejects contradictory
  single-device and raw output commands before reserving a pulse or ID.

- PERF-003 / TEST-004. Offline soak comparisons report the uptime order
  and reject increasing memory low-water marks within one boot.

- OTA-001 / CORE-003 / SEC-004. Founder .485 declares schema 3 pump
  journal support. A loaded extension now requires a compatible OTA
  candidate. The host selector checks the installed receipt before export.

- CORE-003 / OTA-001. Founder .484 reports local pump journal and daily
  budget checksums. Paired OTA receipts can require all three with
  `--require-pump-records`.

- INS-007 / AI-003. Offline scoring recomputes five-minute forecasts
  from timed samples when coverage is present. Use `--require-fit` to
  require that evidence across every input window.

- AI-003. Founder .483 explains unavailable or stopped temperature
  comparisons in the read-only history preview. The browser rejects
  forecasts that resume after rollback or misstate its position.

- UI-011 / OTA-001. Founder .482 adds German and English boot and update
  diagnostics with an independent browser preference. Contradictory phase
  data stays unverified and stale boot information clears on disconnect.

- INS-008. The host usage ledger checks historical counters before
  returning totals and applies the uptime tolerance across the full boot.

- INS-008 / TEST-005. Digital usage windows reject an unavailable ELF,
  conflicting image and slot evidence, or a second ledger binding.
  Existing ledgers acquire a per-boot identity check on import.

- OTA-001 / DIAG-001. Offline update checks retain the reset reason and
  memory minima across saved diagnostics from the same boot and reject
  conflicting boot or image identities.

- CORE-003 / CFG-001. Founder .481 guards scheduled and sensor pulses
  across slot changes on the same switch port. If slot reuse displaces
  a port guard, older firmware will stay paused on the extended journal.

- PERF-003 and TEST-004. Strict workload comparisons require the same
  identity checks in both capture headers.

- OTA-001 and SEC-004. The offline update checker can compare one
  failed partial transfer with the original boot and both local files.

- OTA-001 and SEC-004. OTA receipts retain the verified Founder build
  target and offline checks reject conflicting targets.

- OTA-001 and SEC-004. An upgrade or restart no longer hides an
  invalid application digest in a saved preflight receipt.

- PERF-001, DIAG-001 and OTA-001. Requested OTA diagnostics check
  free heap against its minimum and both memory minima across exports.

- HIST-004. Multi-sensor history pulls reject conflicting capture
  sequences before modifying the local SQLite archive.

- SEC-004. First-flash and OTA manifest parsing rejects non-finite
  numbers anywhere in the document.

- OTA-001. Archived candidate size comparisons require consistent
  partial transfer progress and local image fingerprints.

- OTA-001. Comparing saved receipts now detects missing or decreasing
  failure counts and contradictory transfer details within one boot.

- OTA-001 and SEC-004. Release selection rejects inconsistent startup
  storage counts and unsaved local progress in the installed receipt.

- CORE-003 and TEST-004. The offline pump analyzer leaves a single
  pulse inconclusive if an uncertain level could hide another switch.

- UI-009. Founder .480 brings the Pause and warning banners back into
  view when the current navigation tab is selected again.

- PERF-001, CORE-003 and CFG-002. Founder .479 includes first-use pump
  budget storage in the equipment restore estimate and write checks.

- NET-001, UI-011 and SEC-003. The Wi-Fi wizard supports German and
  English from .477. Founder .478 links the saved result to a specific
  credential trial, including when the network name is reused.

- PERF-003 and TEST-004. Offline comparisons reject contradictory
  firmware or slot evidence within a boot.

- CORE-003 and NET-003. Founder .476 checks the reserved occurrence
  and clock again before a pump start. A schedule can still use its
  configured catch-up window.

- OTA-001, OTA-002 and SEC-004. Founder .475 checks the image trailer
  before a same-version reinstall. The offline handoff checks release
  identity and can verify the original recovery file.

- OTA-001 and CFG-002. Handoff and recovery reports list omitted
  configuration scopes. Compatible builds can require all eleven.

- CFG-002. The restore planner checks every byte of a staged step
  before it exposes the new file.

- DIAG-004, SEC-003 and OTA-001. Founder .474 shows the running
  image, start checks, NVS occupancy at boot and unsaved progress in
  local diagnostics. The support download keeps its previous fields.

- TEST-004 and SEC-004. Pump and analog worksheets check running image
  identity across both snapshots and can verify the standalone binary.

- TEST-004, CORE-003 and OTA-001. The offline off-state checker grades
  saved measurements for an inhibited start or a paused update. It can
  require all seven channels and checks timing and level uncertainty.

- CORE-003 and SENS-001. Founder .473 refuses a pump start based on a
  stale or changed measurement after reservation. The UI identifies
  input and time changes separately.

- CORE-003, NET-003 and MQTT-002. Founder .472 checks the command
  deadline, clock availability and daily charge again after pump
  journal writes. A missed start stays consumed.

- PERF-001, CFG-001 and CFG-002. Founder .470 reports settings capacity
  at boot. Founder .471 checks the live NVS entry count against the
  minimum for a proposed restore. The browser and offline planner flag
  shortfalls before a write.

- OTA-001, SEC-004. Offline handoff can recheck a signed release against
  the installed channel and accepted application. Status checks can
  require saved phase and meter progress. Handoff and recovery compare
  that evidence, disarmed restart and the effective OLED language.

- AI-003. Founder .469 can compare fan demand with a bounded five-minute
  temperature projection in a draft replay. Degraded evidence returns
  the comparison to ordinary control for the rest of the simulation.

- PROF-006. Founder .468 saves resolved zone IDs in equipment schema 9.
  Overview separates saved rule demand from profile drafts. An output
  or switched companion claimed twice prevents the entire assignment.

- UI-011. Founder .467 adds German and English OLED navigation, an
  encoder-only language setting and a bilingual browser guide.

- OTA-001, CFG-002. Founder .466 reports revision and storage checksum
  pairs for saved phases, usage estimates and sensor offsets. A missing
  or changed pair after an update invalidates the comparison.

- AUTO-007. Founder .465 adds a read-only PID replay on live history.
  The preview marks missing measurements and reports ramp and output
  limits. It cannot drive a device.

- VS-006. Founder .464 saves commanded durations and starts for selected
  fixed loads. Flow and energy estimates can trigger a local warning.
  Counting requires a fresh confirmation after restart.

- PROF-005. Founder .463 measures operating time for reviewed phase
  plans. Checkpoints and phase changes require saved Pause. Timing
  remains disarmed after restart until the operator confirms it.

- SEC-004 and HIST-004. The first-flash verifier checks the optional
  history partition. Founder .462 rechecks its layout before mounting.

- HIST-004. Founder .461 can save a selected series once per numbered
  SPIFFS slot over USB in saved Pause. The live recorder continues to
  sample in RAM and never loads historical data into control inputs.

- OTA-001 and SEC-004. Founder .460 verifies the running partition before
  accepting a pending slot. The offline checker distinguishes a confirmed
  update from a normal boot of the original application.

- CFG-002. The restore planner can stage the next reviewed file without
  overwriting an existing one. Founder .459 checks saved Pause, boot,
  both revisions and the prior value for seven individual settings.

- SENS-004. Founder .458 saves serial-bound display offsets for local
  temperature and humidity comparisons. Removing or replacing a sensor
  leaves the new sensor's raw readings unchanged.

- HIST-004, HIST-005, CFG-002. Founder .457 lets the operator limit RAM
  history in Pause. The selected cap survives reboot and can be checked
  with version 9 configuration backups. Samples remain volatile.

- AUTO-006, AUTO-010. Founder .456 checks local groups of manual commands
  before applying them in slot order. An execution failure requests global
  Pause. Saved rules and scheduled assignments retain exclusive control.

- OTA-001. Founder .455 requires a valid readback of a previously pending
  slot after the SDK acknowledges confirmation. Uncertain readback keeps
  Pause and the driver inhibit latched.

- CFG-002. Founder .454 binds dashboard restores to the boot and both
  registry revisions. The ZIP planner checks retained climate inputs before
  recommending replacement of MQTT assignments.

- UI-003. Founder .453 adds live readings, mini trends, the latest logged
  warning, profile previews and zone summaries to the layout editor and
  schema 2 presets. The operation state and active warning remain visible.

- OTA-002. Founder .452 checks the staged release channel and refuses
  same-channel downgrades. A channel switch requires a one-time USB
  selection of the exact target version while paused.

- HIST-004. SQLite imports reject integer measurements that would
  silently round and conflict on replay.

- CORE-003, TEST-004. The pump trace tool can check one isolated
  timer expiry against a supplied lag limit. Electrical pulse width
  still determines the exit code.

- SEC-004, OTA-002. Release selection accepts UTF-8 installed receipts
  with a byte order mark and rejects non-finite numbers before export.

- OTA-001. Healthy OTA checks reject a failed equipment settings flag
  even if the controller's overall settings check passed.

- CI. Browser tests wait for a fresh status response after changing mock data.
  PlatformIO reports the failing suite and avoids duplicate builds when an
  active pull request already tests the same tree.

- OTA-001. The local release selector can check the installed application
  and a configuration ZIP against a single receipt before staging an update.

- PERF-003. The Board 2 auditor can check a fresh, pinned copy of the
  running ten-route workload without issuing a qualification verdict.

- OTA-001. Founder .451 can show written OTA bytes in System through
  a read-only connection opened before the transfer. A full byte count,
  transfer completion and acceptance after reboot are separate checks.

- CFG-002. The optional `--restore-plan` compares a ZIP with a paused
  Founder and identifies the next scope for manual review.

- CFG-002. ZIP previews flag changed virtual sensor inputs even when
  the saved rule and the installed sensor have the same source ID.

- NET-002. The .450 Wi-Fi wizard guides optional IPv4 trials,
  checks the destination name and offers a return to DHCP.

- NET-002. Founder .449 adds an optional static IPv4 trial for
  the connected station in Pause. DHCP remains the default.
  Confirmation requires access through the new station address.

- CFG-003. The .448 System view groups four independent reset
  actions. A new boot clears the selection.

- CFG-003. Founder .447 rejects mixed reset scopes and invalid
  confirmations. The dashboard binds each reset or repair to the
  current boot. Older single-scope API requests remain supported.

- NET-002. The OTA bench checker can verify the expected local name
  against one station IPv4 address before and after all reads.

- NET-002. Founder .446 requires a stable station address throughout
  the two-second Wi-Fi check and renews OTA and mDNS registration
  after a lease change without a disconnect.

- NET-002. Founder .445 checks the optional Core ID on control requests.
  The dashboard pins its control destination until reload. A different
  device at the same address blocks further writes from the page.

- CFG-003. Founder .444 adds a confirmed, local equipment reset in
  Pause. It clears assignments, schedules and rules while retaining
  pump journals, daily reservations and independent settings.

- AUTO-009. Founder .443 reports why an automatic pump request waits
  after a previous occurrence, including clock reversal, cooldown and
  a local minute already consumed.

- OTA-001 and SEC-004. Founder .442 checks the staged application
  descriptor and version before activation. OTA requires the Founder
  marker introduced in .236. USB development remains available.

- SEC-002. Founder .441 limits dashboard and Wi-Fi setup framing to
  the same origin. Top-level navigation and local API access still work.

- OTA-001. Founder .440 saves Pause before receiving application data.
  Equipment storage faults and unconfirmed stops abort the transfer.
  The System panel identifies these failures and refused update targets.

- HIST-004 and PERF-002. Founder .439 checks service test deadlines
  while formatting large history responses. Overlong rendering returns
  HTTP 503 with `HISTORY_BUSY`. The recorder remains available for retry.

- CFG-001. The Founder settings inventory links each store to its
  migration and recovery policy. The native test runner can keep the
  application harness for offline comparisons of two firmware revisions.

- CFG-001. Founder .438 revokes a pending schedule release on a mandatory
  storage fault during a normal boot. If both release records are unreadable,
  a separate recovery block requires verified Pause before another release.

- CORE-003 and CFG-001. Founder .437 remembers prior use of a daily
  pump budget even after removing a limit from the assignment. A lost
  budget requires review in Pause before a limit can be enabled again.

- CFG-001 and CORE-003. Founder .436 detects the loss of a previously
  marked manual or scheduled pump journal and blocks release. Existing
  valid journals receive a marker on their first successful load.

- CFG-001. Founder .435 identifies assignment, manual and scheduled
  journal, and pump budget faults separately in local System diagnostics.
  Unknown fields are omitted from the diagnostic download.

- CFG-001. Founder .434 checks newly saved equipment mappings and
  schedule baselines on load. Existing records remain readable and
  acquire the checksum on their next write. Backup format is unchanged.

- OTA-001 and OTA-002. The offline selector supports
  `--export-application selected.bin` for verified local builds and
  distribution ZIPs. An existing file is preserved.

- PERF-001. Founder .433 retries missing HTTP receiver allocations at
  five-second intervals. Existing requests keep their deadlines and
  remain available when a second receiver recovers.

- CFG-001 and NET-002. Founder .432 verifies the saved OTA hostname
  prefix. An uncertain save leaves the current name in service. The
  System page flags the saved value and retains the draft for a retry.

- SEC-001 and SEC-002. The Founder host suite now takes Wi-Fi forms,
  scan and direct commissioning through the same receiver as control.

- PERF-002. Founder .431 checks the supervised output test during
  HTTP and MQTT send retries on the main loop. Added I²C timeout and
  concurrent release regressions for the seven test ports.

- CORE-005 and PERF-002. Founder .430 rejects an unfinished HTTP
  activation after a global stop or release. Refresh status and review
  the command when the controller reports `CONTROL_CHANGED`.

- PERF-002 and PERF-003. Founder .429 records HTTP receive outcomes
  and separate peak step and connection times. The System view,
  diagnostics download and offline recorder support these fields.

- SEC-002 and PERF-002. Founder .428 reads two HTTP connections in
  turns and expires incomplete requests after five seconds. The API
  documents the request limits and Wi-Fi form requirements.

- VS-005. History browser tests verify the simulated controller identity
  before checking the saved light calibration during a pending poll.

- PERF-003. Host checks distinguish stale readings, downstream timeouts
  and mux isolation failures for the two commissioned sensor sources.

- PERF-001. The capacity regression now passes 64 simulated sensors
  through the device serializer and the full equipment and events fixture.

- PERF-003. Local replay checks sensor and I²C evidence at an inventory
  stop. A replacement sensor cannot conceal a missing required source.

- PROF-001. The shared profile tests cover a combined schema 2
  descriptor, missing capabilities and script fields in six sections.

- OTA-001 and OTA-002. Offline release selection checks saved health,
  analog setpoints, failure counts and boot evidence in both formats.

- OTA-001. Preflight can verify a valid SDK slot on later boots.
  Postflight still requires explicit application acceptance.

- HUB-006. Local and shareable summaries reject inconsistent cycle and
  observation times before producing JSON.

- VS-004. All five live history windows have coverage and clock
  regression cases, including interpolation at the retention boundary.

- PERF-002 and UI-013. Three simulated web clients now exercise the
  independent timer during a stalled status response and page delivery.

- AUTO-012. Founder .427 displays the last rule evaluation age and tick.
  Blocked rules no longer display an active winner label.

- INS-006. Offline opening and watering hypotheses no longer assign a
  journal timestamp that the capture clock passed more than once.

- SEC-002. Founder .426 checks browser request origins on Wi-Fi setup,
  scan and direct commissioning alongside the operational JSON routes.
- PERF-003. The auditor distinguishes a matched sensor-floor abort from
  a completed run. New captures retain sensor and bus details on stop.
- MQTT-003. The network regression now exercises timed cutoffs during
  stalled resolution, connection and delivery.
- DIAG-001. The offline S3 check compares one boot across the controller
  status, System display, diagnostics download and bench receipt.

- CFG-001. Founder .425 invalidates clock readiness when a rejected
  write has already changed the saved timezone or RTC setting.

- CFG-001. Founder .424 rejects release from stale equipment or sensor
  settings after an unconfirmed restore leaves new bytes in storage.

- CFG-001. Founder .423 revokes Run when writing the final Rest release
  reports failure even if the release byte is already visible.

- CFG-001. Founder .422 prevents a missed lookup of both release records
  from letting the next boot inherit Run after repair or brownout.

- CFG-001. Founder .421 blocks stale dashboard writes and legacy OLED
  fallback when the saved settings cannot be located consistently.

- CFG-001. Founder .420 rejects misleading empty exports and marks
  optional climate settings unavailable after conflicting key lookups.

- CFG-001. Founder .419 reports conflicting MQTT storage lookups as
  unavailable instead of confirming an empty input list or broker.

- CFG-001. Founder .418 prevents a missed RTC policy or timezone lookup
  from silently restoring default clock settings. An uncertain network
  lookup also blocks fallback to a compiled SSID and marks an uncertain
  OTA prefix as unavailable.

- CFG-001. Founder .417 protects saved fan policies and the Wi-Fi setup
  key from factory initialization after an inconsistent key lookup.

- CORE-003 / CFG-001. Founder .416 prevents a missed pump budget
  lookup from resetting spent time when a daily limit is re-enabled.

- CORE-003 / CFG-001. Founder .415 blocks replay when storage reports
  conflicting presence checks for the schedule or manual event journal.

- CFG-001. Founder .414 treats a saved Run with one missing release
  record as incomplete and requires Pause before configuration repair.

- CFG-001. Founder .413 revokes both schedule release records independently
  when repairing a failed fan policy during startup.

- CFG-001. Founder .412 preserves virtual sensor drafts and disables
  save and delete while the stored Pause needs repair.

- CFG-001. Founder .411 revokes Run during the same control pass when
  equipment storage fails and the controller enters Pause.

- CORE-003 / CFG-001. Founder .410 blocks a sensor restart with a saved
  cooldown timestamp earlier than the recorded command start.

- CORE-003 / CFG-001. Founder .409 rejects invalid saved pump plan dates
  before catch-up can select an occurrence from before plan creation.

- CFG-001. Founder .408 revokes the stored Run on a mandatory Pause
  even if the Rest byte is temporarily unreadable at boot.

- CFG-001. Backup validation rejects a missing ELF identity encoded as zeros.
  Preview checks target hardware and firmware across both status reads.

- CORE-003 / CFG-001. Founder .407 rejects leftover command data in
  unused or migrated pump journal slots before schedules can resume.

- CFG-001 / DIAG-004. Founder .406 offers a Pause retry for invalid
  or unreadable Rest storage as well as a damaged operation record.

- CFG-001 / TEST-003. Founder .405 offers **Alles pausieren** while
  automatic resume is pending. Maintenance controls that require a
  confirmed Pause stay disabled until the release is cleared.

- CFG-001. Founder .404 rejects climate target reset and OTA hostname
  changes while schedules are waiting to resume.

- CFG-001. Founder .403 persists Pause before manual time can unblock
  a pending schedule, including when writing the optional RTC.

- CFG-001. Founder .402 requires Pause without an active or pending
  schedule release before restoring MQTT inputs.

- CFG-001. Founder .401 blocks named sensor changes while a failed
  Pause or unreadable schedule release could hide a previous Run.

- CORE-003 / CFG-001. Founder .400 blocks budgeted pulses if only the UTC
  day or the reserved duration is present on a switch port.

- CORE-003 / CFG-001. Founder .399 rejects pump reservations missing
  the timestamp needed to enforce sensor cooldown after restart.

- CFG-001. Founder .398 rejects pump budget repair and virtual sensor
  reset when either schedule release record was unreadable at boot.

- CFG-001. Founder .397 respects a Pause saved after startup while
  schedules are waiting for Wi-Fi setup to finish.

- CFG-001. Founder .396 revokes pending schedule release on invalid clock
  storage and requires durable Pause before repairing RTC settings.

- CFG-001. Founder .395 preserves a setup key across transient read failures
  and verifies setup key, direct mode and Wi-Fi credential writes.

- CFG-001. Founder .394 verifies each saved fan policy before applying it.
  An unconfirmed write blocks that channel until successful repair or valid reload.

- CORE-003 / CFG-001. Founder .393 validates the 16 stored manual pump reservations as a ring before accepting commands.

- CORE-003 / CFG-001. Founder .392 rejects inconsistent scheduled pump journals before automatic restart or legacy migration.

- TEST-003. Control the browser status poll while testing a lost equipment acknowledgement.

- CFG-001. Founder .391 requires an explicit Pause before equipment repair if a boot read failed for either schedule release record.

- CFG-001. Founder .390 revokes a pending schedule release before equipment repair can recreate the original revision. A failed Pause must be persisted before saving the assignment.

- TEST-004. Optionally compare saved status endpoints around analog meter readings and share the identity checks with pump trace analysis.

- PERF-002. Cover interrupted headers, zero-byte socket writes after a partial body and dashboard slot reuse.

- OTA-001. Recheck optional failure and preflight acceptance fields in archived update evidence.

- OTA-001. Check failure phase, counter and optional byte evidence even without explicit interruption flags.

- OTA-001. Exercise missing partition, new, invalid, aborted and unknown image states at application startup.

- TEST-004. Add a blank analog meter worksheet and an offline tolerance and uncertainty calculation per output.

- CFG-001 / CFG-002. Add optional `--display-geometry` to configuration capture, verification, preview and update comparison.

- OTA-001 / TEST-004. Reject incomplete or contradictory optional health and analog checks in matched preflight receipts.

- CFG-001 / CFG-002. Reject incomplete rule references before publishing or previewing a configuration archive.

- TEST-004 / CORE-003. Check optional fixture identity across archived local cutoff observations.

- SEC-002 / PERF-002. Exercise all registered operational POST routes and document dashboard timing and browser header behavior.

- CFG-001, Founder .389. Keep the validated sensor graph available for backup and repair after an unverified write. Hold new schedule releases until recovery.

- TEST-005. Provide a single offline Python test command with a dependency preflight and explicit broker exclusions.

- CFG-001, Founder .388. Verify broker, input and dashboard records before acknowledging changes. Retain the active MQTT session on readback failure.

- PERF-003. Allow a completed 24-hour replay to require the recorded pretest handoff digest.

- SEC-004. Reject application and bootloader segment lengths outside the pinned image writer format.

- HIST-004. Add optional byte limits to staged SQLite history exports before publishing to a file or pipe.

- CFG-001, Founder .387. Read back time zone, RTC policy, climate settings and OLED preferences before reporting a successful save.

- CFG-001, Founder .386. Verify stored assignment and plan baseline bytes before applying or starting schedules.

- PERF-002 / PERF-003. Retain optional dashboard timing and boot-scoped outcome deltas in offline soak reports.

- PERF-002, Founder .385. Expose dashboard queue occupancy, outcomes and elapsed vs per-pass peaks in local status.

- PERF-002 / UI-013, Founder .384. Dashboard downloads share one nonblocking send per loop. Two transfers can be pending. A third receives HTTP 503 with Retry-After 1.

- CORE-003 / TEST-004. Validate local and aggregate cutoff timing across both snapshots before reporting per-port changes.

- CORE-003, Founder .383. Read back each event, schedule and daily budget reservation before starting a timed device.

- CFG-001, Founder .382. Verify the saved operation intent and Rest byte before acknowledging a release. A failed final readback triggers a separate Pause write.

- PERF-003. Restore offline replay of the archived 30 s .310 comparison as a separate mode with a pinned recording digest.

- PERF-003. The offline gap audit now separates whole-run logged attempts from successful-read coverage and counts failures outside the widest interval.

- OTA-001 / TEST-004. The update verifier can match the original capture receipt and require a new boot on the opposite OTA slot.

- HIST-004. Invalid stored measurements now abort overlapping SQLite imports even when the new capture omits sample ages.

- SEC-002, Founder .381. Control and the three POST previews require same-origin Fetch Metadata when supplied. Clients without this header retain the existing Origin checks.

- SEC-004. The first-flash verifier enforces the pinned partition generator’s four-byte minimum for data offsets and the unflagged Founder profile.

- PERF-001. The combined capacity tests now cover the maximum checked dashboard layout and recovery after simulated allocation failures.

- OTA-001 / SEC-004. Offline release selection rejects inconsistent silicon revision checks in installed receipts.

- CFG-001, Founder .380. Shared dashboard saves and resets now include a storage checksum. Older firmware cannot load this record. The browser layout file and HTTP schema stay at version 1.

- CFG-001, Founder .379. New OLED panel, brightness, idle and page settings store each value with its complement. Older firmware reads only the previous settings or defaults after a downgrade.

- PERF-002 / MQTT-003, Founder .378. Broker reconfiguration invokes the MQTT disconnect writer only with an established connection.

- HIST-004. The maximum measured-age selection (64 series by 120 captures) hit a real SQLite page ceiling.

- OTA-001. Archived postflight verification independently checks an observed ESP32-S3 silicon revision against the local application's verified header.

- CFG-001, Founder .377. Explicit RTC policy saves now write a checked mode and complement.

- OTA-001 / TEST-004. Offline update receipts report both boot sessions and can require a restart even when reinstalling the same image.

- HIST-004. Multi-source measured-age pulls reject a wall-clock collision across shifted capture windows.

- MQTT-003 / PERF-002, Founder .376. A host reproduction showed that a failed retained offline publish during broker reconfiguration still sent a clean disconnect, suppressing the old broker's Will.

- CORE-003 / TEST-004. The saved-trace analyzer derives water-stop delay only for one complete pulse within the sampling-gap limit.

- HIST-004 / SENS-001. The host archive pulls measured ages for up to 64 exact sensor series in one transaction.

- OTA-001. Interrupted-transfer postflight can match a verified local candidate to the declared size of one new partial transfer in the preflight boot session.

- OTA-001. Opt-in USB serial progress reports written and declared bytes during the blocking ArduinoOTA transfer.

- CFG-001 / MQTT-003. Saved broker settings now have a checksum covering endpoint, credentials and optional CA.

- PERF-001 / HIST-004. Daily, weekly and monthly aggregate responses now size the initial reservation using the retained empty bucket count.

- PERF-002 / MQTT-003. MQTT session subscriptions and retained online publication now share the loop pass write allowance with command replies.

- PERF-001. Live history sizes the initial JSON reservation from retained finite samples and explicit gaps.

- CFG-003. System diagnostics now offers a confirmed factory reset for each individual fan with an unreadable policy.

- SEC-004 / OTA-001. First-flash verification now requires overlapping ESP32-S3 revision ranges for bootloader and application.

- CFG-001. New fan policy writes carry a versioned checksum.

- HIST-004. Host SQLite backup validation now streams every retained point through the same identity, provenance and measurement checks as export.

- CFG-002. Version 7 host configuration backups optionally capture the saved OTA hostname prefix, including an empty factory prefix or a change pending restart.

- CFG-001. Unreadable fan policy records now remain available for diagnosis and hold Founder release.

- OTA-001. The postflight application check now verifies the ESP32-S3 silicon revision at each status checkpoint against the same locally verified image.

- TEST-004 / CORE-003. The offline pump trace worksheet now correlates local before/after status counters for the selected digital port across one board, firmware, ELF and boot.

- SENS-004. The SCD4x reference picker now exposes cached temperature and humidity alongside CO2 for the same serial.

- CFG-001 / CORE-003. Fan mode changes now persist before activating a new demand.

- CFG-001, Founder .365. With a valid schedule release, a corrupt Pause byte previously allowed resumed drive in the host simulation.

- CFG-003, Founder .364. The local settings page can reset just the two climate targets in Pause.

- PERF-003, offline stage handoff. The auditor can verify the qualification start and first status sample after replaying a passed pretest.

- OTA-001, Founder .363. Local OTA receipts retain the SDK’s full ESP32-S3 chip revision.

- UI-003, Founder .362. The overview editor and schema 2 profile presets support a memory widget for free internal heap and PSRAM.

- PERF-001, Founder .361. Daily, weekly and monthly history catalogs serialize one metadata row at a time.

- CFG-002, RTC backup scope. Version 6 configuration archives optionally capture the RTC calendar enable setting and compare it during preview and OTA postflight.

- HIST-004, host archive. SQLite backup now checks the saved page budget before copying and uses the same committed snapshot through the copy.

- CFG-001, Founder .360. Invalid stored RTC enable values block clock settings readiness and calendar access until an explicit successful save.

- Founder .359 shows the written and declared byte counts for the last failed OTA transfer in the local System panel.

- SENS-001 regression coverage verifies a bound temperature rule, dashboard status and retained series across sensor loss and recovery.

- Local cycle journals accept an optional observation ID for retrying an entry without counting it twice.

- INS-006 opening replay checks the order of light and CO2 measurements when sensor ages are available.

- INS-006 watering replay can use recorded humidity measurement ages to check whether readings followed the first observed off command.

- INS-005 offline actuator comparisons check command units and the minimum interval between live captures.

- INS-008 rejects duplicate fields and non-finite numbers in saved digital-load status captures before booking a window.

- PERF-003 Board 2 replay reports the endpoints of the widest status and workload coverage gaps relative to the capture start.

- INS-008 digital usage ledgers report uncovered uptime between recorded windows within each boot.

- AI-001 daily temperature replay reports the contributing training days and compares against the previous day's mean on matched observations.

- INS-007 rejects forecast comparisons when the overlapping history snapshots disagree on their capture sequence.

- INS-008 calibration reports show the range of measured rates across repeated windows at each output setting.

- PERF-003 Board 2 audits distinguish failed reads without a recorded HTTP status from HTTP 503 responses for each affected route.

- CFG-002 archive verification and preview can match a ZIP to the original configuration capture receipt.

- OTA-002 checks the same-version application's SHA-256 when the saved Founder receipt includes the compared image digest.

- HIST-005 validates stored controller and boot IDs before exporting a selected archive point or merging an overlapping import.

- SENS-006 captures preview completion times so slow requests are visible in failover and recovery reports.

- HIST-005 SQLite exports accept `--output` to publish a complete JSON Lines or InfluxDB file atomically.

- PERF-003 includes corroborated byte counts for incomplete HTTP responses in Board 2 audit summaries.

- PERF-003 checks a dated Board 2 completion receipt against the finish time of the raw capture.

- CFG-002 reports a damaged compressed backup member by filename during local verification and preview.

- HIST-005 direct InfluxDB export can include recorded controller and boot IDs on request.

- INS-005 can read measurement ages from the separate identified sensor export alongside the full live history.

- INS-005 offline actuator comparisons use recorded measurement ages to exclude sensor readings cached before each comparison window.

- INS-007 temperature forecast replay checks all shared captures for conflicting temperature values and measurement ages.

- SENS-006 failover replay reports why higher-priority sources were skipped and recognises the controller's unknown-sample-time observations.

- SENS-006 redundancy replay reports the recorded times of the primary and fallback observations on both sides of a recovery.

- OTA-002 release selection can pin a channel in a plain catalog or ZIP to the SHA-256 of the selected application build.

- OTA-002 first-flash assembly compares the selected PlatformIO ELF with the application descriptor when both build files are available.

- OTA-002 first-flash manifests record the application's ELF fingerprint and its embedded version when present. Package verification checks both against firmware.bin.

- PERF-001 soak replay can enforce a byte ceiling on the fixed history PSRAM budget reported by every memory snapshot.

- Founder .344 saves another 84 KiB of history PSRAM using byte-sized per-bucket counts bounded by the recorder cadence (HIST-004).

- Founder .343 saves 168 KiB of fixed history PSRAM while retaining the full daily, weekly and monthly aggregates (HIST-004).

- HIST-005 host archive export scans the time range once for a multi-series selection while preserving series and timestamp order.

- PERF-003 offline replay reports firmware response and send-failure counter changes around failed history and snapshot reads.

- PERF-003 equal-window soak comparisons now identify the selected history source and signal for each capture.

- CFG-002 archive preview checks the final Core, boot and revisions before interpreting optional climate settings.

- CFG-002 ZIP preview lists the exact rule sources that require a separate same-Core sensor backup.

- CFG-002 offline ZIP verification checks the full saved dashboard layout against the firmware's 8 KiB limit.

- Founder .342 uses byte-sized node indices and window widths in the bounded history recipe preview (PERF-001).

- Founder .341 and the offline history evaluator accept three- and five-sample trailing medians as reusable operands in schema-2 recipes (VS-004).

- Founder .340 identifies an absent virtual sensor in equipment previews even when an earlier rule requests an unavailable quantity from an installed sensor (CFG-002).

- Founder .339 identifies the missing virtual source in a native equipment backup preview and explains when to repeat the check after restoring sensors (CFG-002).

- Founder .338 builds the System diagnostic rows on demand. Opening the panel or following a warning shows the latest status sample (UI-013).

- Founder .337 clears equipment and virtual-sensor backup preview results when the controller, boot session or either configuration revision changes (CFG-002).

- PERF-001 host coverage combines maximum virtual and external input counts with full equipment and events, and checks recovery from a truncated Signals build.

- OTA catalog and ZIP creation publish the closed file under its final name without replacing a competing publication (OTA-002).

- First-flash verification can require the independent SHA-256 of the intended application (OTA-001).

- Configuration capture and offline verification check nested equipment, fan, schedule and automation fields before accepting them into an archive (CFG-002).

- Founder .336 validates equipment backup metadata in both preview and restoration before changing the operating mode (CORE-006, CFG-002).

- The manual OTA packaging workflow verifies the final ZIP for the requested channel before artifact upload (OTA-002).

- Founder first-flash package assembly reads the build tree selected by `PLATFORMIO_BUILD_DIR` (OTA-001).

- Founder first-flash packages verify both boot-selection sectors against the pinned framework initializer (OTA-001).

- First-flash verification enforces the Founder's two application slots, including when all package hashes agree (OTA-001).

- SQLite history exports release the archive read lock before writing to the consumer. Selections over 64 KiB use a temporary host file (HIST-004).

- Founder .335 detects impossible pump reservation days and durations and keeps later port reservations exhausted through repair (CORE-003).

- Offline release selection can compare a catalog or distribution bundle against a saved Founder preflight receipt (OTA-002).

- Founder .334 rejects unknown virtual sensor backup fields before either preview or restoration (CORE-006, CFG-002).

- The offline history export can select a single recorded controller and boot, including in archives with older unidentified points (HIST-005).

- Configuration archive verification checks the Founder controller ID and equipment timestamp and schema before preview (CFG-002).

- Configuration capture and offline verification reject unexpected fields in named virtual sensor exports across format versions 1–6 (CFG-002).

- Founder .333 builds the external MQTT section of the Signals response one input at a time (PERF-001).

- Founder .332 checks the integrity of the stored climate source selection. Existing source pairs migrate when changed (CFG-001).

- Added an opt-in climate target scope to configuration capture, offline verification and read-only target comparison (CFG-002).

- Founder .331 verifies persisted climate targets and preserves legacy settings until the next explicit save (CFG-001).

- Founder .330 supports configured MQTT measurement sources in portable profile role previews (SENS-001 and PROF-001).

- Added direct offline OTA ZIP selection with channel, downgrade and signature checks (OTA-002).

- Added pinned-key verification and detached signatures to offline OTA channel bundles (OTA-002 and SEC-004).

- Added opt-in reset-cause and same-boot resource evidence to the read-only bench checker (DIAG-001).

- Founder .329 preserves unreadable and newer-format short pump budget records during paused repair (CORE-003 and CFG-003).

- Added a persistent size limit for the host history database (HIST-004 and HIST-005).

- Protected stored history against invalid host retention settings and preserved explicit repair using the configured controller label (HIST-005).

- Founder .328 exposes the FreeRTOS task count in System and the diagnostics download (DIAG-001).

- Confirmed API-001 concurrent-read latency from the archived three-client Board 1 workload.

- Expanded cold-start regression coverage for interrupted and corrupt schedule release records (CFG-001).

- Added verified stable and beta OTA catalog bundles and a manually dispatched packaging workflow.

- Recorded the completed UI-001 mobile overview acceptance on Board 1 and the owner’s iPhone.

- Added opt-in controller and boot identity to history summaries and verification for prospective temperature comparisons.

- Fixed history smoothing at the beginning of the visible time range and included the filtered value in point inspection.

- Added an offline same-time-of-day temperature reference with per-day evidence and explicit archive coverage.

- Added a read-only comparison of a saved five-minute temperature estimate and a later physical measurement from the same boot.

- Preserved physical controller and boot identity for identified points in the SQLite history archive and JSON Lines exports.

- Added opt-in Founder Home Assistant MQTT discovery provisioning for five read-only environmental sensors per cube.

- Founder .317 can show raw and filtered latest history values for the selected median width.

- Founder .316 shows the observed sample time difference and controller limit in the two-source preview.

- Redundancy replay reports the observed range of fresh source age differences for each decision state.

- Founder .315 compares serial-identified SCD4x CO₂ readings with a reference meter in the browser.

- Founder .314 offers a reference check for a recent isolated sensor value and lets the operator acknowledge it in History.

- A selected sensor pull can add measured sample ages to existing SQLite history points.

- Variable-load usage reports can compare a fully covered estimate with synchronized cumulative meter readings.

- The SQLite history archive can pull selected series directly from a board-identified live snapshot.

- Founder .313 compares live sensor medians before and after an observed output change in the history view.

- Soak comparison supports equal initial status windows from active or completed recordings and retains failed attempts.

- The soak recorder can check the planned route cadence against a target gap before starting a run.

- Founder .312 requests compressed dashboard status when the browser advertises deflate.

- Bench replay reports the observed byte range for truncated HTTP bodies per route.

- Founder .311 warns when a saved redundancy source has a different serial number at the same connector.

- Founder .291 can check a selected equipment or named-sensor backup against the running controller before the operator chooses to restore it.

- Founder .290 adds a paused recovery action for an unreadable pump runtime budget. Replacing lost reservations consumes the full allowance for the current UTC day.

- Founder .289 shows when a calendar-dependent automation condition next changes under fixed sensor readings.

- Founder .288 accounts for the skipped or repeated local hour when displaying the next planned action.

- Founder .287 identifies the header or body in a failed status write and displays its reason and socket byte counts in System diagnostics.

- Founder .286 includes physical output command counts and times in the local diagnostic download.

- Founder .285 extends commanded runtime and start counts to switches and 0–10 V ports. The optional soak check verifies all seven output counters across a paused observation window.

- Founder .284 reports how long each fan port has commanded positive PWM since boot and how often it transitioned from zero. The fan cards display both values alongside their current status.

- Founder .283 and the shared V1 fan driver reach intermediate PWM ramp targets exactly. Timestamp zero is valid for boost expiry and the first stall-supervision sample.

- Founder .282 exposes live and aggregate history omissions in capture diagnostics. Reports can check whether any selected tier dropped samples during the measured window.

- Founder .281 includes a scheduled slot in the next-action preview when the startup or override lock expires at its boundary.

- Founder .280 records the reason and byte counts of the last incomplete HTTP status write. The OTA receipt also validates dashboard identifiers and list sizes against the firmware layout limits.

- Founder .279 binds automatic resume to the stored named-sensor definitions. An older release with a named automation source requires a fresh release. The bench recorder now records announced and received sizes when an HTTP response ends at the wrong length.

- Founder .278 omits already consumed pump slots from the next-action preview after a backward clock adjustment. The console shows its 24-hour preview horizon and checks whether the controller supports resetting named sensors.

- Founder .277 adds a confirmed local reset for named climate sensors in Pause. Existing automation bindings block the reset, and new definitions receive fresh identities.

- Founder .276 uses the 64-bit boot clock for pump startup protection. The ten-minute lock no longer repeats after about 49.7 days of uptime.

- Founder .275 binds a schedule release to the selected timezone. A valid clock configuration from another zone requires a fresh release after boot. Older release records migrate on a successful release.

- Founder .274 applies the 250 ms socket write deadline to operational API rejection replies, including setup isolation, request validation and unknown routes.

- Founder .273 bounds the socket write for a dispatched control acknowledgment to 250 ms and reports incomplete replies independently of the command outcome.

- Founder .272 identifies temporary local control in rule diagnostics and records its start and end, including a local zero-output request.

- Founder .271 improves accessible names, focus handling and contrast across the local console.

- Founder .270 adds exact source and quantity selection to the signals endpoint. Sensor rules and HTTP reads share the same measurement, freshness and units for physical and named derived quantities.

- Founder .269 binds automatic resume to the saved equipment contents as well as their revision. A different plan with the same revision requires a new release.

- Founder .268 lets the OLED carousel show a saved selection of home, climate, output, fan and calculated air-value pages. Fault warnings retain priority over every selection.

- Founder .267 reports why a due pump pulse was held by its UTC-day budget. The device card distinguishes the commanded output from the reason, including when the remaining balance is too small for one pulse.

- Founder .266 identifies the v1 status contract and returns machine-readable errors for rejected commands, snapshot failures and unknown operational API routes.

- Founder .265 supports a persistent schedule timezone. The local Settings page offers five zones during Pause. Invalid zone storage blocks automatic release.

- Founder .264 checks the equipment revision before automatically resuming operation after restart. An explicit release migrates an existing legacy record, as does a successful legacy schedule resume.

- Founder .263 supports an optional UTC-day runtime limit for a timed pump. Manual, scheduled and sensor-triggered pulses reserve their duration on the assigned switch port before energizing.

- Founder .262 clears the fan GPIO output latches before enabling the pins. Both fan PWM channels and both analog setpoint channels receive zero duty before their pins are attached.

- Founder .261 keeps operation paused during an active OLED output test. A global Pause or Stop ends the test before returning, including when requested through MQTT.

- Founder .260 rejects explicit JSON null for equipment save flags and the optional revision before changing assignments or writing settings.

- Founder .259 limits MQTT command acknowledgments to the outcome, message, optional error code and validated command ID.

- Founder .258 resolves the dashboard climate preview and named climate inputs through the same physical source pair, preserving the original sample time and stale-input handling.

- Founder .257 opens one ten-minute recovery AP window during a continuous home-WLAN outage. Station retries continue, and local recovery can reopen the window.
- Founder .256 reports all concurrent controller health faults in priority order and includes the current FreeRTOS task count in HTTP and MQTT status.
- Founder .255 accepts commands only on its own MQTT command topic. The offline ACL generator assigns distinct board, operator and observer permissions per controller.
- Founder .254 revokes saved schedule release on the third short boot in a sequence of software restarts. The startup counter uses retained RAM and clears after a minute of control service.
- Founder .253 checks the RV-3032 calendar immediately when re-enabled, including with active NTP. Disabling calendar use preserves the driver's backup and charger configuration.
- First-flash verification checks the Founder settings partition. OTA receipts and soak samples reject duplicate JSON fields and non-finite controller readings. Offline soak reports identify ambiguous records by line number.
- Profile validation and library command errors keep rejected profile content private. Climate reference tests now cover both leaf-temperature limits and the station-pressure boundary for drying potential.

- Clear only retained aggregate history slots when admitting a series on Founder .251.

- Reduce repeated live-history lookups during ordered sensor and output collection on Founder .250.

- Reuse verified series positions when capturing daily, weekly and monthly history on Founder .249.

- Qualify continuing I²C root scans with stable topology and zero new scan failures in paused bench reports.

- Record the digital timer expiry counter from zero and check for new expirations in paused bench reports.

- Skip follow-on Founder dashboard history reads while the tab is hidden.

- Compare two completed bench captures with matching controller, workload and sensor inventory.

- Cap the body sizes actually received by the bench recorder independently for each HTTP route.

- Download the full live history snapshot as bounded JSON from the Founder dashboard.

- Compare sensor readings offline around a single observed output change in Founder live history.

- Check both reported analog output setpoints during paused bench capture and offline qualification.

- Qualify the controller uptime advance across all samples of one boot in offline bench reports.

- Count ArduinoOTA failures and let the bench checker verify a new failure in the same boot.

- Show the Founder OTA hostname in local status and System when station-only OTA is ready.

- Group Founder event records by area and filter the dashboard by category and warning severity.

- Bind paged Founder event requests to the current boot session when requested by the client.

- Label warnings in the Founder event log and let the dashboard filter to warning events.

- Build a local Founder OTA catalog from application images and their embedded versions.

- Require first-flash components and their manifest to be regular files within the package.

- Verify signed Founder first-flash manifests under a separate signature namespace.

- Verify detached signatures for Founder OTA catalogs against a separately trusted Ed25519 publisher key.

- Return stable error identifiers when a shared dashboard layout save or reset is rejected.

- Detect a stalled recorder by checking the age of its last record in an interim bench report.

- Keep Founder ArduinoOTA and its discovery service on station-only Wi-Fi.

- Count initialized MQTT sessions so bench reports can detect reconnects between status samples.

- Compare the version embedded in new Founder OTA images with the release catalog and running firmware.

- Measure shared dashboard layout downloads and include them in optional paused bench workloads.

- Compare the controller's shared dashboard layout before and after OTA with a read-only receipt.

- Keep keyboard focus on the same port or device when the Founder lists refresh.

- Record operator interruptions during bench captures and let final reports require successful completion for automation.

- Let offline reports qualify a route's first send when the recording proves a zero starting count.

- Show incomplete history, preview and snapshot HTTP sends in Founder System and the diagnostics download.

- Qualify controller-side preview response peaks and incomplete sends in offline bench reports.

- Check the final elapsed time and reconcile recorder totals before an offline soak report accepts a completed duration.

- Check MQTT transport write failures and receive-limit disconnects independently in offline bench reports.

- Reset the shared Founder dashboard layout with explicit confirmation and a revision check.

- Overlay a three- or five-sample median on the live history chart.

- Select and verify stable or beta Founder OTA images from a local release manifest.

- Apply the socket write budget to read-only automation, climate-score and profile previews.

- Bound Founder history and snapshot writes and let offline reports require zero new incomplete sends by route.

- Download and preview a separate dashboard layout backup before restoring browser preferences.

- Save or load a shared dashboard card layout on the Founder controller while retaining local browser preferences.

- Clone portable profiles and archive or recover immutable revisions using an offline local library.

- Compare two validated portable profile revisions offline by their changed fields, roles and automation entries.

- Support bounded pages of retained events via the read-only Founder event endpoint.

- Add stable error identifiers to rejected Wi-Fi setup requests.

- Show sustained illuminance changes across an explicit light threshold, with the measured values around the latest change.

- Estimate lux-hours from available samples for the two most recent completed local days.

- Add an optional OLED idle carousel with a controller fault overlay and a return to the previous screen on encoder input.

- Let offline bench reports enforce client HTTP read-time limits by route.

- Bound first-flash manifest reads and reject duplicate manifest fields.

- Validate the bootloader image and reject partitions in reserved flash sectors during offline Founder first-flash verification.

- Require a valid partition-table checksum and erased space after its end marker when verifying a Founder first-flash package.

- Return stable profile preview errors for validation, incompatible firmware, stale equipment revision and unavailable previews.

- Return stable error codes for rejected Founder HTTP request headers, body framing, sizes and saved automation slots.

- Let offline soak reports require an active MQTT session in every recorded status sample.

- Offer the bundled profile library in Founder Settings and send selected examples through the existing paused profile import.

- Add a keyboard skip link to the active dashboard content and a visible focus outline on text areas.

- Show incomplete HTTP status sends since boot in System and the diagnostics download.
- Include the last observation time and the reason a soak recording did not qualify as complete in offline reports.

- Show a read-only climate score with configurable target ranges, weights and coverage for selected measurement series.
- Check the portable profile contract across CI and the Founder HTTP previews, and let the host validator check an exact target firmware version.
- Index the curated portable profiles with versioned metadata, licenses and checksums, and verify the catalog and submissions in CI.
- Let offline bench reports require complete counters and zero new HTTP status send failures.
- Bound Founder HTTP status writes to 250 ms shared by headers and body and count incomplete sends.
- Qualify firmware response build, send and byte peaks for individual read-only HTTP routes in offline bench reports.
- Let an explicit Founder Pause repair a damaged operation-intent record while keeping the controller paused.
- Save the Founder Pause records before clearing persisted fan requests, and secure the Rest gate before recording a fresh operation release.

- Require the current boot ID for MQTT commands that can energize outputs, and retain their IDs through expiry so retries cannot replay output requests.
- Accept a dispatched global Pause or Stop all during an output interlock and surface an incomplete Pause save with a retry action.
- Validate a supplied browser Origin on Founder control and JSON preview requests.
- Keep the controller IP and broker connection details in local status and expose separate MQTT send counts and timings in System and bench reports. Send a marked MQTT status summary when full detail exceeds the packet budget.
- Verify the first-flash OTA data region and both application slots, and let post-update checks require a new boot ID, healthy settings and matching virtual-sensor configuration.
- Classify freshness against one snapshot time across status aliases, physical and virtual sensors, and history captures.
- Qualify zero new MQTT snapshot failures, full status publishes and individual loop-stage peaks in offline bench reports.
- Pin Python 3.11 and PlatformIO Core 6.1.19 for firmware CI.

- Bind the Founder browser's operation release to the reviewed boot session and equipment revision.
- Retain reported Pause and all seven output duties for independent soak report checks.
- Report MQTT virtual-signal publish timing and failures separately from the status snapshot.
- Add portable examples for humidity exhaust, storage monitoring and two-location enclosure observation.
- Measure Founder history capture latency separately from history HTTP responses and qualify it in offline bench reports.
- Show the saved rules and dependent virtual sensors that prevent removal of a named sensor.
- Report invalid optional Founder preferences and clear the warning after a successful save.
- Move keyboard focus to the new or adjacent condition when a rule group changes.
- Track retained samples per measurement series so Founder can prune the history ring without rescanning each series.
- Export the selected aggregate chart as CSV and show event record numbers on its timeline.
- Suspend automatic Founder dashboard requests in hidden tabs and recheck the controller when a tab returns.
- Check the recorded portion of a running Founder soak with a separate interim report.
- Show daily, weekly and monthly measurement averages in the Founder chart and let users collapse its evaluation and target range controls.
- Let paused Founder users explicitly save confirmed browser time to the hardware clock for offline startup.
- Load Founder equipment records at their exact stored length using strict JSON validation.
- Check bench status gaps against recorder wall-clock timestamps as well as elapsed time.
- Publish Founder status and virtual-sensor MQTT snapshots on separate loop passes.
- Verify first-flash application checksums and erased gaps before replacing a package.
- Guide first-time Founder users from Wi-Fi setup to device assignment, optional profile review and explicit operation release.
- Let a new Founder controller save a paused direct Wi-Fi setup and add a home WLAN later with a verified handover.
- Build Founder profile binding candidates directly from sensor caches and reuse the import response's configuration object.
- Reject malformed controller health before a bench workload and reject concatenated recordings in offline reports.
- Build Founder compact virtual-sensor snapshots one row at a time for Signals and MQTT telemetry.
- Qualify MQTT TCP and handshake timing, worker stack margin and observed broker sessions in offline bench reports.
- Count empty history and snapshot responses as failed workload reads during recording and offline reporting.
- Let bench reports verify the first workload read on a Founder route that has served no requests since boot.
- Offer a confirmed browser-time action in Founder System when the controller is paused and has no valid NTP time.
- Let a paused Founder controller accept manual UTC time on its local API when valid NTP time is unavailable.
- Include rejected MQTT input frames in Founder System diagnostics, the diagnostics download and soak reports.
- Assemble Founder MQTT packets across control-loop passes and report invalid receive frames separately from receive timeouts.
- Build Founder equipment backups and profile preview configuration directly as JSON objects to avoid temporary serialized backups.
- Reuse the validated command ID in Founder MQTT acknowledgments without reparsing the incoming payload.
- Pin Founder OTA boot sessions and compare the bench controller state on both sides of an equipment backup read.
- Check complete equipment identities and timed event IDs, and use strict JSON validation for automation drafts.
- Reject truncated or oversized decoded MQTT settings before saving or disconnecting the current session.
- Validate standard JSON syntax and reject duplicate keys at Founder HTTP and MQTT command intake, using the same object reader as portable profile previews.
- Show and record the Founder MQTT TCP and broker handshake phases, TCP failures and the connection worker stack margin.
- Complete the Founder MQTT broker handshake in the connection worker and report its stack margin.
- Move Founder MQTT TCP dialing off the control loop and report it separately from the broker handshake.
- Keep Founder operational data routes on the normal LAN and limit the setup interface to provisioning.
- Let Founder control clients bind a command to the controller boot session observed in status.
- Drop retained or unverified Founder MQTT command frames before parsing their payloads.
- Pin the expected boot session in bench recording and offline reports.
- Skip Founder hardware clock writes outside the RTC calendar range and report the last successful-read state separately.
- Show how many samples the measurement card has collected toward its five-minute mini history.
- Verify that each selected Founder bench workload route is read throughout a completed test.
- Exercise the checked-in portable profiles through the Founder HTTP bindings preview in CI.
- Match portable profile integer parsing to the schema and reject trailing line breaks in identifiers.
- Include digital timer cutoff counts and firmware lag in Founder System diagnostics.
- Show which prerequisite holds a pending automatic restart in Founder System diagnostics.
- Show Founder MQTT broker lookup timing and transport failure counts in System and the diagnostics download.
- Verify every recorded Founder sample against the expected board, ELF, OTA slot and equipment revision in offline reports.
- Pin exact physical sensor sources in Founder bench recordings and offline reports.
- Apply one 100 ms retry budget per Founder MQTT socket write and close the connection after an incomplete write.
- Close a Founder MQTT session if receiving a packet continues beyond the service deadline.
- Resolve the Founder MQTT broker in the lwIP thread and report lookup timing separately from connection timing.
- Wait a full retry interval after a failed Founder MQTT connection attempt.
- Verify equipment, rules and valid sensor counts in Founder bench reports. Check status coverage at both ends of a completed recording.
- Keep the Founder read-only workload rotation on the status sampling cadence.

- Split Founder VEML7700 configuration writes and verification across sensor passes.

- Require a minimum completed duration in paused Founder bench reports.

- Pace Founder SCD41 readiness polls and restart acquisition after read failures.

- Qualify automatic rule population in paused Founder bench recordings.

- Keep selected Founder sensor freshness current during root scans.

- Cover both 0–10 V channels in the paused port-test host fixture.

- Bound the OTA checker's status and equipment response reads.

- Preserve an armed digital cutoff and require a recognized normal reset cause for automatic schedule resume.

- Check the firmware loop peak against an optional paused bench limit.

- Bound Founder BME280 reset, calibration and warm-up across sensor passes.

- Include memory readings from the first and last status samples in Founder soak reports.

- Serialize named virtual sensors one row at a time after releasing the Founder status document.

- Check firmware HTTP 503 counter deltas in paused Founder acceptance reports.

- Show Founder I²C topology and discovery timing in System and the diagnostics download.

- Pin the qualified firmware fingerprint, OTA slot and equipment revision in paused bench recordings.

- Validate SNTP notifications and wall-clock range before writing the Founder RTC.

- Set an optional maximum gap between status samples in Founder acceptance reports.

- Require verified I²C mux isolation and a complete first root scan before Founder downstream sensor discovery.

- Keep the Founder sensor loop responsive during AHT20 reset, calibration and conversion.

- Reuse the temporary Founder status JSON object across configured auxiliary equipment slots.

- Qualify paused Founder recordings against the selected controller and minimum equipment and sensor counts.

- Report bench response sizes and require complete route and memory coverage when checking acceptance limits.

- Include the required 15-minute window in the paused-bench history summary request.

- Include the controller ID and an optional largest-contiguous-PSRAM floor in offline bench reports.

- Check the Founder bench recorder's read-only routes against the documented HTTP API in CI.

- Document the evidence needed to accept Founder memory, soak and timed cutoff behavior on hardware.

- Validate controller identity and integer uptime before accepting Founder bench samples.

- Measure client-observed status and workload read peaks separately from device timings in bench reports.

- Release temporary Founder status JSON allocations between fan, catalog and equipment groups.

- Detect Founder reboots in paused-bench recordings using the active boot session ID.

- Add a per-boot correlation ID to Founder status.

- Rotate Founder snapshot downloads with history reads during optional paused-bench workloads.

- Preserve Founder timed digital deadline lag in bench reports and support an offline acceptance limit.

- Validate raw UTF-8 in both Founder profile request readers.

- Enforce the Founder control body limit before copying an oversized request from the HTTP server.

- Reject oversized Founder preview bodies before copying them into application memory.

- Report timed digital deadline counts and timer-observed cutoff lag in Founder status.

- Show Founder MQTT status build and send times and failure counts in System diagnostics and the bounded download.

- Retain Founder snapshot download timing peaks and response count deltas in bench reports.

- Report separate Founder HTTP timing and size peaks for event, signal and configuration downloads.

- Retain Founder MQTT status timing peaks and publish failure deltas in bench reports.

- Measure Founder MQTT status construction and transport send independently of broker session service.

- Report Founder MQTT status snapshot construction failures, packet-size skips and transport failures separately.

- Build Founder event snapshots with one reusable JSON row, including when the event ring is full.

- Preserve Founder preview timings and HTTP response count deltas by route in bench reports.

- Report independent response construction, send and size peaks for the four Founder preview routes.

- Validate decoded Founder command names and IDs before dispatch or acknowledgment.

- Retain Founder HTTP control timing and acknowledgment fallback deltas in the bench recorder.

- Report Founder HTTP control processing time, send time and acknowledgment fallback counts.

- Preserve Founder MQTT command outcomes and count acknowledgment construction and transport failures.

- Preserve the HTTP command result when Founder cannot build the detailed acknowledgment.

- Add the clock-loss setting and live indication to Founder browser automation controls.

- Allow opted-in continuous sensor rules to keep regulating during clock loss in the same valid release.

- Validate and preserve explicit per-output Founder clock-loss settings in equipment configuration and backups.

- Identify Founder automatic configurations that can be evaluated independently of the calendar.

- Use one calendar snapshot for the Founder OLED home clock and next action.

- Report completed and aborted Founder I²C root scans and the age of the last complete inventory.

- Use the same validated Founder clock sample for expiry and the timed MQTT command limit.

- Reject extra data after a Founder command object.

- Copy inbound Founder MQTT commands as a complete bounded payload before parsing.

- Reverify Founder RTC backup settings after a confirmed loss of the RTC address.

- Use one Founder clock sample for status time, next action, execution blocks and timed cooldowns.

- Preserve the Founder timed-run journal timestamp across a backward clock correction during a start.

- Retry Founder MQTT session setup after a failed subscription or availability write.

- Report and record Founder MQTT service time independently of connection time.

- Retain the last complete Founder I²C root inventory when a probe times out.

- Require a complete framed body for Founder JSON control and POST preview requests.

- Match the complete JSON media type on Founder control and POST preview requests.

- Record a Founder sensor-driven pulse interruption in the equipment pass that turns the output off.

- Identify calendar-dependent automation conditions in Founder diagnostics.

- Switch an interrupted timed Founder output off before writing the interruption to NVS.

- Derive the next scheduled action and its tomorrow label from the same calendar snapshot.

- Use one calendar sample when saving timed schedule baselines and when selecting the next scheduled action.

- Use one wall-clock sample per Founder equipment pass for local schedule and rule time.

- Report observed Founder HTTP response and 503 counter changes in offline bench logs.

- Count completed responses and HTTP 503s for Founder status and history.

- Verify the complete JSON and enforce a response budget for saved, draft and replay automation previews.

- Check complete bounded profile previews and send a fixed error if the normal JSON error cannot be built.

- Verify the full equipment configuration before saving it or a timed schedule baseline to NVS.

- Reject incomplete or oversized Founder equipment and virtual-sensor exports before presenting them as backups.

- Check buffered history metadata and summary writes and serve the complete history memory error directly from program memory.

- Bound status response reads in the Founder recorder and decline HTTP redirects.

- Verify all five distinct Founder auxiliary output IDs in paused-bench checks.

- Summarize offline Founder bench logs in one pass with bounded sample retention.

- Check configurable memory floors in offline Founder bench reports.

- Include the Founder status response's build-time, send-call and size peaks in paused-bench reports.

- Release the root status document before allocating the equipment and event documents.

- Verify completion of compact virtual-signal JSON and write it directly into the Founder signals response.

- Reject incomplete fan sections in Founder and V1 HTTP status and V1 configuration responses. Check the closing brace in Founder status.

- Return complete HTTP 503 errors when the Founder event log cannot be written, including when it is part of status.

- Include equipment serialization failures in the Founder's `STATUS_MEMORY` response and remove the temporary equipment JSON string.

- Return complete HTTP 503 errors when the Founder status or signals device section cannot be written. Format device and output decimals without temporary heap strings.

- Return HTTP 503 with `STATUS_MEMORY` if the Founder status `outputs` section cannot be appended completely.

- Return HTTP 503 with `STATUS_MEMORY` when the Founder root status object cannot be built or serialized.

- Reduce status JSON buffer growth by reusing a bounded size estimate from the previous serialization.

- Report status JSON build time, HTTP send-call duration and response size separately on Founder.

- Limit Founder OLED frame writes to two changed pages per regular main-loop pass.

- Report OLED canvas rendering and frame flush timings separately in Founder status.

- Add an optional read-only history workload for paused bench recordings.

- Record per-route history HTTP timings on a paused test bench and summarize independent build, send and response size peaks offline.

- Report build time, HTTP send call duration and body size for each Founder history route.

- Bound live and aggregate history response buffers. Return HTTP 503 when the requested history cannot be serialized completely.

- Show the last completed local calendar month and how many of its hourly intervals the 30-day history still retains.

- Show the last completed local calendar week with valid-data coverage in the 30-day history view.

- Compare the two most recent completed local days and show the change in average only when both days have enough usable history.

- Show yesterday's local calendar-day measurement summary with valid-data coverage in the seven-day history view.

- Report whether each aggregate history bucket had consistent controller time for all its captures.

- Show a five-minute air temperature estimate when recent history supports a stable linear extrapolation.

- Check a selected history window for isolated measurement spikes using a user-entered minimum deviation.

- Use matching saved automation warning limits as a read-only history range when no browser range is set.

- Show a linear trend in the Founder history overview when the selected window has sufficient current measurements.

- Report the last ArduinoOTA transfer error in the Founder status API.

- Verify the expected OTA slot and application boot acceptance in the read-only Founder update check.

- Bound the diagnostics download to 4 KiB and omit malformed or unrecognized status values.

- Include a revision-checked equipment configuration digest in Founder OTA bench comparisons.

- Confirm pending Founder OTA builds only after local settings, output drivers and boot Pause are ready.

- Report the running Founder OTA slot and its SDK boot state in the status API.

- Verify a standalone Founder OTA application offline and match its embedded ELF fingerprint to the running board.

- Report the full Founder ELF fingerprint on ESP32-S3 builds whose SDK shortens the formatted digest.

- Add a read-only Founder OTA check for board identity, paused configuration and the expected firmware fingerprint.

- Verify the merged Founder bootloader against the standalone image and the expected flash settings.

- Verify that the merged first-flash image includes the standalone `boot_app0.bin` at `0xe000`.

- Reject first-flash packages with overlapping partitions, including overlaps outside `ota_0`.

- Reject first-flash packages with empty partition ranges or partitions outside the Founder S3 flash.

- Reject first-flash packages whose `ota_0` partition overlaps another partition.

- Verify that the first-flash application fits the packaged `ota_0` partition.

- Reject first-flash package binaries larger than the Founder S3 flash capacity.

- Show the latest and longest MQTT connection attempts in System and downloaded diagnostics.

- Verify that the merged first-flash image contains the standalone application at its configured offset.

- Reject first-flash packages whose application header targets a different chip.

- Verify a Founder first-flash package offline against its target, offsets and SHA-256 manifest.

- Include MQTT connection attempt timings in bench logs and reports.

- Report the latest and longest Founder MQTT connection attempts in status.

- Distinguish disabled MQTT from unavailable MQTT settings in System diagnostics.

- Allocate the large MQTT packet buffer only when a configured broker is about to connect.

- Set the Founder MQTT TCP transport timeout to one second.

- Move keyboard focus to a device's rule diagnosis when opening it from a warning.

- Show the firmware ELF fingerprint in System and downloaded diagnostics.

- Show a central warning when stored virtual-sensor settings are unavailable.

- Name failed settings checks in the central warning and link to System diagnostics.

- Require the current equipment revision for a save that also sets Pause.

- Mark a bench run unsuccessful whenever the reported controller uptime decreases.

- Expose the running firmware's ELF fingerprint and detect a change during bench recordings.

- Include the internal-heap and main-loop stack low-water marks in bench reports.

- Show the Founder main loop's minimum free stack in status and diagnostics.

- Abort bench recordings if the equipment revision changes or becomes unavailable.

- Reject incompatible portable profiles before showing role candidates.

- After a missing profile save reply, show the equipment revision reported on reconnect and require a new review before another import attempt.

- Refresh the controller's Pause status after it rejects a portable profile save.

- Show the Founder controller's WLAN signal strength in status and diagnostics when available.

- Abort bench recordings when any of the five auxiliary outputs or two PWM fans fails to report zero duty.

- Record and summarize PSRAM counters in the bench soak tool.

- Show free PSRAM, its low-water mark and the largest free block in status and diagnostics.

- Stop building profile candidate lists early when they would exceed the 12 KiB response limit.

- Report invalid UTF-8 or a byte order mark before sending a portable profile from Settings.

- Reject invalid JSON string escapes and unpaired Unicode surrogates in portable profile previews and validation.

- Require standard JSON number syntax in portable profile previews.

- Reject unescaped control characters in portable profile JSON strings.

- Require double-quoted object keys and string values in portable profile previews.

- Reject duplicate JSON fields in portable profile previews.

- Reject extra data after the JSON object sent to either profile preview.

- Reject unknown import request fields and enforce schema-specific JSON nesting limits for portable profiles.

- Report invalid portable automation when first opening a profile for role selection.

- Reject unsupported profile fields and invalid role labels before showing binding candidates.

- Check required profile text fields and the optional firmware requirement before showing a profile preview.

- Validate the required portable profile ID and version in both profile previews.

- Reject portable profiles with missing or invalid safety notes before showing role candidates or an import draft.

- Reject invalid portable automation rules and pulse settings even when the optional device role is unassigned.

- Apply reviewed profile rules while paused after downloading the current equipment backup.

- Review translated profile rules and download the current configuration before import.

- Resolve portable role bindings into a validated local rule draft without saving.

- Preview local role selections for a portable profile file in Settings.

- Preview controller sensor sources and assigned devices that match portable profile roles.

- Define and validate the first portable application profile schema with a role-based ventilation example.

- Optionally filter small curve input changes and limit the curve demand rate.

- Edit and simulate custom curves in the device wizard.

- Support custom multi-point linear demand curves for PWM and 0–10 V automation.

- Choose highest, lowest or first active rule for normal automatic demand.

- Add and remove sibling conditions inside UND and ODER groups in the device wizard.

- Show individual condition results in automation previews.

- Explain nested device conditions in plain language in the wizard.

- Combine sensor rules and daily windows with inclusive local date ranges.

- Restrict daily automation windows to selected start weekdays, including overnight windows.

- Add local daily time-window conditions to automatic rules and historical previews.

- Save, edit and remove advanced conditions in the device wizard using the paused save workflow.

- Persist opt-in condition groups and gate normal automatic demand while preserving limit actions and fallback.

- Evaluate optional nested draft conditions at every historical capture.

- Build and test nested conditions visually in the device wizard simulation.

- Add numeric ranges and offsets to draft conditions and reject time-misaligned sensor pairs.

- Compare draft rule readings against constants or another sensor of the same quantity.

- Evaluate nested AND, OR and NOT conditions in draft automation previews.

- Simulate a device rule draft with recorded measurements directly in the wizard review.

- Replay retained raw measurements against a draft rule configuration through the preview API.

- Enter optional simulated readings directly in the device wizard review.

- Support synthetic readings in the automation draft preview API.

- Explain pending rule delays in automation previews.

- Simulate an unsaved automatic rule from the device wizard review before committing settings.

- Validate and simulate an unsaved automation configuration through the read-only preview API.

- Show the saved automation preview on automatic device and fan cards.

- Add a read-only API preview for saved automatic rule demand.

- Display the primary series analysis target range as a band on the live chart.

- Inspect individual chart captures and values with a touch and keyboard slider.

- Select a shorter live history window for the chart, event markers and CSV export.

- Export the visible live history series as CSV, with missing values left empty.

- Overlay recent controller events on the live history chart using monotonic capture time.

- Compare two live history series of the same measurement on a shared scale with separate summaries and gaps for missing values.

- Add or remove exact-source dashboard cards directly from physical and virtual sensor readings.

- Search the dashboard card picker by measurement or source label.

- Add independent dashboard cards for multiple physical sources of the same quantity.

- Allow named virtual measurements to be added to the dashboard independently.

- Pin a measurement card to a particular physical sensor without changing automation inputs.

- Keep previously detected sensors in the Sensors view when they disconnect, with current values cleared and assignments visible. List configured sensor sources that have not been detected since opening the page.

- Label cached per-sensor readings and assignments when the controller connection is lost.

- Show which enabled automatic devices use each physical sensor reading directly, and list named virtual sensors that depend on it.

- Show per-sensor values, sample age, signal quality and history links on the Sensors page.

- Warn in Overview about missing virtual or unsupported physical rule bindings and link to System diagnostics.

- Reject unsupported physical automation inputs when restoring a device backup.

- Reject unsupported physical input bindings when validating a virtual sensor backup.

- Report unsupported physical rule bindings independently of sensor discovery.

- Report missing named virtual signal bindings in the system status before rule evaluation.

- Summarize valid, unusable and unchecked automation inputs in System.

- Show ready and detected physical sensor counts and the configured virtual sensor count in System and the diagnosis download.

- List unavailable virtual-sensor configuration among the checks in the System view and include its readiness flag in the diagnostics download.

- Allow users to show, hide, resize and reorder measurement cards and retain the layout in their browser. A reset restores the default layout.

- Show history analysis ranges on the matching measurement cards and retain them per controller in browser storage.

- Show the approximately five-minute change and a compact line chart on measurement cards with recent, continuous history.

- Show the sensor type and port on dashboard cards with a current physical measurement.
- Preserve keyboard focus on a dashboard history link when readings refresh.

- Open the matching history series directly from a dashboard measurement card.

- Show two measurement cards side by side on supported phone widths and display the age of the latest reading.
- Keep previously seen measurement cards visible when signals become invalid and label cached readings when the controller disconnects.

- Add a volatile 30-day PSRAM history tier with hourly aggregates.
- Add coverage and weighted statistics for completed 6-hour, 24-hour and 7-day history windows.
- Export a selected aggregate history series as CSV from the web interface.
- Report the ESP32 reset cause and minimum free heap in controller status.
- Keep controller status uptime monotonic across the 32-bit millisecond rollover.
- Keep I²C root transactions isolated if a previously detected mux stops responding.
- Avoid a redundant mux write after RTC and OLED root-bus transactions.
- Expose the most recent and maximum main-loop duration in controller status.
- Report web and USB serial as separate loop stages and retain the peak of each stage.
- Keep the main loop running while the SHT4x prepares serial-number and measurement responses.
- Split SCD41 initialization across two sensor polls to keep the command wait outside the main loop.
- Scan one I²C root sensor address per main loop instead of all eight at once.
  Apply discovered addresses only after a complete scan.
- Configure the VEML7700 without the library's synchronous integration delay, and wait for the first reading across polls.
- Report measured lux-hours, coverage and optional threshold durations in recent light-history summaries.
- Publish named saturation and water vapor partial pressure in status, history and MQTT.
  Both are available to PWM fan rules with the usual stale-signal fallback.
- Allow the named estimated wet-bulb temperature in PWM fan rules.
- Allow measured-pressure and estimated drying potential in PWM fan rules.
- Allow virtual climate signals in automatic 0–10 V fan rules.
- Add a local read-only signals endpoint for physical and named virtual measurements.
- Add a local read-only endpoint for the volatile event log.
- Allow temperature and relative humidity differences in PWM fan rules and protect the comparison reference.
- Allow named CO₂ differences in PWM fan rules and protect bound comparison inputs.
- Allow measured and estimated leaf VPD in PWM fan rules and protect bound inputs.
- Allow configured dew point margin in PWM fan rules and protect its inputs during edits and restore.
- Show leaf VPD, dew point margin and both vapor pressures on the OLED for each named virtual sensor.
- Send only changed OLED pages and resend the full frame after a transfer failure.
- Use 64-byte OLED data payloads on targets with a large enough Wire buffer.
- Send only the changed column range within each cached OLED page.
- Keep the control loop running during the OLED power-on settling interval after hot-plug or reconfiguration.
- Revoke automatic schedule release after brownout, panic or watchdog resets and persist Pause across later boots.
  If the Pause write fails, attempt to revoke the separate operation record.
- Download a compact controller health and memory report from the System view.
- Identify failed configuration checks by subsystem in System and include their readiness in diagnostics.

- Add a weekly PSRAM history tier with up to 336 half-hour buckets per
  series. The overview switches between daily and weekly summaries.

- Add a five-minute daily history tier in PSRAM with per-series API and
  a selectable daily table in the overview.

- Add one-minute and one-hour history summaries and a signed rate per
  minute. Count expected samples at one point per 30 seconds.

- Include the median and population standard deviation in recent history
  summaries and the overview, with the same coverage requirements as the mean.

- Estimate time inside and outside a selected history target range. Periods
  without enough measurements are reported as unknown.

- Summarize a selected history series over 5, 15 or 30 minutes. Results show
  sample coverage, average, range and signed change when supported by the data.

- Turn the encoder in **Climate** to see calculated readings and saved
  named climate sensors in either orientation. Wet-bulb estimates are marked.

- Publish named virtual climate signals in a bounded, non-retained MQTT
  snapshot on the controller's `virtual-signals` topic.

- Use a named dew point or absolute humidity signal in PWM fan rules.
  The controller checks the target and limits and applies the saved
  fallback when the selected sample is unavailable.

- Use a shared named climate signal record for status, history and existing
  air VPD rule input. The web view shows invalid, missing and stale readings
  per quantity. The status API keeps its established fields.

- Compare water vapor mixing ratios to assess ventilation drying potential
  in g/kg of dry air. Measured pressure and explicit standard-pressure
  estimates use separate history series. Backups with this setting use version 6.

- Compare two distinct CO₂ sources in the web UI, status API and RAM history.
  CO₂ source bindings are optional on named climate sensors. Backups that
  include a CO₂ pair use format version 5.

- Compare two named climate sensors in the embedded web UI. Temperature and
  relative humidity differences have independent validity, status and RAM
  history. Virtual sensor backups with a comparison use format version 4.

- Add the Founder S3 repository audit and master roadmap with all 116 feature IDs.
- Share missing, stale and invalid input classification across S3 automation,
  diagnostics and event logging. Keep existing status labels and freshness
  thresholds.
- Document S3 output authority and add host regressions for scheduled pump
  interlocks, interrupted pulse replay prevention and the OTA start callback.
- Resolve physical readings by existing source and quantity IDs. Add sample
  time, age and quality to device signals in the S3 status API.
- Show calculated air VPD, dew point and absolute humidity in the local
  overview. Allow an automatic common source or separately saved
  temperature and humidity assignments.
- Accept an exact sensor's air VPD in PWM fan rules and report its quality
  and stale-input fallback through the existing diagnostics and event log.
- Record per-sensor air VPD in the existing bounded RAM history with gaps
  when the underlying measurements are unavailable.
- Show the configured air VPD preview on the OLED Climate page.
- Save up to eight named virtual climate sensors with exact input pairs
  and stable IDs. Expose their readings in Sensors and the status API.
- Use named air VPD in PWM fan rules and record all three named readings in
  RAM history. Protect rule bindings from source changes and deletion.
- Export and restore named climate sensor definitions in a separate backup.
  Keep earlier source keys and protect new bindings against ID reuse after erase.
- Add dew point margin with a physical temperature and a named dew point.
  Check input types, cycles and dependency depth on save and restore.
- Add leaf VPD with measured or estimated leaf temperature and distinct
  history series for the two input modes.
- Show estimated wet-bulb temperature in the overview, named sensors and
  history. Suppress the estimate outside its supported input range.


### Local controller interface

- Add a guided device setup and edit flow, a measurement history on the overview,
  and direct access to devices from the enclosure diagram.
- Offer only free ports when adding devices. Assign new 0–10 V devices to their
  signal output and retain previously saved paired assignments for compatibility.
- Leave all outputs paused when saving and review affected automations before
  resuming operation. Guide Wi-Fi setup through selection, testing and handover.

### OLED and rotary encoder

- Add SSD1312 and SH1107 profiles, including native 64×128 pixel mapping for SH1107.
  Select the controller, orientation and line offset under System → Display.
- Add an English OLED home screen and detail views for climate, outputs, fans
  and network. Turn to select, press to open or go back, and hold to return home.
- Count complete encoder detents and filter contact bounce. Fast turns are
  limited to one menu step per 140 ms and do not queue delayed steps.

- Show sensor source, sample age and lost-sensor status on the OLED.
- Add a saved idle choice after one minute of encoder inactivity: screen off,
  moving GROVA wordmark, or always on.
- Add timed output tests for both fans and free 5 V, 12 V and 0–10 V connections
  while automation is paused.

- Add daily controls on the OLED: confirmed pause and resume, configured
  device controls and 15-minute overrides for automated lights, fans and
  other non-timed outputs. The timed-device screen offers status and stop.
- Preview the next scheduled action on the home screen and in the web
  overview. Display brightness is saved in Settings and port tests are under
  Service.

### Branch organization

- Rename current development/default branch to `main` and frozen V1 reference to
  `legacy/core-v1`, preserving their commits and all release/freeze tags.
- Refresh local tracking references and clarify current versus historical profiles.

### Engineering workflow

- Run all eight mocked browser acceptance suites in GitHub Actions.
- Standardize LF text line endings and add contributor instructions.

### Repository and documentation — 2026-11-16

- Organize current application and tests under `controller/`; consolidate embedded
  tests under `tests/embedded/` and update build/include/CI references.
- Rename documentation and tools by purpose, preserving build and persisted identifiers.
- Refresh the README around GROVA's purpose, capabilities and hardware, with current
  prototype photographs, website button and a documentation index.

## S3 development checkpoint — 2026-11-16

Recorded installed version: `founder-dev.20261116.1`, source `4c04eaf`.

- Bridge short sensor reading failures using the last valid value of the same source
  without refreshing its timestamp; invalidate after 10 seconds and recover automatically.
- Simplify recent event rows to time and text; keep diagnosis links with current warnings.

## S3 development checkpoints — 2026-11-13

- Add per-device manual, scheduled and sensor-driven control, explicit sensor source
  binding, limits, hysteresis, delays, fallback and flexible fan roles.
- Add daily windows, intervals and bounded watering with persistent execution journals
  and restart protection; retain saved pause and configuration across power loss.
- Add rule diagnostics and central warnings.
- Add RAM event logging/export and measurement history, plus validated equipment/rule
  backup and paused restore without network credentials or execution journals.

See [board bring-up](docs/board-bringup.md) for earlier S3 engineering checkpoints
and outstanding physical acceptance. Entries below describe the legacy V1 line.

## v1.0.1

- Exported the standalone cube firmware into the clean `grova-cube-firmware` repository.
- Documented prototype hardware, pinout, safety notes, configuration, API examples, and roadmap.
- Kept MQTT as an optional interface for later local server, app, or cloud integration.

## v1.0.0

- First verified standalone firmware baseline.
- Added DHT22 temperature/humidity sensing.
- Added OLED display and rotary encoder UI.
- Added grow modes: germination, growth, harvest.
- Added automatic/manual light control.
- Added automatic/manual fan control.
- Added pump schedule, pump test, manual stop, and pump safety limits.
- Added persistent climate targets, warning limits, schedules, pump duration, and fan curve.
- Added OTA updates.
- Added local ESP web UI and versioned HTTP status/control/config APIs.
- Added optional MQTT telemetry, commands, and ACKs.
