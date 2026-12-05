# GROVA master development roadmap

## Übergabe für den nächsten Chat

### Status summary on 5 December 2026

**34 of 116 items (29.3%) have reached software testing or hardware validation in the feature matrix.**
Each row counts once. **94 of 116 items (81.0%)** have at least a partial
implementation. Partial items can contain tested subsets with broader work
or bench acceptance still open.

| Matrix status | Items | Share |
| --- | ---: | ---: |
| Hardware validated | 2 | 1.7% |
| Software tested | 32 | 27.6% |
| Partially implemented | 60 | 51.7% |
| Not started | 22 | 19.0% |

**14 of 116 items (12.1%) have reached their final listed validation milestone.**
These are the two hardware-validated items and twelve software-tested items with
no separate bench check. The other 20 software-tested items carry the **H**
flag for outstanding hardware validation.

Of the 28 P0 items, 3 have reached software-tested status and
25 are partially implemented. The immediate bench gates are listed below.

### Current checkpoint and recent changes

- **PERF-001 / PERF-003 comparison** Memory and HTTP peak comparisons show measured sample counts. Each delta requires complete evidence for that metric in both runs. The paused .190 references recorded minimum free internal heap of 188,832 and 188,684 bytes across all 11 and 61 samples respectively.
- **PERF-003 memory trend** Offline reports compare the first and last five samples of each fully observed free-memory metric in one boot. On the 22-sample Board 1 .248 MQTT run, median free internal heap rose from 185,496 to 185,552 bytes. The median largest internal block held at 163,828 bytes. Both PSRAM medians were unchanged.
- **PERF-003 in progress** Board 2 on Founder .248 started the detached 24-hour server recording on 5 December at 21:10 CET. The first 480.09 seconds covered 17 healthy paused samples and 48 root scans with zero new bus faults or timed cutoffs. Review the server's terminal record, `report.json` and `result.json` after 6 December at approximately 21:10 CET. Keep the current session running. [Server run and acceptance criteria](board-bringup.md#board-2-sensor-soak)
- **PERF-003 recorder validation** The offline report rejects an incomplete append after a terminal record, invalid capture duration or cadence, and a finish time earlier than a recorded observation. An open recording remains readable while its last sample is being written. The reader passed an interim check on Board 2 and a final check on the completed Board 1 MQTT capture.
- **PERF-003 comparison** The offline comparison checks for changes to the controller, ELF, slot, equipment revision and population within either capture. This catches a mid-run increase that leaves the reported minimum unchanged. The 50.09 s and 300.11 s Board 1 references also passed the optional disconnected-MQTT check across all 11 and 61 samples. New recordings retain missing or invalid MQTT telemetry as unknown.
- **PERF-002 / MQTT-003** Host tests interrupt a partial .248 status publish by dropping Wi-Fi or changing the broker. Both verify failure accounting, a new MQTT session and delivery of a fresh status without bytes left over from the previous connection.

- **Board 2 recovery** The owner restored power and Board 2 returned on `.156` in a new boot session. A completed 90.12-second check confirmed Pause, zero duties, both sensors and success on all nine read-only workload routes. [Bench record](board-bringup.md#paused-board-1-read-only-reference-on-5-december-2026)

- **CORE-004 / PERF-003 (P0)** Paused workload reports can require a stable I²C topology, continuing root scans and zero new root-scope or probe transport faults. A new Board 1 capture verified five completed scans with zero new failures. [Validation](software-validation.md#founder-bench-i2c-root-scan-continuity)

- **DIAG-001 / PERF-003 (P0)** Founder .247 exposes a zero digital timer expiry baseline. Offline paused workload reports can require the count to stay unchanged. [Validation](software-validation.md#founder-paused-digital-timer-counter)

- **UI-013 / TEST-003** Founder .246 suppresses follow-on history reads when an in-flight response finishes in a hidden tab. The browser regression checks that a status reply reporting a restart resumes history reads on return. [Validation](software-validation.md#founder-dashboard-background-polling)

- **PERF-003 (P0)** The offline comparison checks fixture and sensor identity before comparing completed captures. The two paused Board 1 references exercised it. [Validation](software-validation.md#founder-comparison-of-paused-bench-captures)

- **PERF-001 / PERF-003 (P0)** Offline bench reports can cap the received HTTP body size for each recorded route. Board 1's retained five-minute reference exercised the daily-route check. [Validation](software-validation.md#received-http-body-limits-in-bench-reports)

- **HIST-005 (P2)** Founder .245 downloads the full cached live-history snapshot as compact JSON for offline analysis. [Validation](software-validation.md#founder-live-history-json-download)

- **INS-005 (P2)** An offline live-history comparison reports sensor medians before and after an observed output change, with checks for overlapping changes and incomplete evidence. [Validation](software-validation.md#offline-comparison-around-an-observed-actuator-change)

- **PERF-003 / TEST-004 (P0)** Board 1 on .190 completed 300.11 seconds of read-only workload with 61 paused samples, 60 successful workload reads and 300 seconds of uptime growth in one boot. Two additional samples passed the reported analog setpoint check. [Bench record](board-bringup.md#paused-board-1-read-only-reference-on-5-december-2026)

- **TEST-005 (P0)** Founder .244 passed the Founder build, controller host tests, all ten browser suites and offline app and first-flash verification. The shared Wi-Fi handover changes passed all three firmware builds on .238.

- **PERF-003 / TEST-004 (P0)** Paused bench captures and reports can require zero setpoints on both analog outputs. [Validation](software-validation.md#founder-analog-setpoints-in-paused-bench-reports)

- **PERF-003 (P0)** Offline reports can require an independently specified controller uptime advance in one boot, with evidence in every status sample. [Validation](software-validation.md#soak-recorder-terminal-record-consistency)

- **OTA-001 (P0)** Founder .244 counts error callbacks since boot. The bench checker can require a newly observed failure and the expected phase on the same paused boot. [Validation](software-validation.md#founder-ota-failure-receipts)

- **NET-002 (P1)** Founder .243 displays the configured OTA mDNS hostname in local System while station-only OTA is ready. Both installed boards resolved from Windows and returned distinct controller IDs after Board 2 power was restored. [Validation](software-validation.md#founder-ota-hostname-in-local-status)

- **HIST-006 (P1) · Software tested** Founder .242 adds typed event categories and combines category and warning filters in the dashboard. The four event areas, severity, valid or unknown time, wrap, deduplication and reboot-safe pagination have software coverage. [Validation](software-validation.md#founder-event-severity-and-warning-filter)

- **HIST-006 / API-002** Founder .241 can bind a paged event request to the current boot session so a reboot invalidates its cursor explicitly. [Validation](software-validation.md#founder-boot-session-checks-for-event-pages)

- **HIST-006 (P1)** Founder .240 classifies retained events by severity and adds a keyboard-operable warning filter. The event export retains all recorded entries. [Validation](software-validation.md#founder-event-severity-and-warning-filter)

- **OTA-002 (P2)** The offline builder creates a new stable or beta catalog from verified images and their embedded versions. [Validation](software-validation.md#founder-ota-catalog-creation)

- **SEC-004 (P0)** First-flash verification requires ordinary files for the manifest and every image, keeping the package self-contained. [Validation](software-validation.md#offline-founder-first-flash-manifest-signature-verification)

- **SEC-004 (P0)** The first-flash verifier can check a detached package-manifest signature. First-flash and OTA signatures use distinct namespaces. [Validation](software-validation.md#offline-founder-first-flash-manifest-signature-verification)

- **SEC-004 (P0)** The offline OTA selector verifies detached Ed25519 catalog signatures against an independently supplied publisher key before checking the release artifact. [Validation](software-validation.md#offline-founder-ota-catalog-signature-verification)

- **API-002 (P1)** Founder .239 classifies shared dashboard layout command failures with stable API error codes. [Validation](software-validation.md#founder-dashboard-layout-command-errors)

- **PERF-003 (P0)** Interim soak reports can detect when an open capture stops producing records. The retained Board 2 log exercised the stale-record check. [Validation](software-validation.md#soak-recorder-terminal-record-consistency)

- **SEC-001 / OTA-001 (P0)** Founder .238 scopes the ArduinoOTA listener and mDNS advertisement to station-only Wi-Fi and reopens them after WLAN recovery. [Validation](software-validation.md#founder-ota-station-only-listener)

- **PERF-003 / DIAG-001 (P0)** Founder .237 counts initialized MQTT sessions. The recorder can qualify one unchanged session across a steady-state workload, including reconnects between status samples. [Validation](software-validation.md#founder-mqtt-session-continuity-in-bench-reports)

- **OTA-001 / OTA-002 / SEC-004** Founder .236 embeds its status version in the application. Offline tools can require the record and compare it with the catalog or running firmware. [Validation](software-validation.md#founder-embedded-ota-version)

- **PERF-002 / PERF-003 (P0)** Founder .235 reports the shared dashboard layout route in snapshot telemetry. The paused recorder can include the route in its workload. [Validation](software-validation.md#founder-shared-dashboard-layout-download-timing)

- **OTA-001 (P0)** Read-only preflight receipts can pin the versioned shared dashboard layout for post-OTA comparison. [Validation](software-validation.md#shared-dashboard-layout-in-founder-ota-receipts)

- **UI-012 (P1)** Founder .234 keeps keyboard focus on a port or device button across status-driven updates. When the focused device disappears, the port editor remains reachable from the next focused control. [Validation](software-validation.md#founder-keyboard-focus-during-port-and-device-updates)

- **PERF-003 (P0)** The recorder writes an explicit operator abort on Ctrl+C. Automated final reports can fail on an incomplete capture without supplying a separate duration floor. [Validation](software-validation.md#soak-recorder-terminal-record-consistency)

- **TEST-005 (P0)** Founder .233 passed all three PlatformIO builds, both host runners, ten browser suites and offline application and first-flash verification.

- **PERF-003 (P0)** Reports can check the first send of an untouched history, snapshot or preview route with an explicit zero baseline and a subsequent measured send counter. [Validation](software-validation.md#founder-preview-response-checks-in-bench-reports)

- **DIAG-001 (P0)** Founder .233 shows incomplete history, preview and snapshot sends by group in System and the bounded diagnostics export. [Validation](software-validation.md#founder-http-route-send-diagnostics)

- **PERF-003 (P0)** Offline reports can qualify Founder preview response peaks and incomplete sends from the controller counters while a separate client runs the preview workload. [Validation](software-validation.md#founder-preview-response-checks-in-bench-reports)

- **PERF-003 (P0)** Offline soak reports check the final elapsed time and reconcile terminal sample, failure and uptime discontinuity counts before qualifying duration. [Validation](software-validation.md#soak-recorder-terminal-record-consistency)

- **PERF-003 (P0)** Offline reports can require unchanged MQTT transport write and receive-limit disconnect counters with complete sample coverage. A short paused Board 1 reference on .190 passed all nine read-only routes and terminal-record checks. [Validation](software-validation.md#mqtt-transport-counter-checks-in-bench-reports) [Bench record](board-bringup.md#paused-board-1-read-only-reference-on-5-december-2026)

- **CFG-003 (P1)** Founder .232 supports an explicit, revision-protected reset of the shared dashboard layout. [Validation](software-validation.md#founder-shared-dashboard-layout-reset)

- **SENS-005 (P2)** Founder .231 offers a trailing median overlay for live measurements, with explicit gap handling. [Validation](software-validation.md#founder-live-history-median-overlay)

- **OTA-002 (P2)** The offline release selector defaults to stable, verifies the selected Founder artifact and requires explicit beta and channel-switch choices. [Validation](software-validation.md#offline-founder-ota-channel-selection)

- **PERF-002 (P0)** Founder .230 bounds the write phase of read-only automation, climate-score and profile previews. [Validation](software-validation.md#founder-preview-socket-write-budget)

- **PERF-002 (P0)** Founder .229 applies the 250 ms socket write budget to history and snapshot bodies and headers. Each route tracks its incomplete sends and the offline report can require zero new failures under load. [Validation](software-validation.md#founder-history-and-snapshot-socket-write-budget)

- **CFG-002 (P1)** Founder .228 exports a bounded dashboard layout backup and previews it before local restore. [Validation](software-validation.md#founder-dashboard-layout-backup)

- **UI-002 (P2) · Software tested** Founder .227 saves and loads a shared card layout with revision checks. Local preferences remain available. Physical memory and latency measurements are open. [Validation](software-validation.md#founder-shared-dashboard-layout)

- **PROF-007 (P2) · Software tested** The offline profile library clones and archives validated files and restores an explicitly selected revision for paused review. [Validation](software-validation.md#portable-profile-revision-comparison)

- **PROF-007 (P2)** The host validator compares portable revisions of the same profile and lists changed metadata fields and role entries. [Validation](software-validation.md#portable-profile-revision-comparison)

- **API-002 / HIST-006** Founder .226 adds bounded event pages with an exclusive sequence cursor. Existing event calls retain their full response. [Validation](software-validation.md#founder-event-snapshot-pagination)

- **API-002 (P1)** Founder .225 and the legacy setup handler add stable Wi-Fi request errors for authorization, throttle, trial, scan and direct access. [Validation](software-validation.md#wifi-setup-http-request-errors)

- **INS-006 (P2)** Founder .224 detects sustained illuminance changes around a selected threshold and shows the neighboring readings. [Validation](software-validation.md#founder-sustained-illuminance-changes)

- **VS-005 (P2)** Founder .223 estimates sampled lux-hours for the last two completed local days with at least 75% coverage. Photon budgets remain open. [Validation](software-validation.md#founder-sampled-calendar-day-illuminance-exposure)

- **OLED-002 (P2) · Software tested** Founder .222 can rotate Home, Climate, Outputs and Fans while idle. Controller faults take priority. An encoder turn or press restores the previous screen. [Validation](software-validation.md#founder-idle-oled-carousel)

- **PERF-003 (P0)** Offline reports can cap client HTTP read time independently for status, history and snapshot routes. The retained Board 2 recording exercised the check. Board 1 still reported Pause, zero configured equipment and no broker session. [Validation](software-validation.md#client-http-read-limits-in-bench-reports)

- **SEC-004 (P0)** The first-flash verifier bounds manifest reads to 16 KiB and rejects duplicate fields in the manifest and its component entries. [Validation](software-validation.md#founder-first-flash-manifest-bounds)

- **SEC-004 (P0)** The first-flash verifier checks the standalone bootloader segment layout and image checksum and rejects partitions in the reserved bootloader and partition-table area. The actual .221 package and 135 Python tests passed. [Validation](software-validation.md#founder-bootloader-segment-and-checksum-verification)

- **SEC-004 (P0)** Offline verification requires the partition table checksum and erased padding after its end marker. The .221 first-flash package passed the check. [Validation](software-validation.md#founder-first-flash-partition-checksum-and-padding)
- **TEST-005 (P0)** Founder .221 passed the Founder build, controller host suite and all ten browser suites locally. GitHub PlatformIO also passed for .221. The refreshed offline package and 136 Python tests passed locally after the packaging changes. [Passing .221 GitHub run](https://github.com/grovahome/grova-cube-firmware/actions/runs/47496941240)

- **API-002 (P1)** Founder .221 distinguishes profile validation, firmware incompatibility, stale equipment revision and unavailable previews. [Validation](software-validation.md#founder-http-request-error-codes)

- **API-002 (P1)** Founder .220 adds machine-readable codes for operational HTTP request checks while retaining the status and acknowledgment fields. [Validation](software-validation.md#founder-http-request-error-codes)
- **TEST-005 (P0)** Founder .220 passed the Founder build, controller host suite and route checks locally. The earlier .217 GitHub run failed in the browser suite after compilation. Both .218 GitHub runs passed. [Failed .217 run](https://github.com/grovahome/grova-cube-firmware/actions/runs/47495719516) [Passing .218 run](https://github.com/grovahome/grova-cube-firmware/actions/runs/47496004937)

- **PERF-003 (P0)** The offline report can qualify a broker session in every status sample during a steady-state workload. [Validation](software-validation.md#founder-mqtt-session-coverage-in-workload-reports)

- **HUB-003 (P3) · Software tested** Founder .219 loads checksum-verified curated examples from the controller. It checks package metadata and sends a selected example through the existing role review and paused import. [Validation](software-validation.md#founder-bundled-profile-catalog)
- **TEST-005 (P0)** Founder .219 passed all three PlatformIO builds, the controller host suite, all ten browser suites, route and JavaScript checks, and 131 Python tests.

- **UI-012 (P1)** Founder .218 adds a keyboard skip link to the current content and a visible textarea focus outline. The Founder build, embedded JavaScript and all ten browser suites passed. The physical phone and screen-reader audit remains open. [Validation](software-validation.md#founder-keyboard-skip-link)

- **DIAG-001 (P0)** Founder .217 shows incomplete HTTP status sends since boot in System and in the bounded diagnostics download. [Validation](software-validation.md#founder-http-status-send-diagnostics)
- **PERF-003 (P0)** Offline reports distinguish missing, aborted and short recordings and show the last observed wall-clock time. [Bench report](board-bringup.md#board-2-sensor-soak)
- **TEST-005 (P0)** Founder .217 passed all three local PlatformIO builds, ten browser suites, embedded JavaScript syntax and 131 Python tests.

- **INS-003 (P2) · Software tested** Founder `.216` adds a read-only climate score with configurable ranges and weights for up to three exact series. It explains the contributions and withholds the score if any series lacks coverage. [Validation](software-validation.md#founder-weighted-climate-score)
- **TEST-005 (P0)** The `.216` checkpoint passed all three PlatformIO targets, both host runners, ten mocked browser suites, embedded JavaScript, 131 Python tests and the catalog validator.

- **HUB-001 (P2) · Software tested** CI and both production Founder profile previews pass shared schema-1 conformance cases. The host validator can check the same target firmware version as the controller. Unknown schema revisions are rejected before preparing a draft. [Validation](software-validation.md#founder-portable-profile-conformance)

- **HUB-002 (P2) · Software tested** The Git-tracked catalog indexes all four curated profiles with versioned metadata, licenses and checked SHA-256 digests. CI validates the index and each package. The documented pull-request workflow covers review of new library entries. [Catalog](../profiles/catalog.json) [Validation](software-validation.md#founder-profile-catalog)

- **Board checkpoint** Board 1 (.115) runs Founder .190 in ota_1. Board 2 (.118) remains on Founder .156 with the same boot ID. The 4 December capture ended at Windows shutdown after 57,060.06 seconds and 1,903 healthy samples. The 5 December retry ended with its command session. The owner accepted the 24-hour uptime test. The 5 December read showed 46 h 23 min of uptime in the same boot session. Workload measurements cover the recorded 15 h 51 min. [Bench record](board-bringup.md#board-2-sensor-soak)
- **CFG-001 / DIAG-004 (P0)** `.214` lets an explicit Pause repair a corrupt operation-intent record. The browser uses the existing Pause retry, keeps operation paused and requires a separate review to release it. [Validation](software-validation.md#founder-operation-intent-repair)
- **PERF-002 / PERF-003 (P0)** Offline reports can require firmware build, send and byte limits per read-only route. Board 2's retained evidence exercised the check with a since-boot status send peak of 3.94 s and a build peak of 17.8 ms. [Validation](software-validation.md#founder-http-response-limits-in-bench-reports)
- **PERF-002 (P0)** `.215` gives both status aliases one socket write budget for the header and body. The controller host verifies timeout, connection close and recovery. [Validation](software-validation.md#founder-status-socket-write-budget)
- **PERF-003 (P0)** The recorder retains incomplete status send counts, and the offline report can require complete evidence of zero new failures. [Validation](software-validation.md#founder-status-socket-write-budget)
- **TEST-005 (P0)** `.215` passed the Founder build, both host runners, ten browser suites and route checks. The standalone application and first-flash package passed offline verification.
- **CORE-005 / CFG-001 (P0)** `.213` persists both Pause records before saving fan settings. A fresh release from Pause closes the stored Rest gate before replacing the operation intent, then saves zero fan requests and commits the release. Host tests exercise split records and cold restart followed by explicit retry. [Validation](software-validation.md#founder-pause-and-release-write-order)
- **TEST-005 (P0)** The `.213` checkpoint passed all three local PlatformIO targets, both host runners, ten browser suites, embedded JavaScript and 124 Python tests. The standalone application and first-flash package passed offline verification.
- **PERF-002 (P0)** A temporary authenticated broker on the bench PC accepted paused Board 1 on `.190` and delivered status and virtual signals to a subscriber. The populated `.212` measurement is pending. [Live reference](board-bringup.md#bench-availability-on-4-december-2026)
- **PERF-002 / PERF-003 (P0)** Offline reports can check selected loop stages with independent limits and complete sample coverage. [Validation](software-validation.md#founder-loop-stage-limits-in-bench-reports)
- **TEST-005 (P0)** The branch CI passed for `fd4be7d` (Founder `.212`). The same checkpoint passed all three local PlatformIO targets, the controller host suite, ten browser suites and 124 Python tests. The first-flash package was assembled from the clean source checkpoint and verified offline. [Branch CI](https://github.com/grovahome/grova-cube-firmware/actions/runs/47381062240)
- **DIAG-001 (P0)** `.212` shows compact MQTT status sends in System and the allowlisted diagnostics download. [Validation](software-validation.md#founder-compact-mqtt-status-diagnostics)
- **CORE-005 / DIAG-004 (P0)** `.211` reports an incomplete Pause save while outputs stay off. The browser retries Pause and exports the warning. [Validation](software-validation.md#founder-incomplete-pause-persistence-warning)
- **PERF-003 (P0)** The offline broker report can require full status publishes throughout the qualified workload without a new compact fallback. [Validation](software-validation.md#founder-full-mqtt-status-qualification-in-offline-reports)
- **PERF-001 / MQTT-001** `.210` sends a marked operational MQTT summary when a full status exceeds the packet budget and counts successful summary sends. Full local status keeps equipment and events. [Validation](software-validation.md#founder-compact-mqtt-status-under-the-packet-budget)
- **OTA-001 / CFG-002** The read-only OTA checker records and compares the named virtual-sensor digest with its revision pinned across the export. Board 1 passed the same-boot equipment and virtual-sensor comparison. [Validation](software-validation.md#founder-virtual-sensor-ota-receipt)
- **SENS-001 / VS-002** `.209` uses one evaluation time for named virtual inputs and shares the physical snapshot timestamp in Status, Signals and history. [Validation](software-validation.md#founder-named-virtual-signal-evaluation-time)
- **SENS-001 (P0)** `.208` aligns selected aliases, environment shorthand and the physical climate preview with the device-row timestamp. Stale aliases retain source and age and omit a measurement value. [Validation](software-validation.md#founder-shared-timestamp-for-status-signal-quality)
- **SENS-001 (P0)** `.207` uses one monotonic time for physical sensor status rows and both physical history visitors. [Validation](software-validation.md#founder-consistent-physical-signal-freshness-snapshots)
- **SEC-004 / OTA-001 (P0)** The first-flash verifier also requires a usable secondary OTA slot sized for the packaged application. [Validation](software-validation.md#founder-secondary-ota-slot-in-first-flash-packages)
- **PERF-003 (P0)** The offline broker report can require complete failure counters and zero new status or virtual-signal snapshot failures. [Validation](software-validation.md#founder-mqtt-snapshot-failure-checks-in-offline-reports)
- **TEST-005 (P0)** The workflow pins Python 3.11 and PlatformIO Core 6.1.19 to the locally validated toolchain.
- **DIAG-001 / SEC-003 (P0)** `.206` shows separate MQTT status and virtual-signal publish counts and timings in System and the allowlisted diagnostics download. [Validation](software-validation.md#founder-mqtt-publish-diagnostics-in-system)
- **OTA-001 (P0)** The read-only checker can require a new boot relative to preflight and valid health across the equipment export. The paired positive and negative checks ran on paused Board 1. [Validation](software-validation.md#founder-post-update-boot-and-health-checks)
- **SEC-004 / OTA-001 (P0)** The offline first-flash verifier checks the reserved two-sector OTA data region and the size of `boot_app0.bin` against it. [Validation](software-validation.md#founder-first-flash-ota-metadata-layout)
- **CORE-005 / CORE-002 (P0)** `.205` lets a dispatched global Pause or Stop all cancel automatic recovery during a Wi-Fi trial or OTA inhibit. The host verifies the OTA latch and Pause through restart. [Validation](software-validation.md#founder-explicit-pause-during-output-interlocks)
- **MQTT-002 (P0)** `.204` retains boot-bound MQTT command IDs through expiry, even when other commands fill the ordinary duplicate cache. Stamped stops remain available when every output reservation is in use. [Validation](software-validation.md#founder-mqtt-output-replay-window)
- **SEC-002 (P0)** `.203` applies same-origin checks to control and all three operational POST previews when a browser supplies an Origin. Host checks cover rejection before body reads, matching-origin dispatch and a local client without Origin. [Validation](software-validation.md#founder-operational-post-origin-checks)
- **SEC-003 (P0)** `.202` keeps the board IP and broker configuration details in local status. MQTT retains the boot ID and equipment revision for command binding. [Validation](software-validation.md#founder-mqtt-status-privacy)
- **PERF-003 / MQTT-001 (P0)** `.201` records independent successful MQTT status and virtual-signal sends. An offline report can require progress and cap each send peak separately. [Validation](software-validation.md#founder-mqtt-publish-qualification)
- **MQTT-002 (P0)** `.200` requires the current boot session for MQTT output-enabling commands and RTC configuration. Stamped stops still work without a boot ID. The existing legacy dashboard needs a Founder command adapter before it can release operation over MQTT. [Validation](software-validation.md#founder-required-mqtt-boot-session)
- **PERF-003 (P0)** the recorder retains per-sample output evidence. A fresh Board 1 log passed the independent Pause and all-seven-zero check. [Validation](software-validation.md#founder-recorder-output-evidence)
- **CORE-005 / TEST-003 (P0)** `.199` binds browser operation release to the reviewed boot session and equipment revision. A change disables the open confirmation, and stale requests fail at dispatch. [Validation](software-validation.md#founder-reviewed-operation-release)
- **TEST-005 / SEC-004 (P0)** `.199` passed the Founder build, controller host and browser checks. The verified first-flash package was assembled from clean commit `2bbe219`. The latest completed branch CI at this checkpoint passed for `6d4795f`; the `.199` run was still in progress at the recheck. [Package](software-validation.md#founder-reviewed-operation-release) [Branch CI](https://github.com/grovahome/grova-cube-firmware/actions/runs/47326348657)
- **PERF-003 (P0)** `--report --interim` checks sample health and all selected limits through the latest complete row of an open recording. Board 2 passed the interim checks. The 24-hour command still requires the completed recording. [Validation](software-validation.md#founder-interim-soak-checks)
- **MQTT-001 / PERF-002** `.198` counts and measures status and virtual-signal MQTT snapshots independently. The host acceptance covers caps, separate timing, failures and recovery. [Validation](software-validation.md#founder-virtual-mqtt-telemetry-acceptance)
- **SENS-002 / VS-002** software acceptance covers same-address mux lanes, exact restored VPD inputs, alias changes and recovery without implicit remapping. [Validation](software-validation.md#founder-exact-sensor-and-virtual-binding-acceptance)
- **PROF-004** four curated examples pass schema validation and the paused Founder binding preview. Their guides describe the assumptions and hardware limitations. [Validation](software-validation.md#founder-curated-profile-examples)
- **HIST-004 / PERF-002 / PERF-003 (P0)** `.197` exposes capture timing and count independently of history HTTP. The offline report can require observed captures and a since-boot peak cap. [Validation](software-validation.md#founder-history-capture-timing)
- **HIST-002** software acceptance covers coverage, rollover and clock correction on all three aggregate tiers. Persistence and long-running physical qualification remain open. [Validation](software-validation.md#founder-aggregate-retention-acceptance)
- **UI-004** `.196` completes software acceptance of source-specific sensor status and removal impact. The editor names direct and affected dependent rules before removal. [Validation](software-validation.md#founder-sensor-dependency-acceptance)
- **DIAG-004 (P0)** `.195` completes software acceptance of startup checks. Corrupt optional climate inputs and targets use defaults and produce a repairable warning. The host distinguishes missing optional hardware or an unavailable clock from storage and output failures that block release. [Validation](software-validation.md#founder-startup-diagnostics-acceptance)
- **TEST-005 (P0)** the branch CI run for `.192` passed all three targets, host and browser suites, route and profile checks, offline package verification and the compile-only legacy pump job. The first-flash package also verified locally from the clean source commit. [Validation](software-validation.md#founder-ci-acceptance)
- **UI-006 / UI-012** `.194` completes software acceptance of the nested condition editor. Keyboard add and touch removal place focus on a usable condition operator. [Validation](software-validation.md#founder-nested-condition-editor-acceptance)
- **HIST-004 / PERF-002 (P0)** `.193` prunes the live history ring using one retained count per series. Each capture checks at most 64 outgoing slots for expiry. [Validation](software-validation.md#founder-history-ring-pruning)
- **PERF-001 / PERF-003 (P0)** Board 1 passed a 100.11-second paused reference with nine read routes, 21 healthy status samples and three valid sensors. The representative equipment and broker measurements still require their bench fixtures. [Board measurements](board-bringup.md#bench-availability-on-4-december-2026)
- **UI-001 / UI-007 / UI-008** `.192` completes software acceptance for responsive measurement cards, the single- and dual-series chart and its event timeline. The chart exports the plotted aggregate means, and event markers update with status and show the recorded event number. [Validation](software-validation.md#founder-dashboard-cards-and-chart-acceptance)
- **UI-013 / TEST-003** `.191` suspends timed dashboard requests while the tab is hidden. Returning requires a fresh status response before controls are available and detects restarts from the controller boot session. [Validation](software-validation.md#founder-dashboard-background-polling)
- **TEST-005 / SEC-004 (P0)** the current `.190` checkpoint passed all three PlatformIO targets, Founder host coverage, ten browser suites, 111 Python controller tests and portable profile validation. The first-flash package built from clean commit `77fbaf7` passed offline verification. [Validation](software-validation.md#founder-aggregate-ranges-in-the-measurement-chart)
- **UI-007 / HIST-002** `.190` switches the existing chart between live values and the 24-hour, seven-day and 30-day aggregate tiers. The evaluation and target controls can be collapsed. [Validation](software-validation.md#founder-aggregate-ranges-in-the-measurement-chart)
- **NET-003 / UI-010 (P0)** `.189` offers an explicit, verified hardware-clock write from paused local setup. Failed writes retain the running time, and NTP retains priority on return. [Validation](software-validation.md#founder-explicit-manual-hardware-time)
- **CORE-006 / CFG-001 (P0)** `.188` validates the exact persisted equipment record with the strict JSON reader and allocates only its stored length. Host tests cover recovery and Pause on corrupted records. [Validation](software-validation.md#founder-exact-stored-equipment-json)
- **PERF-003 (P0)** the recorder report checks wall-clock sample gaps independently of elapsed gaps. The active Board 2 sample passed both interim checks. [Validation](software-validation.md#founder-recorder-wall-clock-coverage)
- **PERF-002 / MQTT-001 (P0)** `.187` spreads periodic status and virtual-sensor sends across separate loop passes. Host tests cover independent fallbacks and reconnect; live broker timing remains open. [Validation](software-validation.md#founder-mqtt-publishes-at-most-one-periodic-snapshot-per-pass)
- **SEC-004 / TEST-005 (P0)** the first-flash verifier checks the complete OTA application and erased gaps outside the declared components. Package staging protects the existing destination from validation failures. All 110 Python controller tests passed. [Validation](software-validation.md#founder-first-flash-application-integrity-and-erased-gaps)
- **UI-010 / TEST-003** `.186` hands off first-time network setup to device assignment, an optional profile and explicit operation review. Browser tests cover the paused flow and read-only navigation. [Validation](software-validation.md#founder-guided-setup-handoff)
- **UI-010 / NET-001 / SEC-001** `.185` saves a paused direct Wi-Fi setup, exposes the controller on the protected AP and changes to station mode only after a successful home Wi-Fi trial. Host and browser checks cover the new flow. Phone and radio acceptance remain open. [Validation](software-validation.md#founder-direct-access-commissioning)
- **PERF-001 / HUB-004 (P0)** `.184` generates profile candidates from cached source quality and builds the import draft in the response document. Host coverage includes the larger catalog, stale sources, response caps and paused import. [Validation](software-validation.md#founder-profile-preview-memory)
- **PERF-001 (P0)** `.183` builds compact virtual-sensor snapshots for Signals and MQTT one row at a time. The eight-slot host fixture verifies the compact response and recovery after an eighth-row write failure. [Validation](software-validation.md#founder-compact-virtual-sensor-snapshot-memory)
- **PERF-003 (P0)** bench reports reject concatenated recordings and preserve interim inspection. The recorder checks typed health during preflight. All 107 Python controller tests passed. [Validation](software-validation.md#founder-bench-recording-boundaries)
- **PERF-003 / PERF-002 (P0)** offline reports can qualify observed MQTT TCP, handshake and worker stack limits and require an active-session sample. The recorder and report count empty workload responses as errors. All 105 Python controller tests and portable profile validation passed. [Validation](software-validation.md#founder-broker-bench-report-limits)
- **NET-003 / TEST-003 (P0)** `.181` confirms browser time in System and sends it to the paused controller with the current boot ID. [Validation](software-validation.md#founder-browser-time-while-paused)
- **NET-003 (P0)** `.180` offers a local paused command for temporary manual time. A valid NTP update replaces this monotonic source. [Validation](software-validation.md#founder-paused-manual-time)
- **DIAG-001 / PERF-003 (P0)** `.179` includes rejected MQTT frames in System, diagnostics exports and the bench recorder. Legacy samples retain their existing receive deadline metrics. [Validation](software-validation.md#founder-mqtt-rejected-frame-diagnostics)
- **PERF-002 (P0)** `.178` assembles connected MQTT frames across loop passes with a byte budget per pass and a separate incomplete-frame deadline. [Validation](software-validation.md#founder-incremental-mqtt-receive)
- **PERF-001 / HUB-004 (P0)** `.177` constructs the equipment backup and profile import configuration without producing an intermediate backup string. [Validation](software-validation.md#founder-direct-equipment-backup-construction)
- **PERF-002 / MQTT-002 (P0)** `.176` reuses the command reader's validated ID in MQTT acknowledgments. Outcome and fallback acknowledgment tests pass with simulated transport. [Validation](software-validation.md#founder-single-pass-mqtt-command-decoding)
- **CORE-006 / CFG-001 (P0)** `.175` validates complete equipment and backup identifiers before storage and uses strict JSON for automation drafts. Timed device commands also validate the whole event ID before reservation. [Validation](software-validation.md#founder-equipment-identity-and-draft-validation)
- **OTA-001 (P0)** the bench OTA check verifies that the identity, boot session, running slot and paused state match on both sides of a successful equipment export. The read-only check passed on board 1. [Validation](software-validation.md#founder-ota-equipment-read-and-boot-session)
- **SEC-002 (P0)** `.174` checks the complete decoded MQTT settings before writing storage or disconnecting a session. [Validation](software-validation.md#founder-mqtt-settings-text-validation)
- **SEC-002 / CORE-006 (P0)** `.173` shares one strict JSON object reader across Founder control and portable profile previews. Invalid syntax, malformed Unicode and duplicate keys are rejected before a command can change state or consume its ID. [Validation](software-validation.md#founder-shared-strict-json-intake)
- **PERF-001 / TEST-004 (P0)** both `.156` boards had zero configured slots and rules in the pinned preflight. Board 2 now has two sensors and a fixed location. The populated memory measurement still needs the equipment configuration, verified supply and load isolation. [Bench record](board-bringup.md#memory-margin-bench-availability-on-3-december-2026)
- **PERF-003 (P0)** offline reports independently pin board, ELF, slot, revision and boot session across all samples, in addition to inventory floors and exact sensor sources. Board 2's first 62 samples matched its expected boot session. [Boot verification](software-validation.md#founder-pinned-bench-boot-session) [Source qualification](software-validation.md#founder-exact-sensor-qualification)
- **PERF-002 (P0)** `.171` runs both TCP dialing and the MQTT broker handshake in the connection worker. The control loop picks up the finished session and owns subscription, commands and telemetry. Live broker timing and stack margin remain open. [Worker validation](software-validation.md#founder-mqtt-handshake-worker)
- **DIAG-001 / PERF-003 (P0)** System and the soak recorder now distinguish DNS, TCP and broker handshake and retain the connection worker stack margin. [Diagnostics validation](software-validation.md#founder-mqtt-connection-phase-diagnostics)
- **DIAG-001 (P0)** System and the diagnostics export show broker lookup and transport counters plus timed digital cutoff counts and firmware lag. The browser fixtures reject invalid or private fields. [MQTT transport diagnostics](software-validation.md#founder-mqtt-transport-diagnostics-in-system) [Digital cutoff diagnostics](software-validation.md#founder-digital-cutoff-diagnostics-in-system)
- **DIAG-004 / CORE-004 (P0)** `.162` reports the first prerequisite blocking a pending automatic restart. Host and browser tests cover waiting for time, setup, and the absence of a blocker after the waiting state ends. [Resume diagnostics](software-validation.md#founder-pending-resume-diagnostics)
- **HUB-004 / CORE-006 (P0)** the portable schema and Founder previews agree on integral numeric values. Local drafts store validated portable integer fields as integers. [Profile validation](software-validation.md#founder-portable-profile-integer-compatibility)
- **TEST-005 (P0)** the controller host suite runs checked-in portable examples through the Founder HTTP bindings preview in Pause. Schema coverage continues in the package validation job. [Profile example coverage](software-validation.md#founder-portable-examples-through-http)
- **HIST-004 / PERF-003 (P0)** the `.165` dashboard shows mini-history sample progress after restart. The bench report can enforce a coverage gap separately for each workload route, including the beginning and end of a completed run. [Mini history](software-validation.md#founder-mini-history-warm-up) [Workload coverage](software-validation.md#founder-workload-route-cadence-in-offline-reports)
- **NET-003 (P0)** `.166` checks the RTC calendar range before writeback, reports RTC read success and identifies an invalid clock snapshot as having no time source. Clock tests cover the hardware boundary and periodic work across millisecond wrap. [Clock validation](software-validation.md#founder-rtc-calendar-boundary-and-timing)
- **MQTT-002 (P0)** Founder rejects retained MQTT frames at intake and exposes a discard count. Since `.168`, clients can bind HTTP or MQTT commands to the observed boot session. [MQTT intake](software-validation.md#founder-retained-mqtt-frame-rejection) [Command boot binding](software-validation.md#founder-command-boot-binding)
- **SEC-001 (P0)** `.169` keeps normal status, history and snapshot data off the setup interface. The provisioner continues to use its existing WLAN routes. [Setup interface validation](software-validation.md#founder-setup-interface-data-boundary)
- **PERF-001 / PERF-003 (P0)** status builds one temporary row at a time for equipment and named virtual sensors. Reports can pin board, build, slot and revision and require equipment, rules, sensors, memory, cadence, loop timing, route coverage, HTTP counts and duration. The `.92` read-only reference reached all nine routes in 100.08 seconds with zero read errors. [Status validation](software-validation.md#founder-virtual-sensor-row-status-memory)
- **PERF-002 / CORE-004 / SENS-001 (P0)** AHT20, BME280 and VEML7700 initialization yield across sensor passes. SCD41 polls at a bounded cadence, and root discovery requires mux isolation and a complete initial inventory. Selected signals expire during root scans. System reports mux state, scan age and faults. [Sensor architecture](architecture.md#i2c-devices)
- **CORE-002 / NET-003 / DIAG-002 (P0)** simulated coverage verifies digital cutoff retention, Pause on unknown resets, valid RTC writeback and both analog test ports' cooperative stop. [Pulse and reset](software-validation.md#founder-pulse-cutoff-and-unknown-reset-handling) [Clock](software-validation.md#founder-sntp-and-rtc-writeback-range) [Analog ports](software-validation.md#founder-scan-freshness-and-analog-port-tests)
- **Next · PERF-003 (P0)** Retrieve and qualify the running Board 2 sensor and HTTP workload after its 24-hour window. The earlier uptime acceptance stands. [Soak criteria and server path](board-bringup.md#board-2-sensor-soak)
- **PERF-001 / TEST-004 and PERF-002 (P0)** Board 1 passed the representative memory check on .190 and the populated MQTT workload on .248 after the snapshot write fix. [Memory and broker measurements](board-bringup.md#board-1-populated-memory-and-mqtt-workloads-on-5-december-2026) · [MQTT acceptance](board-bringup.md#perf-002-fix-and-hardware-acceptance-on-founder-248)

Audit baseline: `4fa7c7a` on GitHub `main`, dated 29 November 2026.
Target: `grova_founder_s3` on the GROVA Core ESP32-S3. The historical
`founder-dev.20261125.1` checkpoint and later board installs are recorded in
[board bring-up](board-bringup.md).
This document is the feature matrix and the prioritized implementation backlog.

## Product boundary

GROVA Core is the product. The Cube demonstrates one environment. The same
local controller should support growing, water and air management, terrariums,
storage and monitoring across supported hardware. Application-specific behavior
belongs in declarative profiles and explicit sensor and equipment bindings.
Core control, configuration and history work locally. Optional MQTT, integrations
and profile sharing extend local operation. Profile sharing never gates it.

## Repository audit and evidence

| Area | Verified baseline and decision |
| --- | --- |
| Build and boundaries | [PlatformIO](../platformio.ini) selects the integrated S3 app, isolated S3 bring-up and separate V1 reference. Review `src/controller/` first; shared fan, signal, Rest and WLAN sources also affect V1. Keep legacy-only MQTT, pump and grow-mode features out of S3 status claims. |
| Hardware | [Board definition](../include/boards/grova_core_s3.h) and [schematic and pinout](hardware/core-s3/README.md) identify the N16R8, TCA9548A, RV-3032 and fixed output capabilities. Switches use GPIO4/5/6 (12 V / 5 V / 12 V), analog GPIO7/40 and PWM/tacho GPIO10–13. Verify the actual assembly and electrical limits before changing or energizing any interface. ADC, 1-Wire, RS485, UART and protection pins require feature-specific qualification. |
| Sensor ownership | `devices.cpp` owns bounded physical probing and exact readings keyed by type, mux lane and I²C address. `signal_registry.cpp` holds six selected quantities. Rule source bindings and history series use exact instances. Build a common resolver around these paths before adding an evaluator or changing any persisted IDs. |
| Actuator ownership | `equipment.cpp` owns assignment, modes and lifecycle; `outputs.cpp`, `timed_digital.cpp` and the shared fan driver own actuation. OLED service tests are a bounded exception while paused. Retain the independent timed digital cutoff and evaluate generic output, fan and service paths together. |
| Rules and state | [Automation](automation.md), [scheduling](scheduling.md) and [command safety](command-safety.md) describe existing limits, hysteresis, priority, sensor fallback, local intent and timed journal. Board-specific safety OFF during boot/setup/OTA differs from a validated running fallback. Sensor regulation currently also depends on valid time in the coordinator. |
| Persistence and history | [History and backup](history-backup.md) documents schema/revision, paused restore and a RAM ring. Equipment payload is capped at 12 KiB and backup handling at 16 KiB. Per-actuator rule cap is six, daily plan cap eight slots, event ring 64 records. Recent history has 120 captures at 30 s and 64 series. No persistent time-series storage is implied. |
| Local interfaces | Embedded web status/control, history and configuration routes, device/WLAN wizards, responsive layout and [OLED/encoder controls](display-ui.md) are present. The versioned [API](api.md) distinguishes Founder routes from V1. OLED and HTTP share the application policies where possible. |
| Network and trust | `wifi_ota.cpp`/`wifi_web.cpp` implement protected provisioning and retries. `controller/network.cpp` implements optional MQTT telemetry, status, acknowledgement and commands. Normal LAN writes rely on network trust. HTTP request checks and MQTT deadlines are different concerns from authentication, encryption and reboot-safe replay protection. |
| Releases and evidence | [Changelog](../CHANGELOG.md), [validation](software-validation.md) and [hardware record](board-bringup.md) separate new features, simulated tests and real checkpoints. USB/OTA, I²C and some RTC/WLAN checks exist. Full loads, analog calibration, tachometer faults, recovery and soak tests remain open. |
| Quality assurance | [Test guide](../tests/README.md) and [CI](../.github/workflows/platformio.yml) cover host, browser and builds of all environments. The embedded legacy pump job compiles only. CI passing is software evidence. |
| Board blockers | The H2/U10-EN supply issue and GPIO46/R58 strap interaction remain board-specific acceptance items. A successful USB flash alone does not close manual recovery or supply-path validation. See [bring-up](board-bringup.md#1-power-and-boot). |

## Architectural decisions to resolve first

- **Authority and state.** Output ownership, manual requests, scheduled rules,
  inherited fan priorities and paused test intents need one authority diagram.
  Document which demands may coexist, when a fault can apply a validated
  fallback and when actuation is always inhibited.
- **Signal addressing.** Existing display aliases and exact rule bindings
  serve different purposes. Preserve the persisted source strings while a
  stable instance+quantity key and quality contract are introduced. Define
  the change policy for physically replaced modules before assigning new IDs.
- **Time and failure boundaries.** Keep safety cutoffs on monotonic time.
  Split calendar eligibility from signal availability before attempting
  offline sensor-only control. Measure cooperative loop blocking before adding
  asynchronous services or more simultaneous clients.
- **Configuration and trust.** A board backup, a portable profile and
  diagnostic evidence have separate scopes. Design local authorization and
  compatible migration before turning profile import or new remote actions
  into actuation paths.

## Matrix legend

Status is the strongest demonstrated milestone for the stated scope.
**Not started**, **Partially implemented**, **Implemented**, **Software tested**,
**Hardware validation pending**, **Hardware validated** and **Blocked** distinguish
implementation, tests and measured evidence. A row with **H** still needs the
listed bench evidence even when its current subset has passed software tests.
An implementation-only or compilation-only result does not count as a test.
Published hardware claims need observations for the relevant build, board and load.

Flags: **G** technical foundation available, **N** feature absent, **S** software
test missing for the target scope, **H** hardware validation missing, **A**
architecture decision needed. “Already fully available” is assessed per explicit
subset, for example the current bounded RAM history and equipment backup.
A broad row can remain partial even when those subsets are fully available.
The tests column specifies what must pass to close the row. The hardware column
uses — for work with no distinct bench gate beyond its dependencies.

P0 = safety, stability, architecture; P1 = core customer value; P2 = maturity;
P3 = long-term. Dependencies are sequencing prerequisites for the next slice,
not a requirement to finish every long-term item in a parent feature first.

## Delivery sequence

1. **Founder stabilization (P0).** Keep the build baseline. Audit actuator
   entry points and specify Rest, maintenance, fault and emergency precedence.
   Define LAN/MQTT trust boundaries and command replay requirements. Instrument
   loop, heap and stop latency. Record board-specific validation separately.
2. **Signal foundation (P0/P1).** Unify freshness classification first. Next
   define stable instance+quantity keys and resolve exact physical samples
   without changing persisted rules. Add a bounded dependency graph with
   age/skew checks. Ship reference-tested air VPD, dew point and absolute
   humidity in small slices. Then connect the existing rule engine, histories
   and clients to one computed value.
3. **Dashboard (P1).** Improve compact sensor cards, coverage and keyboard/mobile
   navigation first. Add configurable widgets and event markers when the
   underlying metadata and history tiers exist.
4. **Advanced automation (P1/P2).** Introduce typed comparisons and bounded
   conditions, then dry run and multi-action arbitration. Curves precede PID.
   Preserve simple mode and current timed protections.
5. **Profiles (P1/P2).** Define roles, schema and validators first. Reuse the
   preview/backup/paused import sequence. Add curated examples after acceptance.
6. **Insights (P2).** Grow the existing ring with aggregates and coverage,
   then add local trends, summaries and evidence-qualified suggestions.
7. **Connect (P1/P2).** Harden existing Wi-Fi, clock and MQTT early. Add full
   integration contracts, discovery and external sources once identity and
   network budgets are stable.
8. **Dynamic profiles and community (P2/P3).** Add restart-safe phases, zones
   and journals before optional sharing services.
9. **Adaptive systems (P3).** Validate read-only models and suggestions first.
   Any predictive or distributed actuation stays opt-in and bounded by the
   existing actuator and safety policies.

## First P0 implementation slice

`SENS-001` / `CORE-006`: use a shared pure signal-quality classifier for
automation evaluation, rule diagnostics and event handling. A sample with no
known age is missing. An aged sample is stale at the existing ten-second
boundary. A recent sample rejected by its producer or non-finite is invalid.
Existing supported IDs, the selected-signal registry, rule bindings, public
diagnostic labels and actuation policy are preserved. The classifier is a
reusable prerequisite for virtual inputs. The physical resolver was added in the
following slice. Explicit offline and warm-up states, timestamp alignment and
the derived graph remain open.

### Evidence for this slice

The audited GitHub commit passed [PlatformIO CI](https://github.com/grovahome/grova-cube-firmware/actions/runs/45568397350).
This working change passed all three PlatformIO builds (Founder S3, S3 bring-up
and legacy V1), both host runners, embedded JavaScript syntax and all ten mocked browser suites. The new
classifier assertions cover unknown age, valid zero, the exact stale threshold,
invalid producer values, NaN and infinity. Bench acceptance remains open.

Next small implementation steps:

1. Completed for the scheduled pump slice. Documented the current
   [output authority](architecture.md#output-authority-on-the-esp32-s3).
   Host regressions cover schedule versus manual start, setup, Pause, same-event
   replay prevention and the OTA latch. The registered OTA callback is tested
   separately through host adapters. Full hardware validation and future system
   modes remain open under CORE-002 and CORE-005.
2. Completed for physical inputs. The exact-instance resolver reads the existing
   cache by persisted source and quantity. Tests cover distinct readings at the
   same I²C address on two ports, loss/recovery and the stale boundary.
3. The [status API](api.md#physical-signal-references) exposes per-measurement
   quality, age and sample time with the existing source and quantity IDs.
   The selected alias still feeds the existing overview and other consumers.
4. Completed for the initial air calculations. The read-only
   [virtual climate preview](virtual-sensors.md) uses one exact physical pair
   and reports the oldest input timestamp. The formulas are tested with
   reference vectors and dry, saturated, stale and misaligned input cases.
5. Added independently selectable, persisted physical inputs for the
   single climate preview. Host coverage includes validation, write failure,
   reload and a missing configured source.
6. Added the stable `climate.air_vpd_kpa` quantity for PWM fan rules. The
   physical source is part of the binding. The device cache feeds the overview,
   existing automation and event diagnostics. Host tests cover rule demand,
   stale fallback, recovery and Pause. Electrical fan acceptance remains open.
7. The same source and quantity are recorded in the bounded RAM history.
   Existing output metrics retain their identities. Stale readings remain
   gaps, and new VPD series are added after physical and output series.
8. The OLED Climate screen shows the same preview in kPa. Host tests exercise
   landscape, portrait and the unavailable placeholder.
9. Named virtual climate sensors reuse exact physical references and the
   existing evaluator, with a versioned eight-entry store and stable IDs.
   Host tests cover failure to persist, reload, duplicate names, capacity,
   deleted-ID non-reuse and stale values without implicit source switching.
10. Named air VPD feeds PWM fan rules through a controller-qualified key.
    In-use inputs cannot change or be removed. The bounded RAM history
    records named VPD, dew point and absolute humidity under that key.
    Exact physical VPD bindings retain their original semantics.
11. Scoped named-sensor backup and paused restore preserve identities and exact
    input pairs. New keys are independent of the numeric ID counter. Host
    tests cover legacy migration, erase simulation, wrong board, a bound
    input edit, corrupt storage and failed writes.
12. Added the first typed virtual dependency for dew point margin. The
    compiler rejects missing names, cycles and chains longer than three named
    entries before commit. Storage versions 1 and 2 migrate without rekeying.
13. Added leaf VPD with a measured leaf temperature or an explicit estimated
    offset. Status, backup and history preserve the distinction. Tests cover
    reference values, misaligned samples, expiry, migration and restore.
14. Estimated wet-bulb temperature uses the existing selected air inputs and
    history, with range checks and a saturation boundary test.
15. Temperature and relative humidity differences compare two user-assigned
    physical source pairs from named climate sensors. Each quantity applies its
    own freshness and timing checks. Publish results and gaps in RAM history.
16. CO₂ comparison uses two distinct physical CO₂ bindings, separate timing
    checks, history and backups. Run hardware comparison with two real sensors
    once available.
17. Ventilation drying potential compares humidity mixing ratios using
    explicit standard pressure or selected station-pressure sources.
    Status and history preserve the distinction.
18. Named virtual signals share quantity IDs, units and freshness across
    status and history. The web sensor cards display each quantity's quality.
    The existing named air VPD rule consumes the same sample.
19. PWM fans can use named dew point or absolute humidity through the
    shared signal and rule paths. Validate ranges and use the configured
    fallback for an unavailable sample.
20. Expose a bounded MQTT snapshot of named virtual readings, reusing
    the HTTP signal IDs and units. Validate deletion and unhealthy storage
    semantics before adding Home Assistant discovery.
21. Qualify pressure-backed comparisons, multiple simultaneous dependents,
    PWM ventilation control and broker interoperability on hardware.

The physical signal slice passed the Founder S3 build and controller host suite.
The host bus test used different temperatures at the same address on two mux
channels and checked exact binding, the freshness boundary and recovery.
Real sensor removal and MQTT payload size with a fully populated inventory
remain to be measured.

The virtual climate preview and fixed source selection passed the S3 build,
controller host tests and all ten browser suites. The
[29 November OTA checkpoint](software-validation.md#virtual-climate-preview-checkpoint--29-november-2026)
records live same-source and cross-port readings on one controller. This covers
the read-only preview and leaves general rule integration and instrumentation
validation open.

The PWM-fan VPD rule, per-source RAM history and OLED preview passed the S3
build, controller host suite and all ten browser suites. The
[live checkpoint](software-validation.md#vpd-rule-and-history-checkpoint--29-november-2026)
confirms real VPD in the history API. Actual fan output under load and visual
OLED acceptance on the panel remain open.

The named virtual sensor store passed the S3 build, controller host suite
and all ten browser suites. The [live named-sensor checkpoint](software-validation.md#named-virtual-sensor-checkpoint--29-november-2026)
confirms distinct physical input pairs and stable IDs across rename.

Named rule bindings and history passed the S3 build and both controller and
browser checks. The [live history checkpoint](software-validation.md#named-history-and-rule-checkpoint--29-november-2026)
confirms all three named readings on the paused board. Fan demand, fallback
and configuration guards were checked in the host suite.

Virtual-sensor backup and identity migration passed the S3 build, host suite
and browser suites. The [live recovery checkpoint](software-validation.md#virtual-sensor-recovery-checkpoint--29-november-2026)
confirms an export/restore round trip with the same source identity via the
production API. Full erase is covered by host simulation.

Typed dew point margin dependencies passed the S3 build, host and browser
checks. The [live dew point margin checkpoint](software-validation.md#dew-point-margin-checkpoint--29-november-2026)
confirms a named dependency, measured values in status and history, and the
versioned backup. Surface instrumentation and load tests are still open.

Leaf VPD passed the S3 build, controller host tests and browser suite.
The [live leaf VPD checkpoint](software-validation.md#leaf-vpd-checkpoint--29-november-2026)
confirms separate measured-input and estimated history streams and the
version-3 backup. The test used an air sensor as input for both modes.

Estimated wet-bulb temperature passed the S3 build, controller and browser
checks. The [live estimate checkpoint](software-validation.md#wet-bulb-estimate-checkpoint--29-november-2026)
confirms reported status and history from real input samples. Comparison
with an independent wet-bulb instrument remains open.

The temperature and relative humidity comparison passed the S3 build,
controller host and browser suites. The
[live comparison checkpoint](software-validation.md#climate-comparison-checkpoint--29-november-2026)
confirms two real source pairs, separate history series and the version-4 export.

The CO₂ comparison passed the S3 development build, controller host tests
and all ten browser suites. The
[software validation](software-validation.md#co₂-comparison-development-build--29-november-2026)
covers pair selection, input expiry, recovery, backups and history. A
second physical CO₂ source is needed for a live comparison.

Ventilation drying potential passed the S3 build, controller host tests
and all ten browser suites. The
[live standard-pressure checkpoint](software-validation.md#ventilation-drying-potential-checkpoint--29-november-2026)
confirms the result from two real input pairs, the estimated history series and
the format-6 export. Validation with measured pressure remains open.

Named virtual signal metadata and freshness passed the S3 development
build, controller host suite and all ten browser suites. The
[software validation](software-validation.md#named-climate-signal-development-build--29-november-2026)
records API, history and browser coverage for that checkpoint.

Named dew point and absolute humidity rule bindings passed the S3 build,
controller host suite and all ten browser suites. The
[software validation](software-validation.md#named-climate-pwm-rules-development-build--29-november-2026)
covers validity, stale-input fallback and recovery. A live fan-load test
remains open.

The compact MQTT snapshot passed the S3 build, controller host suite and
all ten browser suites. The
[software validation](software-validation.md#named-climate-mqtt-development-build--29-november-2026)
covers full sensor capacity, shared signal payloads, deletion, cadence and
reconnect using a simulated transport. Live broker delivery remains open.

The Climate menu's calculated and named sensor pages passed the S3 build
and host OLED checks for portrait and landscape. The
[OTA checkpoint](software-validation.md#oled-climate-navigation-checkpoint--29-november-2026)
confirms display detection and preserved settings on the SH1107 board.
Physical text and encoder acceptance remain open.

The recent history summary passed the S3 build, controller host suite
and browser tests. The
[live history checkpoint](software-validation.md#history-summary-checkpoint--29-november-2026)
confirms a short-window result against retained measurements and declining
to report statistics during warmup. Long-term retention remains open.

Time in a selected range passed the S3 build, controller host suite and
browser tests. The [live range checkpoint](software-validation.md#history-target-range-checkpoint--29-november-2026)
confirms inside, outside and unknown durations on the same physical series.
Configured target binding and daily aggregation remain open.

The median and population standard deviation passed the S3 build, host
tests and browser suites. The
[software validation](software-validation.md#history-distribution-development-build--29-november-2026)
covers sample coverage, missing data and numerical stability. Rule bindings
for historical statistics remain open.

The extra windows and endpoint rate passed the S3 build, host and browser
suites. The [live rate checkpoint](software-validation.md#history-rate-checkpoint--29-november-2026)
confirmed a short-window rate using actual capture timestamps. The full
hour and ring rollover were checked in software.

The five-minute daily tier passed the S3 build, host tests and browser
suite. The [live PSRAM checkpoint](software-validation.md#daily-history-checkpoint--29-november-2026)
confirmed allocation and comparison against two raw captures. Long-running
hardware load and a full 24-hour soak remain open.

The weekly tier passed the S3 build, host and browser suites. The
[live weekly checkpoint](software-validation.md#weekly-history-checkpoint--29-november-2026)
confirms that both PSRAM tiers were allocated and the first weekly bucket
matched the live capture values. A seven-day hardware run remains open.

## Feature matrix

### Core and signals

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| CORE-001 | P0 | Partially implemented · A | Board, bus, equipment, outputs, evaluation and presentation are separate. [Founder PWM fan authority](architecture.md#founder-pwm-fan-output-authority) maps normal equipment demand, the paused OLED test, stop paths and the shared driver that owns both PWM channels. Broader cooperative main-loop and split signal boundaries remain open. | — | architecture; keep S3 and V1 build boundaries, map all writers and owners | One documented owner and dependency direction per resource; no duplicate engine | PWM call paths reviewed and [host suites passed](software-validation.md#founder-pwm-output-authority-review); build all variants for code changes | Check service behavior on both S3 boards |
| CORE-002 | P0 | Partially implemented · H, A | Generic outputs enforce ownership and Rest/setup/OTA. An armed digital cutoff survives repeated ON requests at the GPIO driver. The fan arbiter and supervised local diagnostics use their own driver paths. Fault states remain limited. | CORE-001 | outputs, timed_digital, fan arbiter, output_test; route all intents through shared arbitration and retain independent cutoff | Every writer passes equivalent interlocks; electrical OFF distinguished from configured fallback | Scheduled pump interlocks and OTA callback host-tested. Production PWM host regressions cover [test isolation, competing demand and the deadline](software-validation.md#founder-pwm-port-test-regression) and [stall cutoff and restart rejection](software-validation.md#founder-pwm-port-test-stall-regression) on both channels. Injected resets and other contention scenarios remain open. | Scope MOSFET, analog and PWM states under reset and fault |
| CORE-003 | P0 | Partially implemented · H, A | Timed cutoffs, pump startup lock, durable deduplication/journal, sensor fallback and tacho faults exist. Per-device cumulative limits and independent protection inputs remain open. | CORE-002, CORE-004 | equipment, timed_digital, fan; add capability-specific limits first; independent hardware protection for critical loads | No unsafe replay or unbounded pulse; minimum airflow only for explicitly qualified loads | cutoff, cooldown, journal corruption, power loss, time loss | Measure cutoff under load; qualify leak, level, current, temperature and flow feedback before use |
| CORE-004 | P0 | Partially implemented · H, A | Sensor grace/reprobe, Wi-Fi and MQTT retries and paused backup recovery exist. The status API exposes the last ESP32 reset cause and minimum free heap. Brownout, panic, watchdog and unknown resets suppress automatic schedule resume and revoke a stored release using the existing Pause setting. A failed Pause write still revokes the separate operation record when available, while signaling a resume failure. Simultaneous storage failures leave the current session paused. Root transactions require either a confirmed absent mux or a successful channel deselect. An initial timeout gates root access. Downstream discovery requires a complete root inventory, and a successful root deselect restores access after a mux fault. Boot-loop recovery and electrical bus-lock recovery remain open. | CORE-002 | main, i2c_bus, devices, network; record reset causes and bound retry and recovery work | One channel or broker fault leaves unaffected control available; recovery starts safe | injected bus lock, brownout/boot-loop simulation, retry and restore | Physical stuck channel, brownout and manual BOOT/RESET |
| CORE-005 | P0 | Partially implemented · H, A | Rest, setup, device modes, confirmed resume, 15-minute RAM override and timed port tests exist. Dispatched global stops can cancel saved automatic recovery during a temporary output interlock. Formal Maintenance, Safe Mode and E-stop semantics remain. | CORE-002, CORE-003 | app, equipment, output_test; specify state/transition table and safety precedence | Pause/setup/fault cancel overrides or tests as specified; emergency stop semantics explicit | scheduled pump setup/Pause/OTA host-tested; broader transition matrix, clock loss, expiry and competing UI/MQTT remain | Verify local stop and restart with representative loads |
| CORE-006 | P0 | Partially implemented · A | Typed JSON, size/range limits, exclusive port mapping, revisions and staged backup validation exist. Virtual-sensor and equipment backups reject unsupported physical inputs before pause or writes. Automation drafts share the strict JSON reader. Persisted equipment records also require a complete strict JSON object. Equipment backups check complete format, board and equipment identities. Pause-and-save requires the current equipment revision before it can change operation or write settings. Portable profile constraints need a common validator. | CORE-001 | app, equipment, automation, cfg; reuse parse-validate-commit and add graph bounds before import | Bad or oversized transactions leave stored/running state unchanged | fuzz, range, references, interruption, NVS failure/migration | Cut power during saved configuration updates |
| SENS-001 | P0 | Partially implemented · A | The six selected quantities remain available. Aliases expire at the existing stale boundary during a root scan. The physical resolver exposes the exact source and quantity, real sample time, age and quality. Physical device rows and history captures each evaluate freshness from one timestamp. External and derived sources remain open. | CORE-001, CORE-006 | signal_registry, signal_quality, devices; converge source+quantity IDs, metadata, age and quality iteratively | All consumers can resolve one exact source with time/units/status; unknown stays unavailable | quality boundary, NaN, missing/invalid, timestamp wrap, adapter parity | Verify I²C source loss and timestamps |
| SENS-002 | P1 | Software tested · H | The exact resolver distinguishes same-address sensors on separate mux ports. Host tests cover stale readings during loss and alias fallback, recovery and swapping simulated sensor readings between ports. Source IDs follow the port. [Validation](software-validation.md#founder-exact-sensor-and-virtual-binding-acceptance) | SENS-001, SENS-003 | devices, equipment, automation UI; document capacity and explicit remapping | Duplicate-address devices stay independent; no silent rule remap | per-port stubs, remove/replace/reorder tests | Multiple same-address sensors, including fault on one lane |
| SENS-003 | P1 | Partially implemented · H, A | Root/mux addressing and known-driver probing exist. Module EEPROM and serial identity are absent. | SENS-001 | devices, i2c_bus; add descriptor readers, bounded and optional | Existing sensors work without metadata; bad descriptors fall back without ID collision | truncated descriptors, CRC, conflicting identity | Qualify EEPROM-equipped modules and hot replacement |
| SENS-004 | P2 | Not started · N · A, S | Founder lacks per-instance calibration workflow and metadata. | SENS-001, SENS-003 | drivers, storage, API/UI; add sensor-specific methods and explicit applied calibration | Raw/corrected status visible; unsuitable calibration commands refused | offset boundaries, storage migration, unsupported operations | Reference instruments and sensor-specific CO₂ checks |
| SENS-005 | P2 | Partially implemented · A | The browser overlays a three- or five-capture trailing median on the live series and leaves gaps visible. Controller filter selection and rule integration remain open. | SENS-001, CORE-003 | signal processing; bounded raw/filtered paths and quality propagation | Missing data stays missing; safety path meets delay budget | step response, outliers, reset and invalid inputs | Measure latency on real drivers |
| SENS-006 | P1 | Not started · G · A, S | Best-source display and actuator fallback already exist. Rules deliberately keep exact source binding. | SENS-001, SENS-002, VS-003 | signal resolver, automation, events; explicit redundancy policies on top of exact sources | Configured fallback only; transitions emitted and visible; minimum quorum enforced | failover, recovery, stale primary, conflicting values | Disconnect/reconnect mixed sensor sets |

### Virtual sensors

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| VS-001 | P1 | Partially implemented · A, H | Air VPD, dew point, absolute humidity, saturation and vapor pressure are calculated and previewed. Both vapor pressures are available as named status, history and MQTT signals. Dew point margin combines a physical temperature with a named dew point. Leaf VPD distinguishes measured and estimated leaf temperatures. The standard-pressure wet-bulb estimate is available in status and named history. Temperature and relative humidity differences are available in status and named history. CO₂ difference is available in status and history with two physical inputs. Ventilation drying potential compares moisture mixing ratios with either standard or measured pressure. Host integration tests cover two independent CO₂ sources, invalid and stale readings, removal and recovery, and history. A paused .53 board check produced valid temperature and humidity differences and estimated drying potential from SHT4x and SCD41. Two-sensor CO₂ comparison and measured-pressure drying potential still need hardware validation. | SENS-001, VS-002, VS-003 | pure math module; start with air VPD, dew point and absolute humidity, then leaf VPD, pressure, wet bulb, differences and drying potential | Document units, valid ranges and reference values; distinguish estimated leaf temperature | reference vectors, singularities, humidity/dry-air boundaries | Compare representative inputs to reference instrumentation |
| VS-002 | P1 | Software tested · H | Eight named definitions can retain exact independent physical pairs and stable IDs. Host tests cover duplicate names, restored pairs and loss and recovery during an alias change. The comparison and dew point margin can reference another named climate sensor. [Validation](software-validation.md#founder-exact-sensor-and-virtual-binding-acceptance) | SENS-001, CORE-006 | schema, resolver, web editor; reference exact signal keys and allow derived inputs through graph validator | Two VPD definitions can use separate ports and never follow implicit aliases | duplicate names, missing source, import round-trip | Two real measurement pairs |
| VS-003 | P1 | Partially implemented · A, S | The preview and named entries propagate quality and check input timestamps. Named PWM rules use the existing fallback. Dew point margin uses a bounded topological order with cycle and depth validation on save and restore. General virtual input types remain open. | SENS-001, CORE-006 | signal quality, bounded DAG and scheduler; topological evaluation, timestamp skew and rate gates | Cycles/depth rejected; invalid/stale inputs invalidate output and activate existing fallback | cycles, depth, skew, burst, expiry/recovery | Measure dependency update latency |
| VS-004 | P2 | Partially implemented · H · A, S | Recent history summarizes 1, 5, 15, 30 and 60 minutes with coverage, distribution statistics, endpoint change and change per minute. Target dwell is estimated between adjacent samples. Completed 6 h, 24 h and 7-day windows report weighted mean, min/max and sample coverage via the history API. Historical rule signals remain open. | VS-003, HIST-002, HIST-003 | history aggregations, signal resolver; coverage and minimum-sample checks | Min/max/mean/median/deviation/trends and dwell valid only with adequate coverage | gaps, window boundaries, known series, clock jumps | Verify sustained PSRAM budget |
| VS-005 | P2 | Partially implemented · S, H | Short-window history reports lux-hours and observed duration above or below an explicit illuminance threshold, with separate gap coverage. Completed local days show lux-hours estimated from valid samples with at least 75% coverage. Calibrated photon budgets remain open. | VS-003, HIST-003, SENS-004 | signal recipes; separate measured light, inferred periods, lux-hours, calibrated PPFD and DLI | No universal lux conversion; estimates labelled; measured and commanded state remain distinct | day boundary, no sensor, calibration, sparse integration | Calibrated light sensor comparison |
| VS-006 | P2 | Not started · G · A, S | Pump journal, PWM setpoints and tacho RPM exist; generic runtime and resource signals absent. | SENS-001, HIST-003, CORE-003 | equipment events and virtual signals; monotonic duration, bounded counters | Runtime and cycles survive as specified; water/energy estimates labelled and usable in rules | boot interruption, short pulse, counter wrap, estimator units | Tacho, flow/energy meters where supported |
| VS-007 | P3 | Not started · N · A, S | No user-defined expression format. | VS-003, HUB-004 | bounded typed expression tree; fixed operators, no executable code | Reject unit mismatch, divide by zero, cycles and complexity overflow | operator/unit matrix, malformed payloads, bounds | — |
| VS-008 | P1 | Partially implemented · A, S, H | The dashboard reads the preview from status JSON. PWM and 0–10 V fan rules and diagnostics support exact physical and named air VPD, plus named dew point, absolute humidity, saturation and vapor pressure, estimated wet-bulb temperature, dew point margin, CO₂ difference, temperature difference, relative humidity difference and both drying potential modes. Host integration tests cover dew point margin fallback and protect the active rule binding during edits and backup restore. Hardware validation is pending. History tracks named VPD, dew point and absolute humidity. The OLED Climate menu shows the preview and a four-value summary plus leaf VPD, dew point margin and both vapor pressures for each named sensor. Host OLED tests cover the detail page and the estimate label. Display validation on hardware is pending. MQTT publishes named derived signals with the same IDs and units as status and history. Leaf VPD is exposed as a virtual signal in status, history and MQTT, with separate measured and estimated IDs. Both leaf VPD modes can drive PWM rules. Host and browser tests cover distinct IDs, stale fallback, rule binding and protection against changes to bound inputs. Physical PWM validation, configurable derived views and discovery remain open. | VS-001, VS-002, VS-003, MQTT-001 | route derived signals through same registry; thin adapters for UI/OLED/HA/history/profiles | One VPD calculation feeds rule, chart and MQTT under same stable identity | end-to-end virtual source with loss, recovery and export | Real sensor to fan on a safe test load |

### Automation

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| AUTO-001 | P1 | Partially implemented · A | Simple control with per-source rules, limits, hysteresis and schedules exists; no advanced mode. | CORE-002, VS-003 | automation/equipment; extend versioned semantics and keep current simple configuration intact | Old configuration behaves identically; both modes use same output ownership and safety path | golden decisions and migration, UI mode switching | Representative actuator regressions |
| AUTO-002 | P2 | Software tested | Acceptance complete for bounded nested AND/OR/NOT groups in preview, replay and stored equipment rules. The parser compiles up to four levels and 15 nodes. Host tests cover three-valued truth tables, trace parity, malformed trees, both limit boundaries, storage round-trip and safety precedence. The wizard can save, reopen, edit and remove stored groups within the paused save workflow. A paused board checkpoint confirmed nested save and reopen. [Validation](software-validation.md#acceptance-of-bounded-automation-conditions) | AUTO-001, CORE-006 | bounded condition AST, typed predicates, explicit unknown policy | Nested groups deterministic and bounded including unknown operands | truth tables, malformed AST, depth limits | — |
| AUTO-003 | P2 | Partially implemented · A | The draft API supports six numeric comparators with tolerance plus inclusive range and validity predicates. Trends and persisted conditions remain open. | AUTO-002, SENS-001 | typed comparators with unit-aware epsilon and availability/trend operators | Finite comparisons and uncertain data behave explicitly | threshold equality, near zero, invalid input, trend coverage | — |
| AUTO-004 | P2 | Partially implemented · A | The draft API can compare two time-aligned rule readings of the same measurement quantity with optional offset. Profile targets, historical operands and runtime use remain open. | AUTO-003, VS-003, PROF-001 | typed left/right source resolver with units and offsets | Source-to-source and historical comparisons reject mismatched or stale inputs | units, skew, unavailable operands | Cross-port readings under skew |
| AUTO-005 | P1 | Partially implemented · H, A | Daily windows and intervals, time sync, fixed Berlin TZ and monotonic safety cutoffs already exist. Advanced groups accept daily local time windows through the API and wizard, including selected weekdays, overnight and unknown clock states, plus inclusive Gregorian date ranges. | NET-003, CORE-003 | schedule_policy/clock; add calendar/event/phase conditions before optional solar events | DST, RTC/NTP jumps and missing time do not repeat timed activation | midnight, forward/back clock, power loss, DST | RTC retention and synchronization correction |
| AUTO-006 | P2 | Partially implemented · A | One device demand or timed pulse per evaluation, warnings and events exist. | CORE-002, AUTO-002, API-004 | typed action intents routed through existing coordinator, journal and protocol boundaries | Invalid targets or unauthorized actions rejected; compound actions deterministic | action/permission matrix, mixed targets, replay | Representative timed and PWM controls |
| AUTO-007 | P2 | Partially implemented · H, A | Hysteresis, proportional demand, pulses, ramp/startup handling and schedules exist. Custom linear curve demand is available through the configuration API. PID remains open. | CORE-002, CORE-003, AUTO-008 | controller policies; introduce curves first, PID only for qualified actuators | Controller honors bounds, anti-windup, valid input and bumpless mode changes | step response, saturation, rate, invalid measurement | Plant identification and real actuator/load qualification |
| AUTO-008 | P2 | Partially implemented · H | PWM and 0–10 V rules support validated multi-point curves with clamped interpolation. The device wizard can edit, validate and preview curves. Optional per-curve hysteresis and slew limits the normal contribution. Physical output validation remains open. | SENS-001, CORE-002 | pure interpolation utility with sorted knots, clipping, hysteresis and slew limit | Monotonic order checked, out-of-range clamps and rates bounded | ascending/descending, duplicate knots, edge cases | 0–10 V setpoint vs measured voltage and PWM |
| AUTO-009 | P1 | Partially implemented · A | Normal demand supports highest, lowest or first active rule, with deterministic ties and separate limit-action/fallback precedence. Shared groups and exclusive policies remain open. | CORE-002, AUTO-001 | automation/equipment; keep deterministic tie-breaking, expose selected policy and separate safety veto | Decisions explain winner and hardware caps; safety always wins | simultaneous demands, ties, veto, manual/auto contention | Verify concurrent requests at same output |
| AUTO-010 | P2 | Not started · N · A, S | Fan roles are metadata; no group actuation. | AUTO-006, AUTO-009 | equipment grouping; expand requests to protected individual intents | Groups cannot double-command or bypass a member's constraints | overlap, membership removal, partial rejection | Representative mixed load group |
| AUTO-011 | P2 | Software tested | Acceptance complete for the read-only previews of saved automatic rules and unsaved drafts. The wizard supports bounded synthetic readings and historical replay with coverage, per-capture results and optional nested conditions. Host checks verify zero output-driver calls or NVS writes and identical status and event data across successful and rejected previews. Live .87 test readings and replay preserved Pause, outputs, configuration and events. [Validation](software-validation.md#automation-preview-isolation-acceptance) | AUTO-002, AUTO-009, CORE-002 | use evaluator with isolated state, mock samples and no actuator sink | Preview shows result/conflicts without output, journal or persistence writes | assert no hardware calls, missing input, historical replay | — |
| AUTO-012 | P1 | Partially implemented · H | Rule diagnostics and next regular timer action already present; transitions and future advanced explanations incomplete. | AUTO-009, SENS-001 | automation diagnostics, history, UI; carry reason, winning rule, limits and commanded vs measured values | Modes, blockers, timestamps and next scheduled action consistent across consumers | diagnostic API/browser and multi-rule decisions | Correlate status and instrumented actuation |

### Profiles, history and insights

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| PROF-001 | P1 | Partially implemented · A | A versioned portable schema, worked example and host validator cover role-based simple automation. The controller previews explicit role mappings and supports reviewed, paused import. Portable phases and views remain open. | CORE-006, SENS-001, PROF-002 | profile format and validator; extend existing configuration parser with a declarative schema | Versioned descriptors cover roles, capabilities, rules, phases and views; no executable content | schema compatibility, limits, missing roles | Match profile requirements to board capabilities |
| PROF-002 | P1 | Partially implemented · G · A, S | The controller lists candidates by quantity and capability. The web UI previews role selections. The controller resolves explicit bindings into a validated local configuration for manual devices. The browser can confirm and apply the reviewed configuration while paused. Bench validation remains open. | SENS-002, CORE-002 | equipment and profile resolver; separate semantic roles from local bindings | Profile imports on two layouts with explicit bindings and no silent reassignment | required/optional role mapping and duplicate allocation | Two board layouts |
| PROF-003 | P2 | Partially implemented · A, H | Settings previews file and role mappings. The browser rechecks the reviewed draft and downloads an equipment backup before sending a paused save with a revision guard. Browser tests cover changed previews, unavailable backups, cancellation during backup, confirmed rejection, a missing save reply with changed or unchanged revision on reconnect, and successful paused import. Founder host tests exercise the production paused save and backup restore commands, including an injected storage failure. Bench validation and full profile onboarding remain open. | PROF-001, PROF-002, HUB-004 | reuse wizard, backup, preview and staged save pipeline | Missing required roles block activation; preview/backup precede paused import and explicit start | mobile, failed save, incompatible hardware, canceled import | Bench verify no actuation during import |
| PROF-004 | P2 | Software tested · H | [Four curated examples](PROFILE_FORMAT.md#example-profiles) cover temperature ventilation, humidity exhaust, storage sources and enclosure observation. They pass schema and paused role preview checks and document install-specific limits. | PROF-003, HUB-001 | documented profile examples with tunable assumptions and constraints | All proposed use-case examples validate and describe their limitations; sensitive environments need qualified limits | schema fixtures and review for each example | Representative installations before endorsement |
| PROF-005 | P2 | Not started · G · A, H, S | V1 grow modes are legacy; S3 has durable watering journal and schedules but no phases. | PROF-001, AUTO-005, CFG-001 | persist phase cursor and policy; explicit pause accounting and transition triggers | Restart preserves phase without repeating hazardous actions | pause, RTC jump, phase entry, activation and power loss | Multi-day bench activity |
| PROF-006 | P3 | Not started · N · A, S | One configuration space per controller. | PROF-002, AUTO-009, PERF-001 | bounded zone namespace and resource ownership | Zones isolated; shared output arbitration deterministic | zone caps, name collisions, simultaneous demand | Multi-zone physical topology |
| PROF-007 | P2 | Software tested | The host tools compare validated revisions, clone portable profiles and archive and recover exact revisions without overwriting files. Recovered files can be reviewed in the existing paused import. | PROF-001, PROF-003, SEC-003 | profile store, revision diff, clone/export via allowlisted data | Preview, version comparison and rollback preserve secrets and avoid actuation | round-trip, clone, archive, version restore | — |
| HIST-001 | P1 | Software tested · H | 120 RAM captures at 30 s, 64 series including seven outputs, null gaps and omitted-series count documented and host-tested. | — | history_policy, history, web; benchmark buffer and serialization at limits | Reproduce time window, unit isolation, pruning and peak-memory budget | history and browser regression plus high-series benchmark | Measure heap and loop latency on full setup |
| HIST-002 | P2 | Software tested · H | Five-minute, half-hour and hourly buckets cover 24 hours, seven days and 30 days in PSRAM. [Host acceptance](software-validation.md#founder-aggregate-retention-acceptance) covers retention, series recycling, gaps and clock correction. Longer persistent history is tracked under HIST-004 and HIST-005. | HIST-001, HIST-003, PERF-001 | reuse recorder, bounded aggregates for day/week/month and optional long term | Per-tier coverage and retention match configured bounds | rollover, retention, gaps, clock correction | PSRAM, sustained recording |
| HIST-003 | P2 | Software tested | Acceptance complete for numeric history aggregates and time in a manually selected range. Daily, weekly and monthly buckets expose min/max/mean and capture counts. Automatic target binding is tracked under INS-001. | HIST-001, SENS-001 | summarize valid points and time over observed spans | Missing spans never count as zero or in-range | [Host and browser regression](software-validation.md#history-aggregate-and-target-range-acceptance) covers gaps, irregular spacing and boundaries | — |
| HIST-004 | P0 | Partially implemented · H, A | Bounded RAM ring, buffered serialization and flash-free history. Per-series retained counts make pruning one pass over 64 slots. Status and offline reports can measure capture latency independently of HTTP. [Validation](software-validation.md#founder-history-capture-timing) Bounded persistent storage and peak benchmarking remain open. | HIST-001, PERF-001, PERF-002 | measure actual heap, then choose PSRAM and batched writes for longer tiers | History cannot starve control or exceed documented memory/wear limits | resource stress, allocation failure, slow renderer | PSRAM fragmentation and latency over time |
| HIST-005 | P2 | Partially implemented · A, S | The dashboard exports selected aggregates and the full live RAM snapshot. The compact live JSON retains exact series IDs, timestamps and null gaps. Configurable retention and time-series integration remain open. | HIST-002, HIST-004, SEC-003 | opt-in retention and streaming export formats; optional MQTT/Influx adapters | Retention survives reboot as configured; exporting never bypasses privacy or delays control | export schema, disk/flash full, power interruption | Flash-wear and interrupted-write checks |
| HIST-006 | P1 | Software tested · H | The 64-entry RAM ring retains rule, configuration, system and operation events with context, categories and severity. Status and event pages expose the same event rows. A boot-session check rejects stale page cursors, and the UI combines category and severity filters while retaining the complete JSON export. [Validation](software-validation.md#founder-event-severity-and-warning-filter) | SENS-001, CORE-005 | event policy, status and UI; extensible categories, severity, context and recovery event | Unique records and bounded duplicates; time validity and severity visible | Wrap, repeat fault, reboot, context rules and filters passed | Sensor fault and operator action correlation |
| INS-001 | P1 | Software tested | Acceptance complete for the numerical trend, coverage and configured warning range in the history overview. A linear fit uses valid captures at their actual times. A shared pair of saved warning bounds for the exact series provides the range when no manual range is set. Conflicting pairs leave automatic binding unavailable. Anomaly detection is tracked under INS-004. | HIST-003, SENS-001 | compute local trends over qualified windows and expose summaries | Numerical trend and coverage shown; unavailable when samples insufficient | [Trend](software-validation.md#linear-history-trend) and [configured range](software-validation.md#configured-history-warning-range) checks passed | — |
| INS-002 | P2 | Software tested · H | Seven-day history compares the last two completed local days. The 30-day history reports the last completed local week and month from eligible hourly buckets. The month distinguishes retained hours, usable hours and full-period sample coverage. Reports aggregate recorded values. | HIST-002, HIST-003, INS-001 | summarize calendar periods with valid-data coverage and clock consistency | Daily/week/month summaries distinguish measurements and estimates | [Daily comparison](software-validation.md#completed-calendar-day-comparison), [week](software-validation.md#completed-calendar-week-report) and [month](software-validation.md#completed-calendar-month-report) checks passed | Long run spanning day boundary |
| INS-003 | P2 | Software tested | The [climate score](history-backup.md#climate-score) normalizes configurable weights over up to three exact climate series. It explains coverage and contributions and withholds the total when evidence is insufficient. | INS-002, PROF-001 | configurable normalized weighted indicators | Explain each contribution; suppress score when coverage is inadequate | Host weights, missing signals, boundary and normalization; browser configuration and display | — |
| INS-004 | P2 | Software tested · H | The history summary checks isolated sensor spikes with a configurable minimum deviation and five contiguous captures. It reports the latest suspect value and its interpolated baseline. Findings are read-only window observations. | INS-001, HIST-006 | compare a candidate with its neighboring baseline and nearby variation | Isolated deviations traceable to valid captures, with drift and steps distinguished in the fixture | [Host and browser evidence](software-validation.md#isolated-history-spike-check) covers spikes, drift, steps, gaps and stale data | Real fault and normal variation comparisons |
| INS-005 | P2 | Partially implemented · A, H | An offline tool compares medians around one observed output change in a live-history snapshot and detects other output changes, gaps and incomplete evidence. [Validation](software-validation.md#offline-comparison-around-an-observed-actuator-change) Dashboard integration and physical correlation remain open. | VS-006, HIST-003, HIST-006 | compare pre/post windows and label concurrent actuations and uncertainty | Report a sampled difference with adequate evidence and indicate overlapping changes | Controlled time series, overlap and gaps tested offline | Controlled environmental bench runs |
| INS-006 | P2 | Partially implemented · H | The history summary detects sustained changes around a user-selected illuminance threshold and returns timing, direction and neighboring measurements. Opening and watering patterns remain open. [Validation](software-validation.md#founder-sustained-illuminance-changes) | INS-004, VS-005, HIST-006 | annotated pattern matching with confidence and evidence | Separate observed and inferred events | known scenarios, false positives, missing input | Physical opening/light/watering examples |
| INS-007 | P2 | Software tested · H | The five-minute air temperature view shows a five-minute linear estimate only when recent captures support a stable, bounded extrapolation. Gaps, stale data, excessive residuals or fast drift suppress it. | INS-001, INS-004 | reuse the recent history fit and bound residual and extrapolation | Forecast suppressed without stable evidence and labelled as estimate | [Host and browser checks](software-validation.md#short-horizon-air-temperature-estimate) cover steady and changing series, spikes, steps, gaps and stale data | Compare predictions against measured trajectory |
| INS-008 | P2 | Not started · N · A, S | Setpoints/journal are available; no measured or estimated consumption outputs. | VS-006, HIST-003 | optional device ratings, curves and rates; integrate duration with explicit units | Measured and estimated energy/water separate; no PWM-to-power shortcut | unit conversions, missing curves, pulse integration | Compare to power/flow measurements |
| INS-009 | P2 | Not started · N · A, S | Warnings explain thresholds; no recommendations layer. | INS-004, INS-005, INS-008 | rule-based evidence summaries and user acknowledgement | Traceable suggestions never write configuration implicitly | recommendation evidence, conflicting signals and timeout | Review with supported sample installations |

### Adaptive intelligence

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| AI-001 | P3 | Not started · N · A, S | No learning models. | INS-005, HIST-002 | bounded local moving averages/regression with confidence score | Model updates only with sufficient representative data | replay, drift, bias and memory bounds | Controlled training datasets |
| AI-002 | P3 | Not started · N · A, S | No adaptive suggestions. | AI-001, INS-009 | read-only parameter proposals with review history | Suggestions are explained and require explicit acceptance | low confidence, conflicting suggestions, state drift | Validate advice experimentally |
| AI-003 | P3 | Not started · N · A, H, S | No predictive control. | AI-001, AI-002, CORE-002, CORE-003 | explicit opt-in, bounded demand using existing controller and rollback | Fallback under degraded model and immutable safety limits | stability, extreme extrapolation, disabled control | Supervised long-run on qualified hardware |

### Web and OLED

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| UI-001 | P1 | Software tested · H | The dashboard displays reading age and exact source, keeps cards for previously seen invalid signals, labels cached readings on disconnect, and links to the matching recorded series. Cards show a five-minute change and chart when recent history is continuous. [Browser acceptance](software-validation.md#founder-dashboard-cards-and-chart-acceptance) covers phone, tablet and desktop widths. The series links passed a live ESP32 browser check. Shared layout storage is tracked under UI-002. | SENS-001, UI-012 | page.h responsive cards and shared trend metadata | Two cards per row when readable; status and age visible at phone width | phone/tablet/desktop, stale/offline | Real phone performance |
| UI-002 | P2 | Software tested · H | Measurement cards can be shown, hidden and reordered with controller-specific browser preferences and mobile-friendly buttons. Cards can use the default width or span the full row and can follow the automatic source or a specific physical sensor. Named virtual quantities and exact physical sources can be added independently, including multiple sources of the same quantity. The Sensors view can toggle those cards directly and the card picker supports search. A versioned controller record supports explicit save and load across browsers, with revision checks and local preferences retained. [Validation](software-validation.md#founder-shared-dashboard-layout) | UI-003, CFG-001 | bounded versioned layout store with accessible reorder controls | Persist layout; missing widget graceful; mobile reorder works without drag | reload, migration, mobile reorder | Controller memory/latency |
| UI-003 | P2 | Not started · G · A, S | Fixed cards, chart, device status/control, warnings and events exist. | SENS-001, VS-008 | common widget descriptors for metrics, trends, schedule, profiles, alerts, resources and zones | Validated widgets consume shared data; no duplicate computation | renderer, unknown widget, profile preset | Performance at maximum widget count |
| UI-004 | P1 | Software tested · H | The sensor page shows exact locations, readings, age, quality and history links. It retains configured sources and their dependencies during a disconnect. The named sensor editor lists dependent sensors and exact affected rule quantities before removal. [Browser acceptance](software-validation.md#founder-sensor-dependency-acceptance) covers same-address ports, missing sensors and blocked deletion. Calibration is tracked under SENS-004. | SENS-001, SENS-004, VS-003 | sensor UI over instance resolver and reverse dependencies | Per-source age/status and affected rule references visible before deletion | same-address ports, missing sensor, impact preview | Real hot-plug/status check |
| UI-005 | P1 | Partially implemented · H | Device wizard, port map, manual controls, modes, warnings and timetable previews exist. | CORE-002, AUTO-012, VS-006 | extend existing device cards with runtime, protection and active-state provenance | All staged/blocked requests explained; physical evidence separate from setpoints | owned port, pause, overlay, offline mutation | Switch and fan command/feedback |
| UI-006 | P2 | Software tested | The wizard edits and saves nested conditions with typed comparisons and calendar periods. The plain-language expression and per-branch simulation verdicts show the logic before save. [Browser acceptance](software-validation.md#founder-nested-condition-editor-acceptance) covers keyboard and touch focus, preview safety, saved rules and rejection of incompatible calendar settings. Compound actions are tracked under AUTO-006. | AUTO-002, AUTO-003, AUTO-011 | accessible visual bounded editor with expression preview | Nested rules understandable and validated before activation | keyboard, touch, live truth, rejected unsafe input | — |
| UI-007 | P2 | Software tested · H | The chart compares two sources of the same quantity and unit, with separate summaries and null gaps. Live windows constrain chart, events and raw CSV together. The 24-hour, seven-day and 30-day ranges align aggregate means by bucket uptime and export the plotted values. A touch and keyboard slider exposes the exact values and timestamp of the selected capture. [Browser acceptance](software-validation.md#founder-dashboard-cards-and-chart-acceptance) covers export, incompatible units, gaps and range changes. | HIST-002, HIST-003, UI-012 | reuse chart with labeled scales, touch and event overlay | No misleading shared units; multi-series and gaps render correctly | mixed units, gap, zoom, export, event markers | Low-end phone performance |
| UI-008 | P1 | Software tested · H | The chart overlays retained events within its uptime window, refreshes markers when status changes and correlates entries with the event log and JSON export using their sequence number. [Browser acceptance](software-validation.md#founder-dashboard-cards-and-chart-acceptance) covers unknown clock time, repeated events and marker alignment. | HIST-006, UI-007 | event IDs and time alignment in existing lists/charts | Event and measurement share a bounded timeline; unknown time handled | null date, repeated events, markers | Compare sensor disconnection to recorded timeline |
| UI-009 | P1 | Software tested | Acceptance complete for Overview, Devices, Sensors and System navigation and the shared operation and warning banners. Browser tests verify 320, 390 and 1180 px, keyboard navigation, warning links and offline recovery. [Validation](software-validation.md#founder-navigation-and-shared-banners) | UI-012, UI-006, PROF-003 | shared banners outside the active view | Pause/warning state visible throughout and responsive | Viewport navigation, focus and offline states passed | — |
| UI-010 | P1 | Partially implemented · H | `.185` saves and restores the direct AP choice and supports a later home WLAN trial with rollback to direct on failure. Local dashboard, history, and paused control pass host checks. `.186` links those checks to device assignment, optional profile review and explicit release. Physical phone acceptance remains open. | NET-001, NET-003, PROF-003, SEC-001 | Link existing screens with optional profile, explicit safety review and a choice between direct local access and home WLAN. Persist the chosen mode. Keep the ESP32 access point active in direct mode and apply the local access policy to the operating UI. Let users add home WLAN from Settings and switch off the access point only after a successful connection. Keep direct access available if the connection attempt fails. | A new board completes onboarding with or without a profile. Direct mode supports setup, dashboard, sensor history, device settings and local automation without a router, internet or cloud account, including after reboot. Adding a working home WLAN switches access to that network and turns off the ESP32 access point. | Skip WLAN, restart in direct mode, verify local functions, retry invalid credentials, add working WLAN and verify handover | Real phone and Dev board |
| UI-011 | P2 | Not started · N · A, S | German web and English OLED strings are embedded separately. | UI-009, PERF-001 | bounded catalog with locale/number formats, shared stable IDs | English/German covered and fallback text clear | locale switch, missing keys, firmware size | OLED glyph/spacing check |
| UI-012 | P1 | Partially implemented | ARIA labels, keyboard map, responsive layouts and mobile tests exist. A browser regression verifies keyboard focus stays on a history link during dashboard refresh. A central rule warning opens and focuses the selected device diagnosis across status refreshes. A keyboard skip link goes directly to the current content region. Browser checks cover shared navigation, pause and warning text contrast in both themes. The wider contrast and screen-reader audit remains open. | — | audit contrast/focus and fit; encode status as text | Keyboard, touch, screenreader and contrast acceptance | automated accessibility and manual interaction checks | Real phone navigation |
| UI-013 | P1 | Partially implemented · H, A | Periodic requests and follow-on history reads skip hidden tabs. On return, controls wait for a fresh status response and the boot session also detects restarts when uptime has increased. Controller response and loop budgets under concurrent clients remain open. [Validation](software-validation.md#founder-dashboard-background-polling) | PERF-002, HIST-004 | profile polling, payload and UI redraw; transports only after measurement | Concurrent UI does not delay cutoff or exceed heap/latency budgets | slow-link/device load, DOM churn, reconnect | Measure controller loop under clients |
| OLED-001 | P1 | Partially implemented · H | Fixed home, climate/network/devices/service pages. Climate includes calculated readings and one page per saved named sensor. Custom page selection remains open. | VS-008, DIAG-001 | extend current menu with bounded page presets and supported signal metadata | Selected pages persist and degrade cleanly on missing inputs | page config, large labels, unsupported signals | 128×64 landscape and portrait/readability |
| OLED-002 | P2 | Software tested · H | An optional persistent idle mode rotates four read-only pages every five seconds. An active controller fault takes priority and an encoder turn or press returns to the previous screen. [Validation](software-validation.md#founder-idle-oled-carousel) | OLED-001, HIST-006 | add optional carousel plus prioritized warning overlay and return | Fixed/manual mode unaffected; return after warning or input | timing, alert precedence, sleep/wake | Encoder interaction and apparent flicker |
| OLED-003 | P1 | Software tested · H | Encoder/menu, pause/resume review, time-limited override, device stops, setup and service tests exist. Mode contract still incomplete. | CORE-005, CORE-002 | display/inputs; reuse command policy and test confirmation surfaces | Critical actions confirmed with stable revision and valid mode | navigation, detent bounce, stale review, cancel and timeout | Physical encoder, device controls with safe loads |
| OLED-004 | P1 | Software tested · H | Contrast presets, 60 s blank/saver/always-on, wake, multiple controller mappings and headless boot exist; warning wake absent. | OLED-003, HIST-006 | display driver and panel presets; controlled alert wake policy | Display absent does not block control; presets and timing work on supported panels | missing device, restart persistence, saver bounds and warning policy | SH1107 and SSD panels, onboarding orientation/readability |

### Connectivity and external interfaces

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| NET-001 | P1 | Partially implemented · H | Captive portal, scan/manual SSID, credential trial, rollback and reconnect exist. Long outage and recovery-AP lifetime/policy need qualification. | CORE-004, SEC-002 | wifi_ota/wifi_web; separate active provisioning from passive reconnect and preserve local rules | Router loss does not unexpectedly pause commissioned automation; recovery access bounded | bad DHCP, hidden SSID, long outage, credential failure | Real routers and mobile captive portals |
| NET-002 | P1 | Partially implemented · H | MAC-derived identities, DHCP and IP display exist. Station-only OTA advertises a per-board mDNS name, and local status exposes the configured hostname. Windows discovered both installed boards by name and verified their distinct identities. Custom names, static IP and collision recovery remain open. | NET-001, CFG-001 | bounded optional network settings and unique mDNS service names | Two units never impersonate each other; collisions recover | duplicate names, DHCP change, bad static network | DHCP address change and name collisions on LAN |
| NET-003 | P0 | Partially implemented · H, A | RV-3032, NTP and Berlin TZ are available. Each equipment pass, timed baseline save and status response derives its calendar fields from one epoch. The reservation timestamp bounds the run journal after a backward correction. Eligible continuous outputs can explicitly opt in to [clock-independent sensor control](architecture.md#continuous-sensor-demand-during-clock-loss) after observing valid time in the same release. SNTP notifications, wall-clock range and the RTC's supported calendar range gate RTC writes. The runtime probe and write cadence is tested across millisecond wrap. The paused local API can set temporary manual UTC time when NTP time is unavailable. System can confirm and copy browser time during Pause. An explicit action can verify and save this time in the enabled RTC for offline startup. User TZ and hardware timing qualification remain open. | CORE-003 | clock/equipment; split elapsed-time safety and wall-clock scheduling; only qualify sensor-only flow | Bad clock blocks timed actions; device safety never depends on wall-clock jumps | DST, invalid RTC, NTP correction, sensor-only behavior | Long RTC retention and battery switchover |
| MQTT-001 | P1 | Software tested · H | MAC-scoped status, availability and acknowledgment topics retain their contracts. The bounded virtual-signal snapshot carries stable identity and freshness. Both snapshots expose separate timing, size and failure counters, and an oversized status can fall back to a marked operational summary. [Host and recorder acceptance](software-validation.md#founder-virtual-mqtt-telemetry-acceptance) covers caps, unavailable signals and topic isolation. | SENS-001, MQTT-003 | controller/network; version topics and publish useful state with bounded payload | Existing clients remain compatible; new state carries stable ID and freshness | payload caps, unavailable signals and topic isolation | Broker/network and multiple boards |
| MQTT-002 | P0 | Partially implemented · A | Commands require a complete bounded payload and share app validation and deduplication. Expiry and the timed-start limit use one clock sample. Founder drops PUBLISH frames marked retained before command parsing. Output-enabling commands and RTC configuration require the current boot session. Explicit stop commands can omit the boot ID. The boot-bound group retains IDs until expiry in a separate bounded window and caps deadlines at 60 seconds. Broker-side policy and hardware reconnect evidence remain open. | SEC-001, CORE-002, MQTT-003 | command policy, broker ACL and session-safe authorization; keep durable pulse ledger | Retained/replayed commands cannot energize hardware after restart | reconnect, replay, duplicate IDs, deadline and existing journals | Broker restart with paused loads isolated |
| MQTT-003 | P1 | Partially implemented · H, A | Username/password, retained availability and Will, reconnect and fixed timeouts exist; TLS/queue/QoS budgets incomplete. | PERF-002, SEC-002 | transport limits, optional trusted TLS and backoff; test DNS/connect stall | Unreachable broker cannot starve control; verify TLS and queue bound | timeout, backpressure, certificates, disconnect | Physical worst-case loop latency |
| MQTT-004 | P2 | Not started · N · A, S | Legacy V1 discovery is excluded from Founder app. | MQTT-001, SENS-001, SEC-003 | S3 discovery adapter with stable unique IDs and removal messages | Verified entities appear, update and disappear without duplicates | topic snapshots, deletion, two controllers | Home Assistant and broker interoperability |
| MQTT-005 | P2 | Not started · N · A, S | No external sensor ingestion in S3. | SENS-001, MQTT-003, CORE-006 | allowlisted decoders, units, timeout, identity and quality | External values are finite and bounded; offline invokes configured rule fallback | format, stale data, duplicates, malicious-size input | Broker outage with real local fallback |
| API-001 | P1 | Partially implemented | Founder status, control, history and configuration have v1 routes. The read-only signals route serves the physical inventory and compact named virtual measurements. The read-only events route exposes the existing RAM event log and passed a live comparison to status. Host and live board checks passed for the signal snapshot. Two simultaneous clients completed a short [live read check](software-validation.md#local-signal-snapshot-checkpoint--30-november-2026). Further domains, larger client counts and resource exhaustion remain open. | SENS-001, SEC-001 | extend schema and endpoints additively; preserve status alias | Current clients work and new domains have explicit contracts | golden schema, legacy aliases, oversized data | Device latency under concurrent reads |
| API-002 | P1 | Partially implemented | Control retains ok/message and HTTP status. Operational HTTP request checks return stable error identifiers for interface, origin, headers, framing, size and slots. Profile previews also return stable validation, compatibility, revision and availability identifiers. Wi-Fi setup rejections also include stable codes. Events accept a bounded page size and an exclusive sequence cursor. Other domain errors and pagination remain uneven. | API-001, CORE-006 | add stable error code fields, units and timestamp metadata where needed | All error families parse consistently; existing fields unchanged | fixtures for validation, storage, unavailable and network states | — |
| API-003 | P1 | Hardware validated | Acceptance complete for the documented Founder HTTP API. The route inventory matches the registered handlers. Founder and V1 contracts are separated, and read-only examples were checked on the paused .86 board. [Validation](software-validation.md#founder-api-documentation-acceptance) | API-001, SEC-001 | Maintain the versioned [API guide](api.md) as routes change | Examples agree with production routes, auth and payloads | Route, request and response cross-check complete | Read-only samples confirmed on Founder S3 |
| API-004 | P2 | Not started · G · A, S | Warnings, events and MQTT telemetry exist; notification rules and webhooks absent. | SEC-002, HIST-006, MQTT-003 | optional outbound adapters with rate/dedup/cooldown/ack | No notification flood and recovery reports remain bounded | failure loops, cooldown, replay, delivery retries | LAN outage and gateway tests |

### Security, updates and configuration

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| SEC-001 | P0 | Partially implemented · A | The Founder provisioning interface rejects operational routes. Explicitly commissioned direct AP access requires the per-board protected WLAN and AP IP authority, with a local request header for control. Individual operator authorization remains open. | CORE-002, CORE-006 | web/app/MQTT boundary; document trust model and design local pairing, read/operator/admin permissions | Unauthenticated clients cannot mutate; USB recovery and legitimate sessions work | authorization matrix, privilege boundaries and regression for allowed requests | Phone pairing and offline recovery |
| SEC-002 | P0 | Partially implemented · A | Setup throttling and bounded JSON exist. Founder control and previews check the exact JSON media type and framed body length at dispatch. The control and three POST preview handlers reject oversized requests before the application copies the body. Control and portable profile previews reject duplicate decoded keys and nonstandard JSON. MQTT configuration validates full decoded strings before committing. Control and the three POST previews reject nonempty foreign browser origins before copying the body. Authenticated sessions and socket read budgets need explicit design. | SEC-001, PERF-002 | bound ingress/connection handling; protect authenticated browser operations; external access via qualified gateway/VPN | Slow/invalid clients cannot starve control; unsafe cross-origin mutation rejected | defensive request validation, session expiry, browser security checks | Network load and provisioning on real S3 |
| SEC-003 | P0 | Partially implemented | Offline by default with optional MQTT. Equipment backups exclude credentials. The versioned diagnostics export allowlists health fields and aggregate sensor/rule counts and excludes controller identity, network details and raw payloads. MQTT status omits the board IP and broker host, port and username while retaining command-binding fields. Additional export scopes remain open. | CORE-006 | allowlist export fields and sensitivity policy for logs/telemetry | No credential or private identity leak through exports or error paths | secret injection, scrubbed export snapshots | — |
| SEC-004 | P0 | Partially implemented · A, H | The first-flash packager verifies declared Founder target metadata, offsets and artifact SHA-256 values offline with a bounded manifest and unique JSON fields and checks the application's embedded ESP32-S3 chip ID and its byte-for-byte inclusion in the merged image. The full standalone application check and erased merged-image gaps are required. The packaged and merged partition tables and boot_app0 images match. The partition table requires a valid checksum and erased padding after its end marker. The OTA data partition and its image occupy the same two sectors, and the application fits both declared OTA app slots. The verifier checks the standalone bootloader segment layout and image checksum. The merged bootloader must match the standalone ESP32-S3 bootloader after applying the expected flash header and optional embedded SHA-256 update. The verifier rejects overlaps between any two partitions. Every declared partition must occupy a nonempty range inside the 16 MiB flash and outside the reserved bootloader and partition-table area. Binaries are also limited to that capacity. Development and production trust boundaries are documented in [architecture](architecture.md#firmware-release-trust-boundaries). The offline OTA and first-flash verifiers can verify detached Ed25519 signatures against a separately trusted key, with distinct signature namespaces. Production signer provisioning, key custody, controller enforcement and irreversible hardware qualification remain open. | CORE-004 | separate developer/production trust models and recovery; decide qualification before irreversible settings | Corrupt/incompatible image rejected; developers can still flash own firmware | image metadata, signature and recovery tests | Use designated boards for irreversible production qualification |
| OTA-001 | P0 | Partially implemented · H, A | **Normal paused update path accepted on hardware.** Both Founder boards moved to .87 with matching application fingerprints and retained configuration. [Milestone](#ota-001-normal-paused-update-path) The status checker can pin the boot session or require a different session from preflight. It compares controller identity and safe state around equipment reads and can require valid health throughout. ArduinoOTA parks outputs and verified updates preserve config. The read-only bench checker matches board ID, build target, profile, OTA readiness, Pause, zero reported output duty and equipment revision, and can check the expected slot, valid SDK state, application acceptance, ELF fingerprint and equipment payload digest after restart. The paused .84 bench update matched the full fingerprint and preserved the equipment export at revision 16. Offline checks verify the unsigned application header, descriptor, slot size and image integrity before a host-side build comparison. The status API reports the running OTA slot, SDK boot state and last transfer error. Host callbacks confirm that failure after transfer start preserves Pause and output inhibition. The [bench procedure](board-bringup.md#interrupted-ota-bench-check) and a local recovery image are prepared. Physical recovery and load isolation are pending. The [application acceptance gate](architecture.md#founder-ota-boot-acceptance) confirms pending slots after local safety checks and holds drive inhibition on failure. The .86 bench update reported application acceptance and preserved the equipment export. On-device compatibility enforcement, progress and application-controlled rollback remain incomplete. | SEC-004, CORE-004, CFG-001 | versioned metadata, staged activation, migration and backup using existing OTA transport | Wrong/corrupt images rejected; abort or bad boot recovers safe state and config | interruption, bad image, migration and interlocks | Interrupted USB/OTA, rollback and reboot at bench |
| OTA-002 | P2 | Partially implemented · A | The offline host tool selects and verifies releases from a versioned manifest, defaults to stable and rejects same-channel downgrades. Publishing and firmware-side channel selection remain open. | OTA-001, SEC-004 | versioned source/channel manifest; opt-in policy and manual recovery | Stable never receives beta without consent | channel matrix, downgrade and offline | — |
| CFG-001 | P0 | Partially implemented · H | Equipment schema/revision and NVS/journal checks exist. Equipment and virtual-sensor exports and equipment configuration writes verify complete bounded JSON. Complete system schema and coordinated recovery remain open. | CORE-006 | extend existing stores incrementally with migrations, checksums and staged commit | Round-trip and upgrade preserve mappings; invalid NVS never resumes by accident | legacy migration, fault injection, factory defaults | Interrupted persistence and upgrade |
| CFG-002 | P1 | Partially implemented · A | Equipment and named virtual sensor backups support separate paused restoration. Dashboard layout backups have their own versioned file and explicit browser restore. A complete controller image and other scopes remain open. | CFG-001, SEC-003, PROF-001 | allowlisted formats per scope: full, profile, sensors, rules, layout and diagnostics | Scopes serialize only approved fields and import compatibly | schema round-trips, secret stripping and scope confusion | Backup/restore on two compatible boards |
| CFG-003 | P1 | Partially implemented · A | WLAN can be re-provisioned. The shared dashboard layout has a confirmed reset that preserves other stored configuration. The remaining reset scopes are open. | CFG-001, CORE-005 | explicit partitioned reset with confirmation and safe reinitialization | Each scope resets only requested data and leaves actuation safe | cancel, scope combinations, persistence fault | Real reset/re-provisioning |

#### OTA-001 normal paused update path

Accepted for the Founder S3 development LAN. The verified application was
installed on both identified boards. Both reported the checked ELF digest,
SDK state `valid` and GROVA acceptance. Their equipment digests and
revisions matched before and after, and all seven reported duties were
zero. See the [dual-board checkpoint](software-validation.md#founder-diagnostics-export-acceptance).

Remaining acceptance covers interrupted updates, corrupted or incompatible
images at the device boundary, failure-triggered rollback and migration
recovery. A rollback bench needs a verified local recovery path, a known
fallback build, configuration readable by both builds and disconnected loads.

### Diagnostics, resource budgets and tests

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| DIAG-001 | P0 | Partially implemented · H | Status exposes firmware, runtime, heap, total flash/PSRAM, sensors, network state, RTC and output gates. Initialized PSRAM adds current free bytes, low-water mark and largest free block to status, System and the diagnostics download. The same surfaces include available station RSSI, the loop task's minimum free stack in bytes and the firmware ELF fingerprint. The full fingerprint was verified against the application image on the S3 bench board. System and the diagnostics export include MQTT lookup and connect timing, transport failures and independent status and virtual-signal publish timing, failure counters and successful sends. System and the diagnostics download also expose firmware-side timed digital cutoff counts and lag. Status and history include HTTP response and 503 counts since boot. System and the diagnostics download expose the incomplete HTTP status send count and separate totals for history, preview and snapshot sends. | PERF-001 | collect reset reason, low-water marks, PSRAM use, RSSI, tasks/counts and faults in bounded status | Reported health identifies degraded subsystems; no credentials | status contract, forced failures, missing capabilities | Compare readings and reset reason on S3 |
| DIAG-002 | P0 | Software tested · H | Serial I²C/LED and guarded timed port tests; board and application diagnostic targets exist. Both analog test ports passed simulated deadline and setup cancellation. | CORE-002 | keep one-port diagnostics separate from everyday device controls; expand only supported tests | Explicit authorization, correct port, stop/timeout and no conflicting activation | test lockouts, timed cutoff, unsupported port behavior | All MOSFET/PWM/0–10 V ports, tach, RTC and I²C |
| DIAG-003 | P1 | Hardware validated | Acceptance complete for the System diagnostics JSON download. It bounds the UTF-8 file to 4 KiB and exports typed firmware, health, resource and aggregate sensor and rule data. Browser fixtures cover malformed fields, confidential data and the byte limit. Live downloads passed on both .87 boards. [Validation](software-validation.md#founder-diagnostics-export-acceptance) | DIAG-001, HIST-006, SEC-003 | versioned local aggregate with a typed allowlist and byte cap | Export useful without credentials or private network data | redaction and malformed/missing sections passed | Live download on both Founder S3 boards |
| DIAG-004 | P0 | Software tested · H | Boot validates storage, pauses equipment and reports readiness per subsystem. Status distinguishes optional MQTT, virtual sensor and preview settings. Corrupt climate sources and targets use defaults and identify the affected setting. The System view reports sensor readiness, I2C scan and transport faults, and missing or unsupported rule references. [Host and browser acceptance](software-validation.md#founder-startup-diagnostics-acceptance) covers optional and required failures, partial boot and repair. | CORE-004, CFG-001, DIAG-001 | report startup checks per subsystem and distinguish optional peripherals from blockers | Missing optional parts do not disable unrelated services; failed integrity blocks affected outputs | invalid NVS, bad registry/clock and partial boot | Missing sensor/OLED and physical reset cases |
| PERF-001 | P0 | Partially implemented · H | Fixed bounds for slots, rules, events and history exist. Live history responses are limited to 384 KiB and aggregate responses to 192 KiB, with HTTP 503 and a program-memory error body on incomplete construction. Both status aliases return HTTP 503 on construction or write failure in any status section. The root JSON document is released before equipment and events are appended. Equipment status releases JSON storage between fan, catalog and equipment sections. Configured auxiliary equipment and named virtual sensor rows each reuse one temporary object. Compact virtual-sensor Signals and MQTT snapshots also reuse one row, with the existing 16 KiB cap. Event serialization reuses the JSON storage for one row. The events and signals routes verify their standalone snapshots, including final buffered writes. Equipment backups and profile import drafts build the portable configuration directly in their JSON document. Profile candidate construction reads typed measurement caches directly and stops at the 12 KiB response cap. Import builds the proposed configuration directly in its response. Both profile previews verify complete writes and return HTTP 503 on failure. Automation previews verify writes and use a 32 KiB response cap. The bench recorder summarizes PSRAM, internal-heap and loop-stack low-water marks. The 32 KiB MQTT packet buffer is deferred until a configured broker is needed. Runtime peak budgets for heap, PSRAM, stack and clients remain open. | CORE-001 | baseline memory and allocation peaks; set limits before profiles and graphs | Maximum valid configuration fits budgets with guard margin | [History failures](software-validation.md#bounded-history-response-construction), [root status failures](software-validation.md#founder-root-status-memory-failure), [outputs write failures](software-validation.md#founder-outputs-status-memory-failure), [full equipment and events](software-validation.md#founder-full-equipment-status-capacity), profile cap, max graphs, fragmentation and OOM | Real low-water/stack sampling under load |
| PERF-002 | P0 | Partially implemented · H, A | Cooperative loop, I²C timeout/mux isolation and independent timed digital cutoff exist. The timer reports expiry counts and firmware deadline lag. Status exposes loop timing plus separate build, send and size peaks for status, history, control, automation and profile previews, events, signals and both configuration downloads. Timings were verified on board for both status aliases on .91 and for live and monthly history on .88. The paused-bench recorder retains status timing with independent peaks, verified in a short .92 reference run. The status builder uses a bounded size estimate to reduce buffer growth, with a 15.10 ms median build observed on .92. Regular flush and runtime OLED initialization send at most two pages per pass, with a 13.25 ms `display_input` peak observed on .90. SCD41 setup releases the bus while awaiting a stop command. Readiness polling runs at most once per second with reprobe after a read failure. AHT20 releases the bus between reset, calibration and conversion polls. BME280 yields during reset, NVM-copy polling and measurement warm-up. VEML7700 configuration advances one operation per pass. The root scan probes one address per loop and commits only complete results. MQTT TCP and protocol read each use a one-second timeout, with connection, connected-session service and status publish timings reported separately. Broker IPv4 resolution runs in the lwIP thread and status reports its time separately. Failed lookups and failed connections each get a full retry interval. The connected MQTT receive path places at most 512 bytes per pass in a bounded frame buffer and closes incomplete packets after one second. Only complete validated frames enter the library. MQTT socket writes retry within one 100 ms budget and close on an incomplete write. TCP setup and the broker handshake share one short-lived FreeRTOS task, with separate timing and a stack low-water mark. Connected reads, publishes and command callbacks remain in the loop. Status and virtual-sensor periodic publications use separate passes. Hardware timing and electrical cutoff evidence remain open. | CORE-002, CORE-004 | instrument tick duration and stop latency, bound bus/network waits first | Slow drivers/clients cannot block safety deadlines; overload behavior documented | [Status timing](software-validation.md#founder-status-http-timing), [status buffer comparison](software-validation.md#founder-status-buffer-reservation), [history workload](software-validation.md#founder-bench-history-workload), [OLED page budget](software-validation.md#founder-oled-page-budget), stalled bus, slow client/DNS/broker, concurrent test/write | Logic analyzer for cutoffs, loop jitter and bus recovery |
| PERF-003 | P0 | Partially implemented · H | The bench recorder samples a paused controller and requires each of the five auxiliary IDs once and numeric zero duty on all seven outputs. A missing or changed equipment revision aborts recording. Workload reads follow the status sampling cadence, with one rotating route after each eligible sample. The recorder detects changes in the ELF fingerprint when available and uses boot-session IDs and uptime to detect restarts. Optional MQTT connect, connected-service and status-publish timings are retained with separate peaks and observed status-publish failure deltas. The recorder bounds status, history and snapshot download bodies, rotates optional read-only workloads, rejects redirects and reports observed HTTP counter changes, including separate preview and snapshot download peaks and count deltas. Client-observed read peaks are tracked separately and can be capped per route with complete timing evidence. The recorder can require a selected controller ID and minimum equipment, automatic rule and valid sensor counts. It can pin the qualified ELF, OTA slot and equipment revision. The streaming report records client body sizes and can require memory floors a firmware deadline-lag ceiling and maximum status coverage gaps on both time bases, including the start and finish. It can independently enforce equipment, automatic rule and valid sensor floors in every status sample. Applying limits also requires coverage of every selected workload route and complete samples for each selected floor. An optional check requires observed HTTP response deltas without new 503s. An explicit firmware marker supplies a zero baseline for previously untouched routes. The report can independently enforce the completed soak duration. Recorder and report have simulated coverage. The report can qualify measured MQTT TCP and handshake peaks, connection worker stack margin, an observed session or a session in every sample, full status sends, clean publish counters and selected loop-stage peaks. Empty workload reads fail the recording and offline checks. Preflight requires typed health fields and the report requires one recording boundary per file. The first Board 2 capture ended at recorder-host shutdown. The 4 December capture also ended at recorder-host shutdown, and a 5 December retry ended with the command session. The owner accepted the 24-hour uptime test. Continuous workload evidence covers 15 h 51 min. Board 1 passed the representative populated memory and .248 broker workload checks. The Board 2 24-hour workload qualification is running. | PERF-001, PERF-002, TEST-004 | repeatable telemetry and pass/fail thresholds; comparable hardware configs | Record achieved duration, min heap, faults and restart counts, not projected results | timed load/soak and trend analysis | 24 h → 72 h → 7 d → 30 d on qualified setup |
| TEST-001 | P0 | Partially implemented | Host tests cover several policies and failure boundaries; future formulas/graphs/schema/statistics absent. | SENS-001, CORE-006 | extend host tests incrementally with each feature and reference fixtures | Finite/invalid/boundary cases pinned, regressions run in CI | existing host suites plus feature-specific vectors | — |
| TEST-002 | P0 | Partially implemented · H | Host app tests cover assignment, downtime, schedules, journaling, fallback and backups. A backward wall-clock step during a scheduled pump pulse preserves cutoff and no replay in the host harness. A [simulated blocked HTTP send](software-validation.md#founder-timed-cutoff-during-http-send) shows the timer callback cutting drive before the next control pass settles the ledger. Cross-layer future paths absent. | TEST-001, VS-008, OTA-001 | keep actual application entry points under test and inject driver/storage failures | Outputs, API/history and event consequences agree on full scenario | source loss, time jump, restart, bad OTA and broker/router loss | Selected end-to-end checks on real S3 |
| TEST-003 | P0 | Partially implemented | Ten mocked browser suites cover responsive UI, wizards, automation, history, events, diagnostics and backup. Lost profile save coverage includes a status reply that began before the command. Future workflows pending. | UI-012, UI-013 | add feature/slow-link/localization/accessibility coverage to existing suite | Assertions prove safe offline/error states and no unintended writes | mocked UI and network scenarios by feature | Real mobile smoke and accessibility checks |
| TEST-004 | P0 | Partially implemented · H | Bring-up log, hardware docs and some USB/OTA/sensor checkpoints exist. The [performance acceptance records](board-bringup.md#founder-performance-acceptance-records) specify evidence for physical memory, soak and cutoff results. Load, recovery and soak qualification remain open. | CORE-003, DIAG-002, PERF-002 | dated bench matrix with board ID, fitted components, instrumentation and limits | Real observations attached to version, separate from simulations | bench inspection, sensor/bus failures, reset, output and OTA under supervision | H2/U10, GPIO46, RTC retention, tacho, loads and long-run |
| TEST-005 | P0 | Software tested | Branch CI builds all three targets, compiles legacy pump bench tests and runs host, browser, embedded JavaScript, route, soak, OTA, portable profile and package checks. The Founder build verifies the standalone application and assembles and checks a first-flash package. Firmware profile preview fixtures preserve Pause and stored configuration. [CI and local package evidence](software-validation.md#founder-ci-acceptance) passed. | TEST-001, CORE-006, HUB-001 | pin reproducibility where useful; add schema/profile/docs and defensive checks when artifacts exist | Changes verified automatically for supported variants; embedded compile labelled separately | CI workflow with success and failure fixtures | No board flashing by CI |

### Community and distributed systems

| ID | Priority | Status and matrix flags | Scope and current evidence | Dependencies | Components and approach | Acceptance criteria | Required tests | Open hardware validation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| HUB-001 | P2 | Software tested | [Schema 1](../profiles/schema.json) and shared conformance cases cover the host validator and both Founder preview routes. The browser passes UTF-8 profiles to the controller for validation. Version checks reject unsupported formats before a draft. Future schema revisions require explicit migration coverage. | PROF-001, CORE-006 | versioned schema, semantic validation and explicit version handling | Schema-1 format and bounds covered across browser, CI and firmware | Valid/invalid packages, exact firmware matching and unsupported format versions passed | — |
| HUB-002 | P2 | Software tested | [Catalog schema 1](../profiles/catalog.json) indexes the four curated packages with version, category, license and SHA-256. CI verifies index completeness and package contents. The [submission workflow](PROFILE_FORMAT.md#profile-catalog) defines review and versioning for library additions. | HUB-001, PROF-004, HUB-004 | GitHub versioned index, checksums and reviewed submissions | CI rejects invalid packages; stable categories/metadata | Schema, invalid digest, missing license, duplicate version and completeness passed | — |
| HUB-003 | P3 | Software tested | Founder bundles the curated examples and loads them on request in System. The build verifies the checked-in hashes. The browser checks response size, schema and metadata and reuses the role preview and paused import. The file picker remains available. | HUB-002, PROF-003, SEC-004 | serve verified examples from the controller and reuse the local import wizard | Works offline and entering the preview does not change equipment | [Host and browser validation](software-validation.md#founder-bundled-profile-catalog) covers setup exclusion, unavailable or invalid catalog, incompatible profile and reviewed save | — |
| HUB-004 | P0 | Partially implemented · A, S, H | The paused import workflow has browser coverage. Settings rejects invalid UTF-8 and a leading BOM before requesting role candidates. Both previews validate portable rule ranges, references, fallback and pulse limits for bound and unbound roles. The import preview also checks bound rules against the local equipment configuration. Both previews validate the profile ID, version, required text metadata, exact firmware compatibility, safety notes, allowed top-level fields and role declarations. Host tests cover rejection without a draft and valid skipped entries. The import preview reuses parsed profile and candidate documents. Both requests enforce byte and nesting limits, require standard JSON numbers, double-quoted keys and valid string escapes, and reject duplicate keys and extra data after the request object. Both previews and the package validator reject malformed raw UTF-8 and unpaired Unicode surrogates. The portable integer fields accept values expressed with a decimal point or exponent when the value is integral and within range. The import canonicalizes those fields for local equipment validation. Remaining package validation and bench acceptance remain open. | CORE-006, PROF-001, SEC-003 | untrusted declarative import, hard resource/graph/compatibility gates | No activation or limit override without reviewed explicit consent | portable automation, metadata and safety note checks host-tested; byte and depth limits host-tested; paused save and rollback host-tested; parser fuzz, cycles and secrets remain | Bench proof import leaves outputs unenergized |
| HUB-005 | P3 | Not started · N · A, S | No optional community web platform in firmware repository. | HUB-002, HUB-003, HUB-004 | optional service for discovery/review/versioning; keep controller independent | Controller remains local-first and offline-importable | search/version compatibility, publication consent | — |
| HUB-006 | P3 | Not started · N · A, S | No journal workflow; existing events cover brief device activity only. | PROF-005, HIST-005, SEC-003 | cycle metadata and optional external attachments with explicit publication | Private by default; cycle summaries reproducible | export, privacy, incomplete cycles | Pilot user workflow |
| MESH-001 | P3 | Not started · G · A, S | Unique MAC IDs and optional MQTT available; no controller collaboration. | MQTT-003, MQTT-005, SEC-001 | try broker-mediated sharing before any custom mesh | Offline controller remains autonomous; no identity collisions | duplicate IDs, network partition, reconnect | Multiple boards |
| MESH-002 | P3 | Not started · N · A, S | No external node discovery or deployment target. | MESH-001, SENS-001, MQTT-005 | versioned sensor-node identity, capabilities, timeout and quality contract | Stable identities, local fallback and bounded traffic | identity replacement, payload/cadence, stale data | Physical modules for supported measurements |
| MESH-003 | P3 | Not started · N · A, S | No cross-controller automation or distributed arbitration. | MESH-001, MESH-002, AUTO-009, SENS-006 | external readings feed existing rules; local authority and loop detection | Partitions/loops cannot create unsafe or conflicting commands | cycle, conflicting intent, broker outage and fallback | Partitioned multi-board bench |

## Maintenance and definition of done

In each change, reference the feature ID, review affected consumers and tests,
update status based on executed evidence, and add the smallest compatible test
coverage. Update the relevant existing contract and Unreleased changelog.
Before claiming completion, verify configuration versioning and migration,
input/failure handling, API/UI/OLED/MQTT/history effects where relevant, memory
and timing limits, and real hardware results or explicitly open acceptance.
Record unresolved questions with the owner or prerequisite, and distinguish
compiled, simulated and physical evidence. Do not make channel, voltage or
hardware capability changes from a roadmap assumption.
